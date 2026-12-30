#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-update-e2e.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
CANDIDATE="$ROOT/dist/update-candidate"
LAB="$WORK/lab"
# Test key is ephemeral, never uploaded or embedded in the native kernel.
umask 077
openssl genpkey -algorithm ED25519 -out "$WORK/test-only.pem"
openssl pkey -in "$WORK/test-only.pem" -pubout -outform DER -out "$WORK/test-only.der"
update() { python3 "$ROOT/scripts/liam-update-lab.py" "$@"; }
update init "$LAB" "$CANDIDATE/kernel.elf" "$WORK/test-only.der" --initial-sequence 1
update sign "$CANDIDATE" "$WORK/signed-2" --private-key "$WORK/test-only.pem" --sequence 2
update stage "$LAB" "$WORK/signed-2"
update boot-select "$LAB" > "$WORK/trial.json"
python3 - "$WORK/trial.json" <<'PY'
import json, sys
with open(sys.argv[1]) as handle:
    record = json.load(handle)
assert record['slot'] == 'B' and record['sequence'] == 2
PY
cmp "$CANDIDATE/kernel.elf" "$LAB/slot-B.elf"
update boot-select "$LAB" > "$WORK/recovered.json"
python3 - "$WORK/recovered.json" <<'PY'
import json, sys
with open(sys.argv[1]) as handle:
    record = json.load(handle)
assert record['slot'] == 'A' and record['sequence'] == 1
PY
cmp "$CANDIDATE/kernel.elf" "$LAB/slot-A.elf"
if update stage "$LAB" "$WORK/signed-2"; then
  echo "Replayed failed release was accepted" >&2
  exit 1
fi
update sign "$CANDIDATE" "$WORK/signed-3" --private-key "$WORK/test-only.pem" --sequence 3
update stage "$LAB" "$WORK/signed-3"
update boot-select "$LAB" > "$WORK/trial.json"
digest="$(sha256sum "$CANDIDATE/kernel.elf" | cut -d ' ' -f 1)"
update confirm "$LAB" B 3 "$digest"
update boot-select "$LAB" > "$WORK/confirmed.json"
python3 - "$WORK/confirmed.json" <<'PY'
import json, sys
with open(sys.argv[1]) as handle:
    record = json.load(handle)
assert record['slot'] == 'B' and record['sequence'] == 3
PY
cmp "$CANDIDATE/kernel.elf" "$LAB/slot-B.elf"
# Cross-check the actual boot-tested candidate with the same freestanding
# transaction code used in the kernel RAM test, on a fresh regular file.
"$ROOT/scripts/check-update-store-host.sh" "$CANDIDATE/kernel.elf" "$digest"
echo "Real boot-image kernel passed host signed update/rollback and native transaction simulation (no native signature, physical storage or bootloader certification)"
