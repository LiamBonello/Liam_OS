#ifndef LIAM_OS_X86_64_IDT_H
#define LIAM_OS_X86_64_IDT_H

#include "types.h"

#define X86_64_IDT_NMI_VECTOR 2U
#define X86_64_IDT_NMI_IST 2U
#define X86_64_IDT_DOUBLE_FAULT_VECTOR 8U
#define X86_64_IDT_DOUBLE_FAULT_IST 1U
#define X86_64_IDT_PAGE_FAULT_VECTOR 14U
#define X86_64_IDT_PAGE_FAULT_IST 3U
#define X86_64_IRQ_VECTOR_BASE 32U
#define X86_64_IRQ_VECTOR_COUNT 16U
#define X86_64_IRQ_PIT_VECTOR 32U
#define X86_64_IRQ_KEYBOARD_VECTOR 33U
#define X86_64_IRQ_MOUSE_VECTOR 44U
#define X86_64_PIT_DEFAULT_FREQUENCY_HZ 100U
#define X86_64_INPUT_EVENT_QUEUE_CAPACITY 64U
#define X86_64_INPUT_EVENT_TYPE_KEYBOARD 1U
#define X86_64_INPUT_EVENT_TYPE_MOUSE 2U
#define X86_64_INPUT_EVENT_FLAG_PRESSED 1U
#define X86_64_INPUT_EVENT_FLAG_RELEASED 2U
#define X86_64_INPUT_EVENT_FLAG_SHIFT 4U
#define X86_64_INPUT_DEVICE_MAX 4U
#define X86_64_INPUT_DEVICE_TYPE_KEYBOARD 1U
#define X86_64_INPUT_DEVICE_TYPE_MOUSE 2U
#define X86_64_INPUT_DEVICE_TYPE_USB_HID_KEYBOARD 3U
#define X86_64_INPUT_DEVICE_TYPE_USB_HID_MOUSE 4U
#define X86_64_INPUT_DEVICE_BACKEND_PS2 1U
#define X86_64_INPUT_DEVICE_BACKEND_USB_HID 2U
#define X86_64_INPUT_DEVICE_FLAG_PRESENT 1U
#define X86_64_INPUT_DEVICE_FLAG_READY 2U
#define X86_64_INPUT_DEVICE_FLAG_ENUMERATED_ONLY 4U

struct x86_64_input_event {
    u32 type;
    u32 code;
    u32 value;
    u32 flags;
    u32 tick;
    u32 sequence;
};

struct x86_64_idt_state {
    u64 idtr_base;
    u16 idtr_limit;
    u32 exception_gates;
    u32 irq_gates;
    u32 irq_vector_base;
    u32 irq_vector_count;
    u32 irq_pit_vector;
    u32 irq_keyboard_vector;
    u32 irq_mouse_vector;
    u32 irq_gates_ok;
    u32 irq_policy_ok;
    u32 legacy_pic_remapped;
    u32 legacy_pic_all_masked;
    u32 legacy_pic_master_mask;
    u32 legacy_pic_slave_mask;
    u32 nmi_vector;
    u32 nmi_ist;
    u32 nmi_present;
    u32 nmi_ist_ok;
    u32 double_fault_vector;
    u32 double_fault_ist;
    u32 double_fault_present;
    u32 double_fault_ist_ok;
    u32 page_fault_vector;
    u32 page_fault_ist;
    u32 page_fault_present;
    u32 page_fault_ist_ok;
    u32 page_fault_cr2_reporting;
    u32 page_fault_error_decode;
    u32 panic_halt_ready;
    u32 panic_cli_before_hlt;
    u32 diagnostics_ok;
    u32 ist_gates_ok;
};

struct x86_64_timer_state {
    u32 initialized;
    u32 interrupts_enabled_before;
    u32 interrupts_enabled_after;
    u32 irq0_unmasked;
    u32 frequency_hz;
    u32 divisor;
    u32 ticks;
    u32 waited_ticks;
    u32 wait_ok;
    u32 timer_ok;
    u32 preempt_interrupts_seen;
    u32 preempt_user_frames_seen;
    u32 preempt_ring3_frame_ok;
    u32 preempt_kernel_stack_ready;
    u32 preempt_ok;
};

