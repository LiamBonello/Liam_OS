bits 64

%define LIAM_SYSCALL_EXIT 1
%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_PS 11
%define LIAM_SYSCALL_TICKS 15
%define LIAM_SYSCALL_AUDIO_STATUS 22
%define LIAM_SYSCALL_DEVICE_STATUS 23
%define LIAM_STDOUT 1
%define LIAM_PS_BUFFER_LEN 2048
%define LIAM_DEC_BUFFER_LEN 24

section .text
global _start

_start:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel title_text]
    mov edx, title_text_len
    syscall

    mov eax, LIAM_SYSCALL_TICKS
    syscall
    mov r12, rax

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ticks_text]
    mov edx, ticks_text_len
    syscall

    mov rax, r12
    call write_rax_decimal_newline

    mov eax, LIAM_SYSCALL_PS
    lea rdi, [rel ps_buffer]
    mov esi, LIAM_PS_BUFFER_LEN
    syscall
    test rax, rax
    jle .audio

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps_buffer]
    syscall

.audio:
    mov eax, LIAM_SYSCALL_AUDIO_STATUS
    lea rdi, [rel ps_buffer]
    mov esi, LIAM_PS_BUFFER_LEN
    syscall
    test rax, rax
    jle .devices

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps_buffer]
    syscall

.devices:
    mov eax, LIAM_SYSCALL_DEVICE_STATUS
    lea rdi, [rel ps_buffer]
    mov esi, LIAM_PS_BUFFER_LEN
    syscall
    test rax, rax
    jle .ready

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ps_buffer]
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

write_rax_decimal_newline:
    lea rdi, [rel dec_buffer + LIAM_DEC_BUFFER_LEN]
    xor ecx, ecx
    cmp rax, 0
    jne .decimal_convert_loop
    dec rdi
    mov byte [rdi], '0'
    mov ecx, 1
    jmp .decimal_write_number

.decimal_convert_loop:
    xor edx, edx
    mov r8, 10
    div r8
    add dl, '0'
    dec rdi
    mov [rdi], dl
    inc ecx
    test rax, rax
    jne .decimal_convert_loop

.decimal_write_number:
    mov eax, LIAM_SYSCALL_WRITE
    mov rsi, rdi
    mov edi, LIAM_STDOUT
    mov edx, ecx
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel newline_text]
    mov edx, newline_text_len
    syscall
    ret

section .rodata
title_text:
    db "Liam_OS System Monitor", 10
title_text_len equ $ - title_text
ticks_text:
    db "monitor: ticks "
ticks_text_len equ $ - ticks_text
ready_text:
    db "system-monitor: ready", 10
ready_text_len equ $ - ready_text
newline_text:
    db 10
newline_text_len equ $ - newline_text

section .bss
align 16
ps_buffer:
    resb LIAM_PS_BUFFER_LEN
dec_buffer:
    resb LIAM_DEC_BUFFER_LEN
