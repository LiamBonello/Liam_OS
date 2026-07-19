#include "desktop_services.h"

#include "idt.h"
#include "vfs.h"

#define X86_64_DESKTOP_QUANTUM_TICKS 5U
#define X86_64_DESKTOP_WINDOW_X 96U
#define X86_64_DESKTOP_WINDOW_Y 96U
#define X86_64_DESKTOP_WINDOW_WIDTH 420U
#define X86_64_DESKTOP_WINDOW_HEIGHT 260U

static struct x86_64_desktop_services_state desktop_state;
static struct x86_64_framebuffer_state desktop_framebuffer;

static void clear_bytes(void *ptr, usize size)
{
    u8 *bytes = (u8 *)ptr;
    for (usize i = 0; i < size; ++i) {
        bytes[i] = 0U;
    }
}

static u64 append_char(char *buffer, u64 size, u64 offset, char value)
{
    if (offset + 1ULL < size) {
        buffer[offset] = value;
    }

    return offset + 1ULL;
}

static u64 append_string(char *buffer, u64 size, u64 offset, const char *value)
{
    if (value == (const char *)0) {
        return offset;
    }

    for (u64 i = 0ULL; value[i] != '\0'; ++i) {
        offset = append_char(buffer, size, offset, value[i]);
    }

    return offset;
}

static u64 append_u32(char *buffer, u64 size, u64 offset, u32 value)
{
    char digits[10];
    u32 count = 0U;

    if (value == 0U) {
        return append_char(buffer, size, offset, '0');
    }

    while (value != 0U && count < (u32)sizeof(digits)) {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    }

    while (count > 0U) {
        --count;
        offset = append_char(buffer, size, offset, digits[count]);
    }

    return offset;
}

static void refresh_desktop_state(void)
{
    struct x86_64_timer_state timer;
    struct x86_64_keyboard_state keyboard;
    struct x86_64_mouse_state mouse;
    struct x86_64_input_registry_state registry;

    x86_64_timer_get_state(&timer);
    x86_64_keyboard_get_state(&keyboard);
    x86_64_mouse_get_state(&mouse);

    desktop_state.timer_ready = timer.timer_ok;
    desktop_state.scheduler_observed_ticks = timer.ticks;
    desktop_state.scheduler_observed_slices =
        timer.ticks / desktop_state.scheduler_quantum_ticks;
    desktop_state.scheduler_tick_ready =
        (desktop_state.scheduler_observed_ticks != 0U) ? 1U : 0U;
    desktop_state.timer_preempt_interrupts_seen = timer.preempt_interrupts_seen;
    desktop_state.timer_preempt_user_frames_seen = timer.preempt_user_frames_seen;
    desktop_state.timer_preempt_ring3_frame_ok = timer.preempt_ring3_frame_ok;
    desktop_state.timer_preempt_kernel_stack_ready = timer.preempt_kernel_stack_ready;
    desktop_state.timer_preempt_ok = timer.preempt_ok;
    x86_64_input_registry_get_state(&registry);
    desktop_state.input_registry_ready = registry.initialized;
    desktop_state.input_keyboard_ready = keyboard.keyboard_ok;
    desktop_state.input_keyboard_registered = registry.keyboard_registered;
    desktop_state.input_mouse_ready = mouse.mouse_ok;
    desktop_state.input_mouse_registered = registry.mouse_registered;
    desktop_state.input_mouse_detected = mouse.device_detected;
    desktop_state.input_mouse_packets = mouse.packets_seen;
    desktop_state.input_mouse_buttons = mouse.buttons;
    desktop_state.input_mouse_packet_decoder_ready = registry.mouse_packet_decoder_ready;
    desktop_state.input_cursor_initialized = registry.cursor.initialized;
    desktop_state.input_cursor_bounds_set = registry.cursor.bounds_set;
    desktop_state.input_cursor_x = registry.cursor.x;
    desktop_state.input_cursor_y = registry.cursor.y;
    desktop_state.input_cursor_buttons = registry.cursor.buttons;
    desktop_state.input_cursor_packets = registry.cursor.packet_count;
    desktop_state.input_cursor_delta_x = registry.cursor.last_delta_x;
    desktop_state.input_cursor_delta_y = registry.cursor.last_delta_y;
    desktop_state.input_ready =
        ((desktop_state.input_keyboard_ready != 0U) &&
         (desktop_state.input_mouse_ready != 0U) &&
         (registry.desktop_input_stack_ready != 0U)) ? 1U : 0U;
    desktop_state.input_buffer_capacity = keyboard.buffer_capacity;
    desktop_state.input_buffered_chars = keyboard.buffered_chars;
    desktop_state.input_event_capacity = keyboard.event_queue_capacity;
    desktop_state.input_event_queued = keyboard.event_queued;
    desktop_state.input_event_drops = keyboard.event_drops;
    desktop_state.input_event_oldest_sequence = keyboard.event_oldest_sequence;
    desktop_state.input_event_latest_sequence = keyboard.event_latest_sequence;
    desktop_state.input_event_service_ready =
        ((keyboard.keyboard_ok != 0U) &&
         (mouse.mouse_ok != 0U) &&
         (registry.desktop_input_stack_ready != 0U) &&
         (keyboard.event_queue_capacity == X86_64_INPUT_EVENT_QUEUE_CAPACITY)) ? 1U : 0U;
    desktop_state.input_stack_ready = registry.desktop_input_stack_ready;
    desktop_state.storage_readonly_vfs_ready = 1U;
    desktop_state.storage_session_ready = x86_64_vfs_session_storage_ready();
    desktop_state.storage_persistent_ready = x86_64_vfs_persistent_storage_ready();
    desktop_state.storage_mounts = (desktop_state.storage_persistent_ready != 0U) ? 2U : 1U;
    desktop_state.graphics_ready = desktop_framebuffer.initialized;
    desktop_state.window_service_ready =
        ((desktop_state.scheduler_tick_ready != 0U) &&
         (desktop_state.input_ready != 0U) &&
         (desktop_state.input_event_service_ready != 0U) &&
         (desktop_state.storage_readonly_vfs_ready != 0U) &&
         (desktop_state.storage_session_ready != 0U) &&
         (desktop_state.storage_persistent_ready != 0U) &&
         (desktop_state.graphics_ready != 0U)) ? 1U : 0U;
}

