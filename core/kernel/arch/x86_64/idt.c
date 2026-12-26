#include "boot_info.h"
#include "console.h"
#include "fb_terminal.h"
#include "idt.h"
#include "ps2_keyboard.h"
#include "user_mode.h"
#include "userland.h"

#define X86_64_IDT_ENTRIES 256U
#define X86_64_EXCEPTION_COUNT 32U
#define X86_64_KERNEL_CODE_SELECTOR 0x08U
#define X86_64_INTERRUPT_GATE 0x8EU
#define X86_64_IDT_IST_MASK 0x07U
#define X86_64_RFLAGS_INTERRUPT_ENABLE (1ULL << 9U)
#define X86_64_PIC1_COMMAND 0x20U
#define X86_64_PIC1_DATA 0x21U
#define X86_64_PIC2_COMMAND 0xA0U
#define X86_64_PIC2_DATA 0xA1U
#define X86_64_ICW1_INIT 0x10U
#define X86_64_ICW1_ICW4 0x01U
#define X86_64_ICW4_8086 0x01U
#define X86_64_PIC_MASK_ALL 0xFFU
#define X86_64_PIC_EOI 0x20U
#define X86_64_APIC_GLOBAL_ENABLE (1ULL << 11U)
#define X86_64_APIC_X2APIC_ENABLE (1ULL << 10U)
#define X86_64_PIT_CHANNEL_0 0x40U
#define X86_64_PIT_COMMAND 0x43U
#define X86_64_PIT_BASE_FREQUENCY 1193182U
#define X86_64_PIT_MODE_RATE_GENERATOR 0x36U
#define X86_64_KEYBOARD_DATA_PORT 0x60U
#define X86_64_KEYBOARD_STATUS_PORT 0x64U
#define X86_64_KEYBOARD_COMMAND_PORT 0x64U
#define X86_64_KEYBOARD_BUFFER_CAPACITY 128U
#define X86_64_PS2_STATUS_OUTPUT_FULL 0x01U
#define X86_64_PS2_STATUS_INPUT_FULL 0x02U
#define X86_64_PS2_STATUS_AUX 0x20U
#define X86_64_PS2_STATUS_ERROR 0xC0U
#define X86_64_PS2_COMMAND_ENABLE_AUX 0xA8U
#define X86_64_PS2_COMMAND_WRITE_MOUSE 0xD4U
#define X86_64_PS2_MOUSE_SET_DEFAULTS 0xF6U
#define X86_64_PS2_MOUSE_ENABLE_DATA 0xF4U
#define X86_64_PS2_ACK 0xFAU
#define X86_64_PS2_TIMEOUT 100000U
#define X86_64_MOUSE_PACKET_SIZE 3U
#define X86_64_SCANCODE_LEFT_SHIFT_PRESS 0x2AU
#define X86_64_SCANCODE_RIGHT_SHIFT_PRESS 0x36U
#define X86_64_SCANCODE_LEFT_SHIFT_RELEASE 0xAAU
#define X86_64_SCANCODE_RIGHT_SHIFT_RELEASE 0xB6U
#define X86_64_PAGE_FAULT_PRESENT 0x01ULL
#define X86_64_PAGE_FAULT_WRITE 0x02ULL
#define X86_64_PAGE_FAULT_USER 0x04ULL
#define X86_64_PAGE_FAULT_RESERVED 0x08ULL
#define X86_64_PAGE_FAULT_INSTRUCTION 0x10ULL

struct idt_entry {
    u16 offset_low;
    u16 selector;
    u8 ist;
    u8 type_attr;
    u16 offset_mid;
    u32 offset_high;
    u32 zero;
} __attribute__((packed));

struct idt_descriptor {
    u16 limit;
    u64 base;
} __attribute__((packed));

extern void (*x86_64_isr_table[])(void);
extern void (*x86_64_irq_table[])(void);

static struct idt_entry idt[X86_64_IDT_ENTRIES];
static struct idt_descriptor idt_descriptor;
static u32 legacy_pic_remapped;
static u32 legacy_pic_all_masked;
static u8 legacy_pic_master_mask;
static u8 legacy_pic_slave_mask;
static u32 irq_delivery_count;
static u64 last_irq_vector;
static u32 irq_self_test_active;
static volatile u32 timer_ticks;
static struct x86_64_timer_state timer_state;
static struct x86_64_keyboard_state keyboard_state;
static struct x86_64_ps2_keyboard_setup keyboard_setup;
static u32 keyboard_controller_ready;
static u32 keyboard_irq_deliveries;
static u32 keyboard_poll_scancodes;
static u32 input_diagnostics_enabled;
static struct x86_64_mouse_state mouse_state;
static char keyboard_buffer[X86_64_KEYBOARD_BUFFER_CAPACITY];
static u8 mouse_packet[X86_64_MOUSE_PACKET_SIZE];
static u32 keyboard_buffer_head;
static u32 keyboard_buffer_tail;
static u32 keyboard_buffer_count;
static struct x86_64_input_event input_event_queue[X86_64_INPUT_EVENT_QUEUE_CAPACITY];
static u32 input_event_head;
static u32 input_event_tail;
static u32 input_event_count;
static u32 input_event_next_sequence;
static struct x86_64_input_registry_state input_registry_state;

static const u8 scancode_ascii_map[128] = {
    0, 27, '1', '2', '3', '4', '5', '6',
    '7', '8', '9', '0', '-', '=', '\b', '\t',
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
    'o', 'p', '[', ']', '\n', 0, 'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',
    '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0, '*',
    0, ' ',
};

static const u8 scancode_shift_ascii_map[128] = {
    0, 27, '!', '@', '#', '$', '%', '^',
    '&', '*', '(', ')', '_', '+', '\b', '\t',
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',
    'O', 'P', '{', '}', '\n', 0, 'A', 'S',
    'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',
    '"', '~', 0, '|', 'Z', 'X', 'C', 'V',
    'B', 'N', 'M', '<', '>', '?', 0, '*',
    0, ' ',
};

static const char *exception_name(u64 vector)
{
    static const char *names[X86_64_EXCEPTION_COUNT] = {
        "divide error",
        "debug",
        "non-maskable interrupt",
        "breakpoint",
        "overflow",
        "bound range exceeded",
        "invalid opcode",
        "device not available",
        "double fault",
        "coprocessor segment overrun",
        "invalid TSS",
        "segment not present",
        "stack segment fault",
        "general protection fault",
        "page fault",
        "reserved",
        "x87 floating-point exception",
        "alignment check",
        "machine check",
        "SIMD floating-point exception",
        "virtualization exception",
        "control protection exception",
        "reserved",
        "reserved",
        "reserved",
        "reserved",
        "reserved",
        "reserved",
        "hypervisor injection exception",
        "VMM communication exception",
        "security exception",
        "reserved",
    };

    if (vector < X86_64_EXCEPTION_COUNT) {
        return names[vector];
    }

    return "unknown exception";
}

static void zero_idt(void)
{
    u8 *bytes = (u8 *)idt;
    for (usize i = 0; i < sizeof(idt); ++i) {
        bytes[i] = 0U;
    }
}

static u8 exception_ist(u32 vector)
{
    if (vector == X86_64_IDT_DOUBLE_FAULT_VECTOR) {
        return X86_64_IDT_DOUBLE_FAULT_IST;
    }

    if (vector == X86_64_IDT_NMI_VECTOR) {
        return X86_64_IDT_NMI_IST;
    }

    if (vector == X86_64_IDT_PAGE_FAULT_VECTOR) {
        return X86_64_IDT_PAGE_FAULT_IST;
    }

    return 0U;
}

