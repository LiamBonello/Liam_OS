#include "nvme.h"

#include "memory_layout.h"
#include "pmm.h"
#include "storage_geometry.h"

#define X86_64_NVME_REG_CAP 0x0000U
#define X86_64_NVME_REG_INTMS 0x000CU
#define X86_64_NVME_REG_INTMC 0x0010U
#define X86_64_NVME_REG_CC 0x0014U
#define X86_64_NVME_REG_CSTS 0x001CU
#define X86_64_NVME_REG_AQA 0x0024U
#define X86_64_NVME_REG_ASQ 0x0028U
#define X86_64_NVME_REG_ACQ 0x0030U
#define X86_64_NVME_DOORBELL_BASE 0x1000U
#define X86_64_NVME_CSTS_RDY 0x00000001U
#define X86_64_NVME_CC_EN 0x00000001U
#define X86_64_NVME_CC_IOSQES_SHIFT 16U
#define X86_64_NVME_CC_IOCQES_SHIFT 20U
#define X86_64_NVME_ADMIN_IDENTIFY 0x06U
#define X86_64_NVME_ADMIN_CREATE_IO_SQ 0x01U
#define X86_64_NVME_ADMIN_CREATE_IO_CQ 0x05U
#define X86_64_NVME_IO_FLUSH 0x00U
#define X86_64_NVME_IO_WRITE 0x01U
#define X86_64_NVME_IO_READ 0x02U
#define X86_64_NVME_ADMIN_QUEUE_ENTRIES 16U
#define X86_64_NVME_IO_QUEUE_ENTRIES 16U
#define X86_64_NVME_IO_QUEUE_ID 1U
#define X86_64_NVME_NAMESPACE_ID 1U
#define X86_64_NVME_IDENTIFY_CONTROLLER 1U
#define X86_64_NVME_IDENTIFY_NAMESPACE 0U
#define X86_64_NVME_SECTOR_BYTES 512U
#define X86_64_NVME_WRITE_SMOKE_LBA 8ULL
#define X86_64_NVME_COMMAND_SPIN_LIMIT 1000000U
#define X86_64_NVME_READY_SPIN_LIMIT 1000000U

struct x86_64_nvme_command {
    volatile u8 opcode;
    volatile u8 flags;
    volatile u16 cid;
    volatile u32 nsid;
    volatile u64 reserved2;
    volatile u64 metadata;
    volatile u64 prp1;
    volatile u64 prp2;
    volatile u32 cdw10;
    volatile u32 cdw11;
    volatile u32 cdw12;
    volatile u32 cdw13;
    volatile u32 cdw14;
    volatile u32 cdw15;
};

struct x86_64_nvme_completion {
    volatile u32 result;
    volatile u32 reserved;
    volatile u16 sq_head;
    volatile u16 sq_id;
    volatile u16 cid;
    volatile u16 status;
};

static u32 admin_sq_tail;
static u32 admin_cq_head;
static u32 admin_cq_phase;
static u32 io_sq_tail;
static u32 io_cq_head;
static u32 io_cq_phase;
static u16 next_command_id;
static struct x86_64_nvme_state *active_nvme_state;
static const struct x86_64_storage_hw_state *active_nvme_storage;
static struct x86_64_nvme_state published_nvme_state;

static void clear_bytes(void *ptr, usize size)
{
    u8 *bytes = (u8 *)ptr;
    for (usize i = 0U; i < size; ++i) {
        bytes[i] = 0U;
    }
}

static void copy_bytes(void *dest, const void *src, usize size)
{
    u8 *dest_bytes = (u8 *)dest;
    const u8 *src_bytes = (const u8 *)src;
    for (usize i = 0U; i < size; ++i) {
        dest_bytes[i] = src_bytes[i];
    }
}

static u32 lower32(u64 value)
{
    return (u32)(value & 0xFFFFFFFFULL);
}

static u32 upper32(u64 value)
{
    return (u32)((value >> 32U) & 0xFFFFFFFFULL);
}

static u32 mmio_read32(u64 mmio_base, u32 register_offset)
{
    volatile const u32 *register32 = (volatile const u32 *)(mmio_base + (u64)register_offset);
    return *register32;
}

static void mmio_write32(u64 mmio_base, u32 register_offset, u32 value)
{
    volatile u32 *register32 = (volatile u32 *)(mmio_base + (u64)register_offset);
    *register32 = value;
    __asm__ volatile ("" ::: "memory");
}

