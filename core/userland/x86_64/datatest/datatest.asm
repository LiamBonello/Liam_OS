bits 64

%define LIAM_SYSCALL_EXIT 1
%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_TICKS 15
%define LIAM_STDOUT 1

section .text
global _start

_start:
    mov eax, [rel data_counter]
    cmp eax, 41
    jne .failed

    inc dword [rel data_counter]

    mov eax, [rel data_counter]
    cmp eax, 42
    jne .failed

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ok_text]
    mov edx, ok_text_len
    syscall

    ; Exercise a real ring-3 timer interrupt. The normal shell now sleeps
    ; in the kernel while idle, so incidental interrupts in user mode are
    ; not a reliable test. Keep the CPU in user mode between short polls
    ; for ten PIT ticks, with a finite iteration budget if ticks stall.
    mov eax, LIAM_SYSCALL_TICKS
    syscall
    mov r12d, eax
    mov r13d, 2048
.timer_window:
    mov ecx, 1000000
.user_work:
    dec ecx
    jnz .user_work
    mov eax, LIAM_SYSCALL_TICKS
    syscall
    sub eax, r12d
    cmp eax, 10
    jae .timer_ok
    dec r13d
    jnz .timer_window
    jmp .timer_failed
.timer_ok:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel timer_ok_text]
    mov edx, timer_ok_text_len
    syscall

    mov eax, LIAM_SYSCALL_EXIT
    xor edi, edi
    syscall

.timer_failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel timer_failed_text]
    mov edx, timer_failed_text_len
    syscall
    mov eax, LIAM_SYSCALL_EXIT
    mov edi, 1
    syscall

.failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel failed_text]
    mov edx, failed_text_len
    syscall

    mov eax, LIAM_SYSCALL_EXIT
    mov edi, 1
    syscall

.halt:
    hlt
    jmp .halt

section .rodata
ok_text:
    db "selfcheck: writable data segment ok", 10
ok_text_len equ $ - ok_text
failed_text:
    db "selfcheck: writable data segment failed", 10
failed_text_len equ $ - failed_text

timer_ok_text:
    db "selfcheck: user timer window ok", 10
timer_ok_text_len equ $ - timer_ok_text
timer_failed_text:
    db "selfcheck: user timer window failed", 10
timer_failed_text_len equ $ - timer_failed_text

section .data
data_counter:
    dd 41
