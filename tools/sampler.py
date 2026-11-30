"""Where the port's frame time goes: a sampling profiler and the frame log.

    <a 32-bit python.exe> tools/sampler.py SECONDS
        [--from S] [--to S] [--top N] [--every MS] [--exe PATH]
    py -3.10 tools/sampler.py --frames FILE.frames [--from S] [--to S]

Runs the port's Release build with --capture=SECONDS,FILE --profile (no
dialog, no music, no focus taken) and, while it runs, stops its main
thread every MS milliseconds (default 1), reads its instruction pointer
and walks its stack (dbghelp StackWalk64, the build's PDB), and lets it
go on. Then it keeps the samples taken during frames whose g_demoTime
lies in [from, to] - read from FILE.frames, whose times are
QueryPerformanceCounter seconds, the clock time.perf_counter reads - and
prints the functions by self time (where the CPU was) and by inclusive
time (on the stack), and the frame log's averages over the same frames:
gl1's counts and the profile's milliseconds (src/eryx/core/profile.h).
Sampling slows the run several times over: its shares count, not its
milliseconds; --frames on a capture made without it gives those.

It must run under a 32-bit Python, as the port is 32-bit. --frames only
summarises a frame log, under any Python. docs/subsystems/port.txt 3.2.
"""
import argparse
import bisect
import collections
import ctypes
import os
import struct
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes as wt

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
EXE = os.path.join(ROOT, 'build', 'eryx', 'Release', 'eryx.exe')


def frames_read(path):
    """The frame log: its column names and rows of floats."""
    with open(path) as f:
        head = f.readline().strip().split(',')
        rows = [[float(v) for v in line.split(',')]
                for line in f if line.strip()]
    return head, rows


def frames_report(path, lo, hi):
    """Print the averages of the frames in [lo, hi]; return those frames."""
    head, rows = frames_read(path)
    win = [r for r in rows if lo <= r[0] <= hi]
    if not win:
        print('no frames between %.1f and %.1f s' % (lo, hi))
        return []
    n = len(win)
    col = dict((name, i) for i, name in enumerate(head))

    def avg(name):
        return sum(r[col[name]] for r in win) / n

    frame = sum((r[2] - r[1]) * 1000.0 for r in win) / n
    worst = max((r[2] - r[1]) * 1000.0 for r in win)
    print('frames %d, g_demoTime %.2f - %.2f s: App_Frame %.2f ms a frame,'
          ' worst %.2f ms' % (n, win[0][0], win[-1][0], frame, worst))
    state = (avg('draws') - avg('by_key') - avg('by_matrices')
             - avg('by_submit'))
    print('  gl1 a frame: %.0f vertices, %.0f glEnd, %.0f drawn, %.0f draws'
          ' (flushed: %.0f state key, %.0f matrices full, %.0f frame end,'
          ' %.0f state calls)'
          % (avg('vertices'), avg('ends'), avg('drawn'), avg('draws'),
             avg('by_key'), avg('by_matrices'), avg('by_submit'), state))
    print('  ms a frame: glEnd %.2f (its flushes %.2f), cubes %.2f,'
          ' objects %.2f' % (avg('end_ms'), avg('flush_ms'),
                             avg('cubes_ms'), avg('objects_ms')))
    ids = sorted(((avg('id%d_ms' % i), i) for i in range(26)), reverse=True)
    print('  objects by id (ms a frame): ' +
          ', '.join('%d %.2f' % (i, v) for v, i in ids if v >= 0.01))
    return win


# The sampler: Win32 and dbghelp through ctypes, 32-bit only.

class ADDRESS64(ctypes.Structure):
    _fields_ = [('Offset', ctypes.c_uint64), ('Segment', wt.WORD),
                ('Mode', ctypes.c_int)]


class STACKFRAME64(ctypes.Structure):
    _fields_ = [('AddrPC', ADDRESS64), ('AddrReturn', ADDRESS64),
                ('AddrFrame', ADDRESS64), ('AddrStack', ADDRESS64),
                ('AddrBStore', ADDRESS64),
                ('FuncTableEntry', ctypes.c_void_p),
                ('Params', ctypes.c_uint64 * 4), ('Far', wt.BOOL),
                ('Virtual', wt.BOOL), ('Reserved', ctypes.c_uint64 * 3),
                ('KdHelp', ctypes.c_byte * 256)]


class SYMBOL_INFO(ctypes.Structure):
    _fields_ = [('SizeOfStruct', wt.ULONG), ('TypeIndex', wt.ULONG),
                ('Reserved', ctypes.c_uint64 * 2), ('Index', wt.ULONG),
                ('Size', wt.ULONG), ('ModBase', ctypes.c_uint64),
                ('Flags', wt.ULONG), ('Value', ctypes.c_uint64),
                ('Address', ctypes.c_uint64), ('Register', wt.ULONG),
                ('Scope', wt.ULONG), ('Tag', wt.ULONG),
                ('NameLen', wt.ULONG), ('MaxNameLen', wt.ULONG),
                ('Name', ctypes.c_char * 256)]