static void mmio_write64(u64 mmio_base, u32 register_offset, u64 value)
{
    volatile u64 *register64 = (volatile u64 *)(mmio_base + (u64)register_offset);
    *register64 = value;
    __asm__ volatile ("" ::: "memory");
}

static u32 doorbell_stride(const struct x86_64_storage_hw_state *storage)
{
    u32 dstrd = (u32)((storage->nvme_cap >> 32U) & 0x0FULL);
    return 4U << dstrd;
}

static u32 sq_tail_doorbell(const struct x86_64_storage_hw_state *storage, u32 queue_id)
{
    return X86_64_NVME_DOORBELL_BASE + ((2U * queue_id) * doorbell_stride(storage));
}

static u32 cq_head_doorbell(const struct x86_64_storage_hw_state *storage, u32 queue_id)
{
    return X86_64_NVME_DOORBELL_BASE + (((2U * queue_id) + 1U) * doorbell_stride(storage));
}

static u32 allocate_page(u64 *page)
{
    u64 allocated = x86_64_pmm_alloc_page();
    if (allocated == X86_64_PMM_INVALID_PAGE) {
        *page = 0ULL;
        return 0U;
    }

    clear_bytes((void *)allocated, X86_64_PAGE_SIZE);
    *page = allocated;
    return 1U;
}

static u32 allocate_nvme_pages(struct x86_64_nvme_state *state)
{
    if ((allocate_page(&state->admin_sq_page) == 0U) ||
        (allocate_page(&state->admin_cq_page) == 0U) ||
        (allocate_page(&state->io_sq_page) == 0U) ||
        (allocate_page(&state->io_cq_page) == 0U) ||
        (allocate_page(&state->identify_page) == 0U) ||
        (allocate_page(&state->dma_page) == 0U)) {
        return 0U;
    }

    state->admin_queue_entries = X86_64_NVME_ADMIN_QUEUE_ENTRIES;
    state->io_queue_entries = X86_64_NVME_IO_QUEUE_ENTRIES;
    state->queues_allocated = 1U;
    return 1U;
}

static u32 wait_csts_ready(u64 mmio_base, u32 ready)
{
    for (u32 i = 0U; i < X86_64_NVME_READY_SPIN_LIMIT; ++i) {
        u32 csts = mmio_read32(mmio_base, X86_64_NVME_REG_CSTS);
        u32 is_ready = ((csts & X86_64_NVME_CSTS_RDY) != 0U) ? 1U : 0U;
        if (is_ready == ready) {
            return 1U;
        }
    }

    return 0U;
}

static void disable_controller(struct x86_64_nvme_state *state,
                               const struct x86_64_storage_hw_state *storage)
{
    u32 cc = mmio_read32(storage->nvme_mmio_virtual_address, X86_64_NVME_REG_CC);
    if ((cc & X86_64_NVME_CC_EN) != 0U) {
        mmio_write32(storage->nvme_mmio_virtual_address,
                     X86_64_NVME_REG_CC,
                     cc & ~X86_64_NVME_CC_EN);
    }

    state->controller_disabled = wait_csts_ready(storage->nvme_mmio_virtual_address, 0U);
}

static void program_admin_queues(struct x86_64_nvme_state *state,
                                 const struct x86_64_storage_hw_state *storage)
{
    if (state->queues_allocated == 0U || state->controller_disabled == 0U) {
        return;
    }

    mmio_write32(storage->nvme_mmio_virtual_address, X86_64_NVME_REG_INTMS, 0xFFFFFFFFU);
    state->interrupts_masked = 1U;
    mmio_write32(storage->nvme_mmio_virtual_address,
                 X86_64_NVME_REG_AQA,
                 ((X86_64_NVME_ADMIN_QUEUE_ENTRIES - 1U) << 16U) |
                 (X86_64_NVME_ADMIN_QUEUE_ENTRIES - 1U));
    mmio_write64(storage->nvme_mmio_virtual_address,
                 X86_64_NVME_REG_ASQ,
                 state->admin_sq_page);
    mmio_write64(storage->nvme_mmio_virtual_address,
                 X86_64_NVME_REG_ACQ,
                 state->admin_cq_page);

    admin_sq_tail = 0U;
    admin_cq_head = 0U;
    admin_cq_phase = 1U;
    io_sq_tail = 0U;
    io_cq_head = 0U;
    io_cq_phase = 1U;
    next_command_id = 1U;
    state->admin_queues_programmed = 1U;
}

