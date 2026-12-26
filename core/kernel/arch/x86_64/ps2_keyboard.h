#ifndef LIAM_OS_X86_64_PS2_KEYBOARD_H
#define LIAM_OS_X86_64_PS2_KEYBOARD_H

#include "types.h"

/* Hardware I/O boundary: the kernel uses its port I/O functions, while host
 * tests exercise the same protocol against an i8042 model. */
struct x86_64_ps2_keyboard_io {
    u8 (*read)(u16 port);
    void (*write)(u16 port, u8 value);
    void (*wait)(void);
};

struct x86_64_ps2_keyboard_setup {
    const char *stage;
    u8 config;
    u8 reply;
};

/* Call before IRQ1/IRQ12 are unmasked. The auxiliary port is left disabled
 * for the existing mouse initialization to enable. */
u32 x86_64_ps2_keyboard_start(const struct x86_64_ps2_keyboard_io *io,
                             struct x86_64_ps2_keyboard_setup *setup);
/* Nonblocking; do not consume auxiliary-device bytes. */
u32 x86_64_ps2_keyboard_read_scancode(const struct x86_64_ps2_keyboard_io *io, u8 *scancode);

#endif
