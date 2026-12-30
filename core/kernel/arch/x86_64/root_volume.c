#include "root_volume.h"
#include "root_snapshot.h"
#include "liamfs.h"
#include "update_journal.h"

struct root_view {
    u32 parent;
    u64 first;
    u64 count;
};

static struct x86_64_gpt_table scratch_table;
static struct root_view selected_root;
static u32 root_selected;
static u8 root_image[X86_64_ROOT_SNAPSHOT_BYTES];
static u64 root_generation;

static u32 equal_guid(const u8 *a, const u8 *b)
{
    for (u32 i = 0; i < X86_64_GPT_GUID_SIZE; ++i) if (a[i] != b[i]) return 0U;
    return 1U;
}

static u32 parent_read(void *context, u64 lba, void *buffer)
{
    return context && x86_64_block_read_sector(*(u32 *)context, lba, buffer);
}

static u32 root_read(void *context, u64 lba, void *buffer)
{
    const struct root_view *r = context;
    if (!r || !buffer || lba >= r->count || r->first > ~0ULL-lba) return 0U;
    return x86_64_block_read_sector_uncached(r->parent, r->first+lba, buffer);
}

static u32 snapshot_read(void *context, u64 lba, void *buffer)
{
    const u8 *image=context;
    if (!image || !buffer || lba>=X86_64_ROOT_SNAPSHOT_SECTORS) return 0U;
    for (u32 i=0;i<X86_64_BLOCK_SECTOR_SIZE;++i)
        ((u8 *)buffer)[i]=image[lba*X86_64_BLOCK_SECTOR_SIZE+i];
    return 1U;
}

u64 x86_64_root_volume_generation(void)
{
    return root_selected?root_generation:0;
}

static u32 root_marker_valid(void)
{
    static const char expected[] = "storage.persistent=liamfs\n";
    u8 data[sizeof(expected)];
    u32 count = 0U;
    if (!x86_64_liamfs_directory_contains("home") ||
        !x86_64_liamfs_read_file("etc/liam.conf", data, sizeof(data), &count) ||
        count != sizeof(expected)-1U) return 0U;
    for (u32 i = 0; i < count; ++i) if (data[i] != (u8)expected[i]) return 0U;
    return 1U;
}

u32 x86_64_root_volume_mount_read_only(const u8 *unique_guid)
{
    root_selected = 0U;
    u32 found = 0U;
    u8 type[X86_64_GPT_GUID_SIZE];
    struct x86_64_liamfs_state discarded;
    struct root_view candidate = {0U,0U,0U};
    x86_64_liamfs_mount_and_smoke(&discarded, X86_64_ROOT_VOLUME_DEVICE_ID, 0U);
    if (!unique_guid || !x86_64_gpt_parse_guid(X86_64_LIAMFS_ROOT_TYPE_GUID, type)) return 0U;
    for (u32 id = 0; id < X86_64_ROOT_VOLUME_DEVICE_ID; ++id) {
        u64 capacity = 0U;
        u32 writable = 0U;
        if (!x86_64_block_device_geometry(id, &capacity, &writable) || writable ||
            !x86_64_gpt_read(parent_read, &id, capacity, &scratch_table)) continue;
        for (u32 i = 0; i < scratch_table.count; ++i) {
            const struct x86_64_gpt_partition *p = &scratch_table.partitions[i];
            if (!equal_guid(p->unique_guid, unique_guid)) continue;
            if (++found != 1U || !equal_guid(p->type_guid, type) ||
                p->last_lba-p->first_lba+1U != X86_64_LIAMFS_ROOT_SECTORS) return 0U;
            candidate.parent = id;
            candidate.first = p->first_lba;
            candidate.count = p->last_lba-p->first_lba+1U;
        }
    }
    if (found != 1U) return 0U;
    /* Do not overwrite the static context of an already registered view. */
    u64 ignored_capacity;
    u32 ignored_writable;
    if (x86_64_block_device_geometry(X86_64_ROOT_VOLUME_DEVICE_ID,
                                     &ignored_capacity, &ignored_writable)) return 0U;
    selected_root = candidate;
    const struct x86_64_root_snapshot_io io={&selected_root,selected_root.count,root_read,0,0};
    if (!x86_64_root_snapshot_load(&io,root_image,&root_generation)) return 0U;
    if (!x86_64_block_register_device(X86_64_ROOT_VOLUME_DEVICE_ID,
                                      X86_64_BLOCK_SECTOR_SIZE, X86_64_ROOT_SNAPSHOT_SECTORS, 0U,
                                      root_image, snapshot_read, 0) ||
        !x86_64_liamfs_mount_read_only(X86_64_ROOT_VOLUME_DEVICE_ID) || !root_marker_valid()) {
        x86_64_liamfs_mount_and_smoke(&discarded, X86_64_ROOT_VOLUME_DEVICE_ID, 0U);
        return 0U;
    }
    root_selected = 1U;
    return 1U;
}

u32 x86_64_root_volume_update_ready(void)
{
    u64 capacity;
    u32 writable, found=0, index=0, record;
    u8 type[X86_64_GPT_GUID_SIZE];
    u8 a[X86_64_BLOCK_SECTOR_SIZE], b[X86_64_BLOCK_SECTOR_SIZE];
    struct x86_64_update_journal state;
    if (!root_selected ||
        !x86_64_gpt_parse_guid(X86_64_UPDATE_REGION_TYPE_GUID,type) ||
        !x86_64_block_device_geometry(selected_root.parent,&capacity,&writable) || writable ||
        !x86_64_gpt_read(parent_read,&selected_root.parent,capacity,&scratch_table)) return 0U;
    for (u32 i=0; i<scratch_table.count; ++i) {
        const struct x86_64_gpt_partition *p=&scratch_table.partitions[i];
        if (!equal_guid(p->type_guid,type)) continue;
        if (++found!=1 || p->last_lba-p->first_lba+1!=X86_64_UPDATE_REGION_SECTORS) return 0U;
        index=i;
    }
    return found==1 &&
           x86_64_gpt_partition_read(&scratch_table,index,parent_read,&selected_root.parent,0,a) &&
           x86_64_gpt_partition_read(&scratch_table,index,parent_read,&selected_root.parent,1,b) &&
           x86_64_update_journal_select(a,b,&state,&record);
}