static void enable_controller(struct x86_64_nvme_state *state,
                              const struct x86_64_storage_hw_state *storage)
{
    u32 cc;

    if ((state->controller_disabled == 0U) ||
        (state->admin_queues_programmed == 0U)) {
        return;
    }

    cc = X86_64_NVME_CC_EN |
         (6U << X86_64_NVME_CC_IOSQES_SHIFT) |
         (4U << X86_64_NVME_CC_IOCQES_SHIFT);
    mmio_write32(storage->nvme_mmio_virtual_address, X86_64_NVME_REG_CC, cc);
    state->controller_enabled = wait_csts_ready(storage->nvme_mmio_virtual_address, 1U);
    state->admin_queue_ready = state->controller_enabled;
}

static u32 completion_success(const struct x86_64_nvme_completion *completion)
{
    return (((completion->status >> 1U) & 0x7FFFU) == 0U) ? 1U : 0U;
}

static void copy_nvme_command(struct x86_64_nvme_command *dest,
                              const struct x86_64_nvme_command *source)
{
    dest->opcode = source->opcode;
    dest->flags = source->flags;
    dest->cid = source->cid;
    dest->nsid = source->nsid;
    dest->reserved2 = source->reserved2;
    dest->metadata = source->metadata;
    dest->prp1 = source->prp1;
    dest->prp2 = source->prp2;
    dest->cdw10 = source->cdw10;
    dest->cdw11 = source->cdw11;
    dest->cdw12 = source->cdw12;
    dest->cdw13 = source->cdw13;
    dest->cdw14 = source->cdw14;
    dest->cdw15 = source->cdw15;
}

static u32 wait_for_completion(struct x86_64_nvme_state *state,
                               const struct x86_64_storage_hw_state *storage,
                               u32 queue_id,
                               u32 *cq_head,
                               u32 *cq_phase,
                               u16 command_id)
{
    struct x86_64_nvme_completion *cq =
        (struct x86_64_nvme_completion *)((queue_id == 0U) ?
                                          state->admin_cq_page :
                                          state->io_cq_page);
    u32 entries = (queue_id == 0U) ?
                  X86_64_NVME_ADMIN_QUEUE_ENTRIES :
                  X86_64_NVME_IO_QUEUE_ENTRIES;

    for (u32 i = 0U; i < X86_64_NVME_COMMAND_SPIN_LIMIT; ++i) {
        struct x86_64_nvme_completion *completion = &cq[*cq_head];
        if (((u32)completion->status & 1U) == *cq_phase) {
            u32 ok = ((completion->cid == command_id) &&
                      (completion->sq_id == queue_id) &&
                      (completion_success(completion) != 0U)) ? 1U : 0U;
            *cq_head = (*cq_head + 1U) % entries;
            if (*cq_head == 0U) {
                *cq_phase ^= 1U;
            }
            mmio_write32(storage->nvme_mmio_virtual_address,
                         cq_head_doorbell(storage, queue_id),
                         *cq_head);
            return ok;
        }
    }

    return 0U;
}

static u32 submit_admin_command(struct x86_64_nvme_state *state,
                                const struct x86_64_storage_hw_state *storage,
                                const struct x86_64_nvme_command *source)
{
    struct x86_64_nvme_command *sq =
        (struct x86_64_nvme_command *)state->admin_sq_page;
    u32 slot = admin_sq_tail;
    u16 command_id = next_command_id++;

    copy_nvme_command(&sq[slot], source);
    sq[slot].cid = command_id;
    __asm__ volatile ("" ::: "memory");
    admin_sq_tail = (admin_sq_tail + 1U) % X86_64_NVME_ADMIN_QUEUE_ENTRIES;
    mmio_write32(storage->nvme_mmio_virtual_address,
                 sq_tail_doorbell(storage, 0U),
                 admin_sq_tail);

    u32 completed = wait_for_completion(state, storage, 0U,
                                        &admin_cq_head, &admin_cq_phase,
                                        command_id);
    return completed;
}

