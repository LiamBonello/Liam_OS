#include "ps2_keyboard.h"

#define DATA_PORT 0x60U
#define STATUS_PORT 0x64U
#define COMMAND_PORT 0x64U
#define STATUS_OUTPUT_FULL 0x01U
#define STATUS_INPUT_FULL 0x02U
#define STATUS_AUX 0x20U
#define STATUS_ERROR 0xC0U
#define CONFIG_IRQ1 0x01U
#define CONFIG_CLOCK1_DISABLED 0x10U
#define CONFIG_TRANSLATE 0x40U
#define DISABLE_FIRST_PORT 0xADU
#define DISABLE_SECOND_PORT 0xA7U
#define ENABLE_FIRST_PORT 0xAEU
#define READ_CONFIG 0x20U
#define WRITE_CONFIG 0x60U
#define DISABLE_SCANNING 0xF5U
#define SELECT_SCAN_SET 0xF0U
#define ENABLE_SCANNING 0xF4U
#define ACK 0xFAU
#define RESEND 0xFEU
#define WAIT_LIMIT 100000U
#define FLUSH_LIMIT 32U
#define DEVICE_RETRIES 3U

static u32 valid_io(const struct x86_64_ps2_keyboard_io *io)
{
    return io != (const struct x86_64_ps2_keyboard_io *)0 &&
           io->read != 0 && io->write != 0 && io->wait != 0;
}

static u32 write_ready(const struct x86_64_ps2_keyboard_io *io, u16 port, u8 value)
{
    for (u32 i = 0U; i < WAIT_LIMIT; ++i) {
        u8 status = io->read(STATUS_PORT);
        if (status == 0xFFU) return 0U;
        if ((status & STATUS_INPUT_FULL) == 0U) {
            io->write(port, value);
            return 1U;
        }
        io->wait();
    }
    return 0U;
}

static u32 read_reply(const struct x86_64_ps2_keyboard_io *io, u8 *reply)
{
    for (u32 i = 0U; i < WAIT_LIMIT; ++i) {
        u8 status = io->read(STATUS_PORT);
        if (status == 0xFFU) return 0U;
        if ((status & STATUS_OUTPUT_FULL) != 0U) {
            u8 byte = io->read(DATA_PORT);
            if ((status & (STATUS_AUX | STATUS_ERROR)) != 0U) return 0U;
            *reply = byte;
            return 1U;
        }
        io->wait();
    }
    return 0U;
}

static u32 flush_output(const struct x86_64_ps2_keyboard_io *io)
{
    for (u32 i = 0U; i < FLUSH_LIMIT; ++i) {
        u8 status = io->read(STATUS_PORT);
        if (status == 0xFFU) return 0U;
        if ((status & STATUS_OUTPUT_FULL) == 0U) return 1U;
        (void)io->read(DATA_PORT);
    }
    return (io->read(STATUS_PORT) & STATUS_OUTPUT_FULL) == 0U;
}

static u32 config_write(const struct x86_64_ps2_keyboard_io *io, u8 config)
{
    return write_ready(io, COMMAND_PORT, WRITE_CONFIG) &&
           write_ready(io, DATA_PORT, config);
}

static u32 device_command(const struct x86_64_ps2_keyboard_io *io, u8 command, u8 *reply)
{
    for (u32 i = 0U; i < DEVICE_RETRIES; ++i) {
        *reply = 0xFFU;
        if (!write_ready(io, DATA_PORT, command) || !read_reply(io, reply)) return 0U;
        if (*reply == ACK) return 1U;
        if (*reply != RESEND) return 0U;
    }
    return 0U;
}

u32 x86_64_ps2_keyboard_start(const struct x86_64_ps2_keyboard_io *io,
                             struct x86_64_ps2_keyboard_setup *setup)
{
    u8 config;
    setup->stage = "quiesce ports";
    setup->config = 0xFFU;
    setup->reply = 0xFFU;
    if (!valid_io(io)) return 0U;

    /* Firmware may leave scanning, IRQ1 or the first interface disabled.
     * Quiesce both channels while reading controller replies. IRQ1 remains
     * masked until the device has acknowledged scanning and translation. */
    if (!write_ready(io, COMMAND_PORT, DISABLE_FIRST_PORT) ||
        !write_ready(io, COMMAND_PORT, DISABLE_SECOND_PORT) ||
        !flush_output(io)) return 0U;

    setup->stage = "read config";
    if (!write_ready(io, COMMAND_PORT, READ_CONFIG) ||
        !read_reply(io, &setup->config)) return 0U;

    /* Preserve other controller configuration bits. The existing mouse
     * initialization enables the auxiliary interface after this completes. */
    setup->stage = "enable port 1";
    config = (u8)((setup->config | CONFIG_TRANSLATE | CONFIG_CLOCK1_DISABLED) & ~CONFIG_IRQ1);
    if (!config_write(io, config) ||
        !write_ready(io, COMMAND_PORT, ENABLE_FIRST_PORT)) return 0U;

    setup->stage = "disable scanning (F5)";
    if (!device_command(io, DISABLE_SCANNING, &setup->reply)) return 0U;
    setup->stage = "select set 2 (F0/02)";
    if (!device_command(io, SELECT_SCAN_SET, &setup->reply) ||
        !device_command(io, 2U, &setup->reply)) return 0U;

    /* Verify the translation and clock bits while scan bytes cannot be
     * mistaken for the controller's reply. */
    setup->stage = "verify config";
    setup->config = 0xFFU;
    if (!write_ready(io, COMMAND_PORT, READ_CONFIG) ||
        !read_reply(io, &setup->config) ||
        (setup->config & (CONFIG_TRANSLATE | CONFIG_CLOCK1_DISABLED | CONFIG_IRQ1)) !=
            CONFIG_TRANSLATE) return 0U;

    setup->stage = "enable scanning (F4)";
    if (!device_command(io, ENABLE_SCANNING, &setup->reply)) return 0U;

    /* Set-2 device scancodes are translated by i8042 into the set-1
     * codes the existing kernel decoder understands. */
    setup->stage = "enable IRQ1";
    if (!config_write(io, (u8)(setup->config | CONFIG_IRQ1))) return 0U;
    setup->stage = "ready";
    return 1U;
}

u32 x86_64_ps2_keyboard_read_scancode(const struct x86_64_ps2_keyboard_io *io, u8 *scancode)
{
    if (!valid_io(io) || scancode == (u8 *)0) return 0U;

    u8 status = io->read(STATUS_PORT);
    if (status == 0xFFU || (status & STATUS_OUTPUT_FULL) == 0U ||
        (status & STATUS_AUX) != 0U) return 0U;

    u8 byte = io->read(DATA_PORT);
    if ((status & STATUS_ERROR) != 0U || byte == ACK || byte == RESEND ||
        byte == 0U || byte == 0xFFU) return 0U;

    *scancode = byte;
    return 1U;
}
