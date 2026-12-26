# Source from UEFI VM checks. Use matched CODE and fresh writable VARS files.
# Without the pflash variable store, some OVMF versions persist variables in
# the EFI system partition (NvVars), invalidating whole-disk write tests.
prepare_ovmf_pair() {
  destination="$1"
  for code in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/edk2/ovmf/OVMF_CODE.fd; do
    vars="$(dirname "$code")/$(basename "$code" | sed 's/OVMF_CODE/OVMF_VARS/')"
    if [ -f "$code" ] && [ -f "$vars" ]; then
      OVMF_CODE="$code"
      OVMF_VARS="$destination/OVMF_VARS.fd"
      cp "$vars" "$OVMF_VARS"
      chmod u+w "$OVMF_VARS"
      return 0
    fi
  done
  echo "Missing matching OVMF CODE and VARS firmware files" >&2
  return 1
}
