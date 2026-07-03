global x86_64_user_init_image_start
global x86_64_user_init_image_end
global x86_64_user_audiod_image_start
global x86_64_user_audiod_image_end
global x86_64_user_datatest_image_start
global x86_64_user_datatest_image_end
global x86_64_user_device_manager_image_start
global x86_64_user_device_manager_image_end
global x86_64_user_eventd_image_start
global x86_64_user_eventd_image_end
global x86_64_user_file_manager_image_start
global x86_64_user_file_manager_image_end
global x86_64_user_hello_image_start
global x86_64_user_hello_image_end
global x86_64_user_inputd_image_start
global x86_64_user_inputd_image_end
global x86_64_user_sessiond_image_start
global x86_64_user_sessiond_image_end
global x86_64_user_settings_image_start
global x86_64_user_settings_image_end
global x86_64_user_storaged_image_start
global x86_64_user_storaged_image_end
global x86_64_user_sysinfo_image_start
global x86_64_user_sysinfo_image_end
global x86_64_user_system_monitor_image_start
global x86_64_user_system_monitor_image_end
global x86_64_user_terminal_image_start
global x86_64_user_terminal_image_end
global x86_64_user_text_editor_image_start
global x86_64_user_text_editor_image_end
global x86_64_user_timed_image_start
global x86_64_user_timed_image_end
global x86_64_user_windowd_image_start
global x86_64_user_windowd_image_end
global x86_64_user_windowd_service_image_start
global x86_64_user_windowd_service_image_end

section .rodata
align 16
x86_64_user_init_image_start:
    incbin "build/x86_64/userland/init.elf"
x86_64_user_init_image_end:

align 16
x86_64_user_audiod_image_start:
    incbin "build/x86_64/userland/audiod.elf"
x86_64_user_audiod_image_end:

align 16
x86_64_user_datatest_image_start:
    incbin "build/x86_64/userland/datatest.elf"
x86_64_user_datatest_image_end:

align 16
x86_64_user_device_manager_image_start:
    incbin "build/x86_64/userland/device-manager.elf"
x86_64_user_device_manager_image_end:

align 16
x86_64_user_eventd_image_start:
    incbin "build/x86_64/userland/eventd.elf"
x86_64_user_eventd_image_end:

align 16
x86_64_user_file_manager_image_start:
    incbin "build/x86_64/userland/file-manager.elf"
x86_64_user_file_manager_image_end:

align 16
x86_64_user_hello_image_start:
    incbin "build/x86_64/userland/hello.elf"
x86_64_user_hello_image_end:

align 16
x86_64_user_inputd_image_start:
    incbin "build/x86_64/userland/inputd.elf"
x86_64_user_inputd_image_end:

align 16
x86_64_user_sessiond_image_start:
    incbin "build/x86_64/userland/sessiond.elf"
x86_64_user_sessiond_image_end:

align 16
x86_64_user_settings_image_start:
    incbin "build/x86_64/userland/settings.elf"
x86_64_user_settings_image_end:

align 16
x86_64_user_storaged_image_start:
    incbin "build/x86_64/userland/storaged.elf"
x86_64_user_storaged_image_end:

align 16
x86_64_user_sysinfo_image_start:
    incbin "build/x86_64/userland/sysinfo.elf"
x86_64_user_sysinfo_image_end:

align 16
x86_64_user_system_monitor_image_start:
    incbin "build/x86_64/userland/system-monitor.elf"
x86_64_user_system_monitor_image_end:

align 16
x86_64_user_terminal_image_start:
    incbin "build/x86_64/userland/terminal.elf"
x86_64_user_terminal_image_end:

align 16
x86_64_user_text_editor_image_start:
    incbin "build/x86_64/userland/text-editor.elf"
x86_64_user_text_editor_image_end:

align 16
x86_64_user_timed_image_start:
    incbin "build/x86_64/userland/timed.elf"
x86_64_user_timed_image_end:

align 16
x86_64_user_windowd_image_start:
    incbin "build/x86_64/userland/windowd.elf"
x86_64_user_windowd_image_end:

align 16
x86_64_user_windowd_service_image_start:
    incbin "build/x86_64/userland/windowd-service.elf"
x86_64_user_windowd_service_image_end:
