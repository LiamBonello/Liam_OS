# x86_64 Desktop Foundation Contracts

This file defines the stable kernel/userland contracts that must stay boring before Liam_OS moves deeper into desktop work.

## Build And Check Contract

- `make` builds the x86_64 ISO from the repository root.
- `make run` boots the x86_64 ISO in QEMU.
- `make check` runs the canonical x86_64 smoke test.
- i386 remains available only through explicit `legacy-i386` targets.

## Process Contract

- `/bin/init` is PID 1 and owns interactive shell behavior until the service manager takes over that responsibility.
- User processes are spawned through the x86_64 exec/spawn syscall path.
- Child process completion is observed through `wait`.
- `ps` must report enough state to validate foreground processes, service-shaped processes, child exits, and scheduler counters.
- `spawn` creates a child process without replacing the current foreground process.
- `exec` replaces the current foreground user image once the target executable has been loaded.
- `yield` is the stable cooperative scheduler checkpoint until timer-driven preemption lands.
- `sleep-ticks` is also a scheduler checkpoint after the requested delay.
- Long-lived background services must not be considered complete until saved user context exists.
- The scheduler milestone sequence is tracked in `core/kernel/arch/x86_64/SCHEDULING.md`.

## Service Startup Contract

- Core services must be started once by init/session code, not opportunistically on every shell input.
- Service startup must report success or failure through serial-visible status text until a richer service manager exists.
- Service names should describe the subsystem they own, not test/demo behavior.
- Services may be short-lived readiness probes before saved user context exists.
- Long-lived services must call `yield` in their loop and must be covered by smoke markers once the scheduler can resume yielded user contexts.

Current core services:

- `/bin/windowd-service`: keeps the window service reachable while the desktop session is still being split out.
- `/bin/sessiond`: persistent desktop session entry point for status reporting, window presentation, input polling, and timer-paced frame execution.
- `/bin/inputd`: input readiness probe for keyboard/event service coverage.
- `/bin/storaged`: storage readiness probe for VFS, RAM-backed session storage, and LiamFS coverage.
- `/bin/audiod`: audio readiness probe for HDA/runtime coverage.
- `/bin/device-manager`: device readiness probe for storage, network, input, graphics, and audio status.

## Framebuffer And Window Contract

- The framebuffer must expose width, height, pitch, bpp, RGB format, and mapped virtual address diagnostics.
- Window presentation must go through `x86_64_desktop_services_present_system_window`.
- The window present syscall returns `1` only after the system window has actually been drawn.
- `/bin/sessiond` is responsible for presenting the system window on a timer-paced cadence.

## Input Contract

- Keyboard readiness is reported through input status.
- Input events are read through the input-events syscall with bounded event counts.
- Empty event queues are valid and must not fail desktop readiness checks.
- Input services may poll cooperatively until blocking input wait and saved user context exist.

## Timer Contract

- Ticks must be monotonically observable.
- `sleep-ticks` must return after at least the requested number of ticks.
- Desktop scheduler readiness for this phase is based on nonzero observed ticks.
- Desktop/session code should use ticks for pacing instead of busy drawing loops.
- Timer-driven preemption is not complete until the timer interrupt can save the current user context and return to a selected runnable process.

## Storage Contract

Current storage is intentionally small but block-backed on x86_64:

- read-only embedded VFS for system files and executables
- volatile `/tmp/session.txt` RAM-backed session file
- AHCI-backed block device 0 with single-sector read and write smoke coverage
- fixed-size block cache with read hit/miss diagnostics
- LiamFS persistent filesystem with superblock, fixed inode table, root directory, create/read/write/delete file smoke coverage, and directory create/list smoke coverage
- `/etc/liam.conf` exposed through the VFS and validated by `/bin/storaged`

LiamFS is not POSIX and should not be described as POSIX-compatible. It is the current persistent x86_64 configuration store, not a general-purpose production filesystem.

## Desktop Session Contract

`/bin/sessiond` is wired into the x86_64 userland image, covered by `make check`, and currently launched as the final foreground desktop-session process in the smoke test.

`/bin/sessiond` currently owns:

- starting the desktop compositor/window service through the spawn syscall
- reporting desktop readiness once at startup
- presenting the system window once at startup
- reporting `sessiond: ready` once startup succeeds
- remaining alive as the desktop session process
- polling input events in bounded batches
- presenting frames at a timer-paced cadence
- calling `yield` once per frame so cooperative scheduler checkpoints are observable

## Desktop Application Contract

Phase 2 desktop applications are first-class x86_64 userland executables, not host-side placeholders or fake demo entries.

Current Phase 2 applications:

- `/bin/terminal`: reports desktop service status and exits cleanly.
- `/bin/file-manager`: reads the embedded VFS file index and exits cleanly.
- `/bin/settings`: reports desktop and input service status and exits cleanly.
- `/bin/system-monitor`: reports scheduler ticks and process state and exits cleanly.
- `/bin/text-editor`: reads the volatile session buffer and exits cleanly.

Each Phase 2 application must remain covered by `make check`. The smoke test launches every app, waits for clean exit, and requires its app-specific `: ready` marker before the desktop session is started.

## Next Completion Bar

The next desktop milestone is saved user context plus runnable background services. It is complete only when `/bin/sessiond` remains foreground while at least one service process yields and later resumes without losing PID, CR3, stack, or readiness state.
