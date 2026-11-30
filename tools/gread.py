#!/usr/bin/env python3
"""Read typed values out of the exe's Ghidra database (read-only).

    py -3.10 tools/gread.py d ADDR [ADDR...]     doubles
    py -3.10 tools/gread.py f ADDR [ADDR...]     floats
    py -3.10 tools/gread.py i ADDR [ADDR...]     int32
    py -3.10 tools/gread.py b ADDR [N]           N bytes as hex (default 16)
    py -3.10 tools/gread.py s ADDR               a C string

Goes through tools/gq.py, so it only ever reads the eryx project.
PROGRAM selects the build (default: the exe).
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gq  # noqa: E402

PROGRAM = os.environ.get('PROGRAM', 'ASD-Beyond the walls of Eryx.exe')


def mem(addr, n):
    r = json.loads(gq.call('read_memory', {'program': PROGRAM,
                                           'address': '0x%08x' % addr,
                                           'length': str(n)}))
    return bytes(r['data'])


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    gq.check()
    kind, addrs = argv[0], [int(a, 16) for a in argv[1:]]
    if kind == 'b':
        n = addrs[1] if len(addrs) > 1 else 16
        print('%08x  %s' % (addrs[0], mem(addrs[0], n).hex(' ')))
        return
    if kind == 's':
        b = mem(addrs[0], 256)
        print('%08x  %r' % (addrs[0], b.split(b'\0')[0].decode('latin-1')))
        return
    fmt, size = {'d': ('<d', 8), 'f': ('<f', 4), 'i': ('<i', 4)}[kind]
    for a in addrs:
        print('%08x  %r' % (a, struct.unpack(fmt, mem(a, size))[0]))


if __name__ == '__main__':
    main(sys.argv[1:])
