bits 64

%define LIAM_SYSCALL_EXIT 1
%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_DEVICE_STATUS 23
%define LIAM_STDOUT 1
%define LIAM_BUFFER_LEN 2048

section .text
global _start

_start:
    mov eax, LIAM_SYSCALL_DEVICE_STATUS
    lea rdi, [rel status_buffer]
    mov esi, LIAM_BUFFER_LEN
    syscall
    test rax, rax
    jle .ready

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel status_buffer]
    syscall

.ready:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ready_text]
    mov edx, ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_EXIT
    xor edi, edi
    syscall

section .rodata
ready_text:
    db "device-manager: ready", 10
ready_text_len equ $ - ready_text

section .bss
align 16
status_buffer:
    resb LIAM_BUFFER_LEN
