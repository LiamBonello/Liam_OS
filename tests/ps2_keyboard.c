#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ps2_keyboard.h"

/* The hardware is the only substituted dependency. Model the controller's
 * input/output registers, separate command/data paths and device replies. */
static struct {
    u8 config;
    u8 output;
    u8 output_status;
    u8 output_full;
    u8 config_write;
    u8 awaiting_set;
    u8 scan_set;
    u8 scanning;
    u8 resend_once;
    u8 no_reply;
    u8 absent;
    u8 busy;
    u8 ignore_translation;
    u32 reads;
    u32 writes;
    u32 waits;
} controller;

static void queue(u8 byte, u8 status)
{
    assert(!controller.output_full);
    controller.output = byte;
    controller.output_status = status;
    controller.output_full = 1U;
}

static u8 read_port(u16 port)
{
    ++controller.reads;
    if (port == 0x64U) {
        if (controller.absent) return 0xFFU;
        return (controller.busy ? 2U : 0U) |
               (controller.output_full ? (1U | controller.output_status) : 0U);
    }
    assert(port == 0x60U && controller.output_full);
    controller.output_full = 0U;
    return controller.output;
}

static void write_port(u16 port, u8 value)
{
    ++controller.writes;
    assert(!controller.absent && !controller.busy);

    if (port == 0x64U) {
        switch (value) {
        case 0xAD: controller.config |= 0x10U; return;
        case 0xA7: controller.config |= 0x20U; return;
        case 0xAE: controller.config &= (u8)~0x10U; return;
        case 0x20:
            assert((controller.config & 0x20U) && !controller.scanning);
            queue(controller.config, 0U); return;
        case 0x60: controller.config_write = 1U; return;
        default: assert(!"unexpected controller command");
        }
    }

    assert(port == 0x60U);
    if (controller.config_write) {
        controller.config = value;
        if (controller.ignore_translation) controller.config &= (u8)~0x40U;
        controller.config_write = 0U;
        return;
    }
    assert((controller.config & 0x10U) == 0U && (controller.config & 1U) == 0U);
    if (controller.no_reply) return;
    if (controller.resend_once) {
        controller.resend_once = 0U;
        queue(0xFEU, 0U);
        return;
    }
    if (controller.awaiting_set) {
        assert(value == 2U);
        controller.scan_set = value;
        controller.awaiting_set = 0U;
    } else {
        switch (value) {
        case 0xF5: controller.scanning = 0U; controller.scan_set = 0U; break;
        case 0xF0: assert(!controller.scanning); controller.awaiting_set = 1U; break;
        case 0xF4: assert(controller.scan_set == 2U); controller.scanning = 1U; break;
        default: assert(!"unexpected keyboard device command");
        }
    }
    queue(0xFAU, 0U);
}

static void wait_io(void) { ++controller.waits; }

static const struct x86_64_ps2_keyboard_io io = {
    read_port, write_port, wait_io
};

static void reset(void)
{
    memset(&controller, 0, sizeof(controller));
    /* Firmware left IRQ1 and both clocks disabled; preserve IRQ12/system bits. */
    controller.config = 0x36U;
}

static void disabled_firmware_keyboard_is_enabled(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    /* Stale firmware/aux data must not be interpreted as a keyboard reply. */
    queue(0xABU, 0x20U);
    controller.resend_once = 1U;
    assert(x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "ready") == 0 && setup.config == 0x66U && setup.reply == 0xFAU);
    assert(controller.scanning && controller.scan_set == 2U);
    assert(controller.config == 0x67U); /* IRQ1, IRQ12, system, aux disabled, translation */
    assert(!controller.output_full);
}

static void absent_or_unresponsive_controller_fails_boundedly(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.absent = 1U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "quiesce ports") == 0);
    assert(controller.writes == 0U && controller.reads < 16U);

    reset();
    controller.busy = 1U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(controller.writes == 0U && controller.waits <= 100000U);

    reset();
    controller.no_reply = 1U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "disable scanning (F5)") == 0 && setup.reply == 0xFFU);
    assert(!controller.scanning && !(controller.config & 1U));
    assert(controller.waits <= 100000U);

    reset();
    controller.ignore_translation = 1U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "verify config") == 0 && setup.config == 0x26U);
    assert(!controller.scanning && !(controller.config & 1U));
}

static void poll_reads_keyboard_not_mouse_or_corrupt_data(void)
{
    u8 scan = 0U;
    reset();
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
    queue(0x1EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1EU);
    assert(!controller.output_full);

    queue(0x09U, 0x20U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && controller.output_full);
    (void)read_port(0x60U);

    queue(0x1EU, 0x80U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && !controller.output_full);
    queue(0xFAU, 0U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && !controller.output_full);
}

int main(void)
{
    disabled_firmware_keyboard_is_enabled();
    absent_or_unresponsive_controller_fails_boundedly();
    poll_reads_keyboard_not_mouse_or_corrupt_data();
    puts("PASS: PS/2 startup protocol, ACK/resend, bounded failure and keyboard-only reads");
    return 0;
}