void x86_64_desktop_services_init(const struct x86_64_framebuffer_state *framebuffer)
{
    clear_bytes(&desktop_state, sizeof(desktop_state));
    clear_bytes(&desktop_framebuffer, sizeof(desktop_framebuffer));

    desktop_state.initialized = 1U;
    desktop_state.scheduler_quantum_ticks = X86_64_DESKTOP_QUANTUM_TICKS;

    if (framebuffer != (const struct x86_64_framebuffer_state *)0) {
        desktop_framebuffer = *framebuffer;
        x86_64_input_registry_update_cursor_bounds(framebuffer->width, framebuffer->height);
    }

    refresh_desktop_state();
}

void x86_64_desktop_services_get_state(struct x86_64_desktop_services_state *state)
{
    if (state == (struct x86_64_desktop_services_state *)0) {
        return;
    }

    refresh_desktop_state();
    *state = desktop_state;
}

u64 x86_64_desktop_services_snapshot(char *buffer, u64 size)
{
    if (buffer == (char *)0 || size == 0ULL || desktop_state.initialized == 0U) {
        return 0ULL;
    }

    refresh_desktop_state();

    u64 offset = 0ULL;
    offset = append_string(buffer, size, offset, "desktop services\n");
    offset = append_string(buffer, size, offset, "scheduler-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.scheduler_tick_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "scheduler-ticks ");
    offset = append_u32(buffer, size, offset, desktop_state.scheduler_observed_ticks);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "scheduler-slices ");
    offset = append_u32(buffer, size, offset, desktop_state.scheduler_observed_slices);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "timer-preempt-interrupts ");
    offset = append_u32(buffer, size, offset, desktop_state.timer_preempt_interrupts_seen);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "timer-preempt-user-frames ");
    offset = append_u32(buffer, size, offset, desktop_state.timer_preempt_user_frames_seen);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "timer-preempt-ring3-frame-ok ");
    offset = append_u32(buffer, size, offset, desktop_state.timer_preempt_ring3_frame_ok);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "timer-preempt-kernel-stack-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.timer_preempt_kernel_stack_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "timer-preempt-ok ");
    offset = append_u32(buffer, size, offset, desktop_state.timer_preempt_ok);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-registry-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_registry_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-keyboard-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_keyboard_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-keyboard-registered ");
    offset = append_u32(buffer, size, offset, desktop_state.input_keyboard_registered);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-detected ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_detected);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-packets ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_packets);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-registered ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_registered);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-buttons ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_buttons);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-mouse-packet-decoder-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_mouse_packet_decoder_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-initialized ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_initialized);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-bounds ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_bounds_set);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-x ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_x);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-y ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_y);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-buttons ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_buttons);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-packets ");
    offset = append_u32(buffer, size, offset, desktop_state.input_cursor_packets);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-delta-x ");
    offset = append_u32(buffer, size, offset, (u32)desktop_state.input_cursor_delta_x);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-cursor-delta-y ");
    offset = append_u32(buffer, size, offset, (u32)desktop_state.input_cursor_delta_y);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-buffered ");
    offset = append_u32(buffer, size, offset, desktop_state.input_buffered_chars);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_service_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-capacity ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_capacity);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-queued ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_queued);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-drops ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_drops);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-stack-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.input_stack_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-oldest ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_oldest_sequence);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "input-events-latest ");
    offset = append_u32(buffer, size, offset, desktop_state.input_event_latest_sequence);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "storage-readonly-vfs ");
    offset = append_u32(buffer, size, offset, desktop_state.storage_readonly_vfs_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "storage-session ");
    offset = append_u32(buffer, size, offset, desktop_state.storage_session_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "storage-persistent ");
    offset = append_u32(buffer, size, offset, desktop_state.storage_persistent_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "graphics-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.graphics_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "window-service-ready ");
    offset = append_u32(buffer, size, offset, desktop_state.window_service_ready);
    offset = append_char(buffer, size, offset, '\n');
    offset = append_string(buffer, size, offset, "window-present-calls ");
    offset = append_u32(buffer, size, offset, desktop_state.window_present_calls);
    offset = append_char(buffer, size, offset, '\n');

    u64 bytes = (offset < size) ? offset : (size - 1ULL);
    if (offset < size) {
        buffer[bytes] = '\0';
    } else {
        buffer[bytes] = '\0';
    }

    desktop_state.snapshot_ok = (bytes > 0ULL && offset < size) ? 1U : 0U;
    return bytes;
}

