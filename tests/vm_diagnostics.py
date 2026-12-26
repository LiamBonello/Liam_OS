#!/usr/bin/env python3
import importlib.util
import pathlib
import unittest

spec = importlib.util.spec_from_file_location('vm_diagnostics', pathlib.Path(__file__).resolve().parents[1] / 'scripts/check-vm-diagnostics.py')
vm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vm)


def framebuffer(width=800, height=600, bpp=24, address=0xE0000000):
    pitch = width * (bpp // 8)
    pages = (pitch * height + address % 0x200000 + 0x1FFFFF) // 0x200000
    virtual = 0xFFFF900000000000 + address % 0x200000
    fields = {'width': width, 'height': height, 'pitch': pitch, 'bpp': bpp,
              'address': hex(address), 'virtual address': hex(virtual), 'huge pages': pages,
              'surface width': width, 'surface height': height, 'surface pitch': pitch,
              'surface bpp': bpp, 'surface address': hex(virtual), 'surface bytes per pixel': bpp // 8}
    for key in ('found', 'type', 'RGB format ok', 'mapping ready', 'surface ready', 'surface boot info ready', 'surface format ready', 'surface mapping ready', 'clear ok', 'fill ok', 'pixel ok', 'smoke ok'):
        fields[key] = 1
    return '\n'.join(f'Framebuffer {key}: {value}' for key, value in fields.items()) + '\n'


def block():
    fields = {'read requests': 340, 'read sectors': 340, 'write requests': 82, 'write sectors': 82,
              'cache read hits': 133, 'cache read misses': 207, 'cache write updates': 82,
              'cache entries': 4, 'cache valid entries': 4, 'cache dirty entries': 0, 'write unsupported': 0}
    for key in ('read ok', 'write ok', 'write supported', 'cache dirty tracking', 'driver ready'):
        fields[key] = 1
    return 'Disposable storage smoke enabled: 1\n' + '\n'.join(f'Block {key}: {value}' for key, value in fields.items()) + '\n'


class VMDiagnostics(unittest.TestCase):
    def test_dynamic_modes(self):
        for args in ((800, 600, 24), (1024, 768, 32), (1920, 1080, 32), (3840, 2160, 32, 0xE0001000)):
            vm.check_framebuffer(framebuffer(*args))

    def test_bad_geometry_rejected(self):
        for old, new in (('pitch: 2400','pitch: 1'), ('huge pages: 1','huge pages: 0'), ('smoke ok: 1','smoke ok: 0'), ('width: 800','width: 0')):
            with self.assertRaises(ValueError):
                vm.check_framebuffer(framebuffer().replace(old, new))

    def test_block_accounting(self):
        vm.check_disposable_block(block())
        for old, new in (('write sectors: 82','write sectors: 0'), ('read requests: 340','read requests: 341'), ('cache read hits: 133','cache read hits: 0'), ('write unsupported: 0','write unsupported: 1'), ('enabled: 1','enabled: 0')):
            with self.assertRaises(ValueError):
                vm.check_disposable_block(block().replace(old, new))

    def test_missing_and_conflicting_marker(self):
        for log in ('', framebuffer() + 'Framebuffer width: 999\n'):
            with self.assertRaises(ValueError):
                vm.check_framebuffer(log)


if __name__ == '__main__':
    unittest.main()
