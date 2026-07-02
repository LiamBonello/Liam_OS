#include "block.h"

static struct x86_64_block_state block_state;
static struct x86_64_block_device block_devices[X86_64_BLOCK_MAX_DEVICES];

static void clear_bytes(void *ptr, usize size)
{
    u8 *bytes = (u8 *)ptr;
    for (usize i = 0U; i < size; ++i) {
        bytes[i] = 0U;
    }
}

static struct x86_64_block_device *find_device(u32 id)
{
    if (id >= X86_64_BLOCK_MAX_DEVICES) {
        return (struct x86_64_block_device *)0;
    }

    if (block_devices[id].registered == 0U) {
        return (struct x86_64_block_device *)0;
    }

    return &block_devices[id];
}

void x86_64_block_init(struct x86_64_block_state *state)
{
    clear_bytes(&block_state, sizeof(block_state));
    clear_bytes(block_devices, sizeof(block_devices));
    block_state.initialized = 1U;
    block_state.online = 1U;
    block_state.boot_device_id = X86_64_BLOCK_DEVICE_ID_NONE;

    if (state != &block_state) {
        *state = block_state;
    }
}

u32 x86_64_block_register_device(u32 id,
                                 u32 sector_size,
                                 u32 write_supported,
                                 void *context,
                                 x86_64_block_read_sector_fn read_sector,
                                 x86_64_block_write_sector_fn write_sector)
{
    if ((block_state.initialized == 0U) ||
        (id >= X86_64_BLOCK_MAX_DEVICES) ||
        (sector_size == 0U) ||
        (read_sector == (x86_64_block_read_sector_fn)0)) {
        return 0U;
    }

    block_devices[id].id = id;
    block_devices[id].registered = 1U;
    block_devices[id].sector_size = sector_size;
    block_devices[id].write_supported = write_supported;
    block_devices[id].context = context;
    block_devices[id].read_sector = read_sector;
    block_devices[id].write_sector = write_sector;

    block_state.devices_registered += 1U;
    if (block_state.boot_device_id == X86_64_BLOCK_DEVICE_ID_NONE) {
        block_state.boot_device_id = id;
        block_state.sector_size = sector_size;
        block_state.write_supported = write_supported;
    }

    block_state.driver_ready = 0U;

    return 1U;
}

u32 x86_64_block_read_sector(u32 id, u64 lba, void *buffer)
{
    struct x86_64_block_device *device = find_device(id);

    block_state.read_requests += 1U;
    if ((device == (struct x86_64_block_device *)0) ||
        (buffer == (void *)0) ||
        (device->read_sector == (x86_64_block_read_sector_fn)0)) {
        return 0U;
    }

    if (device->read_sector(device->context, lba, buffer) == 0U) {
        return 0U;
    }

    block_state.read_sectors += 1U;
    block_state.read_ok = 1U;
    block_state.driver_ready =
        ((block_state.online != 0U) &&
         (block_state.devices_registered != 0U) &&
         (block_state.sector_size == X86_64_BLOCK_SECTOR_SIZE) &&
         (block_state.read_ok != 0U)) ? 1U : 0U;
    return 1U;
}

u32 x86_64_block_write_sector(u32 id, u64 lba, const void *buffer)
{
    struct x86_64_block_device *device = find_device(id);

    (void)lba;
    (void)buffer;
    block_state.write_requests += 1U;
    if ((device == (struct x86_64_block_device *)0) ||
        (device->write_supported == 0U) ||
        (device->write_sector == (x86_64_block_write_sector_fn)0)) {
        block_state.write_unsupported += 1U;
        return 0U;
    }

    if (device->write_sector(device->context, lba, buffer) == 0U) {
        return 0U;
    }

    block_state.write_sectors += 1U;
    block_state.write_ok = 1U;
    return 1U;
}

const struct x86_64_block_state *x86_64_block_get_state(void)
{
    return &block_state;
}