class THREADENTRY32(ctypes.Structure):
    _fields_ = [('dwSize', wt.DWORD), ('cntUsage', wt.DWORD),
                ('th32ThreadID', wt.DWORD),
                ('th32OwnerProcessID', wt.DWORD), ('tpBasePri', wt.LONG),
                ('tpDeltaPri', wt.LONG), ('dwFlags', wt.DWORD)]


class MODULEINFO(ctypes.Structure):
    _fields_ = [('lpBaseOfDll', ctypes.c_void_p),
                ('SizeOfImage', wt.DWORD), ('EntryPoint', ctypes.c_void_p)]


CONTEXT_FULL = 0x10007
CONTEXT_SIZE = 716          # the x86 CONTEXT
OFF_EBP, OFF_EIP, OFF_ESP = 0xb4, 0xb8, 0xc4


def main_thread(k32, pid):
    """The process's first thread: WinMain's."""
    snap = k32.CreateToolhelp32Snapshot(0x4, 0)
    te = THREADENTRY32()
    te.dwSize = ctypes.sizeof(te)
    tid = None
    ok = k32.Thread32First(snap, ctypes.byref(te))
    while ok:
        if te.th32OwnerProcessID == pid:
            tid = te.th32ThreadID
            break
        ok = k32.Thread32Next(snap, ctypes.byref(te))
    k32.CloseHandle(snap)
    return tid


