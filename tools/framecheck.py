"""Hold a port frame against the original's at the same clock.

    py -3.10 tools/framecheck.py SECONDS [SECONDS ...] [--skip FUNC ...]
                                 [--out DIR]                 from PowerShell

For each SECONDS of g_demoTime: launches the original under the shim
(muted, fixed 1/60 s step), patches each --skip function's entry to
return at once - by default the object draws the port does not have
yet (UNPORTED); a --skip name is found in the maps and its own RET
read from Ghidra - runs to the
clock exactly, dumps the frame and quits; then renders the port's
Release build at the same clock (eryx.exe --capture) and compares the
two RGB frames. The original draws a 1024 x 768 viewport into a
smaller drawing area and shows its bottom-left corner
(docs/subsystems/framework.txt 3); the port's window is 1024 x 768, so
the port's bottom-left corner of the original's size is compared.
Writes OUT/frame_S_orig.png, _port.png and _diff.png (the difference
x 8). Exit status 0 when no
pixel differs by more than 2 - and with --calls, when every call
Map_DrawObjects makes to Obj_DrawById on that frame, its arguments
included, is the original's. Run it from PowerShell: the sandboxed
Bash sees neither the pipe nor the desktop. docs/subsystems/port.txt 5.
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import agentctl  # noqa: E402

# the object draws the port does not have yet: the default --skip
UNPORTED = []
PORT_EXE = os.path.join(ROOT, 'build', 'eryx', 'Release', 'eryx.exe')
# entry, the RET that returns from it at once (its stack arguments);
# any other function named to --skip is looked up (skip_patch)
SKIPS = {'Map_DrawCubes': (0x00412120, 'c20400'),
         'Map_DrawObjects': (0x004180a0, 'c20800'),
         'Obj_DrawById': (0x00417ce0, 'c21800')}


def rtex(path):
    with open(path, 'rb') as f:
        d = f.read()
    if d[:4] != b'RTEX':
        raise SystemExit('%s: not an RTEX file' % path)
    w, h = struct.unpack_from('<ii', d, 4)
    return w, h, d[12:]


def png(path, w, h, rgb_bottom_up):
    """An RGB PNG from bottom-first rows."""
    rows = [rgb_bottom_up[(h - 1 - y) * w * 3:(h - y) * w * 3]
            for y in range(h)]
    raw = b''.join(b'\0' + r for r in rows)

    def chunk(t, b):
        return (struct.pack('>I', len(b)) + t + b
                + struct.pack('>I', zlib.crc32(t + b) & 0xffffffff))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n'
                + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def rgb(rgba):
    return bytes(b for i, b in enumerate(rgba) if i % 4 != 3)


def skip_patch(name):
    """A function's entry and the RET that skips it: SKIPS, or the maps."""
    if name in SKIPS:
        return SKIPS[name]
    fmap = os.path.join(ROOT, 'reverse', 'exports', 'eryx', 'function_map.txt')
    for line in open(fmap):
        f = line.split(',')
        if len(f) > 2 and f[2] == name:
            addr = int(f[0], 16)
            break
    else:
        raise SystemExit('no function %s in the map' % name)
    out = subprocess.run([sys.executable, os.path.join(HERE, 'gq.py'), 'call',
                          'disassemble_function', 'address=0x%08x' % addr,
                          'program=ASD-Beyond the walls of Eryx.exe'],
                         capture_output=True, text=True).stdout
    rets = set(re.findall(r'RET( 0x[0-9a-f]+)?\s*$', out, re.M))
    if len(rets) != 1:
        raise SystemExit('%s: not one kind of RET (%s)' % (name, sorted(rets)))
    n = rets.pop().strip()
    n = int(n, 16) if n else 0
    return addr, ('c2%02x%02x' % (n & 0xff, n >> 8)) if n else 'c3'