static void set_idt_gate(u32 vector, void (*handler)(void), u8 ist)
{
    u64 address = (u64)handler;

    idt[vector].offset_low = (u16)(address & 0xFFFFU);
    idt[vector].selector = X86_64_KERNEL_CODE_SELECTOR;
    idt[vector].ist = ist & X86_64_IDT_IST_MASK;
    idt[vector].type_attr = X86_64_INTERRUPT_GATE;
    idt[vector].offset_mid = (u16)((address >> 16U) & 0xFFFFU);
    idt[vector].offset_high = (u32)(address >> 32U);
    idt[vector].zero = 0U;
}

static void load_idt(const struct idt_descriptor *descriptor)
{
    __asm__ volatile ("lidt (%0)" : : "r"(descriptor) : "memory");
}

static void read_idtr(struct idt_descriptor *descriptor)
{
    __asm__ volatile ("sidt %0" : "=m" (*descriptor));
}

static u8 inb(u16 port)
{
    u8 value;
    __asm__ volatile ("inb %1, %0" : "=a" (value) : "Nd" (port));
    return value;
}

static void outb(u16 port, u8 value)
{
    __asm__ volatile ("outb %0, %1" : : "a" (value), "Nd" (port));
}

static void io_wait(void)
{
    outb(0x80U, 0U);
}

static const struct x86_64_ps2_keyboard_io keyboard_io = {
    inb, outb, io_wait
};

static u64 read_cr2(void)
{
    u64 value;
    __asm__ volatile ("movq %%cr2, %0" : "=r" (value));
    return value;
}

static u64 read_rflags(void)
{
    u64 value;
    __asm__ volatile ("pushfq; popq %0" : "=r" (value));
    return value;
}

static void enable_interrupts(void)
{
    __asm__ volatile ("sti" ::: "memory");
}

static u32 gate_present(u32 vector)
{
    return (idt[vector].selector == X86_64_KERNEL_CODE_SELECTOR &&
            idt[vector].type_attr == X86_64_INTERRUPT_GATE) ? 1U : 0U;
}

static u32 gate_ist(u32 vector)
{
    return (u32)(idt[vector].ist & X86_64_IDT_IST_MASK);
}

static u32 count_irq_gates(void)
{
    u32 gates = 0U;

    for (u32 irq = 0; irq < X86_64_IRQ_VECTOR_COUNT; ++irq) {
        gates += gate_present(X86_64_IRQ_VECTOR_BASE + irq);
    }

    return gates;
}

static u32 ps2_wait_input_clear(void)
{
    for (u32 i = 0U; i < X86_64_PS2_TIMEOUT; ++i) {
        if ((inb(X86_64_KEYBOARD_STATUS_PORT) & X86_64_PS2_STATUS_INPUT_FULL) == 0U) {
            return 1U;
        }
        io_wait();
    }

    return 0U;
}

static u32 ps2_wait_output_full(void)
{
    for (u32 i = 0U; i < X86_64_PS2_TIMEOUT; ++i) {
        if ((inb(X86_64_KEYBOARD_STATUS_PORT) & X86_64_PS2_STATUS_OUTPUT_FULL) != 0U) {
            return 1U;
        }
        io_wait();
    }

    return 0U;
}

static u32 ps2_write_command(u8 command)
{
    if (ps2_wait_input_clear() == 0U) {
        return 0U;
    }

    outb(X86_64_KEYBOARD_COMMAND_PORT, command);
    return 1U;
}

static u32 ps2_write_data(u8 value)
{
    if (ps2_wait_input_clear() == 0U) {
        return 0U;
    }

    outb(X86_64_KEYBOARD_DATA_PORT, value);
    return 1U;
}

static u32 ps2_write_mouse(u8 value)
{
    mouse_state.command_attempts += 1U;

    if (ps2_write_command(X86_64_PS2_COMMAND_WRITE_MOUSE) == 0U ||
        ps2_write_data(value) == 0U) {
        mouse_state.command_failures += 1U;
        return 0U;
    }

    return 1U;
}

static u32 ps2_mouse_expect_ack(void)
{
    if (ps2_wait_output_full() == 0U) {
        mouse_state.command_failures += 1U;
        return 0U;
    }

    u8 value = inb(X86_64_KEYBOARD_DATA_PORT);
    if (value == X86_64_PS2_ACK) {
        mouse_state.command_acks += 1U;
        return 1U;
    }

    mouse_state.command_failures += 1U;
    return 0U;
}

static void remap_and_mask_legacy_pic(void)
{
    outb(X86_64_PIC1_COMMAND, X86_64_ICW1_INIT | X86_64_ICW1_ICW4);
    io_wait();
    outb(X86_64_PIC2_COMMAND, X86_64_ICW1_INIT | X86_64_ICW1_ICW4);
    io_wait();

    outb(X86_64_PIC1_DATA, X86_64_IRQ_VECTOR_BASE);
    io_wait();
    outb(X86_64_PIC2_DATA, X86_64_IRQ_VECTOR_BASE + 8U);
    io_wait();

    outb(X86_64_PIC1_DATA, 0x04U);
    io_wait();
    outb(X86_64_PIC2_DATA, 0x02U);
    io_wait();

    outb(X86_64_PIC1_DATA, X86_64_ICW4_8086);
    io_wait();
    outb(X86_64_PIC2_DATA, X86_64_ICW4_8086);
    io_wait();

    outb(X86_64_PIC1_DATA, X86_64_PIC_MASK_ALL);
    outb(X86_64_PIC2_DATA, X86_64_PIC_MASK_ALL);

    legacy_pic_master_mask = inb(X86_64_PIC1_DATA);
    legacy_pic_slave_mask = inb(X86_64_PIC2_DATA);
    legacy_pic_remapped = 1U;
    legacy_pic_all_masked = ((legacy_pic_master_mask == X86_64_PIC_MASK_ALL) &&
                             (legacy_pic_slave_mask == X86_64_PIC_MASK_ALL)) ? 1U : 0U;
}

static void unmask_irq0(void)
{
    u8 mask = inb(X86_64_PIC1_DATA);
    mask = (u8)(mask & ~1U);
    outb(X86_64_PIC1_DATA, mask);
    timer_state.irq0_unmasked = ((inb(X86_64_PIC1_DATA) & 1U) == 0U) ? 1U : 0U;
}

static void unmask_irq1(void)
{
    u8 mask = inb(X86_64_PIC1_DATA);
    mask = (u8)(mask & ~2U);
    outb(X86_64_PIC1_DATA, mask);
    keyboard_state.irq1_unmasked = ((inb(X86_64_PIC1_DATA) & 2U) == 0U) ? 1U : 0U;
}

static void unmask_irq12(void)
{
    u8 master_mask = inb(X86_64_PIC1_DATA);
    u8 slave_mask = inb(X86_64_PIC2_DATA);

    master_mask = (u8)(master_mask & ~4U);
    slave_mask = (u8)(slave_mask & ~16U);
    outb(X86_64_PIC1_DATA, master_mask);
    outb(X86_64_PIC2_DATA, slave_mask);

    mouse_state.irq12_unmasked =
        (((inb(X86_64_PIC1_DATA) & 4U) == 0U) &&
         ((inb(X86_64_PIC2_DATA) & 16U) == 0U)) ? 1U : 0U;
}

