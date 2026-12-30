#include "block.h"

static struct x86_64_block_state block_state;
static struct x86_64_block_device block_devices[X86_64_BLOCK_MAX_DEVICES];
static struct x86_64_block_cache_entry {
    u32 valid;
    u32 dirty;
    u32 device_id;
    u64 lba;
    u8 data[X86_64_BLOCK_SECTOR_SIZE];
} block_cache[X86_64_BLOCK_CACHE_ENTRIES];
static u32 block_cache_next_victim;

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

static void refresh_cache_counters(void)
{
    block_state.cache_valid_entries = 0U;
    block_state.cache_dirty_entries = 0U;
    for (u32 i = 0U; i < X86_64_BLOCK_CACHE_ENTRIES; ++i) {
        if (block_cache[i].valid != 0U) {
            block_state.cache_valid_entries += 1U;
        }
        if (block_cache[i].dirty != 0U) {
            block_state.cache_dirty_entries += 1U;
        }
    }
}

static struct x86_64_block_cache_entry *find_cache_entry(u32 id, u64 lba)
{
    for (u32 i = 0U; i < X86_64_BLOCK_CACHE_ENTRIES; ++i) {
        if ((block_cache[i].valid != 0U) &&
            (block_cache[i].device_id == id) &&
            (block_cache[i].lba == lba)) {
            return &block_cache[i];
        }
    }

    return (struct x86_64_block_cache_entry *)0;
}

static struct x86_64_block_cache_entry *select_cache_entry(void)
{
    for (u32 i = 0U; i < X86_64_BLOCK_CACHE_ENTRIES; ++i) {
        if (block_cache[i].valid == 0U) {
            return &block_cache[i];
        }
    }

    struct x86_64_block_cache_entry *entry = &block_cache[block_cache_next_victim];
    block_cache_next_victim = (block_cache_next_victim + 1U) % X86_64_BLOCK_CACHE_ENTRIES;
    return entry;
}

static void update_cache_entry(u32 id, u64 lba, const void *buffer, u32 dirty)
{
    struct x86_64_block_cache_entry *entry = find_cache_entry(id, lba);
    if (entry == (struct x86_64_block_cache_entry *)0) {
        entry = select_cache_entry();
    }

    entry->valid = 1U;
    entry->dirty = dirty;
    entry->device_id = id;
    entry->lba = lba;
    copy_bytes(entry->data, buffer, X86_64_BLOCK_SECTOR_SIZE);
    refresh_cache_counters();
}

void x86_64_block_init(struct x86_64_block_state *state)
{
    clear_bytes(&block_state, sizeof(block_state));
    clear_bytes(block_devices, sizeof(block_devices));
    clear_bytes(block_cache, sizeof(block_cache));
    block_cache_next_victim = 0U;
    block_state.initialized = 1U;
    block_state.online = 1U;
    block_state.boot_device_id = X86_64_BLOCK_DEVICE_ID_NONE;
    block_state.cache_entries = X86_64_BLOCK_CACHE_ENTRIES;
    block_state.cache_dirty_tracking = 1U;

    if (state != &block_state) {
        *state = block_state;
    }
}

u32 x86_64_block_register_device(u32 id,
                                 u32 sector_size,
                                 u64 sector_count,
                                 u32 write_supported,
                                 void *context,
                                 x86_64_block_read_sector_fn read_sector,
                                 x86_64_block_write_sector_fn write_sector)
{
    if ((block_state.initialized == 0U) ||
        (id >= X86_64_BLOCK_MAX_DEVICES) ||
        (sector_size != X86_64_BLOCK_SECTOR_SIZE) ||
        (sector_count == 0U) ||
        (find_device(id) != (struct x86_64_block_device *)0) ||
        ((write_supported != 0U) && (write_sector == (x86_64_block_write_sector_fn)0)) ||
        (read_sector == (x86_64_block_read_sector_fn)0)) {
        return 0U;
    }

    block_devices[id].id = id;
    block_devices[id].registered = 1U;
    block_devices[id].sector_size = sector_size;
    block_devices[id].sector_count = sector_count;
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

    block_state.driver_ready =
        ((block_state.online != 0U) &&
         (block_state.devices_registered != 0U) &&
         (block_state.sector_size == X86_64_BLOCK_SECTOR_SIZE) &&
         ((block_state.read_ok != 0U) || (block_state.write_ok != 0U))) ? 1U : 0U;

    return 1U;
}

u32 x86_64_block_register_flush(u32 id, x86_64_block_flush_fn flush)
{
    struct x86_64_block_device *device = find_device(id);
    if (!device || !device->write_supported || !flush || device->flush) return 0U;
    device->flush = flush;
    return 1U;
}

