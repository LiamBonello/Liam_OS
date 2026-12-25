bits 64

%define LIAM_SYSCALL_EXIT 1
%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_DESKTOP_STATUS 13
%define LIAM_SYSCALL_INPUT_STATUS 17
%define LIAM_SYSCALL_AUDIO_STATUS 22
%define LIAM_SYSCALL_DEVICE_STATUS 23
%define LIAM_STDOUT 1
%define LIAM_BUFFER_LEN 2048

section .text
global _start

_start:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel title_text]
    mov edx, title_text_len
    syscall

    mov eax, LIAM_SYSCALL_DESKTOP_STATUS
    lea rdi, [rel status_buffer]
    mov esi, LIAM_BUFFER_LEN
    syscall
    test rax, rax
    jle .input

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel status_buffer]
    syscall

.input:
    mov eax, LIAM_SYSCALL_INPUT_STATUS
    lea rdi, [rel status_buffer]
    mov esi, LIAM_BUFFER_LEN
    syscall
    test rax, rax
    jle .audio

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel status_buffer]
    syscall

.audio:
    mov eax, LIAM_SYSCALL_AUDIO_STATUS
    lea rdi, [rel status_buffer]
    mov esi, LIAM_BUFFER_LEN
    syscall
    test rax, rax
    jle .devices

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel status_buffer]
    syscall

.devices:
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
    lea rsi, [rel update_text]
    mov edx, update_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ready_text]
    mov edx, ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_EXIT
    xor edi, edi
    syscall

section .rodata
title_text:
    db "Liam_OS Settings", 10
title_text_len equ $ - title_text
update_text:
    db "System updates: unavailable (experimental boot)", 10
update_text_len equ $ - update_text
ready_text:
    db "settings: ready", 10
ready_text_len equ $ - ready_text

section .bss
align 16
status_buffer:
    resb LIAM_BUFFER_LEN
