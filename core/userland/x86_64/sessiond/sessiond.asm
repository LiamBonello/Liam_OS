bits 64

%define LIAM_SYSCALL_WRITE 2
%define LIAM_SYSCALL_YIELD 10
%define LIAM_SYSCALL_DESKTOP_STATUS 13
%define LIAM_SYSCALL_WINDOW_PRESENT 14
%define LIAM_SYSCALL_TICKS 15
%define LIAM_SYSCALL_SLEEP_TICKS 16
%define LIAM_SYSCALL_INPUT_STATUS 17
%define LIAM_SYSCALL_INPUT_EVENTS 18
%define LIAM_SYSCALL_SPAWN 19
%define LIAM_STDOUT 1
%define LIAM_STATUS_BUFFER_LEN 1024
%define LIAM_EVENT_BUFFER_LEN 48
%define LIAM_STACK_BYTES (LIAM_STATUS_BUFFER_LEN + LIAM_EVENT_BUFFER_LEN)
%define LIAM_EVENT_BUFFER_OFFSET 0
%define LIAM_STATUS_BUFFER_OFFSET LIAM_EVENT_BUFFER_LEN
%define LIAM_SESSION_FRAME_TICKS 2

section .text
global _start

_start:
    sub rsp, LIAM_STACK_BYTES

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel title_text]
    mov edx, title_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel session_reached_text]
    mov edx, session_reached_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel window_service_start_text]
    mov edx, window_service_start_text_len
    syscall

    mov eax, LIAM_SYSCALL_SPAWN
    lea rdi, [rel window_service_path]
    syscall
    test rax, rax
    jle .window_service_failed

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel window_service_started_text]
    mov edx, window_service_started_text_len
    syscall
    jmp .desktop_status

.window_service_failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel window_service_failed_text]
    mov edx, window_service_failed_text_len
    syscall

.desktop_status:
    mov eax, LIAM_SYSCALL_DESKTOP_STATUS
    lea rdi, [rsp + LIAM_STATUS_BUFFER_OFFSET]
    mov esi, LIAM_STATUS_BUFFER_LEN
    syscall
    test rax, rax
    jle .desktop_status_failed

    mov rdx, rax
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rsp + LIAM_STATUS_BUFFER_OFFSET]
    syscall
    jmp .present_window

.desktop_status_failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel status_failed_text]
    mov edx, status_failed_text_len
    syscall

.present_window:
    mov eax, LIAM_SYSCALL_WINDOW_PRESENT
    syscall
    cmp rax, 1
    jne .present_failed

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel present_ok_text]
    mov edx, present_ok_text_len
    syscall
    jmp .ready

.present_failed:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel present_failed_text]
    mov edx, present_failed_text_len
    syscall

.ready:
    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel desktop_ready_text]
    mov edx, desktop_ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel ready_text]
    mov edx, ready_text_len
    syscall

    mov eax, LIAM_SYSCALL_WRITE
    mov edi, LIAM_STDOUT
    lea rsi, [rel frame_checkpoint_text]
    mov edx, frame_checkpoint_text_len
    syscall

.session_loop:
    mov eax, LIAM_SYSCALL_INPUT_STATUS
    lea rdi, [rsp + LIAM_STATUS_BUFFER_OFFSET]
    mov esi, LIAM_STATUS_BUFFER_LEN
    syscall
    test rax, rax
    jle .present_frame

    mov eax, LIAM_SYSCALL_INPUT_EVENTS
    lea rdi, [rsp + LIAM_EVENT_BUFFER_OFFSET]
    mov esi, 2
    syscall

.present_frame:
    mov eax, LIAM_SYSCALL_WINDOW_PRESENT
    syscall

    mov eax, LIAM_SYSCALL_SLEEP_TICKS
    mov edi, LIAM_SESSION_FRAME_TICKS
    syscall

    mov eax, LIAM_SYSCALL_YIELD
    syscall

    jmp .session_loop

section .rodata
title_text:
    db "Liam_OS desktop session", 10
title_text_len equ $ - title_text
session_reached_text:
    db "boot-pipeline: sessiond ready", 10
session_reached_text_len equ $ - session_reached_text
window_service_path:
    db "/bin/windowd-service", 0
window_service_start_text:
    db "sessiond: starting desktop compositor/window service", 10
window_service_start_text_len equ $ - window_service_start_text
window_service_started_text:
    db "sessiond: desktop compositor/window service started", 10
window_service_started_text_len equ $ - window_service_started_text
window_service_failed_text:
    db "sessiond: desktop compositor/window service start failed", 10
window_service_failed_text_len equ $ - window_service_failed_text
status_failed_text:
    db "sessiond: desktop status unavailable", 10
status_failed_text_len equ $ - status_failed_text
present_ok_text:
    db "sessiond: system window presented", 10
present_ok_text_len equ $ - present_ok_text
present_failed_text:
    db "sessiond: system window present failed", 10
present_failed_text_len equ $ - present_failed_text
ready_text:
    db "sessiond: ready", 10
ready_text_len equ $ - ready_text
desktop_ready_text:
    db "boot-pipeline: desktop ready", 10
desktop_ready_text_len equ $ - desktop_ready_text
frame_checkpoint_text:
    db "sessiond: frame checkpoint", 10
frame_checkpoint_text_len equ $ - frame_checkpoint_text