static void send_pic_eoi(u64 vector)
{
    if (vector >= (u64)(X86_64_IRQ_VECTOR_BASE + 8U) &&
        vector < (u64)(X86_64_IRQ_VECTOR_BASE + X86_64_IRQ_VECTOR_COUNT)) {
        outb(X86_64_PIC2_COMMAND, X86_64_PIC_EOI);
    }

    if (vector >= (u64)X86_64_IRQ_VECTOR_BASE &&
        vector < (u64)(X86_64_IRQ_VECTOR_BASE + X86_64_IRQ_VECTOR_COUNT)) {
        outb(X86_64_PIC1_COMMAND, X86_64_PIC_EOI);
    }
}

static u32 timer_handle_irq(u64 vector)
{
    if (vector != X86_64_IRQ_PIT_VECTOR) {
        return 0U;
    }

    timer_ticks += 1U;
    timer_state.ticks = timer_ticks;
    return 1U;
}

void x86_64_timer_preempt_capture(u64 vector,
                                  u64 interrupted_rip,
                                  u64 interrupted_cs,
                                  u64 interrupted_rflags,
                                  u64 interrupted_rsp)
{
    if (vector != X86_64_IRQ_PIT_VECTOR) {
        return;
    }

    timer_state.preempt_interrupts_seen += 1U;
    timer_state.preempt_kernel_stack_ready =
        (x86_64_user_mode_kernel_rsp != 0ULL) ? 1U : 0U;
    if ((interrupted_cs & 3ULL) != 3ULL) {
        return;
    }

    timer_state.preempt_user_frames_seen += 1U;
    timer_state.preempt_ring3_frame_ok =
        ((interrupted_rip >= X86_64_USER_CODE_BASE) &&
         (interrupted_rip < X86_64_USER_HEAP_BASE) &&
         (interrupted_rsp >= X86_64_USER_STACK_BASE) &&
         (interrupted_rsp < X86_64_USER_STACK_TOP) &&
         ((interrupted_rsp & 7ULL) == 0ULL) &&
         ((interrupted_rflags & X86_64_RFLAGS_INTERRUPT_ENABLE) != 0ULL)) ? 1U : 0U;
    timer_state.preempt_ok =
        ((timer_state.preempt_ring3_frame_ok != 0U) &&
         (timer_state.preempt_kernel_stack_ready != 0U)) ? 1U : 0U;
}

static void keyboard_buffer_reset(void)
{
    keyboard_buffer_head = 0U;
    keyboard_buffer_tail = 0U;
    keyboard_buffer_count = 0U;
    input_event_head = 0U;
    input_event_tail = 0U;
    input_event_count = 0U;
    input_event_next_sequence = 1U;
    keyboard_state.buffered_chars = 0U;
    keyboard_state.buffer_capacity = X86_64_KEYBOARD_BUFFER_CAPACITY;
    keyboard_state.buffer_overflows = 0U;
    keyboard_state.event_queue_capacity = X86_64_INPUT_EVENT_QUEUE_CAPACITY;
    keyboard_state.event_queued = 0U;
    keyboard_state.event_drops = 0U;
    keyboard_state.event_oldest_sequence = 0U;
    keyboard_state.event_latest_sequence = 0U;
    keyboard_state.event_read_calls = 0U;
    keyboard_state.events_read = 0U;
    keyboard_state.read_calls = 0U;
    keyboard_state.bytes_read = 0U;
}

static u32 input_event_latest_sequence(void)
{
    return (input_event_next_sequence == 0U) ? 0U : (input_event_next_sequence - 1U);
}

static void input_event_push(u32 type, u32 code, u32 value, u32 flags)
{
    if (input_event_count >= X86_64_INPUT_EVENT_QUEUE_CAPACITY) {
        input_event_head = (input_event_head + 1U) % X86_64_INPUT_EVENT_QUEUE_CAPACITY;
        input_event_count -= 1U;
        keyboard_state.event_drops += 1U;
    }

    input_event_queue[input_event_tail].type = type;
    input_event_queue[input_event_tail].code = code;
    input_event_queue[input_event_tail].value = value;
    input_event_queue[input_event_tail].flags = flags;
    input_event_queue[input_event_tail].tick = timer_ticks;
    input_event_queue[input_event_tail].sequence = input_event_next_sequence++;
    input_event_tail = (input_event_tail + 1U) % X86_64_INPUT_EVENT_QUEUE_CAPACITY;
    input_event_count += 1U;
    keyboard_state.event_queued = input_event_count;
    keyboard_state.event_oldest_sequence =
        (input_event_count == 0U) ? 0U : input_event_queue[input_event_head].sequence;
    keyboard_state.event_latest_sequence = input_event_latest_sequence();
}

static void keyboard_buffer_push(u8 ascii)
{
    if (keyboard_buffer_count >= X86_64_KEYBOARD_BUFFER_CAPACITY) {
        keyboard_state.buffer_overflows += 1U;
        return;
    }

    keyboard_buffer[keyboard_buffer_tail] = (char)ascii;
    keyboard_buffer_tail = (keyboard_buffer_tail + 1U) % X86_64_KEYBOARD_BUFFER_CAPACITY;
    keyboard_buffer_count += 1U;
    keyboard_state.buffered_chars = keyboard_buffer_count;
}

static u8 keyboard_translate_scancode(u8 scancode)
{
    if (scancode >= 128U) {
        return 0U;
    }

    if (keyboard_state.shift_pressed != 0U) {
        return scancode_shift_ascii_map[scancode];
    }

    return scancode_ascii_map[scancode];
}

static void report_keyboard_input(u8 scancode, u8 ascii, u32 from_irq)
{
    x86_64_serial_write_line(from_irq ? "x86_64 keyboard IRQ received" :
                                       "x86_64 keyboard polled scancode received");
    x86_64_serial_write_hex32("Keyboard scancode: 0x", scancode);
    x86_64_serial_write_u32("Keyboard ascii: ", ascii);
    x86_64_serial_write_u32("Keyboard scancodes seen: ", keyboard_state.scancodes_seen);
    x86_64_serial_write_u32("Keyboard translated chars: ", keyboard_state.translated_chars_seen);
    x86_64_serial_write_u32("Keyboard buffered chars: ", keyboard_state.buffered_chars);
}

static u32 keyboard_accept_scancode(u8 scancode, u32 from_irq)
{
    keyboard_state.scancodes_seen += 1U;
    keyboard_poll_scancodes += !from_irq;
    keyboard_state.last_scancode = scancode;

    if (scancode == X86_64_SCANCODE_LEFT_SHIFT_PRESS ||
        scancode == X86_64_SCANCODE_RIGHT_SHIFT_PRESS) {
        keyboard_state.shift_pressed = 1U;
        keyboard_state.make_codes_seen += 1U;
        input_event_push(X86_64_INPUT_EVENT_TYPE_KEYBOARD, scancode, 0U,
                         X86_64_INPUT_EVENT_FLAG_PRESSED | X86_64_INPUT_EVENT_FLAG_SHIFT);
        return 1U;
    }

    if (scancode == X86_64_SCANCODE_LEFT_SHIFT_RELEASE ||
        scancode == X86_64_SCANCODE_RIGHT_SHIFT_RELEASE) {
        keyboard_state.shift_pressed = 0U;
        keyboard_state.break_codes_seen += 1U;
        input_event_push(X86_64_INPUT_EVENT_TYPE_KEYBOARD, scancode, 0U,
                         X86_64_INPUT_EVENT_FLAG_RELEASED | X86_64_INPUT_EVENT_FLAG_SHIFT);
        return 1U;
    }

    if ((scancode & 0x80U) != 0U) {
        keyboard_state.break_codes_seen += 1U;
        input_event_push(X86_64_INPUT_EVENT_TYPE_KEYBOARD, scancode, 0U,
                         X86_64_INPUT_EVENT_FLAG_RELEASED);
        return 1U;
    }

    keyboard_state.make_codes_seen += 1U;

    u8 ascii = keyboard_translate_scancode(scancode);
    keyboard_state.last_ascii = ascii;
    input_event_push(X86_64_INPUT_EVENT_TYPE_KEYBOARD, scancode, ascii,
                     X86_64_INPUT_EVENT_FLAG_PRESSED);
    if (ascii != 0U) {
        keyboard_state.translated_chars_seen += 1U;
        keyboard_buffer_push(ascii);
        report_keyboard_input(scancode, ascii, from_irq);
    }

    return 1U;
}

