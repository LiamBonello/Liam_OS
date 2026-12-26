#ifndef LIAM_OS_X86_64_FB_TERMINAL_H
#define LIAM_OS_X86_64_FB_TERMINAL_H
#include "framebuffer.h"
/* Bounded local diagnostic console; no allocation, compositor, or GPU driver. */
u32 x86_64_fb_terminal_init(const struct x86_64_framebuffer_state *framebuffer);
void x86_64_fb_terminal_write(const char *text, u64 size);
/* Reserve the last row for status without moving the terminal cursor. */
void x86_64_fb_terminal_status(const char *text, u64 size);
#endif
