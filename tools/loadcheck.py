"""Hold the port's loaded data against the original's, byte for byte.

    py -3.10 tools/loadcheck.py [--keep DIR]        from PowerShell

Runs build/eryx/Release/eryx.exe --loadtest=DIR, launches the original
under the shim (tools/agentctl.py launch: muted, fixed step, held at
frame 0, Demo_Load done), and compares what each holds:

    textures 10 - 12   the shim's TEXDUMP of g_ctx.textures[id] against
                       the port's glGetTexImage, RGBA
    map2.bmp copies    demo+0x10 (grey) and demo+0x14 (keys), 60,000
                       bytes each
    random table       demo+0x8, the first and last 64 KB of the
                       2,000,000 doubles the port keeps
    meshes             the 19 slots from demo+0x1573c: per object its
                       face count and Eryx_Face bytes

The shim is QUIT at the end. Exit status 0 when everything matches.
Run it from PowerShell: the sandboxed Bash sees neither the pipe nor
the desktop. docs/subsystems/port.txt 4 says what it has shown.
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import agentctl  # noqa: E402

PORT_EXE = os.path.join(ROOT, 'build', 'eryx', 'Release', 'eryx.exe')
G_DEMO = 0x0045a178
G_CTX_TEXTURES = 0x0045af08 + 0x13638
MESH_BASE = 0x1573c
MESH_SLOTS = 19
RAND_DOUBLES = 2000000
WINDOW = 65536


def u32(b, o=0):
    return struct.unpack_from('<I', b, o)[0]


def mem(addr, n):
    return agentctl.read_mem('shim', addr, n)


def rtex(path):
    with open(path, 'rb') as f:
        d = f.read()
    if d[:4] != b'RTEX':
        raise SystemExit('%s: not an RTEX file' % path)
    w, h = struct.unpack_from('<ii', d, 4)
    return w, h, d[12:]


def vector(addr):
    """first, last of an MSVC 7.1 std::vector: +4 and +8."""
    v = mem(addr, 16)
    return u32(v, 4), u32(v, 8)


def report(name, ok, detail=''):
    print('%-14s %s%s' % (name, 'match' if ok else 'DIFFER', detail))
    return ok


def check_textures(port, tmp):
    ok = True
    for tid in (10, 11, 12):
        tex = u32(mem(G_CTX_TEXTURES + tid * 4, 4))
        path = os.path.join(tmp, 'orig_tex_%d.rtex' % tid)
        reply = agentctl.send('shim', 'TEXDUMP tex=%d path=%s' % (tex, path))
        if not reply.startswith('OK'):
            raise SystemExit('TEXDUMP %d: %s' % (tex, reply.strip()))
        a = rtex(path)
        b = rtex(os.path.join(port, 'tex_%d.rtex' % tid))
        same = a == b
        detail = ''
        if not same and a[:2] == b[:2]:
            diff = sum(1 for x, y in zip(a[2], b[2]) if x != y)
            detail = ' (%dx%d, %d of %d bytes differ)' % (
                a[0], a[1], diff, len(a[2]))
        elif not same:
            detail = ' (%dx%d against %dx%d)' % (a[0], a[1], b[0], b[1])
        else:
            detail = ' (%dx%d)' % a[:2]
        ok &= report('texture %d' % tid, same, detail)
    return ok


def check_demo(port):
    ok = True
    demo = u32(mem(G_DEMO, 4))
    fields = mem(demo, 0x1c)
    for off, name in ((0x10, 'map_grey'), (0x14, 'map_keys')):
        orig = mem(u32(fields, off), 60000)
        with open(os.path.join(port, name + '.bin'), 'rb') as f:
            mine = f.read()
        ok &= report(name, orig == mine)
    table = u32(fields, 8)
    with open(os.path.join(port, 'rand.bin'), 'rb') as f:
        mine = f.read()
    end = RAND_DOUBLES * 8
    same = (mem(table, WINDOW) == mine[:WINDOW] and
            mem(table + end - WINDOW, WINDOW) == mine[end - WINDOW:end])
    ok &= report('random table', same, ' (first and last 64 KB)')
    for slot in range(MESH_SLOTS):
        first, last = vector(demo + MESH_BASE + slot * 16)
        orig = b''
        for obj in range(first, last, 16):
            f0, f1 = vector(obj)
            orig += struct.pack('<I', (f1 - f0) // 64)
            if f1 > f0:
                orig += mem(f0, f1 - f0)
        with open(os.path.join(port, 'mesh_%d.bin' % slot), 'rb') as f:
            mine = f.read()
        ok &= report('mesh %d' % slot, orig == mine,
                     ' (%d objects, %d bytes)'
                     % ((last - first) // 16, len(orig)))
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--keep', help='write the port dump here and keep it')
    args = ap.parse_args()
    tmp = args.keep or tempfile.mkdtemp(prefix='eryx_loadcheck_')
    os.makedirs(tmp, exist_ok=True)
    rc = subprocess.call([PORT_EXE, '--loadtest=' + tmp],
                         cwd=os.path.dirname(PORT_EXE))
    if rc != 0:
        raise SystemExit('the port\'s --loadtest failed (exit %d)' % rc)
    subprocess.check_call([sys.executable,
                           os.path.join(HERE, 'agentctl.py'), 'launch'])
    try:
        ok = check_textures(tmp, tmp)
        ok &= check_demo(tmp)
    finally:
        agentctl.send('shim', 'QUIT')
    print('ALL MATCH' if ok else 'MISMATCH')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
