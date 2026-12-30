#!/usr/bin/env python3
"""Require safe arguments on normal, Intel and basic graphics boot entries."""
from pathlib import Path
import re
import sys


def check(text: str) -> None:
    for label, argument in (
        ("Live system (amd64)", None),
        ("Liam OS - Intel hybrid graphics (NVIDIA recovery)", "module_blacklist=nouveau"),
        ("Liam OS - basic graphics recovery", "nomodeset"),
    ):
        match = re.search(r'^menuentry "' + re.escape(label) + r'"[^\n]*\{\n(.*?)^\}', text, re.M | re.S)
        assert match is not None, f"Missing GRUB entry: {label}"
        body = match.group(1).splitlines()
        linux = next(line for line in body if line.strip().startswith("linux"))
        for token in ("boot=live", "nopersistence", "noresume", "systemd.gpt_auto=0"):
            assert token in linux.split(), f"Missing {token}: {label}"
        if argument:
            assert argument in linux.split(), f"Missing {argument}: {label}"
        else:
            assert "nomodeset" not in linux.split() and "module_blacklist=nouveau" not in linux.split()
        assert any(line.strip().startswith("initrd") for line in body)


if __name__ == "__main__":
    check(Path(sys.argv[1]).read_text())
    print("PASS: verified all three live graphics choices on exact ISO GRUB configuration")
