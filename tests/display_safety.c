#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fb_terminal.h"

static struct x86_64_boot_summary info(u32 width, u32 height, u8 bpp)
{
    struct x86_64_boot_summary s = {0};
    s.framebuffer_type = X86_64_FRAMEBUFFER_TYPE_RGB;
    s.framebuffer_addr = 0xe0000000ULL;
    s.framebuffer_width = width; s.framebuffer_height = height; s.framebuffer_bpp = bpp;
    s.framebuffer_pitch = width * (bpp / 8U) + 4U;
    s.framebuffer_red_field_position = 16; s.framebuffer_red_mask_size = 8;
    s.framebuffer_green_field_position = 8; s.framebuffer_green_mask_size = 8;
    s.framebuffer_blue_field_position = 0; s.framebuffer_blue_mask_size = 8;
    s.framebuffer_rgb_format_ok = 1U;
    return s;
}

static void geometry(void)
{
    struct x86_64_boot_summary s = info(1920,1080,32);
    assert(x86_64_framebuffer_geometry_valid(&s));
    s = info(800,600,24); assert(x86_64_framebuffer_geometry_valid(&s));
    s = info(1366,768,32); assert(x86_64_framebuffer_geometry_valid(&s));
    s = info(3840,2160,32); assert(x86_64_framebuffer_geometry_valid(&s));
    s.framebuffer_pitch = 1; assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(1920,1080,32); s.framebuffer_red_field_position = 31; assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(1920,1080,32); s.framebuffer_blue_field_position = 8; assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(1920,1080,32); s.framebuffer_green_mask_size = 0; assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(1920,1080,32); s.framebuffer_addr = (1ULL<<52U) - 16U; assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(8192,8192,32); assert(!x86_64_framebuffer_geometry_valid(&s));
    s = info(1920,1080,16); assert(!x86_64_framebuffer_geometry_valid(&s));
}

static void render(u32 width, u32 height, u8 depth)
{
    struct x86_64_boot_summary s = info(width,height,depth);
    u64 length = (u64)s.framebuffer_pitch * height;
    unsigned char *buf = malloc((size_t)length + 32U);
    assert(buf);
    memset(buf, 0xA5, (size_t)length + 32U);
    struct x86_64_paging_builder_state mapping = {0};
    mapping.builder_ok = mapping.framebuffer_entry_ok = 1;
    mapping.framebuffer_virtual_address = (u64)(buf + 16);
    mapping.framebuffer_bytes = length;
    struct x86_64_framebuffer_state fb;
    x86_64_framebuffer_init(&fb,&s,&mapping);
    assert(fb.initialized && x86_64_fb_terminal_init(&fb));
    u32 background = x86_64_framebuffer_rgb(&fb,12,18,28);
    assert(buf[16] == (u8)background);
    x86_64_fb_terminal_write("A",1);
    u32 ink_x = width >= 1600U && height >= 900U ? 3U : 2U;
    assert(buf[16 + ink_x * (depth/8U)] != (u8)background);
    x86_64_fb_terminal_write("\b",1);
    assert(buf[16 + ink_x * (depth/8U)] == (u8)background);

    u32 rows = height / (9U * ink_x);
    if (rows > 30U) rows = 30U;
    u64 status_pixel = 16U + (u64)(rows - 1U) * 9U * ink_x * s.framebuffer_pitch +
                       ink_x * (depth / 8U);
    x86_64_fb_terminal_status("A", 1U);
    assert(buf[status_pixel] != (u8)background);
    const char line[] = "Liam_OS x86_64 shell online 12345 ?\n";
    for (u32 n=0;n<45U;++n) x86_64_fb_terminal_write(line,sizeof(line)-1U);
    x86_64_fb_terminal_write("\r\b\xff\n",4);
    assert(buf[status_pixel] != (u8)background);
    x86_64_fb_terminal_status("", 0U);
    assert(buf[status_pixel] == (u8)background);
    assert(!x86_64_framebuffer_put_pixel(&fb,width,height,0));
    for (u32 i=0;i<16;++i) assert(buf[i]==0xA5 && buf[16+length+i]==0xA5);
    /* Padding at end of every scan line must be untouched. */
    for (u32 y=0;y<height;++y) for (u32 x=width*(depth/8U);x<s.framebuffer_pitch;++x)
        assert(buf[16+(u64)y*s.framebuffer_pitch+x]==0xA5);
    mapping.framebuffer_bytes = length-1;
    x86_64_framebuffer_init(&fb,&s,&mapping); assert(!fb.initialized);
    assert(!x86_64_fb_terminal_init(&fb));
    free(buf);
}

int main(void)
{
    geometry();
    render(800,600,24); render(1366,768,32); render(1920,1080,32);
    puts("Framebuffer geometry, visible terminal, scrolling and guard-byte tests passed");
    return 0;
}
