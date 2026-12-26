#!/usr/bin/env python3
"""Validate relationships in actual VM boot diagnostics, not fixed counters."""
import re
import sys


def number(log, name):
    values = re.findall(r'^' + re.escape(name) + r': (0x[0-9a-fA-F]+|[0-9]+)\s*$', log, re.M)
    if not values:
        raise ValueError(f'missing numerical marker: {name}')
    parsed = {int(value, 16 if value.startswith('0x') else 10) for value in values}
    if len(parsed) != 1:
        raise ValueError(f'inconsistent numerical marker: {name}')
    return parsed.pop()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_framebuffer(log):
    get = lambda name: number(log, 'Framebuffer ' + name)
    width, height, pitch, bpp = (get(k) for k in ('width', 'height', 'pitch', 'bpp'))
    address, virtual = get('address'), get('virtual address')
    require(0 < width <= 8192 and 0 < height <= 8192 and bpp in (24, 32), 'invalid framebuffer dimensions/depth')
    require(width * (bpp // 8) <= pitch <= 65536, 'invalid framebuffer pitch')
    size = pitch * height
    require(0x100000 <= address and address + size <= 1 << 52 and size <= 128 * 1024 * 1024, 'invalid framebuffer span')
    page = 2 * 1024 * 1024
    offset = address % page
    require(virtual == 0xFFFF900000000000 + offset, 'incorrect framebuffer virtual offset')
    require(get('huge pages') == (size + offset + page - 1) // page, 'incorrect framebuffer mapping coverage')
    for key, value in (('width', width), ('height', height), ('pitch', pitch), ('bpp', bpp), ('address', virtual), ('bytes per pixel', bpp // 8)):
        require(get('surface ' + key) == value, 'inconsistent framebuffer surface ' + key)
    for key in ('found', 'type', 'RGB format ok', 'mapping ready', 'surface ready', 'surface boot info ready', 'surface format ready', 'surface mapping ready', 'clear ok', 'fill ok', 'pixel ok', 'smoke ok'):
        require(get(key) == 1, 'framebuffer failed: ' + key)
    return f'{width}x{height} {bpp}-bit, pitch {pitch}, verified mapping and pixel smoke'


def check_disposable_block(log):
    # This applies ONLY to deliberately writable disposable VM disks.
    require(number(log, 'Disposable storage smoke enabled') == 1, 'not a disposable storage test')
    get = lambda name: number(log, 'Block ' + name)
    reads, writes = get('read requests'), get('write requests')
    hits, misses = get('cache read hits'), get('cache read misses')
    require(reads >= 2 and reads == get('read sectors') and hits >= 1 and misses >= 1 and reads == hits + misses, 'failed/inconsistent block reads')
    require(writes > 0 and writes == get('write sectors') == get('cache write updates'), 'failed/inconsistent disposable writes')
    require(get('cache entries') == 4 and 1 <= get('cache valid entries') <= 4 and get('cache dirty entries') == 0, 'invalid cache accounting')
    for key in ('read ok', 'write ok', 'write supported', 'cache dirty tracking', 'driver ready'):
        require(get(key) == 1, 'block failed: ' + key)
    require(get('write unsupported') == 0, 'unexpected rejected write')
    return f'{reads} successful reads, {writes} successful disposable writes, cache accounting consistent'


def main():
    if len(sys.argv) != 2:
        raise ValueError('usage: check-vm-diagnostics.py SERIAL_LOG')
    with open(sys.argv[1], encoding='utf-8', errors='replace') as handle:
        log = handle.read()
    print('PASS: ' + check_framebuffer(log))
    print('PASS: ' + check_disposable_block(log))


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as error:
        print(f'FAIL: {error}', file=sys.stderr)
        sys.exit(1)
