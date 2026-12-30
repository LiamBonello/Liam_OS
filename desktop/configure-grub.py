#!/usr/bin/env python3
"""Add safe live boot choices without cloning Debian's versioned kernel paths."""
from pathlib import Path
import re
import sys


def configure(template: str) -> str:
    sample = re.search(
        r'^# menuentry "Alternate live boot" \{\n'
        r'^# (linux[^\n]*?) custom options here\s*\n'
        r'^# (initrd[^\n]*)\n^# \}', template, re.M
    )
    if sample is None:
        raise ValueError("Upstream live-build alternate boot template changed")
    linux, initrd = sample.groups()
    entries = []
    for title, argument in (
        ("Liam OS - Intel hybrid graphics (NVIDIA recovery)", "module_blacklist=nouveau"),
        ("Liam OS - basic graphics recovery", "nomodeset"),
    ):
        entries.append(f'menuentry "{title}" {{\n    {linux} {argument}\n    {initrd}\n}}\n')
    return (
        template + "\n# Liam OS compatibility choices\n" + "\n".join(entries)
        + '\nset default=0\n'
        # SMBIOS type 1, product-name string. If unavailable, normal stays the default.
        + 'if smbios --type 1 --get-string 5 --set=liam_product; then\n'
        + '    if [ "$liam_product" = "ROG Strix G531GU_G531GU" ]; then\n'
        + '        set default="Liam OS - Intel hybrid graphics (NVIDIA recovery)"\n'
        + '    fi\nfi\n'
        + 'set timeout_style=menu\nset timeout=10\n' 
    )


if __name__ == "__main__":
    source, destination = map(Path, sys.argv[1:])
    destination.write_text(configure(source.read_text()))