static u32 keyboard_handle_irq(u64 vector)
{
    if (vector != X86_64_IRQ_KEYBOARD_VECTOR) return 0U;
    keyboard_irq_deliveries += 1U;
    u8 scancode;
    /* A pending IRQ can be stale after a polling read; AUX bytes belong to
     * the mouse handler and must never enter the keyboard decoder. */
    if (keyboard_controller_ready &&
        x86_64_ps2_keyboard_read_scancode(&keyboard_io, &scancode)) {
        keyboard_accept_scancode(scancode, 1U);
    }
    return 1U;
}

static s32 mouse_sign_extend_delta(u8 value, u32 negative)
{
    if (negative != 0U) {
        return (s32)value - 256;
    }

    return (s32)value;
}

static u32 mouse_poll_output(void)
{
    u8 status = inb(X86_64_KEYBOARD_STATUS_PORT);
    const u8 aux_output = X86_64_PS2_STATUS_OUTPUT_FULL | X86_64_PS2_STATUS_AUX;
    if (status == 0xFFU || (status & aux_output) != aux_output) {
        return 0U;
    }

    u8 value = inb(X86_64_KEYBOARD_DATA_PORT);
    if ((status & X86_64_PS2_STATUS_ERROR) != 0U) {
        mouse_state.packet_index = 0U;
        return 1U;
    }
    mouse_state.bytes_seen += 1U;

    if (mouse_state.packet_index == 0U && (value & 0x08U) == 0U) {
        return 1U;
    }

    mouse_packet[mouse_state.packet_index++] = value;
    if (mouse_state.packet_index < X86_64_MOUSE_PACKET_SIZE) {
        return 1U;
    }

    u8 flags = mouse_packet[0];
    mouse_state.packet_index = 0U;
    mouse_state.packets_seen += 1U;
    mouse_state.buttons = (u32)(flags & 0x07U);
    mouse_state.last_flags = flags;
    mouse_state.last_delta_x = mouse_sign_extend_delta(mouse_packet[1], (flags & 0x10U) != 0U);
    mouse_state.last_delta_y = mouse_sign_extend_delta(mouse_packet[2], (flags & 0x20U) != 0U);
    x86_64_input_registry_note_mouse_packet(mouse_state.last_delta_x,
                                             mouse_state.last_delta_y,
                                             mouse_state.buttons,
                                             mouse_state.packets_seen);
    input_event_push(X86_64_INPUT_EVENT_TYPE_MOUSE,
                     mouse_state.buttons,
                     ((u32)mouse_packet[1] << 8U) | (u32)mouse_packet[2],
                     flags);

    return 1U;
}

static void run_irq_self_test(void)
{
    u32 before = irq_delivery_count;

    x86_64_serial_write_u32("IRQ self-test requested: ", 1U);
    x86_64_serial_write_u32("IRQ self-test vector: ", X86_64_IRQ_PIT_VECTOR);
    irq_self_test_active = 1U;
    __asm__ volatile ("int $32" ::: "memory");
    irq_self_test_active = 0U;
    x86_64_serial_write_u32("IRQ self-test delivered: ", irq_delivery_count - before);
    x86_64_serial_write_u32("IRQ self-test returned: ", 1U);
}

static void report_page_fault_error(u64 error_code)
{
    x86_64_serial_write_hex64("CR2 fault address: 0x", read_cr2());
    x86_64_serial_write_u32("PF present violation: ",
                            ((error_code & X86_64_PAGE_FAULT_PRESENT) != 0ULL) ? 1U : 0U);
    x86_64_serial_write_u32("PF write access: ",
                            ((error_code & X86_64_PAGE_FAULT_WRITE) != 0ULL) ? 1U : 0U);
    x86_64_serial_write_u32("PF user access: ",
                            ((error_code & X86_64_PAGE_FAULT_USER) != 0ULL) ? 1U : 0U);
    x86_64_serial_write_u32("PF reserved-bit violation: ",
                            ((error_code & X86_64_PAGE_FAULT_RESERVED) != 0ULL) ? 1U : 0U);
    x86_64_serial_write_u32("PF instruction fetch: ",
                            ((error_code & X86_64_PAGE_FAULT_INSTRUCTION) != 0ULL) ? 1U : 0U);
}