struct x86_64_keyboard_state {
    u32 initialized;
    u32 irq1_unmasked;
    u32 scancodes_seen;
    u32 make_codes_seen;
    u32 break_codes_seen;
    u32 translated_chars_seen;
    u32 shift_pressed;
    u32 buffered_chars;
    u32 buffer_capacity;
    u32 buffer_overflows;
    u32 event_queue_capacity;
    u32 event_queued;
    u32 event_drops;
    u32 event_oldest_sequence;
    u32 event_latest_sequence;
    u32 event_read_calls;
    u32 events_read;
    u32 read_calls;
    u32 bytes_read;
    u32 last_scancode;
    u32 last_ascii;
    u32 keyboard_ok;
};

struct x86_64_mouse_state {
    u32 initialized;
    u32 controller_ready;
    u32 device_detected;
    u32 irq12_unmasked;
    u32 packet_size;
    u32 packet_index;
    u32 bytes_seen;
    u32 packets_seen;
    u32 command_attempts;
    u32 command_acks;
    u32 command_failures;
    u32 buttons;
    s32 last_delta_x;
    s32 last_delta_y;
    u32 last_flags;
    u32 mouse_ok;
};

struct x86_64_input_device {
    u32 type;
    u32 backend;
    u32 present;
    u32 ready;
    u32 enumerated_only;
    u32 instance_id;
    u32 event_count;
    u32 last_sequence;
    u32 flags;
};

struct x86_64_input_cursor_state {
    u32 initialized;
    u32 bounds_set;
    u32 x;
    u32 y;
    u32 width;
    u32 height;
    u32 buttons;
    s32 last_delta_x;
    s32 last_delta_y;
    u32 packet_count;
    u32 last_packet_count;
    u32 packet_decoder_ready;
    u32 desktop_input_stack_ready;
};

struct x86_64_input_registry_state {
    u32 initialized;
    u32 registry_ready;
    u32 device_count;
    u32 keyboard_registered;
    u32 mouse_registered;
    u32 usb_hid_registered;
    u32 cursor_initialized;
    u32 cursor_bounds_set;
    u32 mouse_packet_decoder_ready;
    u32 desktop_input_stack_ready;
    struct x86_64_input_device devices[X86_64_INPUT_DEVICE_MAX];
    struct x86_64_input_cursor_state cursor;
};

void x86_64_idt_init(void);
void x86_64_idt_get_state(struct x86_64_idt_state *state);
void x86_64_timer_initialize(u32 frequency_hz);
void x86_64_timer_wait_for_ticks(u32 ticks);
void x86_64_timer_get_state(struct x86_64_timer_state *state);
void x86_64_keyboard_initialize(void);
void x86_64_keyboard_get_state(struct x86_64_keyboard_state *state);
void x86_64_input_diagnostics_start(u64 apic_base);
void x86_64_input_diagnostics_refresh(void);
void x86_64_mouse_initialize(void);
void x86_64_mouse_get_state(struct x86_64_mouse_state *state);
u64 x86_64_keyboard_read(char *buffer, u64 size);
u64 x86_64_input_events_read(struct x86_64_input_event *events, u64 max_events);
u64 x86_64_input_events_read_from(u32 *cursor, struct x86_64_input_event *events, u64 max_events);
u32 x86_64_input_events_latest_sequence(void);
void x86_64_input_registry_initialize(u32 usb_controller_count,
                                      u32 xhci_controller_count,
                                      u32 usb_hid_foundation_ready);
void x86_64_input_registry_get_state(struct x86_64_input_registry_state *state);
void x86_64_input_registry_update_cursor_bounds(u32 width, u32 height);
void x86_64_input_registry_note_mouse_packet(s32 delta_x,
                                              s32 delta_y,
                                              u32 buttons,
                                              u32 packet_count);
void x86_64_exception_handler(u64 vector, u64 error_code);
void x86_64_timer_preempt_capture(u64 vector,
                                  u64 interrupted_rip,
                                  u64 interrupted_cs,
                                  u64 interrupted_rflags,
                                  u64 interrupted_rsp);
void x86_64_irq_handler(u64 vector);

#endif
