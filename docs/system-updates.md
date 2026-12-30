# Liam OS system updates — experimental implementation

**Status: native metadata/integrity primitives, A/B reservation and journal, disposable-backend native transaction engine and VM device integration, plus host-only signed A/B reference implementation; not native OTA or production release software.**
The aim is one USB install followed by verified updates from Settings, preserving user
files. Neither installed mode nor the updater is ready to write a physical disk.
Keep the native kernel; Python and OpenSSL are build/test-host dependencies only.

## Build and release pipeline

`Production` remains the only source branch used for release development. A push
runs `make check-update-safety-host` and all existing boot and disk integrity gates.
Once those pass, `make x86_64-update-candidate` extracts `kernel.elf` from the exact
validated live and installed EFI partitions and compares both against the built
kernel. The candidate contains a bounded payload plus canonical `candidate.json`
with product, architecture, experimental channel, schema, source commit, length
and SHA-256. The subsequent CI step rehearses signing, staging, rollback and health
confirmation on disposable host files using that exact payload and a temporary
**test-only** key. Only the unsigned candidate is uploaded. An ordinary commit is
not a released update; do not install or sign candidates from failing runs.

Signing is a distinct release-authority action; do not place a private signing key
in GitHub secrets for this push workflow or in the repository. No production trust
root has been selected. A future stable channel must use a separate production
security policy, reviewed immutable release, offline root trust, scoped signing
keys, versioned metadata, rotation and revocation. Signed release metadata with
expiration, delegated trust and freshness protection should follow established
practices such as [The Update Framework](https://theupdateframework.io/docs/security/).
The single-key lab protocol is not a TUF implementation.

## Native kernel milestone

The native kernel now compiles a bounded, allocation-free parser for the exact
canonical signed manifest bytes produced by the host lab, and SHA-256 integrity
verification for a bounded streaming payload (maximum 32 MiB). A separate freshness
check accepts an externally trusted time and sequence high-water mark. No key or
network connection is involved in this verification primitive. Manifest contents
are untrusted until an authenticated signature verifier is integrated; a matching
SHA-256 alone proves no publisher identity. Native boot checks require the
integrity self-test marker, and host tests compare the C implementation against
Python canonical metadata and SHA-256 across block and padding boundaries.

The previously separate Debian/APT edition is retired. Its GPG archive keys and
APT repository are not native update trust roots. GitHub Pages can later serve
public signed native manifests and payloads, but no production trust root or
native endpoint is provisioned. Remove the unused APT environment secrets.
Production branch development is not equivalent to publishing an update.

## Native installed-image layout and journal milestone

The host-built experimental installed VM image now contains three GPT
partitions. The live USB is unchanged.

| Partition | Size | Purpose |
| --- | --- | --- |
| EFI system partition | 64 MiB | Existing GRUB/boot kernel |
| LiamFS root | 16 MiB | Experimental two-bank snapshot of user-data/configuration, read-only |
| Liam OS update region | 65 MiB | 1 MiB control area, two 32 MiB native payload slots |

The new default installed image is 160 MiB. The update region is initialized
only inside a separate blank regular file. It has a versioned 512-byte
journal record at relative sector 0, with a second record at sector 1
reserved for the next generation; both payload slots are empty. The
finished image validator verifies GPT geometry, initial metadata and empty
slots. Installed kernel boot probes the journal only on the same validated
read-only parent as the chosen root partition. The two installed VM tests
require a successful journal inspection and unchanged whole-disk bytes.

The freestanding C journal policy models enrollment, staging only an
inactive slot, consuming a trial attempt, promoting a matching running
version/digest, and rollback without reducing the high-water sequence.
The record format has strict bounds and CRC32; reading two adjacent
records checks that the state transition is lawful. Host regression
tests simulate every possible prefix of a torn record overwrite (513
positions), invalid transitions, conflicting records, replay, and slot
bounds. CRC32 detects accidental corruption, not malicious tampering.
An old surviving journal after a torn write is recoverable metadata, not
a trusted high-water counter.

The kernel still boots directly from the EFI partition. Both slots in the
distributed installed VM image remain empty, and there is no real trial boot
or automatic activation. The journal functions are pure policy and serialization,
not a privileged update service.

## Native transaction engine (disposable backends only)

`update_store.c` implements the next integration layer in freestanding C.
It accepts a strictly bounded 65 MiB partition-relative I/O interface with
explicit write, flush and independent readback callbacks. Current callers are limited to private RAM sectors at kernel boot, disposable regular-file host tests, and an isolated marked VM-only block-device fixture. There is deliberately **no production physical block-device binding**.

The engine models initial enrollment, streaming staging, trial selection and
health confirmation. It checks the confirmed slot before staging, validates a
newer candidate (using externally authenticated metadata and trusted time),
writes only the inactive slot, hashes the incoming stream, flushes, then hashes
the actual stored bytes, including checking final-sector zero padding.
Only after readback matches does it write the alternate journal record,
flush and independently read both records. A trial is returned only after its
attempt counter has been committed; an unconfirmed or damaged trial rolls back
to the intact confirmed slot. Corrupted confirmed payloads fail closed.
Failures after writes begin may be ambiguous: callers must recover/reopen the
backend before continuing, not assume a failed call left all bytes unchanged.

The kernel boot selftest exercises the entire lifecycle on private RAM sectors.
Host tests use a volatile-cache/durable-media model and independently inject
failures before and after each stage/selection/confirmation callback, including
torn writes and corrupt readback. A separate disposable regular-file integration
test calls fsync, closes and reopens the file and verifies untouched outside-region
sentinels. CI additionally runs that integration on the exact boot-tested
kernel payload, cross-checking SHA-256 against the existing host tool.
The separate destructive VM kernel now runs a three-version transaction using
the same storage engine against both virtual AHCI and NVMe devices. The binding
requires the exact 80 MiB test geometry, a complete test-only marker, blank
target sectors, explicit write permission and successful device flush. It
restricts I/O to four known sectors in a 65 MiB reserved region; it is not a
general partition-write API. AHCI uses IDENTIFY-gated FLUSH CACHE EXT, NVMe
uses namespace-specific Flush. Readback bypasses the Liam block software cache.
CI independently verifies both persisted journals, distinct payload SHA-256
digests, diagnostic patterns and all non-test sectors after the VM exits.
The normal kernel rejects the destructive boot token even if manually inserted
in GRUB; CI boots a repackaged copy of the exact normal kernel to prove that
it leaves marked fixture disks untouched. These are emulated-device tests,
not evidence that physical SSDs survive power loss or a real boot succeeds.

Still required: native Ed25519 verification of exact signed manifests, protected
monotonic sequence and key provisioning, production partition-scoped uncached reads and device flush validation, trusted bootloader/recovery selection and authenticated
running identity. Callback inputs are privileged test inputs, not an external
update API. Test signatures, digests and CRCs do not establish verified boot.

## What the host lab implements

- Exact-byte Ed25519 verification using OpenSSL's implementation; a separately
  provisioned trusted Ed25519 DER public key, not one supplied in a bundle.
- Strict canonical JSON, no duplicate, unexpected or missing fields, fixed product,
  architecture/channel, payload size limit (32 MiB), SHA-256, monotonic signed release
  sequence, 30-day maximum validity and expiry checks using host time.
- Fixed filenames and regular files only; streaming hashes and copies in 64 KiB
  chunks; no executing downloaded scripts, extracting archives, partition writes or
  device access. A private lab directory with a trusted parent is required. Do not
  run as root. No network downloads are performed.
- A/B model: active slot stays unchanged, stage only the inactive slot; verify the
  actual written bytes, fsync and atomically replace state after payload durability.
  A persisted high-water sequence prohibits replay, including failed trial releases.
  A state lock prevents concurrent lab operations. A failed operation before state
  commit leaves the old active slot selected (an orphan inactive payload is harmless).
- Boot selection consumes one trial attempt before returning the candidate. Next
  selection rolls back to the last confirmed slot if no matching simulated health
  confirmation was committed. A damaged candidate is rejected; a damaged active
  slot fails closed. There is no real watchdog, bootloader or recovery partition yet.
- User data is outside system slots. The tests verify a separate user-data fixture
  and active payload remain unchanged on rejected and interrupted operations.

## Developer rehearsal (Linux host, no sudo, no actual device)

```sh
make check-update-safety-host
# After full boot and disk checks on a real Git checkout:
make x86_64-release
make x86_64-update-candidate
make check-x86_64-update-candidate
```

The candidate output directory must be new (intentionally prevents stale signatures
or accidental replacement); use a fresh build directory or remove only your known
old generated `dist/update-candidate` directory before regenerating. `make clean`
removes generated `dist/` output. The host runner uses Python 3 and OpenSSL 3.

To inspect the host CLI: `python3 scripts/liam-update-lab.py --help`. Its commands
`candidate`, `sign`, `init`, `stage`, `boot-select`, `confirm`, `status` accept only
host files/directories. `sign` requires a separately controlled Ed25519 PEM key with
private permissions; `init` pins an Ed25519 DER public key and takes a trusted initial
kernel/version. `confirm` is a simulation, never evidence that a guest has booted.
Run `make check-x86_64-update-candidate` for the whole rehearsal with temporary keys;
no private key or signed test release is distributed. Real key generation and
secure provisioning require the owner to establish a separate release authority.

## Native integration gates (mandatory before a combined physical test)

1. Install onto an explicitly selected and confirmed SSD. The experimental VM
   layout now reserves A/B slots and separate user-data, but requires durable
   power-loss safe physical device writes and flushes, physical volume identity and actual NVMe/AHCI tests. Current experimental LiamFS
   is not adequate for this. Never overwrite the active slot or user partition.
2. A verified bootloader/recovery environment with a pinned trust root, protected
   monotonic metadata for rollback protection, two-slot selection, watchdog/boot
   attempts, actual kernel identity and authenticated health confirmation. Verified
   boot must validate the signed manifest and payload, not just mutable state hashes.
   Rollback is a controlled recovery to the last confirmed slot, not permission to
   install an older downloaded release. A local privileged attacker can corrupt lab
   state; there is no TPM or Secure Boot trust chain in the prototype.
3. Native network drivers, IP/TCP/DNS, reliable HTTPS with certificate validation,
   trustworthy clock and entropy, bounded/resumable downloads, metered-network and
   bandwidth/power policy. No runtime should poll aggressively or download while
   gaming unless explicitly permitted. Offline/replayed metadata cannot be treated
   as proof that no update is available. The lab tests validity at staging; production
   freshness must also address freeze, compromised keys and fast-forward attacks.
4. Settings integration backed by an authorized update service, version/status,
   check/download/pause/install/reboot, history and recovery. No UI claiming updates
   are ready until the service is operational. Kernel-only payloads are currently
   sufficient for rehearsing the embedded userland; future independent packages and
   bootloader/root filesystem upgrades need their own version/compatibility policy.
5. VM lifecycle tests: install v1, save a user file, deliver authentic v2, reject
   altered v2, cut power at every transaction stage, boot trial v2, roll back on failed
   health, then install and confirm v3, reboot without USB and verify the user file.
   Repeat on real dedicated hardware with verified recovery. Only then enable OTA
   or call the combined laptop test installation-ready.

For efficient operation, plan to retain only two bounded system slots, stream the
payload, and leave the update service idle except for scheduled or user-requested
checks. Delta packages are a future optimization; the lab sends the full kernel.

## Persistent files across system updates

The installed-image builder now uses a copy-on-write envelope for the root
filesystem, separate from the update region. Host-side transactional tests
commit a file without modifying the previous bank; the native installed boot
loads only a verified committed snapshot. CI exercises a disk-only boot after
a saved-file commit and a second boot after simulated newest-bank corruption.
These are storage foundations, not automatic updates: the native running OS
cannot yet commit files, there is no native boot-slot selector or signed
network transport, and the root filesystem is still the tiny LiamFS v1.
See [installation readiness](usb-and-installation.md).
