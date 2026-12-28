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
    u32 resend_count;
    u8 no_reply;
    u8 absent;
    u8 busy;
    u8 ignore_translation;
    u8 fail_device_command;
    u32 reads;
    u32 writes;
    u32 device_command_writes;
    u32 waits;
    u32 reply_delay;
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
        if (controller.reply_delay > 0U) {
            controller.reply_delay--;
            return (controller.busy ? 2U : 0U);
        }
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
    ++controller.device_command_writes;
    if (controller.no_reply) return;
    if (controller.fail_device_command && value == controller.fail_device_command) return;
    if (controller.resend_count > 0U) {
        controller.resend_count--;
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
    controller.resend_count = 1U;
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

/* --- New coverage: controller initialization failure --- */

static void init_fails_on_resend_exhaustion(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.resend_count = 3U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "disable scanning (F5)") == 0);
    assert(setup.reply == 0xFEU);
    assert(controller.device_command_writes == 3U);
    assert(!controller.scanning && !(controller.config & 1U));
}

static void init_succeeds_after_bounded_resends(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.resend_count = 2U;
    assert(x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "ready") == 0);
    assert(controller.device_command_writes == 6U);
    assert(controller.scanning && controller.scan_set == 2U);
}

static void init_succeeds_with_delayed_replies(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.reply_delay = 3U;
    assert(x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "ready") == 0);
    assert(controller.scanning && controller.scan_set == 2U);
}

static void init_fails_at_scan_set_selection(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    /* F5 is ACKed, then the select-set-2 command (0xF0) receives no reply. */
    controller.fail_device_command = 0xF0U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "select set 2 (F0/02)") == 0);
    assert(setup.reply == 0xFFU);
    assert(controller.waits <= 100000U);
    assert(!controller.scanning && !(controller.config & 1U));
}

static void init_fails_at_enable_scanning(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.fail_device_command = 0xF4U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "enable scanning (F4)") == 0);
    assert(setup.reply == 0xFFU);
    assert(controller.waits <= 100000U);
    assert(!controller.scanning && !(controller.config & 1U));
}

static void init_fails_after_scan_set_selected(void)
{
    struct x86_64_ps2_keyboard_setup setup;
    reset();
    controller.fail_device_command = 0x02U;
    assert(!x86_64_ps2_keyboard_start(&io, &setup));
    assert(strcmp(setup.stage, "select set 2 (F0/02)") == 0);
    assert(setup.reply == 0xFFU);
    assert(controller.scan_set == 0U);
    assert(!controller.scanning);
}

/* --- New coverage: key press and release handling --- */

static void read_scancode_make_and_break_codes(void)
{
    u8 scan = 0xFFU;
    reset();
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
    assert(scan == 0xFFU && !controller.output_full);

    /* Press 'a' (set-1 make code 0x1E). */
    queue(0x1EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1EU);
    assert(!controller.output_full);

    /* Release 'a' (set-1 make code with the break bit set, 0x1E | 0x80). */
    queue(0x9EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x9EU);
    assert(!controller.output_full);

    /* Press then release left shift. */
    queue(0x2AU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x2AU);
    queue(0xAAU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0xAAU);
    assert(!controller.output_full);

    /* Null and 0xFF bytes are never delivered as scancodes. */
    queue(0x00U, 0U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && !controller.output_full);
    queue(0xFFU, 0U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && !controller.output_full);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
}

/* --- New coverage: modifier and extended scancodes --- */

static void read_scancode_modifiers_and_extended(void)
{
    u8 scan = 0U;
    reset();

    /* Modifier press/release bytes pass through unchanged. */
    queue(0x2AU, 0U); /* left shift press */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x2AU);
    queue(0x36U, 0U); /* right shift press */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x36U);
    queue(0x1DU, 0U); /* left ctrl press */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1DU);
    queue(0x38U, 0U); /* left alt press */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x38U);
    queue(0xAAU, 0U); /* left shift release */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0xAAU);
    assert(!controller.output_full);

    /* Extended scancode: 0xE0 prefix byte, then the extended make code. */
    queue(0xE0U, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0xE0U);
    queue(0x1CU, 0U); /* numpad enter make (extended) */
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1CU);
    assert(!controller.output_full);
}

/* --- New coverage: auxiliary mouse data --- */

static void read_scancode_aux_bytes_skipped_then_keyboard(void)
{
    u8 scan = 0xFFU;
    reset();

    queue(0x30U, 0x20U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && controller.output_full);
    assert(scan == 0xFFU);
    (void)read_port(0x60U);
    assert(!controller.output_full);

    queue(0x31U, 0x20U);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan) && controller.output_full);
    assert(scan == 0xFFU);
    (void)read_port(0x60U);
    assert(!controller.output_full);

    queue(0x1EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1EU);
    assert(!controller.output_full);
}

/* --- New coverage: polling when IRQ1 delivery is unavailable --- */

static void polling_drains_scancodes_without_irq(void)
{
    u8 scan = 0xFFU;
    u8 config_before;
    u32 waits_before;
    reset();
    config_before = controller.config;
    waits_before = controller.waits;

    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
    assert(scan == 0xFFU);
    assert(controller.waits == waits_before);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
    assert(controller.waits == waits_before);
    assert(!controller.output_full);

    queue(0x1EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x1EU);
    queue(0x9EU, 0U);
    assert(x86_64_ps2_keyboard_read_scancode(&io, &scan) && scan == 0x9EU);

    assert(!controller.output_full);
    assert(!x86_64_ps2_keyboard_read_scancode(&io, &scan));
    assert(controller.waits == waits_before);

    assert(controller.config == config_before);
}

int main(void)
{
    disabled_firmware_keyboard_is_enabled();
    absent_or_unresponsive_controller_fails_boundedly();
    poll_reads_keyboard_not_mouse_or_corrupt_data();
    init_fails_on_resend_exhaustion();
    init_succeeds_after_bounded_resends();
    init_succeeds_with_delayed_replies();
    init_fails_at_scan_set_selection();
    init_fails_at_enable_scanning();
    init_fails_after_scan_set_selected();
    read_scancode_make_and_break_codes();
    read_scancode_modifiers_and_extended();
    read_scancode_aux_bytes_skipped_then_keyboard();
    polling_drains_scancodes_without_irq();
    puts("PASS: PS/2 startup protocol, ACK/resend, bounded failure and keyboard-only reads");
    return 0;
}