def original(seconds, skips, path, calls=None):
    subprocess.check_call([sys.executable,
                           os.path.join(HERE, 'agentctl.py'), 'launch'])
    try:
        if calls:
            # Obj_DrawById's arguments, on the frame that reaches SECONDS
            reply = agentctl.send(
                'shim', 'HOOK add addr=417ce0 log=a0,a1,a2,a3,a4,a5 cap=0'
                ' when=absd+45a340>=%r' % (seconds - 1e-6))
            if not reply.startswith('OK'):
                raise SystemExit('HOOK: %s' % reply.strip())
        for name in skips:
            addr, ret = skip_patch(name)
            if calls and name == 'Obj_DrawById':
                # after the 7 bytes the hook moves, so the hook still logs
                addr = 0x00417ce7
            reply = agentctl.send('shim',
                                  'WRITE addr=%x value=%s' % (addr, ret))
            if not reply.startswith('OK'):
                raise SystemExit('WRITE %s: %s' % (name, reply.strip()))
        reply = agentctl.send('shim', 'RUN_TO clock=%r exact' % seconds)
        if not reply.startswith('OK'):
            raise SystemExit('RUN_TO: %s' % reply.strip())
        reply = agentctl.send('shim', 'DUMP path=%s' % path)
        if not reply.startswith('OK'):
            raise SystemExit('DUMP: %s' % reply.strip())
        if calls:
            agentctl.send('shim', 'TRACE path=%s' % calls)
    finally:
        agentctl.send('shim', 'QUIT')


def calls_compare(orig_path, port_path):
    """Obj_DrawById's calls, the original's against the port's."""
    orig = []
    for line in open(orig_path):
        f = dict(w.split('=') for w in line.split() if '=' in w)
        if 'a0' not in f:
            continue
        lo, hi = int(f['a0'], 16), int(f['a1'], 16)
        phase = struct.unpack('<d', struct.pack('<II', lo, hi))[0]
        orig.append((phase,)
                    + tuple(int(f['a%d' % i], 16) for i in range(2, 6)))
    port = [tuple([float(w[0])] + [int(v) for v in w[1:]])
            for w in (line.split() for line in open(port_path)) if w]
    bad = [i for i, (a, b) in enumerate(zip(orig, port))
           if abs(a[0] - b[0]) > 1e-9 or a[1:] != b[1:]]
    print('          object draws: %d in the original, %d in the port,'
          ' %d differ'
          % (len(orig), len(port), len(bad) + abs(len(orig) - len(port))))
    for i in bad[:5]:
        print('            #%d %r against %r' % (i, orig[i], port[i]))
    return len(orig) == len(port) and not bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('seconds', type=float, nargs='+')
    ap.add_argument('--skip', nargs='*', default=UNPORTED)
    ap.add_argument('--out', default=None)
    ap.add_argument('--calls', action='store_true',
                    help='also compare the arguments of the object draws')
    args = ap.parse_args()
    out = args.out or tempfile.mkdtemp(prefix='eryx_framecheck_')
    os.makedirs(out, exist_ok=True)
    worst = 0
    for s in args.seconds:
        tag = ('%g' % s).replace('.', '_')
        op = os.path.join(out, 'frame_%s_orig.rtex' % tag)
        pp = os.path.join(out, 'frame_%s_port.rtex' % tag)
        oc = None
        if args.calls:
            oc = os.path.join(out, 'frame_%s_orig.calls' % tag)
        original(s, args.skip, op, oc)
        w, h, a = rtex(op)
        rc = subprocess.call([PORT_EXE, '--capture=%r,%s' % (s, pp)],
                             cwd=os.path.dirname(PORT_EXE))
        if rc != 0:
            raise SystemExit('the port\'s --capture failed (exit %d)' % rc)
        pw, ph, b = rtex(pp)
        if pw < w or ph < h:
            raise SystemExit('the port\'s %dx%d is smaller than %dx%d'
                             % (pw, ph, w, h))
        b = b''.join(b[y * pw * 4:(y * pw + w) * 4] for y in range(h))
        a, b = rgb(a), rgb(b)
        diff = bytes(min(255, abs(x - y) * 8) for x, y in zip(a, b))
        px = [max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]),
                  abs(a[i + 2] - b[i + 2]))
              for i in range(0, len(a), 3)]
        big = sum(1 for d in px if d > 2)
        print('%8.3f s  %dx%d  %7d differ, %7d by more than 2, largest %3d'
              % (s, w, h, sum(1 for d in px if d), big, max(px)))
        png(os.path.join(out, 'frame_%s_orig.png' % tag), w, h, a)
        png(os.path.join(out, 'frame_%s_port.png' % tag), w, h, b)
        png(os.path.join(out, 'frame_%s_diff.png' % tag), w, h, diff)
        worst = max(worst, big)
        if args.calls and not calls_compare(oc, pp + '.calls'):
            worst = max(worst, 1)
    print('frames in %s' % out)
    print('ALL WITHIN 2' if worst == 0 else 'MISMATCH')
    return 0 if worst == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