static u32 submit_io_command(struct x86_64_nvme_state *state,
                             const struct x86_64_storage_hw_state *storage,
                             const struct x86_64_nvme_command *source)
{
    struct x86_64_nvme_command *sq =
        (struct x86_64_nvme_command *)state->io_sq_page;
    u32 slot = io_sq_tail;
    u16 command_id = next_command_id++;

    copy_nvme_command(&sq[slot], source);
    sq[slot].cid = command_id;
    __asm__ volatile ("" ::: "memory");
    io_sq_tail = (io_sq_tail + 1U) % X86_64_NVME_IO_QUEUE_ENTRIES;
    mmio_write32(storage->nvme_mmio_virtual_address,
                 sq_tail_doorbell(storage, X86_64_NVME_IO_QUEUE_ID),
                 io_sq_tail);

    return wait_for_completion(state, storage, X86_64_NVME_IO_QUEUE_ID,
                               &io_cq_head, &io_cq_phase,
                               command_id);
}

static u32 identify_controller(struct x86_64_nvme_state *state,
                               const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_nvme_command command;
    clear_bytes(&command, sizeof(command));
    clear_bytes((void *)state->identify_page, X86_64_PAGE_SIZE);

    command.opcode = X86_64_NVME_ADMIN_IDENTIFY;
    command.prp1 = state->identify_page;
    command.cdw10 = X86_64_NVME_IDENTIFY_CONTROLLER;
    state->identify_controller_issued = 1U;
    state->identify_controller_completed = submit_admin_command(state, storage, &command);
    return state->identify_controller_completed;
}

static u32 identify_namespace(struct x86_64_nvme_state *state,
                              const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_nvme_command command;
    const u8 *identify;

    clear_bytes(&command, sizeof(command));
    clear_bytes((void *)state->identify_page, X86_64_PAGE_SIZE);

    command.opcode = X86_64_NVME_ADMIN_IDENTIFY;
    command.nsid = X86_64_NVME_NAMESPACE_ID;
    command.prp1 = state->identify_page;
    command.cdw10 = X86_64_NVME_IDENTIFY_NAMESPACE;
    state->identify_namespace_issued = 1U;
    state->identify_namespace_completed = submit_admin_command(state, storage, &command);
    if (state->identify_namespace_completed == 0U) {
        return 0U;
    }

    identify = (const u8 *)state->identify_page;
    state->namespace_id = X86_64_NVME_NAMESPACE_ID;
    state->namespace_sectors = x86_64_nvme_identify_sectors(identify, X86_64_PAGE_SIZE);
    state->namespace_block_bytes = state->namespace_sectors != 0U ? X86_64_NVME_SECTOR_BYTES : 0U;
    state->namespace_ready = state->namespace_sectors > X86_64_NVME_WRITE_SMOKE_LBA;
    return state->namespace_ready;
}

static u32 create_io_completion_queue(struct x86_64_nvme_state *state,
                                      const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_nvme_command command;
    clear_bytes(&command, sizeof(command));

    command.opcode = X86_64_NVME_ADMIN_CREATE_IO_CQ;
    command.prp1 = state->io_cq_page;
    command.cdw10 = X86_64_NVME_IO_QUEUE_ID |
                    ((X86_64_NVME_IO_QUEUE_ENTRIES - 1U) << 16U);
    command.cdw11 = 1U;
    state->io_completion_queue_created = submit_admin_command(state, storage, &command);
    return state->io_completion_queue_created;
}

static u32 create_io_submission_queue(struct x86_64_nvme_state *state,
                                      const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_nvme_command command;
    clear_bytes(&command, sizeof(command));

    command.opcode = X86_64_NVME_ADMIN_CREATE_IO_SQ;
    command.prp1 = state->io_sq_page;
    command.cdw10 = X86_64_NVME_IO_QUEUE_ID |
                    ((X86_64_NVME_IO_QUEUE_ENTRIES - 1U) << 16U);
    command.cdw11 = 1U | (X86_64_NVME_IO_QUEUE_ID << 16U);
    state->io_submission_queue_created = submit_admin_command(state, storage, &command);
    state->io_queues_ready =
        ((state->io_completion_queue_created != 0U) &&
         (state->io_submission_queue_created != 0U)) ? 1U : 0U;
    return state->io_submission_queue_created;
}

static void fill_write_smoke_pattern(u64 page)
{
    u8 *bytes = (u8 *)page;
    for (usize i = 0U; i < X86_64_NVME_SECTOR_BYTES; ++i) {
        bytes[i] = (u8)((i ^ 0xA7U) & 0xFFU);
    }
}

