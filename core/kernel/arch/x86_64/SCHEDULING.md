# x86_64 Scheduling Milestones

This document defines the path from the current single-foreground user-mode execution model to a usable Liam_OS desktop scheduler. All new work should land on the `development` branch and target x86_64 first.

## Current State

The x86_64 branch has the core pieces needed for scheduling work:

- user processes are loaded through the `exec` and `spawn` syscall paths
- process table entries track PID, state, mode, image path, CR3, user entry, user stack, and exit status
- `ps` reports enough process state for smoke tests
- child exit records are observable through `wait`
- `/bin/sessiond` owns the desktop session loop
- `/bin/windowd-service` is a long-lived service-shaped process
- timer ticks and `sleep-ticks` exist and are smoke-tested
- `yield`, `sleep-ticks`, and `window-present` now pass through user-mode scheduler checkpoint accounting
- process table entries now reserve saved user context, parent PID, scheduling class, block reason, wake tick, and scheduler counters

The main limitation is that `spawn` currently creates ready user processes but does not provide true concurrent service execution while the foreground session keeps running.

## Milestone 1: Cooperative Background Checkpoint

Goal: prove that the kernel can distinguish foreground processes from service/background processes and that the desktop session has explicit scheduler checkpoints.

Required behavior:

- `spawn` keeps returning a child PID without replacing the foreground process.
- `yield` becomes the stable place where a foreground user process voluntarily gives the kernel a chance to schedule background work.
- `sleep-ticks` also behaves as a scheduler checkpoint after the requested tick delay.
- `window-present` is counted as a scheduler-adjacent checkpoint because the desktop session presents one frame per loop.
- `ps` exposes ready/running/exited service processes clearly enough for smoke tests.
- `/bin/sessiond` must call `yield` once per frame after input polling and window presentation.
- `/bin/windowd-service` must remain service-shaped and must not exit after initial readiness.

Implemented pieces:

- `/bin/sessiond` emits `sessiond: frame checkpoint` before entering the paced desktop loop.
- `struct x86_64_user_mode_state` records scheduler checkpoint counters and last runnable candidate metadata.
- `x86_64_user_mode_syscall_entry` calls `x86_64_process_prepare_next_user` at cooperative checkpoint syscalls.
- The first checkpoint emits `x86_64 cooperative scheduler checkpoint online` plus scheduler diagnostics to serial output.

Acceptance markers:

- `sessiond: ready`
- `sessiond: frame checkpoint`
- `x86_64 cooperative scheduler checkpoint online`
- `User mode scheduler checkpoints: `
- `User mode scheduler runnable child: `
- `User mode scheduler checkpoint ok: `
- `windowd-service ready`
- `PID STATE MODE NAME`
- `/bin/windowd-service`
- `user-sched `

## Milestone 2: Runnable Background Services

Goal: allow short-lived background services to make progress without stealing the foreground session permanently.

Required behavior:

- The kernel can pick a ready background process from the process table.
- The chosen process gets a valid user entry, user stack, CR3, and RFLAGS transition frame.
- When that process exits, the kernel records the child status, reaps it when appropriate, and resumes the foreground process.
- The foreground process keeps its PID and dispatcher state after the background process exits.

Initial scope:

- short-lived services and apps only
- no infinite service loops until saved user context exists
- no preemption yet

Acceptance markers:

- `spawn_process_created: 1` in dispatcher diagnostics
- background child appears in `ps` before run
- child exit appears through `wait`
- foreground shell/session resumes afterward

## Milestone 3: Saved User Context

Goal: support long-lived services that yield and resume later.

Required process state additions:

- saved RIP
- saved RSP
- saved RFLAGS
- saved general-purpose registers needed by the syscall ABI
- blocked reason
- wake tick for sleeping processes
- parent PID
- service/background flag
- scheduling quantum counters

Implemented pieces:

- `struct x86_64_process_saved_context` reserves RIP, RSP, RFLAGS, CR3, and general-purpose register storage.
- `struct x86_64_process` now tracks parent PID, scheduling class, block reason, wake tick, scheduler counters, and saved context.
- `struct x86_64_user_schedule_state` now exposes saved-context metadata for scheduler diagnostics.
- `struct x86_64_process_smoke_state` now has fields for process class counts, blocked/sleeping counts, saved-context status, and scheduled saved state.

Next `process.c` implementation step:

- initialize foreground/service/background class fields when processes are created
- set `parent_pid` for spawned children
- add saved-context helper functions that copy syscall-frame RIP/RSP/RFLAGS/registers into the process table
- extend `x86_64_process_snapshot` to print class, parent PID, block reason, yields, runs, and saved-context validity
- extend `x86_64_process_prepare_next_user` to prefer saved context when present and fall back to initial entry/RSP only for never-run processes
- update process smoke diagnostics to prove saved context can be written and read before actual process resumption is enabled

Required state transitions:

- ready -> running
- running -> ready on `yield`
- running -> sleeping on `sleep-ticks`
- sleeping -> ready when wake tick is reached
- running -> exited on `exit`
- exited -> unused after `wait`/reap

Acceptance markers:

- `/bin/sessiond` remains foreground
- `/bin/windowd-service` keeps yielding and later resumes
- `/bin/inputd` can block/wait for input without freezing the session
- repeated `ps` calls show stable PIDs and changing scheduler counters

## Milestone 4: Timer-Driven Preemption

Goal: make scheduling independent of userland voluntarily calling `yield`.

Required behavior:

- timer interrupt records scheduler ticks
- current user context is saved on interrupt
- next runnable process is selected by policy
- kernel returns to the chosen process with the correct CR3 and user frame
- interrupts are masked/unmasked safely across context switch boundaries

Initial policy:

- simple round-robin
- foreground process gets no special privilege except optional interactive priority later
- sleeping and blocked processes are skipped

Acceptance markers:

- long-running user loop cannot freeze the desktop
- `sleep-ticks` no longer busy-waits in a way that starves services
- smoke test can run session, compositor, and input service concurrently

## Milestone 5: Service Manager

Goal: move service ownership out of ad hoc shell/session startup and into a small system service layer.

Required behavior:

- `/bin/init` starts required services once
- service state is visible through `ps` or a future `svc list`
- services report readiness once
- failed services are visible and can be restarted later

Initial services:

- `/bin/windowd-service`
- `/bin/inputd`
- `/bin/storaged`
- `/bin/audiod`
- `/bin/device-manager`

Acceptance markers:

- `init: service pid ` for every started core service
- each service has one owner and one readiness marker
- session startup does not repeatedly opportunistically spawn the same service

## Guardrails

- Do not describe LiamFS as POSIX-compatible.
- Do not land x86_64 scheduler work on i386 except for explicit legacy preservation.
- Do not add new long-lived services until saved user context exists.
- Keep every milestone covered by `scripts/check-x86_64.sh` before calling it complete.
- Prefer one large coherent milestone over many small unverified scheduler edits.