static void halt_after_exception(void)
{
    x86_64_serial_write_line("x86_64 panic halt");
    x86_64_serial_write_line("Panic halt mode: cli; hlt");

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

void x86_64_idt_init(void)
{
    zero_idt();

    for (u32 vector = 0; vector < X86_64_EXCEPTION_COUNT; ++vector) {
        set_idt_gate(vector, x86_64_isr_table[vector], exception_ist(vector));
    }

    for (u32 irq = 0; irq < X86_64_IRQ_VECTOR_COUNT; ++irq) {
        set_idt_gate(X86_64_IRQ_VECTOR_BASE + irq, x86_64_irq_table[irq], 0U);
    }

    idt_descriptor.limit = (u16)(sizeof(idt) - 1U);
    idt_descriptor.base = (u64)&idt[0];
    load_idt(&idt_descriptor);
    remap_and_mask_legacy_pic();

    if (x86_64_irq_self_test_requested != 0U) {
        run_irq_self_test();
    }

    if (x86_64_exception_self_test_requested != 0U) {
        x86_64_serial_write_u32("Exception self-test requested: ", 1U);
        x86_64_serial_write_line("x86_64 exception self-test: ud2");
        __asm__ volatile ("ud2");
    }

    x86_64_timer_initialize(X86_64_PIT_DEFAULT_FREQUENCY_HZ);
    x86_64_timer_wait_for_ticks(3U);
    x86_64_keyboard_initialize();
    x86_64_mouse_initialize();
}

void x86_64_idt_get_state(struct x86_64_idt_state *state)
{
    struct idt_descriptor idtr;
    u32 exception_gates = 0U;
    u32 irq_gates = count_irq_gates();
    u32 irq_gates_ok = (irq_gates == X86_64_IRQ_VECTOR_COUNT) ? 1U : 0U;
    u32 nmi_ist = gate_ist(X86_64_IDT_NMI_VECTOR);
    u32 double_fault_ist = gate_ist(X86_64_IDT_DOUBLE_FAULT_VECTOR);
    u32 page_fault_ist = gate_ist(X86_64_IDT_PAGE_FAULT_VECTOR);

    read_idtr(&idtr);

    for (u32 vector = 0; vector < X86_64_EXCEPTION_COUNT; ++vector) {
        exception_gates += gate_present(vector);
    }

    state->idtr_base = idtr.base;
    state->idtr_limit = idtr.limit;
    state->exception_gates = exception_gates;
    state->irq_gates = irq_gates;
    state->irq_vector_base = X86_64_IRQ_VECTOR_BASE;
    state->irq_vector_count = X86_64_IRQ_VECTOR_COUNT;
    state->irq_pit_vector = X86_64_IRQ_PIT_VECTOR;
    state->irq_keyboard_vector = X86_64_IRQ_KEYBOARD_VECTOR;
    state->irq_mouse_vector = X86_64_IRQ_MOUSE_VECTOR;
    state->irq_gates_ok = irq_gates_ok;
    state->legacy_pic_remapped = legacy_pic_remapped;
    state->legacy_pic_all_masked = legacy_pic_all_masked;
    state->legacy_pic_master_mask = legacy_pic_master_mask;
    state->legacy_pic_slave_mask = legacy_pic_slave_mask;
    state->irq_policy_ok = ((irq_gates_ok != 0U) &&
                            (legacy_pic_remapped != 0U) &&
                            (legacy_pic_all_masked != 0U)) ? 1U : 0U;

    state->nmi_vector = X86_64_IDT_NMI_VECTOR;
    state->nmi_ist = nmi_ist;
    state->nmi_present = gate_present(X86_64_IDT_NMI_VECTOR);
    state->nmi_ist_ok = (nmi_ist == X86_64_IDT_NMI_IST) ? 1U : 0U;

    state->double_fault_vector = X86_64_IDT_DOUBLE_FAULT_VECTOR;
    state->double_fault_ist = double_fault_ist;
    state->double_fault_present = gate_present(X86_64_IDT_DOUBLE_FAULT_VECTOR);
    state->double_fault_ist_ok = (double_fault_ist == X86_64_IDT_DOUBLE_FAULT_IST) ? 1U : 0U;

    state->page_fault_vector = X86_64_IDT_PAGE_FAULT_VECTOR;
    state->page_fault_ist = page_fault_ist;
    state->page_fault_present = gate_present(X86_64_IDT_PAGE_FAULT_VECTOR);
    state->page_fault_ist_ok = (page_fault_ist == X86_64_IDT_PAGE_FAULT_IST) ? 1U : 0U;
    state->page_fault_cr2_reporting = 1U;
    state->page_fault_error_decode = 1U;
    state->panic_halt_ready = 1U;
    state->panic_cli_before_hlt = 1U;
    state->diagnostics_ok = ((state->page_fault_cr2_reporting != 0U) &&
                             (state->page_fault_error_decode != 0U) &&
                             (state->panic_halt_ready != 0U) &&
                             (state->panic_cli_before_hlt != 0U)) ? 1U : 0U;

    state->ist_gates_ok = ((state->nmi_present != 0U) &&
                           (state->nmi_ist_ok != 0U) &&
                           (state->double_fault_present != 0U) &&
                           (state->double_fault_ist_ok != 0U) &&
                           (state->page_fault_present != 0U) &&
                           (state->page_fault_ist_ok != 0U)) ? 1U : 0U;
}

void x86_64_timer_initialize(u32 frequency_hz)
{
    if (frequency_hz == 0U) {
        frequency_hz = X86_64_PIT_DEFAULT_FREQUENCY_HZ;
    }

    u32 divisor = X86_64_PIT_BASE_FREQUENCY / frequency_hz;
    if (divisor == 0U) {
        divisor = 1U;
    }

    timer_ticks = 0U;
    timer_state.initialized = 1U;
    timer_state.frequency_hz = frequency_hz;
    timer_state.divisor = divisor;
    timer_state.ticks = 0U;
    timer_state.waited_ticks = 0U;
    timer_state.wait_ok = 0U;
    timer_state.timer_ok = 0U;
    timer_state.preempt_interrupts_seen = 0U;
    timer_state.preempt_user_frames_seen = 0U;
    timer_state.preempt_ring3_frame_ok = 0U;
    timer_state.preempt_kernel_stack_ready = 0U;
    timer_state.preempt_ok = 0U;
    timer_state.interrupts_enabled_before = ((read_rflags() & X86_64_RFLAGS_INTERRUPT_ENABLE) != 0ULL) ? 1U : 0U;

    outb(X86_64_PIT_COMMAND, X86_64_PIT_MODE_RATE_GENERATOR);
    outb(X86_64_PIT_CHANNEL_0, (u8)(divisor & 0xFFU));
    outb(X86_64_PIT_CHANNEL_0, (u8)((divisor >> 8U) & 0xFFU));

    unmask_irq0();
    enable_interrupts();

    timer_state.interrupts_enabled_after = ((read_rflags() & X86_64_RFLAGS_INTERRUPT_ENABLE) != 0ULL) ? 1U : 0U;
}

void x86_64_timer_wait_for_ticks(u32 ticks)
{
    u32 start = timer_ticks;
    u32 spin_budget = 200000000U;

    while ((u32)(timer_ticks - start) < ticks && spin_budget > 0U) {
        --spin_budget;
        __asm__ volatile ("pause" ::: "memory");
    }

    timer_state.ticks = timer_ticks;
    timer_state.waited_ticks = timer_ticks - start;
    timer_state.wait_ok = (timer_state.waited_ticks >= ticks) ? 1U : 0U;
    timer_state.timer_ok = ((timer_state.initialized != 0U) &&
                            (timer_state.irq0_unmasked != 0U) &&
                            (timer_state.interrupts_enabled_after != 0U) &&
                            (timer_state.wait_ok != 0U)) ? 1U : 0U;
}

void x86_64_timer_get_state(struct x86_64_timer_state *state)
{
    timer_state.ticks = timer_ticks;
    *state = timer_state;
}

void x86_64_keyboard_initialize(void)
{
    keyboard_state.initialized = 1U;
    keyboard_state.scancodes_seen = 0U;
    keyboard_state.make_codes_seen = 0U;
    keyboard_state.break_codes_seen = 0U;
    keyboard_state.translated_chars_seen = 0U;
    keyboard_state.shift_pressed = 0U;
    keyboard_state.last_scancode = 0U;
    keyboard_state.last_ascii = 0U;
    keyboard_state.keyboard_ok = 0U;
    keyboard_irq_deliveries = 0U;
    keyboard_poll_scancodes = 0U;
    keyboard_buffer_reset();

    /* IDT initialization starts with IRQ1/IRQ12 masked. Do not rely on
     * firmware having enabled the i8042 port or selected a scan code set. */
    keyboard_controller_ready = x86_64_ps2_keyboard_start(&keyboard_io, &keyboard_setup);
    keyboard_state.irq1_unmasked = 0U;
    if (keyboard_controller_ready) {
        unmask_irq1();
    }
    keyboard_state.keyboard_ok = ((keyboard_controller_ready != 0U) &&
                                  (keyboard_state.irq1_unmasked != 0U) &&
                                  (timer_state.interrupts_enabled_after != 0U)) ? 1U : 0U;
    x86_64_serial_write_u32("PS2 keyboard controller initialized: ", keyboard_controller_ready);
}

static void input_diag_hex(char *text, u32 digits, u32 value)
{
    static const char hex[] = "0123456789ABCDEF";
    for (u32 i = digits; i > 0U; --i) {
        text[i - 1U] = hex[value & 15U];
        value >>= 4U;
    }
}

static void input_diag_write(const char *text)
{
    u64 length = 0U;
    while (text[length] != '\0') ++length;
    x86_64_fb_terminal_write(text, length);
    x86_64_serial_write(text);
}

void x86_64_input_diagnostics_start(u64 apic_base)
{
    char setup[] = " CCB=00 reply=00\n";
    input_diag_hex(setup + 5, 2U, keyboard_setup.config);
    input_diag_hex(setup + 14, 2U, keyboard_setup.reply);
    input_diag_write("PS/2 setup: ");
    input_diag_write(keyboard_setup.stage);
    input_diag_write(setup);

    char masks[] = "PIC masks=00/00, APIC mode=";
    input_diag_hex(masks + 10, 2U, inb(X86_64_PIC1_DATA));
    input_diag_hex(masks + 13, 2U, inb(X86_64_PIC2_DATA));
    input_diag_write(masks);
    if ((apic_base & X86_64_APIC_GLOBAL_ENABLE) == 0U) {
        input_diag_write("off\n");
    } else if ((apic_base & X86_64_APIC_X2APIC_ENABLE) != 0U) {
        input_diag_write("x2APIC\n");
    } else {
        input_diag_write("xAPIC\n");
    }
    input_diag_write("Stdin polling active without IRQ wakeups\n");

    input_diagnostics_enabled = 1U;
    x86_64_input_diagnostics_refresh();
}

void x86_64_input_diagnostics_refresh(void)
{
    if (!input_diagnostics_enabled) return;
    char status[] = "PIT:000000 IRQ1:0000 SCAN:0000 POLL:0000 CHAR:0000 READ:0000 ST:00";
    input_diag_hex(status + 4, 6U, timer_ticks);
    input_diag_hex(status + 16, 4U, keyboard_irq_deliveries);
    input_diag_hex(status + 26, 4U, keyboard_state.scancodes_seen);
    input_diag_hex(status + 36, 4U, keyboard_poll_scancodes);
    input_diag_hex(status + 46, 4U, keyboard_state.translated_chars_seen);
    input_diag_hex(status + 56, 4U, keyboard_state.read_calls);
    input_diag_hex(status + 64, 2U, inb(X86_64_KEYBOARD_STATUS_PORT));
    x86_64_fb_terminal_status(status, sizeof(status) - 1U);
}

void x86_64_keyboard_get_state(struct x86_64_keyboard_state *state)
{
    keyboard_state.buffered_chars = keyboard_buffer_count;
    keyboard_state.buffer_capacity = X86_64_KEYBOARD_BUFFER_CAPACITY;
    keyboard_state.event_queue_capacity = X86_64_INPUT_EVENT_QUEUE_CAPACITY;
    keyboard_state.event_queued = input_event_count;
    keyboard_state.event_oldest_sequence =
        (input_event_count == 0U) ? 0U : input_event_queue[input_event_head].sequence;
    keyboard_state.event_latest_sequence = input_event_latest_sequence();
    *state = keyboard_state;
}

void x86_64_mouse_initialize(void)
{
    mouse_state.initialized = 1U;
    mouse_state.controller_ready = 0U;
    mouse_state.device_detected = 0U;
    mouse_state.irq12_unmasked = 0U;
    mouse_state.packet_size = X86_64_MOUSE_PACKET_SIZE;
    mouse_state.packet_index = 0U;
    mouse_state.bytes_seen = 0U;
    mouse_state.packets_seen = 0U;
    mouse_state.command_attempts = 0U;
    mouse_state.command_acks = 0U;
    mouse_state.command_failures = 0U;
    mouse_state.buttons = 0U;
    mouse_state.last_delta_x = 0;
    mouse_state.last_delta_y = 0;
    mouse_state.last_flags = 0U;
    mouse_state.mouse_ok = 0U;
    for (u32 i = 0U; i < X86_64_MOUSE_PACKET_SIZE; ++i) {
        mouse_packet[i] = 0U;
    }

    mouse_state.controller_ready = ps2_write_command(X86_64_PS2_COMMAND_ENABLE_AUX);
    if (mouse_state.controller_ready != 0U) {
        if (ps2_write_mouse(X86_64_PS2_MOUSE_SET_DEFAULTS) != 0U && ps2_mouse_expect_ack() != 0U) {
            mouse_state.device_detected = 1U;
        }
        if (ps2_write_mouse(X86_64_PS2_MOUSE_ENABLE_DATA) != 0U && ps2_mouse_expect_ack() != 0U) {
            mouse_state.device_detected = 1U;
        }
    }

    unmask_irq12();
    mouse_state.mouse_ok = ((mouse_state.initialized != 0U) &&
                            (mouse_state.controller_ready != 0U) &&
                            (mouse_state.irq12_unmasked != 0U) &&
                            (mouse_state.packet_size == X86_64_MOUSE_PACKET_SIZE)) ? 1U : 0U;

    x86_64_serial_write_line("x86_64 PS/2 mouse service");
    x86_64_serial_write_u32("PS2 mouse initialized: ", mouse_state.initialized);
    x86_64_serial_write_u32("PS2 mouse controller ready: ", mouse_state.controller_ready);
    x86_64_serial_write_u32("PS2 mouse device detected: ", mouse_state.device_detected);
    x86_64_serial_write_u32("PS2 mouse IRQ12 unmasked: ", mouse_state.irq12_unmasked);
    x86_64_serial_write_u32("PS2 mouse packet size: ", mouse_state.packet_size);
    x86_64_serial_write_u32("PS2 mouse command attempts: ", mouse_state.command_attempts);
    x86_64_serial_write_u32("PS2 mouse command acks: ", mouse_state.command_acks);
    x86_64_serial_write_u32("PS2 mouse command failures: ", mouse_state.command_failures);
    x86_64_serial_write_u32("PS2 mouse driver ready: ", mouse_state.mouse_ok);
}

void x86_64_mouse_get_state(struct x86_64_mouse_state *state)
{
    if (state == (struct x86_64_mouse_state *)0) {
        return;
    }

    *state = mouse_state;
}

void x86_64_input_registry_initialize(u32 usb_controller_count,
                                      u32 xhci_controller_count,
                                      u32 usb_hid_foundation_ready)
{
    u32 index = 0U;

    input_registry_state.initialized = 0U;
    input_registry_state.registry_ready = 0U;
    input_registry_state.device_count = 0U;
    input_registry_state.keyboard_registered = 0U;
    input_registry_state.mouse_registered = 0U;
    input_registry_state.usb_hid_registered = 0U;
    input_registry_state.cursor_initialized = 0U;
    input_registry_state.cursor_bounds_set = 0U;
    input_registry_state.mouse_packet_decoder_ready = 0U;
    input_registry_state.desktop_input_stack_ready = 0U;
    input_registry_state.cursor.initialized = 1U;
    input_registry_state.cursor.bounds_set = 0U;
    input_registry_state.cursor.x = 0U;
    input_registry_state.cursor.y = 0U;
    input_registry_state.cursor.width = 1024U;
    input_registry_state.cursor.height = 768U;
    input_registry_state.cursor.buttons = 0U;
    input_registry_state.cursor.last_delta_x = 0;
    input_registry_state.cursor.last_delta_y = 0;
    input_registry_state.cursor.packet_count = 0U;
    input_registry_state.cursor.last_packet_count = 0U;
    input_registry_state.cursor.packet_decoder_ready = (mouse_state.packet_size == X86_64_MOUSE_PACKET_SIZE) ? 1U : 0U;
    input_registry_state.cursor.desktop_input_stack_ready = 0U;

    for (u32 i = 0U; i < X86_64_INPUT_DEVICE_MAX; ++i) {
        input_registry_state.devices[i].type = 0U;
        input_registry_state.devices[i].backend = 0U;
        input_registry_state.devices[i].present = 0U;
        input_registry_state.devices[i].ready = 0U;
        input_registry_state.devices[i].enumerated_only = 0U;
        input_registry_state.devices[i].instance_id = 0U;
        input_registry_state.devices[i].event_count = 0U;
        input_registry_state.devices[i].last_sequence = 0U;
        input_registry_state.devices[i].flags = 0U;
    }

    if (keyboard_state.initialized != 0U) {
        input_registry_state.devices[index].type = X86_64_INPUT_DEVICE_TYPE_KEYBOARD;
        input_registry_state.devices[index].backend = X86_64_INPUT_DEVICE_BACKEND_PS2;
        input_registry_state.devices[index].present = 1U;
        input_registry_state.devices[index].ready = keyboard_state.keyboard_ok;
        input_registry_state.devices[index].enumerated_only = 0U;
        input_registry_state.devices[index].instance_id = 1U;
        input_registry_state.devices[index].flags = X86_64_INPUT_DEVICE_FLAG_PRESENT |
                                                     X86_64_INPUT_DEVICE_FLAG_READY;
        input_registry_state.device_count += 1U;
        index += 1U;
    }

    if (mouse_state.initialized != 0U) {
        input_registry_state.devices[index].type = X86_64_INPUT_DEVICE_TYPE_MOUSE;
        input_registry_state.devices[index].backend = X86_64_INPUT_DEVICE_BACKEND_PS2;
        input_registry_state.devices[index].present = 1U;
        input_registry_state.devices[index].ready = mouse_state.mouse_ok;
        input_registry_state.devices[index].enumerated_only = 0U;
        input_registry_state.devices[index].instance_id = 2U;
        input_registry_state.devices[index].flags = X86_64_INPUT_DEVICE_FLAG_PRESENT |
                                                     X86_64_INPUT_DEVICE_FLAG_READY;
        input_registry_state.device_count += 1U;
        index += 1U;
    }

    if ((usb_hid_foundation_ready != 0U) &&
        (usb_controller_count != 0U) &&
        (xhci_controller_count != 0U)) {
        input_registry_state.devices[index].type = X86_64_INPUT_DEVICE_TYPE_USB_HID_KEYBOARD;
        input_registry_state.devices[index].backend = X86_64_INPUT_DEVICE_BACKEND_USB_HID;
        input_registry_state.devices[index].present = 1U;
        input_registry_state.devices[index].ready = usb_hid_foundation_ready;
        input_registry_state.devices[index].enumerated_only = 1U;
        input_registry_state.devices[index].instance_id = 3U;
        input_registry_state.devices[index].flags = X86_64_INPUT_DEVICE_FLAG_PRESENT |
                                                     X86_64_INPUT_DEVICE_FLAG_READY |
                                                     X86_64_INPUT_DEVICE_FLAG_ENUMERATED_ONLY;
        input_registry_state.device_count += 1U;
        index += 1U;

        input_registry_state.devices[index].type = X86_64_INPUT_DEVICE_TYPE_USB_HID_MOUSE;
        input_registry_state.devices[index].backend = X86_64_INPUT_DEVICE_BACKEND_USB_HID;
        input_registry_state.devices[index].present = 1U;
        input_registry_state.devices[index].ready = usb_hid_foundation_ready;
        input_registry_state.devices[index].enumerated_only = 1U;
        input_registry_state.devices[index].instance_id = 4U;
        input_registry_state.devices[index].flags = X86_64_INPUT_DEVICE_FLAG_PRESENT |
                                                     X86_64_INPUT_DEVICE_FLAG_READY |
                                                     X86_64_INPUT_DEVICE_FLAG_ENUMERATED_ONLY;
        input_registry_state.device_count += 1U;
        input_registry_state.usb_hid_registered = 1U;
    }

    input_registry_state.keyboard_registered = (keyboard_state.keyboard_ok != 0U) ? 1U : 0U;
    input_registry_state.mouse_registered = (mouse_state.mouse_ok != 0U) ? 1U : 0U;
    input_registry_state.initialized = 1U;
    input_registry_state.cursor_initialized = input_registry_state.cursor.initialized;
    input_registry_state.cursor_bounds_set = input_registry_state.cursor.bounds_set;
    input_registry_state.mouse_packet_decoder_ready = input_registry_state.cursor.packet_decoder_ready;
    input_registry_state.desktop_input_stack_ready =
        ((input_registry_state.keyboard_registered != 0U) &&
         (input_registry_state.mouse_registered != 0U) &&
         (input_registry_state.cursor_initialized != 0U) &&
         (input_registry_state.cursor_bounds_set != 0U) &&
         (input_registry_state.mouse_packet_decoder_ready != 0U)) ? 1U : 0U;
    input_registry_state.registry_ready =
        ((input_registry_state.initialized != 0U) &&
         (input_registry_state.desktop_input_stack_ready != 0U)) ? 1U : 0U;
}

void x86_64_input_registry_get_state(struct x86_64_input_registry_state *state)
{
    if (state == (struct x86_64_input_registry_state *)0) {
        return;
    }

    input_registry_state.initialized = 1U;
    input_registry_state.keyboard_registered = (keyboard_state.keyboard_ok != 0U) ? 1U : 0U;
    input_registry_state.mouse_registered = (mouse_state.mouse_ok != 0U) ? 1U : 0U;
    input_registry_state.cursor_initialized = input_registry_state.cursor.initialized;
    input_registry_state.cursor_bounds_set = input_registry_state.cursor.bounds_set;
    input_registry_state.mouse_packet_decoder_ready = input_registry_state.cursor.packet_decoder_ready;
    input_registry_state.desktop_input_stack_ready =
        ((input_registry_state.keyboard_registered != 0U) &&
         (input_registry_state.mouse_registered != 0U) &&
         (input_registry_state.cursor_initialized != 0U) &&
         (input_registry_state.cursor_bounds_set != 0U) &&
         (input_registry_state.mouse_packet_decoder_ready != 0U)) ? 1U : 0U;
    input_registry_state.registry_ready =
        ((input_registry_state.initialized != 0U) &&
         (input_registry_state.desktop_input_stack_ready != 0U)) ? 1U : 0U;
    *state = input_registry_state;
}

void x86_64_input_registry_update_cursor_bounds(u32 width, u32 height)
{
    input_registry_state.cursor.initialized = 1U;
    input_registry_state.cursor.width = (width == 0U) ? 1024U : width;
    input_registry_state.cursor.height = (height == 0U) ? 768U : height;
    input_registry_state.cursor.bounds_set =
        ((input_registry_state.cursor.width != 0U) &&
         (input_registry_state.cursor.height != 0U)) ? 1U : 0U;
    input_registry_state.cursor_initialized = input_registry_state.cursor.initialized;
    input_registry_state.cursor_bounds_set = input_registry_state.cursor.bounds_set;
    input_registry_state.desktop_input_stack_ready =
        ((input_registry_state.keyboard_registered != 0U) &&
         (input_registry_state.mouse_registered != 0U) &&
         (input_registry_state.cursor_initialized != 0U) &&
         (input_registry_state.cursor_bounds_set != 0U) &&
         (input_registry_state.mouse_packet_decoder_ready != 0U)) ? 1U : 0U;
    input_registry_state.registry_ready =
        ((input_registry_state.initialized != 0U) &&
         (input_registry_state.desktop_input_stack_ready != 0U)) ? 1U : 0U;
}

void x86_64_input_registry_note_mouse_packet(s32 delta_x,
                                              s32 delta_y,
                                              u32 buttons,
                                              u32 packet_count)
{
    input_registry_state.cursor.initialized = 1U;
    input_registry_state.cursor.last_delta_x = delta_x;
    input_registry_state.cursor.last_delta_y = delta_y;
    input_registry_state.cursor.buttons = buttons;
    input_registry_state.cursor.last_packet_count = packet_count;
    input_registry_state.cursor.packet_count = packet_count;
    input_registry_state.cursor.packet_decoder_ready = 1U;
    if (input_registry_state.cursor.bounds_set != 0U) {
        s32 next_x = (s32)input_registry_state.cursor.x + delta_x;
        s32 next_y = (s32)input_registry_state.cursor.y + delta_y;

        if (next_x < 0) {
            next_x = 0;
        } else if (next_x > (s32)input_registry_state.cursor.width) {
            next_x = (s32)input_registry_state.cursor.width;
        }

        if (next_y < 0) {
            next_y = 0;
        } else if (next_y > (s32)input_registry_state.cursor.height) {
            next_y = (s32)input_registry_state.cursor.height;
        }

        input_registry_state.cursor.x = (u32)next_x;
        input_registry_state.cursor.y = (u32)next_y;
    }
    input_registry_state.cursor_initialized = input_registry_state.cursor.initialized;
    input_registry_state.cursor_bounds_set = input_registry_state.cursor.bounds_set;
    input_registry_state.mouse_packet_decoder_ready = input_registry_state.cursor.packet_decoder_ready;
    input_registry_state.desktop_input_stack_ready =
        ((input_registry_state.keyboard_registered != 0U) &&
         (input_registry_state.mouse_registered != 0U) &&
         (input_registry_state.cursor_initialized != 0U) &&
         (input_registry_state.cursor_bounds_set != 0U) &&
         (input_registry_state.mouse_packet_decoder_ready != 0U)) ? 1U : 0U;
    input_registry_state.registry_ready =
        ((input_registry_state.initialized != 0U) &&
         (input_registry_state.desktop_input_stack_ready != 0U)) ? 1U : 0U;
}

u64 x86_64_keyboard_read(char *buffer, u64 size)
{
    if (buffer == (char *)0 || size == 0ULL || keyboard_state.initialized == 0U) {
        return 0ULL;
    }

    /* Drain the shared controller output with IRQ handlers excluded. A
     * pending AUX byte can otherwise block keyboard input when IRQ12 is
     * unavailable. Route AUX bytes to the mouse decoder. */
    u64 flags = read_rflags();
    __asm__ volatile ("cli" ::: "memory");
    if (keyboard_controller_ready) {
        for (u32 i = 0U; i < 16U; ++i) {
            u8 scancode;
            if (x86_64_ps2_keyboard_read_scancode(&keyboard_io, &scancode)) {
                keyboard_accept_scancode(scancode, 0U);
            } else if (!mouse_poll_output()) {
                break;
            }
        }
    }
    keyboard_state.read_calls += 1U;

    u64 bytes = 0ULL;
    while (bytes < size && keyboard_buffer_count > 0U) {
        buffer[bytes] = keyboard_buffer[keyboard_buffer_head];
        keyboard_buffer_head = (keyboard_buffer_head + 1U) % X86_64_KEYBOARD_BUFFER_CAPACITY;
        keyboard_buffer_count -= 1U;
        bytes += 1ULL;
    }

    keyboard_state.buffered_chars = keyboard_buffer_count;
    keyboard_state.bytes_read += (u32)bytes;
    if ((flags & X86_64_RFLAGS_INTERRUPT_ENABLE) != 0ULL) enable_interrupts();
    return bytes;
}

u64 x86_64_input_events_read(struct x86_64_input_event *events, u64 max_events)
{
    static u32 legacy_cursor;
    return x86_64_input_events_read_from(&legacy_cursor, events, max_events);
}

u64 x86_64_input_events_read_from(u32 *cursor, struct x86_64_input_event *events, u64 max_events)
{
    if (events == (struct x86_64_input_event *)0 ||
        cursor == (u32 *)0 ||
        max_events == 0ULL ||
        keyboard_state.initialized == 0U) {
        return 0ULL;
    }

    keyboard_state.event_read_calls += 1U;

    u32 current_cursor = *cursor;
    if (input_event_count == 0U) {
        *cursor = input_event_latest_sequence();
        keyboard_state.event_queued = 0U;
        return 0ULL;
    }

    u32 oldest_sequence = input_event_queue[input_event_head].sequence;
    if (current_cursor < oldest_sequence - 1U) {
        current_cursor = oldest_sequence - 1U;
    }

    u64 count = 0ULL;
    for (u32 i = 0U; i < input_event_count && count < max_events; ++i) {
        u32 index = (input_event_head + i) % X86_64_INPUT_EVENT_QUEUE_CAPACITY;
        if (input_event_queue[index].sequence > current_cursor) {
            events[count] = input_event_queue[index];
            *cursor = input_event_queue[index].sequence;
            count += 1ULL;
        }
    }

    keyboard_state.event_queued = input_event_count;
    keyboard_state.event_oldest_sequence = oldest_sequence;
    keyboard_state.event_latest_sequence = input_event_latest_sequence();
    keyboard_state.events_read += (u32)count;
    return count;
}

u32 x86_64_input_events_latest_sequence(void)
{
    return input_event_latest_sequence();
}

void x86_64_exception_handler(u64 vector, u64 error_code)
{
    const char *name = exception_name(vector);

    x86_64_console_write_at("x86_64 exception", 23, 0);
    x86_64_console_write_at(name, 24, 0);

    x86_64_serial_write_line("x86_64 exception");
    x86_64_serial_write("Name: ");
    x86_64_serial_write_line(name);
    x86_64_serial_write_hex64("Vector: 0x", vector);
    x86_64_serial_write_hex64("Error code: 0x", error_code);

    if (vector == X86_64_IDT_PAGE_FAULT_VECTOR) {
        report_page_fault_error(error_code);
    }

    halt_after_exception();
}

void x86_64_irq_handler(u64 vector)
{
    if (irq_self_test_active == 0U && timer_handle_irq(vector) != 0U) {
        send_pic_eoi(vector);
        return;
    }

    if (irq_self_test_active == 0U && keyboard_handle_irq(vector) != 0U) {
        send_pic_eoi(vector);
        return;
    }

    if (irq_self_test_active == 0U && vector == X86_64_IRQ_MOUSE_VECTOR) {
        mouse_poll_output();
        send_pic_eoi(vector);
        return;
    }

    irq_delivery_count += 1U;
    last_irq_vector = vector;

    x86_64_serial_write_line("x86_64 IRQ received");
    x86_64_serial_write_hex64("IRQ vector: 0x", vector);
    x86_64_serial_write_u32("IRQ delivery count: ", irq_delivery_count);
    x86_64_serial_write_hex64("IRQ last vector: 0x", last_irq_vector);

    if (irq_self_test_active == 0U) {
        send_pic_eoi(vector);
    }
}
