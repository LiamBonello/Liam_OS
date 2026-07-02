bits 64

%define LIAM_SYSCALL_EXIT 1
%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_INPUT_STATUS 17
%define LIAM_STDOUT 1
%define LIAM_INPUT_BUFFER_LEN 512

section .text
global _start

_start:
    sub rsp, LIAM_INPUT_BUFFER_LEN

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel title_text]
    mov edx, title_text_len
    syscall

    mov eax, LIAM_SYSCALL_INPUT_STATUS
    mov rdi, rsp
    mov esi, LIAM_INPUT_BUFFER_LEN
    syscall
    test rax, rax
    jle .failed

    mov r12, rax
    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    mov rsi, rsp
    syscall

    mov rdi, rsp
    mov rsi, r12
    lea rdx, [rel keyboard_ready_text]
    mov ecx, keyboard_ready_text_len
    call contains_text
    test eax, eax
    jz .diagnostics_failed

    mov rdi, rsp
    mov rsi, r12
    lea rdx, [rel buffer_capacity_text]
    mov ecx, buffer_capacity_text_len
    call contains_text
    test eax, eax
    jz .diagnostics_failed

    mov rdi, rsp
    mov rsi, r12
    lea rdx, [rel event_capacity_text]
    mov ecx, event_capacity_text_len
    call contains_text
    test eax, eax
    jz .diagnostics_failed

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps2_driver_ready_text]
    mov edx, ps2_driver_ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps2_buffer_ready_text]
    mov edx, ps2_buffer_ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps2_event_ready_text]
    mov edx, ps2_event_ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps2_smoke_ready_text]
    mov edx, ps2_smoke_ready_text_len
    syscall
    jmp .exit_success

.diagnostics_failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps2_failed_text]
    mov edx, ps2_failed_text_len
    syscall
    jmp .exit_failure

.failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel failed_text]
    mov edx, failed_text_len
    syscall

.exit_failure:
    mov eax, LIAM_SYSCALL_EXIT
    mov edi, 1
    syscall

.exit_success:
    mov eax, LIAM_SYSCALL_EXIT
    xor edi, edi
    syscall

.halt:
    hlt
    jmp .halt

contains_text:
    test rcx, rcx
    jnz .contains_nonempty
    mov eax, 1
    ret

.contains_nonempty:
    cmp rsi, rcx
    jae .contains_search
    xor eax, eax
    ret

.contains_search:
    xor r8, r8

.contains_next_start:
    mov r9, rsi
    sub r9, rcx
    cmp r8, r9
    ja .contains_not_found

    lea r11, [rdi + r8]
    xor r10, r10

.contains_compare:
    cmp r10, rcx
    je .contains_found

    mov al, [r11 + r10]
    cmp al, [rdx + r10]
    jne .contains_advance

    inc r10
    jmp .contains_compare

.contains_advance:
    inc r8
    jmp .contains_next_start

.contains_found:
    mov eax, 1
    ret

.contains_not_found:
    xor eax, eax
    ret

section .rodata
title_text:
    db "Liam_OS input service", 10
title_text_len equ $ - title_text
failed_text:
    db "input-status failed", 10
failed_text_len equ $ - failed_text
keyboard_ready_text:
    db "keyboard-ready 1"
keyboard_ready_text_len equ $ - keyboard_ready_text
buffer_capacity_text:
    db "capacity 128"
buffer_capacity_text_len equ $ - buffer_capacity_text
event_capacity_text:
    db "event-capacity 64"
event_capacity_text_len equ $ - event_capacity_text
ps2_driver_ready_text:
    db "ps2-keyboard-driver-ready ok", 10
ps2_driver_ready_text_len equ $ - ps2_driver_ready_text
ps2_buffer_ready_text:
    db "ps2-keyboard-buffer-capacity ok", 10
ps2_buffer_ready_text_len equ $ - ps2_buffer_ready_text
ps2_event_ready_text:
    db "ps2-keyboard-event-queue ok", 10
ps2_event_ready_text_len equ $ - ps2_event_ready_text
ps2_smoke_ready_text:
    db "ps2-keyboard-userland-smoke ok", 10
ps2_smoke_ready_text_len equ $ - ps2_smoke_ready_text
ps2_failed_text:
    db "ps2-keyboard-diagnostics failed", 10
ps2_failed_text_len equ $ - ps2_failed_text