def modules(proc):
    """(base, end, name) of every module loaded now."""
    psapi = ctypes.WinDLL('psapi')
    arr = (ctypes.c_void_p * 1024)()
    need = wt.DWORD()
    psapi.EnumProcessModules(proc, arr, ctypes.sizeof(arr),
                             ctypes.byref(need))
    out = []
    for h in arr[:need.value // ctypes.sizeof(ctypes.c_void_p)]:
        mi = MODULEINFO()
        name = ctypes.create_unicode_buffer(260)
        psapi.GetModuleInformation(proc, ctypes.c_void_p(h), ctypes.byref(mi),
                                   ctypes.sizeof(mi))
        psapi.GetModuleBaseNameW(proc, ctypes.c_void_p(h), name, 260)
        out.append((mi.lpBaseOfDll, mi.lpBaseOfDll + mi.SizeOfImage,
                    name.value))
    return sorted(out)


def apis():
    """kernel32, dbghelp and winmm, with the signatures used here."""
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    dbg = ctypes.WinDLL('dbghelp')
    k32.OpenThread.restype = wt.HANDLE
    k32.OpenProcess.restype = wt.HANDLE
    k32.CreateToolhelp32Snapshot.restype = wt.HANDLE
    dbg.StackWalk64.argtypes = [wt.DWORD, wt.HANDLE, wt.HANDLE,
                                ctypes.POINTER(STACKFRAME64),
                                ctypes.c_void_p, ctypes.c_void_p,
                                ctypes.c_void_p, ctypes.c_void_p,
                                ctypes.c_void_p]
    dbg.SymFromAddr.argtypes = [wt.HANDLE, ctypes.c_uint64,
                                ctypes.POINTER(ctypes.c_uint64),
                                ctypes.POINTER(SYMBOL_INFO)]
    dbg.SymInitialize.argtypes = [wt.HANDLE, ctypes.c_char_p, wt.BOOL]
    return k32, dbg, ctypes.WinDLL('winmm')


def walk(k32, dbg, proc, thread, ctx, ctxp):
    """The stopped thread's stack, innermost first."""
    base = ctypes.addressof(ctx)
    table = ctypes.cast(dbg.SymFunctionTableAccess64, ctypes.c_void_p)
    modbase = ctypes.cast(dbg.SymGetModuleBase64, ctypes.c_void_p)
    struct.pack_into('<I', ctx, ctxp - base, CONTEXT_FULL)
    if not k32.GetThreadContext(thread, ctypes.c_void_p(ctxp)):
        return []
    ebp, eip, esp = (struct.unpack_from('<I', ctx, ctxp - base + o)[0]
                     for o in (OFF_EBP, OFF_EIP, OFF_ESP))
    sf = STACKFRAME64()
    sf.AddrPC.Offset, sf.AddrPC.Mode = eip, 3
    sf.AddrFrame.Offset, sf.AddrFrame.Mode = ebp, 3
    sf.AddrStack.Offset, sf.AddrStack.Mode = esp, 3
    pcs = []
    for _ in range(48):
        if not dbg.StackWalk64(0x014c, proc, thread, ctypes.byref(sf),
                               ctypes.c_void_p(ctxp), None, table, modbase,
                               None):
            break
        if sf.AddrPC.Offset == 0:
            break
        pcs.append(sf.AddrPC.Offset)
    return pcs


def sample(args):
    if struct.calcsize('P') != 4:
        raise SystemExit('run this under a 32-bit Python (see the header)')
    k32, dbg, winmm = apis()
    out = os.path.join(tempfile.gettempdir(),
                       'eryx_sample_%d.rtex' % os.getpid())
    frames = out + '.frames'
    exe = os.path.abspath(args.exe)
    child = subprocess.Popen([exe, '--capture=%s,%s' % (args.seconds, out),
                              '--profile'], cwd=os.path.dirname(exe))
    # the first frame line: the GL driver and every DLL are loaded by then
    while child.poll() is None and (not os.path.exists(frames)
                                    or os.path.getsize(frames) < 400):
        time.sleep(0.05)
    proc = k32.OpenProcess(0x0410 | 0x0008, False, child.pid)
    thread = k32.OpenThread(0x0002 | 0x0008 | 0x0040, False,
                            main_thread(k32, child.pid))
    dbg.SymSetOptions(0x2 | 0x4 | 0x10)
    dbg.SymInitialize(proc, os.path.dirname(exe).encode(), True)
    mods = modules(proc)
    ctx = ctypes.create_string_buffer(CONTEXT_SIZE + 16)
    ctxp = ctypes.addressof(ctx) + (-ctypes.addressof(ctx)) % 16
    samples = []
    winmm.timeBeginPeriod(1)
    try:
        while child.poll() is None:
            if k32.SuspendThread(thread) != 0xffffffff:
                pcs = walk(k32, dbg, proc, thread, ctx, ctxp)
                t = time.perf_counter()
                k32.ResumeThread(thread)
                if pcs:
                    samples.append((t, pcs))
            time.sleep(args.every / 1000.0)
    finally:
        winmm.timeEndPeriod(1)
    names = {}
    sym = SYMBOL_INFO()
    ours = os.path.basename(exe).lower()

    def name_of(pc):
        if pc in names:
            return names[pc]
        i = bisect.bisect_right(mods, (pc, float('inf'), '')) - 1
        inside = i >= 0 and mods[i][0] <= pc < mods[i][1]
        mod = mods[i][2] if inside else '?'
        sym.SizeOfStruct = ctypes.sizeof(SYMBOL_INFO) - 256
        sym.MaxNameLen = 255
        disp = ctypes.c_uint64()
        n = mod
        if mod.lower() == ours and dbg.SymFromAddr(proc, pc,
                                                   ctypes.byref(disp),
                                                   ctypes.byref(sym)):
            n = sym.Name.decode(errors='replace')
        names[pc] = n
        return n

    win = frames_report(frames, args.lo, args.hi)
    spans = sorted((r[1], r[2]) for r in win)
    starts = [s[0] for s in spans]

    def in_window(t):
        i = bisect.bisect_right(starts, t) - 1
        return i >= 0 and t <= spans[i][1]

    kept = [pcs for t, pcs in samples if in_window(t)]
    print('\nsamples: %d taken, %d in the window' % (len(samples), len(kept)))
    if not kept:
        return 1
    selfc, incl = collections.Counter(), collections.Counter()
    for pcs in kept:
        selfc[name_of(pcs[0])] += 1
        for n in set(name_of(pc) for pc in pcs):
            incl[n] += 1
    total = float(len(kept))
    print('\nself (where the CPU was):')
    for n, c in selfc.most_common(args.top):
        print('  %5.1f%%  %s' % (100.0 * c / total, n))
    print('\ninclusive (on the stack):')
    for n, c in incl.most_common(args.top):
        print('  %5.1f%%  %s' % (100.0 * c / total, n))
    return 0


def main():
    ap = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('seconds', nargs='?', type=float)
    ap.add_argument('--frames', help='only summarise this frame log')
    ap.add_argument('--from', dest='lo', type=float, default=0.0)
    ap.add_argument('--to', dest='hi', type=float, default=1e9)
    ap.add_argument('--top', type=int, default=30)
    ap.add_argument('--every', type=float, default=1.0,
                    help='milliseconds between samples')
    ap.add_argument('--exe', default=EXE)
    args = ap.parse_args()
    if args.frames:
        frames_report(args.frames, args.lo, args.hi)
        return 0
    if args.seconds is None:
        ap.error('SECONDS or --frames')
    return sample(args)


if __name__ == '__main__':
    sys.exit(main())