u64 x86_64_desktop_services_present_system_window(void)
{
    refresh_desktop_state();

    if (desktop_state.window_service_ready == 0U) {
        desktop_state.present_ok = 0U;
        return 0ULL;
    }

    u32 shadow = x86_64_framebuffer_rgb(&desktop_framebuffer, 22U, 28U, 36U);
    u32 body = x86_64_framebuffer_rgb(&desktop_framebuffer, 226U, 232U, 240U);
    u32 title = x86_64_framebuffer_rgb(&desktop_framebuffer, 56U, 118U, 214U);
    u32 edge = x86_64_framebuffer_rgb(&desktop_framebuffer, 20U, 24U, 32U);

    u32 shadow_ok = x86_64_framebuffer_fill_rect(&desktop_framebuffer,
                                                 X86_64_DESKTOP_WINDOW_X + 8U,
                                                 X86_64_DESKTOP_WINDOW_Y + 8U,
                                                 X86_64_DESKTOP_WINDOW_WIDTH,
                                                 X86_64_DESKTOP_WINDOW_HEIGHT,
                                                 shadow);
    u32 body_ok = x86_64_framebuffer_fill_rect(&desktop_framebuffer,
                                               X86_64_DESKTOP_WINDOW_X,
                                               X86_64_DESKTOP_WINDOW_Y,
                                               X86_64_DESKTOP_WINDOW_WIDTH,
                                               X86_64_DESKTOP_WINDOW_HEIGHT,
                                               body);
    u32 title_ok = x86_64_framebuffer_fill_rect(&desktop_framebuffer,
                                                X86_64_DESKTOP_WINDOW_X,
                                                X86_64_DESKTOP_WINDOW_Y,
                                                X86_64_DESKTOP_WINDOW_WIDTH,
                                                36U,
                                                title);
    u32 edge_ok = x86_64_framebuffer_fill_rect(&desktop_framebuffer,
                                               X86_64_DESKTOP_WINDOW_X,
                                               X86_64_DESKTOP_WINDOW_Y,
                                               X86_64_DESKTOP_WINDOW_WIDTH,
                                               2U,
                                               edge);

    desktop_state.window_present_calls += 1U;
    desktop_state.last_window_x = X86_64_DESKTOP_WINDOW_X;
    desktop_state.last_window_y = X86_64_DESKTOP_WINDOW_Y;
    desktop_state.last_window_width = X86_64_DESKTOP_WINDOW_WIDTH;
    desktop_state.last_window_height = X86_64_DESKTOP_WINDOW_HEIGHT;
    desktop_state.present_ok =
        ((shadow_ok != 0U) && (body_ok != 0U) && (title_ok != 0U) && (edge_ok != 0U)) ? 1U : 0U;

    return (desktop_state.present_ok != 0U) ? 1ULL : 0ULL;
}

void x86_64_desktop_services_run_smoke(struct x86_64_desktop_services_state *state)
{
    char buffer[1024];
    u64 snapshot_bytes = x86_64_desktop_services_snapshot(buffer, sizeof(buffer));
    u64 present_result = x86_64_desktop_services_present_system_window();

    refresh_desktop_state();
    desktop_state.snapshot_ok = (snapshot_bytes > 0ULL && snapshot_bytes < sizeof(buffer)) ? 1U : 0U;
    desktop_state.present_ok = (present_result == 1ULL) ? 1U : 0U;
    desktop_state.smoke_ok =
        ((desktop_state.initialized != 0U) &&
         (desktop_state.scheduler_tick_ready != 0U) &&
         (desktop_state.input_ready != 0U) &&
         (desktop_state.input_keyboard_ready != 0U) &&
         (desktop_state.input_mouse_ready != 0U) &&
         (desktop_state.input_registry_ready != 0U) &&
         (desktop_state.input_stack_ready != 0U) &&
         (desktop_state.input_event_service_ready != 0U) &&
         (desktop_state.storage_readonly_vfs_ready != 0U) &&
         (desktop_state.storage_session_ready != 0U) &&
         (desktop_state.storage_persistent_ready != 0U) &&
         (desktop_state.graphics_ready != 0U) &&
         (desktop_state.window_service_ready != 0U) &&
         (desktop_state.snapshot_ok != 0U) &&
         (desktop_state.present_ok != 0U)) ? 1U : 0U;

    if (state != (struct x86_64_desktop_services_state *)0) {
        *state = desktop_state;
    }
}