static u32 sector_matches_write_smoke_pattern(u64 page)
{
    const u8 *bytes = (const u8 *)page;
    for (usize i = 0U; i < X86_64_NVME_SECTOR_BYTES; ++i) {
        if (bytes[i] != (u8)((i ^ 0xA7U) & 0xFFU)) {
            return 0U;
        }
    }

    return 1U;
}

static u32 submit_sector_io(struct x86_64_nvme_state *state,
                            const struct x86_64_storage_hw_state *storage,
                            u64 lba,
                            u32 opcode)
{
    struct x86_64_nvme_command command;
    if (state->namespace_ready == 0U || lba >= state->namespace_sectors ||
        (opcode != X86_64_NVME_IO_READ && opcode != X86_64_NVME_IO_WRITE) ||
        (opcode == X86_64_NVME_IO_WRITE && !state->diagnostic_writes_allowed)) return 0U;
    clear_bytes(&command, sizeof(command));

    command.opcode = (u8)opcode;
    command.nsid = state->namespace_id;
    command.prp1 = state->dma_page;
    command.cdw10 = lower32(lba);
    command.cdw11 = upper32(lba);
    command.cdw12 = 0U;
    return submit_io_command(state, storage, &command);
}

static void run_read_smoke(struct x86_64_nvme_state *state,
                           const struct x86_64_storage_hw_state *storage)
{
    clear_bytes((void *)state->dma_page, X86_64_PAGE_SIZE);
    state->read_command_issued = 1U;
    state->read_command_completed =
        submit_sector_io(state, storage, 0ULL, X86_64_NVME_IO_READ);
    state->read_error = (state->read_command_completed == 0U) ? 1U : 0U;
    state->read_sector_ready = (state->read_error == 0U) ? 1U : 0U;
}

static u32 diagnostic_sector_is_blank(const struct x86_64_nvme_state *state)
{
    const u8 *bytes = (const u8 *)state->dma_page;
    for (u32 i = 0U; i < X86_64_NVME_SECTOR_BYTES; ++i) {
        if (bytes[i] != 0U) {
            return 0U;
        }
    }
    return 1U;
}

static void run_write_smoke(struct x86_64_nvme_state *state,
                            const struct x86_64_storage_hw_state *storage)
{
    if (state->read_sector_ready == 0U || state->read_error != 0U ||
        diagnostic_sector_is_blank(state) == 0U) {
        return;
    }
    clear_bytes((void *)state->dma_page, X86_64_PAGE_SIZE);
    if (submit_sector_io(state, storage, X86_64_NVME_WRITE_SMOKE_LBA, X86_64_NVME_IO_READ) == 0U ||
        diagnostic_sector_is_blank(state) == 0U) {
        return;
    }
    fill_write_smoke_pattern(state->dma_page);
    state->write_command_issued = 1U;
    state->write_command_completed =
        submit_sector_io(state, storage, X86_64_NVME_WRITE_SMOKE_LBA, X86_64_NVME_IO_WRITE);
    state->write_error = (state->write_command_completed == 0U) ? 1U : 0U;
    state->write_sector_ready = (state->write_error == 0U) ? 1U : 0U;

    if (state->write_sector_ready == 0U) {
        return;
    }

    clear_bytes((void *)state->dma_page, X86_64_PAGE_SIZE);
    state->write_readback_ready =
        submit_sector_io(state, storage, X86_64_NVME_WRITE_SMOKE_LBA, X86_64_NVME_IO_READ);
    state->write_pattern_ok =
        ((state->write_readback_ready != 0U) &&
         (sector_matches_write_smoke_pattern(state->dma_page) != 0U)) ? 1U : 0U;
}

