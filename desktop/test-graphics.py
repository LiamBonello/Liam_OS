#!/usr/bin/env python3
"""Exercise graphics policy against the exact physical test IDs and other PCs."""
from pathlib import Path
import importlib.util
import subprocess
import tempfile
import unittest

root = Path(__file__).resolve().parent
config = root / "support/root/etc/default/grub.d/60-liam-graphics.cfg"


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, root / file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


configure_grub = load("configure_grub", "configure-grub.py")
check_grub = load("check_grub", "check-grub.py")


class GraphicsPolicy(unittest.TestCase):
    def generate(self, model, ids, mode="auto"):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary)
            (path / "class/dmi/id").mkdir(parents=True)
            (path / "class/dmi/id/product_name").write_text(model + "\n")
            for i, (vendor, device) in enumerate(ids):
                card = path / "bus/pci/devices" / str(i)
                card.mkdir(parents=True)
                (card / "vendor").write_text(vendor + "\n")
                (card / "device").write_text(device + "\n")
            policy = path / "policy"
            policy.write_text(config.read_text().replace("/sys/", str(path) + "/"))
            return subprocess.check_output(
                ["sh", "-ec", '. "$1"; printf "%s" "$GRUB_CMDLINE_LINUX"', "sh", str(policy)],
                env={"PATH": "/usr/bin:/bin", "LIAM_GRAPHICS_MODE": mode, "GRUB_CMDLINE_LINUX": "quiet"},
                text=True,
            ).split()

    def test_exact_model_and_cards(self):
        self.assertIn("module_blacklist=nouveau", self.generate(
            "ROG Strix G531GU_G531GU", [("0x8086", "0x3e9b"), ("0x10de", "0x2191")]))

    def test_other_laptop_and_mismatched_gpu_untouched(self):
        self.assertEqual(self.generate("Other PC", [("0x8086", "0x3e9b"), ("0x10de", "0x2191")]), ["quiet"])
        self.assertEqual(self.generate("ROG Strix G531GU_G531GU", [("0x10de", "0x2191")]), ["quiet"])

    def test_explicit_recovery_and_normal(self):
        self.assertEqual(self.generate("Other PC", [], "intel"), ["quiet", "module_blacklist=nouveau"])
        self.assertEqual(self.generate("Other PC", [], "safe"), ["quiet", "nomodeset"])
        self.assertEqual(self.generate("ROG Strix G531GU_G531GU",
            [("0x8086", "0x3e9b"), ("0x10de", "0x2191")], "normal"), ["quiet"])

    def test_build_menu_options_retain_safety(self):
        args = "boot=live components username=liam nopersistence noresume systemd.gpt_auto=0"
        template = (
            'menuentry "Live system (amd64)" {\n'
            f'    linux /live/vmlinuz {args}\n    initrd /live/initrd.img\n}}\n'
            '# menuentry "Alternate live boot" {\n'
            f'# linux /live/vmlinuz {args} custom options here\n'
            '# initrd /live/initrd.img\n# }\n'
        )
        output = configure_grub.configure(template)
        check_grub.check(output)
        self.assertIn('if [ "$liam_product" = "ROG Strix G531GU_G531GU" ]; then', output)
        with self.assertRaises(AssertionError):
            check_grub.check(output.replace("module_blacklist=nouveau", "invalid-option"))

    def test_unknown_template_fails_closed(self):
        with self.assertRaises(ValueError):
            configure_grub.configure("unexpected content")


if __name__ == "__main__":
    unittest.main()