u32 x86_64_block_flush(u32 id)
{
    struct x86_64_block_device *device = find_device(id);
    if (!device || !device->write_supported || !device->flush) return 0U;
    if (!device->flush(device->context)) {
        /* Failed durability acknowledgement: cached content is not evidence. */
        for (u32 i=0; i<X86_64_BLOCK_CACHE_ENTRIES; ++i)
            if (block_cache[i].valid && block_cache[i].device_id==id)
                block_cache[i].valid=block_cache[i].dirty=0U;
        refresh_cache_counters();
        return 0U;
    }
    for (u32 i=0; i<X86_64_BLOCK_CACHE_ENTRIES; ++i)
        if (block_cache[i].valid && block_cache[i].device_id==id)
            block_cache[i].dirty=0U;
    refresh_cache_counters();
    return 1U;
}

u32 x86_64_block_device_geometry(u32 id, u64 *sector_count, u32 *write_supported)
{
    struct x86_64_block_device *device = find_device(id);
    if (!device || !sector_count || !write_supported) return 0U;
    *sector_count = device->sector_count;
    *write_supported = device->write_supported;
    return 1U;
}

u32 x86_64_block_read_sector(u32 id, u64 lba, void *buffer)
{
    struct x86_64_block_device *device = find_device(id);
    struct x86_64_block_cache_entry *entry;

    block_state.read_requests += 1U;
    if ((device == (struct x86_64_block_device *)0) ||
        (buffer == (void *)0) ||
        (lba >= device->sector_count) ||
        (device->read_sector == (x86_64_block_read_sector_fn)0)) {
        return 0U;
    }

    entry = find_cache_entry(id, lba);
    if (entry != (struct x86_64_block_cache_entry *)0) {
        copy_bytes(buffer, entry->data, X86_64_BLOCK_SECTOR_SIZE);
        block_state.cache_read_hits += 1U;
        block_state.read_sectors += 1U;
        block_state.read_ok = 1U;
        refresh_cache_counters();
        return 1U;
    }

    block_state.cache_read_misses += 1U;
    if (device->read_sector(device->context, lba, buffer) == 0U) {
        return 0U;
    }

    update_cache_entry(id, lba, buffer, 0U);
    block_state.read_sectors += 1U;
    block_state.read_ok = 1U;
    block_state.driver_ready =
        ((block_state.online != 0U) &&
         (block_state.devices_registered != 0U) &&
         (block_state.sector_size == X86_64_BLOCK_SECTOR_SIZE) &&
         (block_state.read_ok != 0U)) ? 1U : 0U;
    return 1U;
}

u32 x86_64_block_read_sector_uncached(u32 id, u64 lba, void *buffer)
{
    struct x86_64_block_device *device = find_device(id);
    struct x86_64_block_cache_entry *entry;
    block_state.read_requests++;
    if (!device || !buffer || lba>=device->sector_count || !device->read_sector) return 0U;
    entry=find_cache_entry(id,lba);
    /* Never satisfy verification reads from the software cache, even on failure. */
    if (entry) {
        entry->valid=entry->dirty=0U;
        refresh_cache_counters();
    }
    block_state.cache_read_misses++;
    if (!device->read_sector(device->context,lba,buffer)) return 0U;
    update_cache_entry(id,lba,buffer,0U);
    block_state.read_sectors++;
    block_state.read_ok=1U;
    block_state.driver_ready=1U;
    return 1U;
}

u32 x86_64_block_write_sector(u32 id, u64 lba, const void *buffer)
{
    struct x86_64_block_device *device = find_device(id);

    block_state.write_requests += 1U;
    if ((device == (struct x86_64_block_device *)0) ||
        (buffer == (const void *)0) ||
        (lba >= device->sector_count) ||
        (device->write_supported == 0U) ||
        (device->write_sector == (x86_64_block_write_sector_fn)0)) {
        block_state.write_unsupported += 1U;
        return 0U;
    }

    if (device->write_sector(device->context, lba, buffer) == 0U) {
        struct x86_64_block_cache_entry *entry=find_cache_entry(id,lba);
        if (entry) entry->valid=entry->dirty=0U;
        refresh_cache_counters();
        return 0U;
    }

    update_cache_entry(id, lba, buffer, 1U);
    block_state.cache_write_updates += 1U;
    block_state.write_sectors += 1U;
    block_state.write_ok = 1U;
    block_state.driver_ready =
        ((block_state.online != 0U) &&
         (block_state.devices_registered != 0U) &&
         (block_state.sector_size == X86_64_BLOCK_SECTOR_SIZE) &&
         ((block_state.read_ok != 0U) || (block_state.write_ok != 0U))) ? 1U : 0U;
    refresh_cache_counters();
    return 1U;
}

const struct x86_64_block_state *x86_64_block_get_state(void)
{
    return &block_state;
}
