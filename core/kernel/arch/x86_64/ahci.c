#include "ahci.h"
#include "console.h"
#include "pmm.h"
#include "storage_geometry.h"

#define X86_64_AHCI_CAP_S64A (1U << 31U)
#define X86_64_AHCI_CAP_SNCQ (1U << 30U)
#define X86_64_AHCI_CAP_NCS_SHIFT 8U
#define X86_64_AHCI_CAP_NCS_MASK 0x1FU
#define X86_64_AHCI_MAX_PORTS 32U
#define X86_64_AHCI_PORT_DET_PRESENT 0x03U
#define X86_64_AHCI_PORT_IPM_ACTIVE 0x01U
#define X86_64_AHCI_SIG_ATA 0x00000101U
#define X86_64_AHCI_SIG_ATAPI 0xEB140101U
#define X86_64_AHCI_COMMAND_ENGINE_PAGES 4U
#define X86_64_AHCI_PORT_CMD_ST (1U << 0U)
#define X86_64_AHCI_PORT_CMD_FRE (1U << 4U)
#define X86_64_AHCI_PORT_CMD_FR (1U << 14U)
#define X86_64_AHCI_PORT_CMD_CR (1U << 15U)
#define X86_64_AHCI_TFD_STS_ERR (1U << 0U)
#define X86_64_AHCI_TFD_STS_DRQ (1U << 3U)
#define X86_64_AHCI_TFD_STS_BSY (1U << 7U)
#define X86_64_AHCI_PxIS_TFES (1U << 30U)
#define X86_64_AHCI_FIS_TYPE_REG_H2D 0x27U
#define X86_64_AHCI_ATA_CMD_FLUSH_EXT 0xEAU
#define X86_64_AHCI_ATA_CMD_IDENTIFY 0xECU
#define X86_64_AHCI_ATA_CMD_READ_DMA_EXT 0x25U
#define X86_64_AHCI_ATA_CMD_WRITE_DMA_EXT 0x35U
#define X86_64_AHCI_COMMAND_HEADER_CFL_DWORDS 5U
#define X86_64_AHCI_COMMAND_HEADER_WRITE (1U << 6U)
#define X86_64_AHCI_COMMAND_HEADER_PRDTL_ONE 1U
#define X86_64_AHCI_COMMAND_HEADER_BYTES 32U
#define X86_64_AHCI_COMMAND_TABLE_PRDT_OFFSET 0x80U
#define X86_64_AHCI_SECTOR_BYTES 512U
#define X86_64_AHCI_WRITE_SMOKE_LBA 8ULL
#define X86_64_AHCI_ENGINE_SPIN_LIMIT 100000U
#define X86_64_AHCI_COMMAND_SPIN_LIMIT 1000000U

static struct x86_64_ahci_state published_ahci_state;

struct x86_64_ahci_hba_memory {
    volatile u32 cap;
    volatile u32 ghc;
    volatile u32 is;
    volatile u32 pi;
};

struct x86_64_ahci_port_registers {
    volatile u32 clb;
    volatile u32 clbu;
    volatile u32 fb;
    volatile u32 fbu;
    volatile u32 is;
    volatile u32 ie;
    volatile u32 cmd;
    volatile u32 rsv0;
    volatile u32 tfd;
    volatile u32 sig;
    volatile u32 ssts;
    volatile u32 sctl;
    volatile u32 serr;
    volatile u32 sact;
    volatile u32 ci;
    volatile u32 sntf;
    volatile u32 fbs;
};

struct x86_64_ahci_command_header {
    volatile u16 flags;
    volatile u16 prdtl;
    volatile u32 prdbc;
    volatile u32 ctba;
    volatile u32 ctbau;
    volatile u32 reserved[4];
};

struct x86_64_ahci_prdt_entry {
    volatile u32 dba;
    volatile u32 dbau;
    volatile u32 reserved;
    volatile u32 dbc;
};