void x86_64_nvme_probe(struct x86_64_nvme_state *state,
                       const struct x86_64_storage_hw_state *storage,
                       u32 storage_mode)
{
    clear_bytes(state, sizeof(*state));

    if (storage == (const struct x86_64_storage_hw_state *)0 || (storage_mode != X86_64_STORAGE_DISPOSABLE_SMOKE &&
         storage_mode != X86_64_STORAGE_INSTALLED_READ_ONLY)) {
        return;
    }

    state->diagnostic_writes_allowed = storage_mode == X86_64_STORAGE_DISPOSABLE_SMOKE;
    state->controller_found = storage->nvme_controller_found;
    state->mmio_mapped = storage->nvme_mmio_mapped;
    state->registers_ready = storage->nvme_registers_read;
    state->controller_ready_before = storage->nvme_controller_ready;
    if ((state->controller_found == 0U) ||
        (state->mmio_mapped == 0U) ||
        (state->registers_ready == 0U)) {
        return;
    }

    active_nvme_state = state;
    active_nvme_storage = storage;

    /* Firmware may leave the controller running. Quiesce its DMA before
       allocating/clearing new queues, and never write queue registers if the
       disable handshake failed. This is especially important on self-boot. */
    disable_controller(state, storage);
    if (state->controller_disabled == 0U || allocate_nvme_pages(state) == 0U) {
        return;
    }
    program_admin_queues(state, storage);
    enable_controller(state, storage);
    if (state->admin_queue_ready == 0U) {
        return;
    }

    if (identify_controller(state, storage) == 0U) {
        return;
    }

    if (identify_namespace(state, storage) == 0U) {
        return;
    }

    if (create_io_completion_queue(state, storage) == 0U) {
        return;
    }

    if (create_io_submission_queue(state, storage) == 0U) {
        return;
    }

    run_read_smoke(state, storage);
    if (state->diagnostic_writes_allowed) run_write_smoke(state, storage);

    state->initialized = 1U;
    state->driver_ready =
        ((state->controller_enabled != 0U) &&
         (state->admin_queue_ready != 0U) &&
         (state->namespace_ready != 0U) &&
         (state->io_queues_ready != 0U) &&
         (state->read_sector_ready != 0U) &&
         (state->read_error == 0U) &&
         (!state->diagnostic_writes_allowed ||
          (state->write_sector_ready != 0U && state->write_error == 0U &&
           state->write_readback_ready != 0U && state->write_pattern_ok != 0U))) ? 1U : 0U;
}

u32 x86_64_nvme_read_sector(struct x86_64_nvme_state *state,
                            u64 lba,
                            void *buffer)
{
    if ((state == (struct x86_64_nvme_state *)0) ||
        (buffer == (void *)0) ||
        (state->driver_ready == 0U) ||
        (lba >= state->namespace_sectors) ||
        (active_nvme_state != state) ||
        (active_nvme_storage == (const struct x86_64_storage_hw_state *)0)) {
        return 0U;
    }

    clear_bytes((void *)state->dma_page, X86_64_PAGE_SIZE);
    if (submit_sector_io(state, active_nvme_storage, lba, X86_64_NVME_IO_READ) == 0U) {
        state->driver_ready=0U;
        return 0U;
    }

    copy_bytes(buffer, (const void *)state->dma_page, X86_64_NVME_SECTOR_BYTES);
    return 1U;
}

/* Namespace-specific non-data Flush. Not reachable from read-only boots. */
u32 x86_64_nvme_flush(struct x86_64_nvme_state *state)
{
    struct x86_64_nvme_command command;
    if (!state || !state->diagnostic_writes_allowed || !state->write_pattern_ok ||
        !state->driver_ready || !state->namespace_ready || !state->io_queues_ready ||
        active_nvme_state!=state || !active_nvme_storage) return 0U;
    clear_bytes(&command,sizeof(command));
    command.opcode=X86_64_NVME_IO_FLUSH;
    command.nsid=state->namespace_id;
    if (submit_io_command(state,active_nvme_storage,&command)) return 1U;
    state->driver_ready=0U;
    return 0U;
}

u32 x86_64_nvme_write_sector(struct x86_64_nvme_state *state,
                             u64 lba,
                             const void *buffer)
{
    if ((state == (struct x86_64_nvme_state *)0) ||
        (buffer == (const void *)0) ||
        (state->driver_ready == 0U) ||
        (!state->diagnostic_writes_allowed || !state->write_pattern_ok) ||
        (lba >= state->namespace_sectors) ||
        (active_nvme_state != state) ||
        (active_nvme_storage == (const struct x86_64_storage_hw_state *)0)) {
        return 0U;
    }

    copy_bytes((void *)state->dma_page, buffer, X86_64_NVME_SECTOR_BYTES);
    if (submit_sector_io(state, active_nvme_storage, lba, X86_64_NVME_IO_WRITE)) return 1U;
    state->driver_ready=0U;
    return 0U;
}

void x86_64_nvme_publish_state(const struct x86_64_nvme_state *state)
{
    if (state == (const struct x86_64_nvme_state *)0) {
        return;
    }

    published_nvme_state = *state;
}

const struct x86_64_nvme_state *x86_64_nvme_get_state(void)
{
    return &published_nvme_state;
}