static void clear_page(u64 page)
{
    u8 *bytes = (u8 *)page;
    for (usize i = 0U; i < X86_64_PAGE_SIZE; ++i) {
        bytes[i] = 0U;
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

static u32 allocate_page(u64 *page)
{
    u64 allocated = x86_64_pmm_alloc_page();
    if (allocated == X86_64_PMM_INVALID_PAGE) {
        *page = 0ULL;
        return 0U;
    }

    clear_page(allocated);
    *page = allocated;
    return 1U;
}

static void clear_ahci_state(struct x86_64_ahci_state *state)
{
    state->initialized = 0U;
    state->diagnostic_writes_allowed = 0U;
    state->controller_found = 0U;
    state->bar_ready = 0U;
    state->mmio_mapped = 0U;
    state->hba_probe_safe = 0U;
    state->hba_registers_read = 0U;
    state->hba_ports_implemented = 0U;
    state->hba_command_slots = 0U;
    state->hba_64bit_capable = 0U;
    state->hba_ncq_capable = 0U;
    state->ports_scanned = 0U;
    state->device_ports = 0U;
    state->sata_device_ports = 0U;
    state->atapi_device_ports = 0U;
    state->first_device_port = 0U;
    state->first_device_signature = 0U;
    state->first_device_status = 0U;
    state->sector_count = 0ULL;
    state->flush_ext_supported = 0U;
    state->command_buffers_allocated = 0U;
    state->command_list_page = 0ULL;
    state->received_fis_page = 0ULL;
    state->command_table_page = 0ULL;
    state->dma_buffer_page = 0ULL;
    state->command_port_programmed = 0U;
    state->command_list_bound = 0U;
    state->received_fis_bound = 0U;
    state->command_engine_stopped = 0U;
    state->command_engine_started = 0U;
    state->command_engine_ready = 0U;
    state->read_slot_ready = 0U;
    state->read_command_prepared = 0U;
    state->read_command_issued = 0U;
    state->read_command_completed = 0U;
    state->read_sector_ready = 0U;
    state->read_sector_zeroed = 0U;
    state->read_error = 0U;
    state->write_slot_ready = 0U;
    state->write_command_prepared = 0U;
    state->write_command_issued = 0U;
    state->write_command_completed = 0U;
    state->write_sector_ready = 0U;
    state->write_error = 0U;
    state->write_readback_ready = 0U;
    state->write_pattern_ok = 0U;
    state->driver_ready = 0U;
}

static void wait_for_port_bits_clear(struct x86_64_ahci_port_registers *port_regs,
                                     u32 bits,
                                     u32 *cleared)
{
    *cleared = 0U;
    for (u32 i = 0U; i < X86_64_AHCI_ENGINE_SPIN_LIMIT; ++i) {
        if ((port_regs->cmd & bits) == 0U) {
            *cleared = 1U;
            return;
        }
    }
}

static void allocate_command_engine_buffers(struct x86_64_ahci_state *state)
{
    if (state->sata_device_ports == 0U) {
        return;
    }

    if ((allocate_page(&state->command_list_page) == 0U) ||
        (allocate_page(&state->received_fis_page) == 0U) ||
        (allocate_page(&state->command_table_page) == 0U) ||
        (allocate_page(&state->dma_buffer_page) == 0U)) {
        return;
    }

    state->command_buffers_allocated = X86_64_AHCI_COMMAND_ENGINE_PAGES;
}

static struct x86_64_ahci_port_registers *selected_port_regs(
    const struct x86_64_ahci_state *state,
    const struct x86_64_storage_hw_state *storage)
{
    u64 port_base = storage->ahci_mmio_virtual_address +
                    0x100ULL + ((u64)state->first_device_port * 0x80ULL);
    return (struct x86_64_ahci_port_registers *)port_base;
}

static void bind_command_engine_buffers(struct x86_64_ahci_state *state,
                                        const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_ahci_port_registers *port_regs;
    u32 clb_hi = upper32(state->command_list_page);
    u32 fb_hi = upper32(state->received_fis_page);

    if (state->command_buffers_allocated != X86_64_AHCI_COMMAND_ENGINE_PAGES) {
        return;
    }

    if ((state->hba_64bit_capable == 0U) && ((clb_hi != 0U) || (fb_hi != 0U))) {
        return;
    }

    port_regs = selected_port_regs(state, storage);
    /* Never replace firmware DMA pointers while commands are active. */
    if (port_regs->ci != 0U || port_regs->sact != 0U) return;
    port_regs->cmd &= ~X86_64_AHCI_PORT_CMD_ST;
    u32 stopped = 0U;
    wait_for_port_bits_clear(port_regs, X86_64_AHCI_PORT_CMD_CR, &stopped);
    if (!stopped) return;
    port_regs->cmd &= ~X86_64_AHCI_PORT_CMD_FRE;
    wait_for_port_bits_clear(port_regs, X86_64_AHCI_PORT_CMD_FR, &stopped);
    if (!stopped || port_regs->ci != 0U || port_regs->sact != 0U) return;
    state->command_engine_stopped = 1U;

    port_regs->clb = lower32(state->command_list_page);
    port_regs->clbu = clb_hi;
    port_regs->fb = lower32(state->received_fis_page);
    port_regs->fbu = fb_hi;

    state->command_list_bound =
        ((port_regs->clb == lower32(state->command_list_page)) &&
         (port_regs->clbu == clb_hi)) ? 1U : 0U;
    state->received_fis_bound =
        ((port_regs->fb == lower32(state->received_fis_page)) &&
         (port_regs->fbu == fb_hi)) ? 1U : 0U;
    state->command_port_programmed =
        ((state->command_list_bound != 0U) &&
         (state->received_fis_bound != 0U)) ? 1U : 0U;
}

static void start_command_engine(struct x86_64_ahci_state *state,
                                 const struct x86_64_storage_hw_state *storage)
{
    struct x86_64_ahci_port_registers *port_regs;
    if (state->command_port_programmed == 0U || state->command_engine_stopped == 0U) {
        return;
    }

    port_regs = selected_port_regs(state, storage);
    port_regs->cmd |= X86_64_AHCI_PORT_CMD_FRE;
    port_regs->cmd |= X86_64_AHCI_PORT_CMD_ST;
    state->command_engine_started =
        ((port_regs->cmd & (X86_64_AHCI_PORT_CMD_ST | X86_64_AHCI_PORT_CMD_FRE)) ==
         (X86_64_AHCI_PORT_CMD_ST | X86_64_AHCI_PORT_CMD_FRE)) ? 1U : 0U;
    state->command_engine_ready = state->command_engine_started;
}

static u32 sector_is_zeroed(u64 page)
{
    const u8 *bytes = (const u8 *)page;
    for (usize i = 0U; i < X86_64_AHCI_SECTOR_BYTES; ++i) {
        if (bytes[i] != 0U) {
            return 0U;
        }
    }

    return 1U;
}

static void fill_write_smoke_pattern(u64 page)
{
    u8 *bytes = (u8 *)page;
    for (usize i = 0U; i < X86_64_AHCI_SECTOR_BYTES; ++i) {
        bytes[i] = (u8)((i ^ 0x5AU) & 0xFFU);
    }
}

static u32 sector_matches_write_smoke_pattern(u64 page)
{
    const u8 *bytes = (const u8 *)page;
    for (usize i = 0U; i < X86_64_AHCI_SECTOR_BYTES; ++i) {
        if (bytes[i] != (u8)((i ^ 0x5AU) & 0xFFU)) {
            return 0U;
        }
    }

    return 1U;
}

static void copy_bytes(void *dest, const void *src, usize size)
{
    u8 *dest_bytes = (u8 *)dest;
    const u8 *src_bytes = (const u8 *)src;
    for (usize i = 0U; i < size; ++i) {
        dest_bytes[i] = src_bytes[i];
    }
}

static void reset_read_request_state(struct x86_64_ahci_state *state)
{
    state->read_slot_ready = 0U;
    state->read_command_prepared = 0U;
    state->read_command_issued = 0U;
    state->read_command_completed = 0U;
    state->read_sector_ready = 0U;
    state->read_sector_zeroed = 0U;
    state->read_error = 0U;
}

static void reset_write_request_state(struct x86_64_ahci_state *state)
{
    state->write_slot_ready = 0U;
    state->write_command_prepared = 0U;
    state->write_command_issued = 0U;
    state->write_command_completed = 0U;
    state->write_sector_ready = 0U;
    state->write_error = 0U;
}

static void reset_write_smoke_state(struct x86_64_ahci_state *state)
{
    reset_write_request_state(state);
    state->write_readback_ready = 0U;
    state->write_pattern_ok = 0U;
}

static void prepare_dma_ext_command(struct x86_64_ahci_state *state,
                                    u64 lba,
                                    u32 command,
                                    u32 is_write)
{
    struct x86_64_ahci_command_header *header =
        (struct x86_64_ahci_command_header *)state->command_list_page;
    u8 *table = (u8 *)state->command_table_page;
    struct x86_64_ahci_prdt_entry *prdt =
        (struct x86_64_ahci_prdt_entry *)(state->command_table_page +
                                          X86_64_AHCI_COMMAND_TABLE_PRDT_OFFSET);
    u32 table_hi = upper32(state->command_table_page);
    u32 buffer_hi = upper32(state->dma_buffer_page);

    if (state->command_engine_ready == 0U ||
        (is_write && !state->diagnostic_writes_allowed) ||
        (command != X86_64_AHCI_ATA_CMD_IDENTIFY && lba >= state->sector_count)) {
        return;
    }

    if ((state->hba_64bit_capable == 0U) && ((table_hi != 0U) || (buffer_hi != 0U))) {
        return;
    }

    clear_page(state->command_list_page);
    clear_page(state->command_table_page);
    if (is_write == 0U) {
        clear_page(state->dma_buffer_page);
    }

    header[0].flags = X86_64_AHCI_COMMAND_HEADER_CFL_DWORDS |
                      ((is_write != 0U) ? X86_64_AHCI_COMMAND_HEADER_WRITE : 0U);
    header[0].prdtl = X86_64_AHCI_COMMAND_HEADER_PRDTL_ONE;
    header[0].prdbc = 0U;
    header[0].ctba = lower32(state->command_table_page);
    header[0].ctbau = table_hi;

    table[0] = X86_64_AHCI_FIS_TYPE_REG_H2D;
    table[1] = 0x80U;
    table[2] = (u8)command;
    table[3] = 0U;
    table[4] = (u8)(lba & 0xFFULL);
    table[5] = (u8)((lba >> 8U) & 0xFFULL);
    table[6] = (u8)((lba >> 16U) & 0xFFULL);
    table[7] = command == X86_64_AHCI_ATA_CMD_IDENTIFY ? 0U : 0x40U;
    table[8] = (u8)((lba >> 24U) & 0xFFULL);
    table[9] = (u8)((lba >> 32U) & 0xFFULL);
    table[10] = (u8)((lba >> 40U) & 0xFFULL);
    table[11] = 0U;
    table[12] = command == X86_64_AHCI_ATA_CMD_IDENTIFY ? 0U : 1U;
    table[13] = 0U;

    prdt[0].dba = lower32(state->dma_buffer_page);
    prdt[0].dbau = buffer_hi;
    prdt[0].reserved = 0U;
    prdt[0].dbc = (X86_64_AHCI_SECTOR_BYTES - 1U) | (1U << 31U);

    u32 prepared =
        ((header[0].flags == (X86_64_AHCI_COMMAND_HEADER_CFL_DWORDS |
                              ((is_write != 0U) ? X86_64_AHCI_COMMAND_HEADER_WRITE : 0U))) &&
         (header[0].prdtl == X86_64_AHCI_COMMAND_HEADER_PRDTL_ONE) &&
         (header[0].ctba == lower32(state->command_table_page)) &&
         (header[0].ctbau == table_hi) &&
         (table[0] == X86_64_AHCI_FIS_TYPE_REG_H2D) &&
         (table[2] == (u8)command) &&
         (prdt[0].dba == lower32(state->dma_buffer_page)) &&
         (prdt[0].dbau == buffer_hi)) ? 1U : 0U;

    if (is_write != 0U) {
        state->write_command_prepared = prepared;
    } else {
        state->read_command_prepared = prepared;
    }
}

static void issue_dma_ext_command(struct x86_64_ahci_state *state,
                                  const struct x86_64_storage_hw_state *storage,
                                  u32 is_write)
{
    struct x86_64_ahci_port_registers *port_regs;
    u32 command_prepared = (is_write != 0U) ?
                           state->write_command_prepared :
                           state->read_command_prepared;

    if (command_prepared == 0U) {
        return;
    }

    port_regs = selected_port_regs(state, storage);
    port_regs->is = 0xFFFFFFFFU;
    port_regs->serr = 0xFFFFFFFFU;

    for (u32 i = 0U; i < X86_64_AHCI_COMMAND_SPIN_LIMIT; ++i) {
        if ((port_regs->tfd & (X86_64_AHCI_TFD_STS_BSY | X86_64_AHCI_TFD_STS_DRQ)) == 0U &&
            port_regs->ci == 0U && port_regs->sact == 0U) {
            if (is_write != 0U) {
                state->write_slot_ready = 1U;
            } else {
                state->read_slot_ready = 1U;
            }
            break;
        }
    }

    if (((is_write != 0U) ? state->write_slot_ready : state->read_slot_ready) == 0U) {
        return;
    }

    port_regs->ci = 1U;
    if (is_write != 0U) {
        state->write_command_issued = 1U;
    } else {
        state->read_command_issued = 1U;
    }

    for (u32 i = 0U; i < X86_64_AHCI_COMMAND_SPIN_LIMIT; ++i) {
        if ((port_regs->is & X86_64_AHCI_PxIS_TFES) != 0U) {
            if (is_write != 0U) {
                state->write_error = 1U;
            } else {
                state->read_error = 1U;
            }
            return;
        }

        if ((port_regs->tfd & X86_64_AHCI_TFD_STS_ERR) != 0U) {
            if (is_write != 0U) {
                state->write_error = 1U;
            } else {
                state->read_error = 1U;
            }
            return;
        }

        if ((port_regs->ci & 1U) == 0U) {
            const struct x86_64_ahci_command_header *header =
                (const struct x86_64_ahci_command_header *)state->command_list_page;
            if (header[0].prdbc != X86_64_AHCI_SECTOR_BYTES) return;
            if (is_write != 0U) {
                state->write_command_completed = 1U;
            } else {
                state->read_command_completed = 1U;
            }
            break;
        }
    }

    if (((is_write != 0U) ? state->write_command_completed : state->read_command_completed) == 0U) {
        return;
    }

    if (is_write != 0U) {
        state->write_sector_ready = 1U;
    } else {
        state->read_sector_ready = 1U;
        state->read_sector_zeroed = sector_is_zeroed(state->dma_buffer_page);
    }
}

static void report_read_smoke(const struct x86_64_ahci_state *state)
{
    x86_64_serial_write_u32("AHCI read slot ready: ", state->read_slot_ready);
    x86_64_serial_write_u32("AHCI read command prepared: ", state->read_command_prepared);
    x86_64_serial_write_u32("AHCI read command issued: ", state->read_command_issued);
    x86_64_serial_write_u32("AHCI read command completed: ", state->read_command_completed);
    x86_64_serial_write_u32("AHCI read sector ready: ", state->read_sector_ready);
    x86_64_serial_write_u32("AHCI read sector zeroed: ", state->read_sector_zeroed);
    x86_64_serial_write_u32("AHCI read error: ", state->read_error);
}

static void report_write_smoke(const struct x86_64_ahci_state *state)
{
    x86_64_serial_write_u32("AHCI write smoke LBA: ", (u32)X86_64_AHCI_WRITE_SMOKE_LBA);
    x86_64_serial_write_u32("AHCI write slot ready: ", state->write_slot_ready);
    x86_64_serial_write_u32("AHCI write command prepared: ", state->write_command_prepared);
    x86_64_serial_write_u32("AHCI write command issued: ", state->write_command_issued);
    x86_64_serial_write_u32("AHCI write command completed: ", state->write_command_completed);
    x86_64_serial_write_u32("AHCI write sector ready: ", state->write_sector_ready);
    x86_64_serial_write_u32("AHCI write error: ", state->write_error);
    x86_64_serial_write_u32("AHCI write readback ready: ", state->write_readback_ready);
    x86_64_serial_write_u32("AHCI write pattern ok: ", state->write_pattern_ok);
}

static u32 identify_device(struct x86_64_ahci_state *state,
                           const struct x86_64_storage_hw_state *storage)
{
    if (state->first_device_signature != X86_64_AHCI_SIG_ATA) return 0U;
    reset_read_request_state(state);
    prepare_dma_ext_command(state, 0ULL, X86_64_AHCI_ATA_CMD_IDENTIFY, 0U);
    issue_dma_ext_command(state, storage, 0U);
    if (state->read_sector_ready == 0U || state->read_error != 0U) return 0U;
    state->sector_count = x86_64_ata_identify_sectors(
        (const u8 *)state->dma_buffer_page, X86_64_AHCI_SECTOR_BYTES);
    state->flush_ext_supported=x86_64_ata_flush_ext_supported(
        (const u8 *)state->dma_buffer_page,X86_64_AHCI_SECTOR_BYTES);
    return state->sector_count > X86_64_AHCI_WRITE_SMOKE_LBA;
}

static void run_read_smoke(struct x86_64_ahci_state *state,
                           const struct x86_64_storage_hw_state *storage, u32 require_blank)
{
    reset_read_request_state(state);
    prepare_dma_ext_command(state, 0ULL, X86_64_AHCI_ATA_CMD_READ_DMA_EXT, 0U);
    issue_dma_ext_command(state, storage, 0U);
    state->driver_ready =
        ((state->read_sector_ready != 0U) &&
         (!require_blank || state->read_sector_zeroed != 0U) &&
         (state->read_error == 0U)) ? 1U : 0U;
    report_read_smoke(state);
}

static void run_write_smoke(struct x86_64_ahci_state *state,
                            const struct x86_64_storage_hw_state *storage)
{
    reset_write_smoke_state(state);
    if (state->driver_ready == 0U) {
        return;
    }
    reset_read_request_state(state);
    prepare_dma_ext_command(state, X86_64_AHCI_WRITE_SMOKE_LBA,
                            X86_64_AHCI_ATA_CMD_READ_DMA_EXT, 0U);
    issue_dma_ext_command(state, storage, 0U);
    if (state->read_sector_ready == 0U || state->read_error != 0U ||
        sector_is_zeroed(state->dma_buffer_page) == 0U) {
        state->driver_ready = 0U;
        return;
    }
    fill_write_smoke_pattern(state->dma_buffer_page);
    prepare_dma_ext_command(state, X86_64_AHCI_WRITE_SMOKE_LBA,
                            X86_64_AHCI_ATA_CMD_WRITE_DMA_EXT, 1U);
    issue_dma_ext_command(state, storage, 1U);

    if ((state->write_sector_ready != 0U) && (state->write_error == 0U)) {
        reset_read_request_state(state);
        prepare_dma_ext_command(state, X86_64_AHCI_WRITE_SMOKE_LBA,
                                X86_64_AHCI_ATA_CMD_READ_DMA_EXT, 0U);
        issue_dma_ext_command(state, storage, 0U);
        state->write_readback_ready =
            ((state->read_sector_ready != 0U) && (state->read_error == 0U)) ? 1U : 0U;
        state->write_pattern_ok =
            ((state->write_readback_ready != 0U) &&
             (sector_matches_write_smoke_pattern(state->dma_buffer_page) != 0U)) ? 1U : 0U;
    }

    state->driver_ready =
        ((state->driver_ready != 0U) &&
         (state->write_sector_ready != 0U) &&
         (state->write_error == 0U) &&
         (state->write_readback_ready != 0U) &&
         (state->write_pattern_ok != 0U)) ? 1U : 0U;
    report_write_smoke(state);
}

u32 x86_64_ahci_read_sector(struct x86_64_ahci_state *state,
                            const struct x86_64_storage_hw_state *storage,
                            u64 lba,
                            void *buffer)
{
    if ((state == (struct x86_64_ahci_state *)0) ||
        (storage == (const struct x86_64_storage_hw_state *)0) ||
        (buffer == (void *)0) ||
        (state->driver_ready == 0U) ||
        (state->command_engine_ready == 0U) ||
        (lba >= state->sector_count)) {
        return 0U;
    }

    reset_read_request_state(state);
    prepare_dma_ext_command(state, lba, X86_64_AHCI_ATA_CMD_READ_DMA_EXT, 0U);
    issue_dma_ext_command(state, storage, 0U);
    if ((state->read_sector_ready == 0U) || (state->read_error != 0U)) {
        state->driver_ready = state->command_engine_ready = 0U;
        return 0U;
    }

    copy_bytes(buffer, (const void *)state->dma_buffer_page, X86_64_AHCI_SECTOR_BYTES);
    return 1U;
}

/* Non-data FLUSH CACHE EXT command. This path is deliberately restricted to
 * the disposable smoke mode; a timeout poisons the engine rather than
 * allowing new DMA commands to reuse potentially live command buffers. */
u32 x86_64_ahci_flush(struct x86_64_ahci_state *state,
                        const struct x86_64_storage_hw_state *storage)
{
    if (!state || !storage || !state->diagnostic_writes_allowed ||
        !state->driver_ready || !state->write_pattern_ok ||
        !state->command_engine_ready || !state->flush_ext_supported) return 0U;
    struct x86_64_ahci_port_registers *port=selected_port_regs(state,storage);
    if (port->ci || port->sact ||
        (port->tfd&(X86_64_AHCI_TFD_STS_BSY|X86_64_AHCI_TFD_STS_DRQ))) goto fail;
    clear_page(state->command_list_page);
    clear_page(state->command_table_page);
    struct x86_64_ahci_command_header *header=(void *)state->command_list_page;
    u8 *table=(void *)state->command_table_page;
    header[0].flags=X86_64_AHCI_COMMAND_HEADER_CFL_DWORDS;
    header[0].ctba=lower32(state->command_table_page);
    header[0].ctbau=upper32(state->command_table_page);
    /* No PRDT or DMA buffer, write bit clear. */
    table[0]=X86_64_AHCI_FIS_TYPE_REG_H2D;
    table[1]=0x80U;
    table[2]=X86_64_AHCI_ATA_CMD_FLUSH_EXT;
    port->is=0xffffffffU;
    port->serr=0xffffffffU;
    __asm__ volatile ("" ::: "memory");
    port->ci=1U;
    for (u32 i=0; i<X86_64_AHCI_COMMAND_SPIN_LIMIT; ++i) {
        if ((port->is&X86_64_AHCI_PxIS_TFES) || (port->tfd&X86_64_AHCI_TFD_STS_ERR)) break;
        if (!(port->ci&1U) && !(port->tfd&(X86_64_AHCI_TFD_STS_BSY|X86_64_AHCI_TFD_STS_DRQ))) return 1U;
        __asm__ volatile ("pause");
    }
fail:
    state->driver_ready=0U;
    state->command_engine_ready=0U;
    return 0U;
}

u32 x86_64_ahci_write_sector(struct x86_64_ahci_state *state,
                             const struct x86_64_storage_hw_state *storage,
                             u64 lba,
                             const void *buffer)
{
    if ((state == (struct x86_64_ahci_state *)0) ||
        (storage == (const struct x86_64_storage_hw_state *)0) ||
        (buffer == (const void *)0) ||
        (!state->diagnostic_writes_allowed || !state->write_pattern_ok || !state->driver_ready) ||
        (state->command_engine_ready == 0U) ||
        (lba >= state->sector_count)) {
        return 0U;
    }

    reset_write_request_state(state);
    copy_bytes((void *)state->dma_buffer_page, buffer, X86_64_AHCI_SECTOR_BYTES);
    prepare_dma_ext_command(state, lba, X86_64_AHCI_ATA_CMD_WRITE_DMA_EXT, 1U);
    issue_dma_ext_command(state, storage, 1U);
    if ((state->write_sector_ready == 0U) || (state->write_error != 0U)) {
        state->driver_ready = state->command_engine_ready = 0U;
        return 0U;
    }

    return 1U;
}

void x86_64_ahci_probe(struct x86_64_ahci_state *state,
                       const struct x86_64_storage_hw_state *storage,
                       u32 storage_mode)
{
    clear_ahci_state(state);

    if (storage == 0 || (storage_mode != X86_64_STORAGE_DISPOSABLE_SMOKE &&
                         storage_mode != X86_64_STORAGE_INSTALLED_READ_ONLY)) {
        return;
    }

    state->diagnostic_writes_allowed = storage_mode == X86_64_STORAGE_DISPOSABLE_SMOKE;
    state->controller_found = storage->ahci_controller_found;
    state->bar_ready = storage->ahci_mmio_bar_ready;
    state->mmio_mapped = storage->ahci_mmio_mapped;
    state->hba_probe_safe =
        ((state->controller_found != 0U) &&
         (state->bar_ready != 0U) &&
         (state->mmio_mapped != 0U)) ? 1U : 0U;

    if (state->hba_probe_safe != 0U) {
        const struct x86_64_ahci_hba_memory *hba =
            (const struct x86_64_ahci_hba_memory *)storage->ahci_mmio_virtual_address;
        u32 cap = hba->cap;
        state->hba_ports_implemented = hba->pi;
        state->hba_command_slots = ((cap >> X86_64_AHCI_CAP_NCS_SHIFT) &
                                    X86_64_AHCI_CAP_NCS_MASK) + 1U;
        state->hba_64bit_capable = ((cap & X86_64_AHCI_CAP_S64A) != 0U) ? 1U : 0U;
        state->hba_ncq_capable = ((cap & X86_64_AHCI_CAP_SNCQ) != 0U) ? 1U : 0U;
        state->hba_registers_read = 1U;

        for (u32 port = 0U; port < X86_64_AHCI_MAX_PORTS; ++port) {
            u32 port_bit = 1U << port;
            if ((state->hba_ports_implemented & port_bit) == 0U) {
                continue;
            }

            const struct x86_64_ahci_port_registers *port_regs =
                (const struct x86_64_ahci_port_registers *)
                (storage->ahci_mmio_virtual_address + 0x100ULL + ((u64)port * 0x80ULL));
            u32 ssts = port_regs->ssts;
            u32 det = ssts & 0x0FU;
            u32 ipm = (ssts >> 8U) & 0x0FU;
            u32 sig = port_regs->sig;

            if ((det != X86_64_AHCI_PORT_DET_PRESENT) ||
                (ipm != X86_64_AHCI_PORT_IPM_ACTIVE)) {
                continue;
            }

            state->device_ports |= port_bit;
            if (state->ports_scanned == 0U ||
                (sig == X86_64_AHCI_SIG_ATA && state->first_device_signature != X86_64_AHCI_SIG_ATA)) {
                state->first_device_port = port;
                state->first_device_signature = sig;
                state->first_device_status = ssts;
            }

            if (sig == X86_64_AHCI_SIG_ATAPI) {
                state->atapi_device_ports |= port_bit;
            } else if (sig == X86_64_AHCI_SIG_ATA) {
                state->sata_device_ports |= port_bit;
            }

            state->ports_scanned++;
        }

        if (storage_mode == X86_64_STORAGE_INSTALLED_READ_ONLY &&
            (state->sata_device_ports & (state->sata_device_ports - 1U))) return;
        allocate_command_engine_buffers(state);
        bind_command_engine_buffers(state, storage);
        start_command_engine(state, storage);
        if (identify_device(state, storage)) {
            run_read_smoke(state, storage, state->diagnostic_writes_allowed);
            if (state->diagnostic_writes_allowed) run_write_smoke(state, storage);
        }
    }

    state->initialized = 1U;
}

void x86_64_ahci_publish_state(const struct x86_64_ahci_state *state)
{
    if (state == (const struct x86_64_ahci_state *)0) {
        return;
    }

    published_ahci_state = *state;
}

const struct x86_64_ahci_state *x86_64_ahci_get_state(void)
{
    return &published_ahci_state;
}
