#!/usr/bin/env python3
"""Run the stock demo windowed and MUTED, and screenshot it on a schedule.

    py -3.10 tools/rundemo.py [--exe NAME] [--every S] [--until S] [--out DIR]

Runs reverse/patched/run/<exe> (default the exe) - never the release
in reverse/ghidra/ (CLAUDE.md 11). It answers the setup dialog through
window messages: Music UNTICKED, Windowed TICKED, the default
resolution, then Run. The demo is never started with music.

It then saves a PNG of the GL window's client area every S seconds
(default 10) of wall time until S seconds (default 190, past the
demo's 184.5 s end), as DIR/eryx_TTTs.png (default %TEMP%/eryx_run -
rule 14), and closes the demo.

Run it from PowerShell, not the sandboxed Bash: it needs the desktop.
Wall-clock captures are [observed] evidence with roughly a second of
timing slack - the demo has no fixed clock until there is a shim.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import os
import struct
import subprocess
import sys
import tempfile
import time
import zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
RUN = os.path.join(ROOT, 'reverse', 'patched', 'run')
TITLE = ' = Beyond the walls of Eryx. ASD 2007 = '

ID_RUN, ID_MUSIC, ID_WINDOWED = 0x0001, 0x03f3, 0x03f4
BM_SETCHECK, WM_COMMAND, WM_CLOSE = 0x00f1, 0x0111, 0x0010

u32 = ctypes.WinDLL('user32', use_last_error=True)
g32 = ctypes.WinDLL('gdi32', use_last_error=True)
u32.GetDlgItem.restype = wt.HWND
u32.SendMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
u32.GetDC.restype = wt.HDC
g32.CreateCompatibleDC.restype = wt.HDC
g32.CreateCompatibleBitmap.restype = wt.HBITMAP
g32.SelectObject.restype = wt.HGDIOBJ
# 64-bit handles overflow ctypes' default int conversion; declare them.
u32.GetDC.argtypes = [wt.HWND]
u32.ReleaseDC.argtypes = [wt.HWND, wt.HDC]
u32.GetClientRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
u32.ClientToScreen.argtypes = [wt.HWND, ctypes.POINTER(wt.POINT)]
u32.SetForegroundWindow.argtypes = [wt.HWND]
g32.CreateCompatibleDC.argtypes = [wt.HDC]
g32.CreateCompatibleBitmap.argtypes = [wt.HDC, ctypes.c_int, ctypes.c_int]
g32.SelectObject.argtypes = [wt.HDC, wt.HGDIOBJ]
g32.BitBlt.argtypes = [wt.HDC] + [ctypes.c_int] * 4 + [wt.HDC] + \
    [ctypes.c_int] * 2 + [wt.DWORD]
g32.GetDIBits.argtypes = [wt.HDC, wt.HBITMAP, wt.UINT, wt.UINT,
                          ctypes.c_void_p, ctypes.c_void_p, wt.UINT]
g32.DeleteObject.argtypes = [wt.HGDIOBJ]
g32.DeleteDC.argtypes = [wt.HDC]


def windows_of(pid):
    """Top-level visible windows of a process, as (hwnd, title, class)."""
    out = []
    proto = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

    def cb(h, _):
        p = wt.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            t = ctypes.create_unicode_buffer(256)
            c = ctypes.create_unicode_buffer(256)
            u32.GetWindowTextW(h, t, 256)
            u32.GetClassNameW(h, c, 256)
            out.append((h, t.value, c.value))
        return True
    u32.EnumWindows(proto(cb), 0)
    return out


def wait_for(pid, pred, timeout):
    t0 = time.time()
    while time.time() - t0 < timeout:
        for w in windows_of(pid):
            if pred(w):
                return w[0]
        time.sleep(0.1)
    return None


def png(path, w, h, bgra):
    """Write a top-down 32-bit BGRA buffer as an RGB PNG (stdlib only)."""
    rows = bytearray()
    for y in range(h):
        rows.append(0)
        line = bgra[y * w * 4:(y + 1) * w * 4]
        rgb = bytearray(w * 3)
        rgb[0::3] = line[2::4]
        rgb[1::3] = line[1::4]
        rgb[2::3] = line[0::4]
        rows += rgb

    def chunk(k, d):
        c = struct.pack('>I', len(d)) + k + d
        return c + struct.pack('>I', zlib.crc32(k + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(bytes(rows), 6)))
        f.write(chunk(b'IEND', b''))


def grab(hwnd, path):
    """Copy the window's client area from the screen into a PNG."""
    r = wt.RECT()
    u32.GetClientRect(hwnd, ctypes.byref(r))
    pt = wt.POINT(0, 0)
    u32.ClientToScreen(hwnd, ctypes.byref(pt))
    w, h = r.right, r.bottom
    if w <= 0 or h <= 0:
        return False
    sdc = u32.GetDC(None)
    mdc = g32.CreateCompatibleDC(sdc)
    bmp = g32.CreateCompatibleBitmap(sdc, w, h)
    old = g32.SelectObject(mdc, bmp)
    g32.BitBlt(mdc, 0, 0, w, h, sdc, pt.x, pt.y, 0x00CC0020)
    hdr = struct.pack('<IiiHHIIiiII', 40, w, -h, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * h * 4)
    g32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.create_string_buffer(hdr), 0)
    g32.SelectObject(mdc, old)
    g32.DeleteObject(bmp)
    g32.DeleteDC(mdc)
    u32.ReleaseDC(None, sdc)
    png(path, w, h, buf.raw)
    return True


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', default='ASD-Beyond the walls of Eryx.exe')
    ap.add_argument('--every', type=float, default=10.0)
    ap.add_argument('--until', type=float, default=190.0)
    ap.add_argument('--out', default=os.path.join(tempfile.gettempdir(),
                                                  'eryx_run'))
    a = ap.parse_args(argv)
    exe = os.path.join(RUN, a.exe)
    if not os.path.isfile(exe):
        sys.exit('no %s - copy the release into reverse/patched/run/' % exe)
    os.makedirs(a.out, exist_ok=True)

    p = subprocess.Popen([exe], cwd=RUN)
    try:
        dlg = wait_for(p.pid, lambda w: w[2] == '#32770', 20)
        if not dlg:
            sys.exit('the setup dialog did not appear')
        u32.SendMessageW(u32.GetDlgItem(dlg, ID_MUSIC), BM_SETCHECK, 0, 0)
        u32.SendMessageW(u32.GetDlgItem(dlg, ID_WINDOWED), BM_SETCHECK, 1, 0)
        print('dialog: Music off, Windowed on, Run')
        u32.SendMessageW(dlg, WM_COMMAND, ID_RUN, 0)

        win = wait_for(p.pid, lambda w: w[2] == 'OpenGL', 120)
        if not win:
            others = windows_of(p.pid)
            sys.exit('no GL window; windows: %r' % others)
        t0 = time.time()
        print('GL window up')
        n = 0
        while time.time() - t0 < a.until and p.poll() is None:
            target = n * a.every
            while time.time() - t0 < target:
                time.sleep(0.02)
            for w in windows_of(p.pid):
                if w[2] == '#32770' or w[2] == '#32770 (Dialog)':
                    print('message box: %r' % (w[1],))
            u32.SetForegroundWindow(win)
            path = os.path.join(a.out, 'eryx_%03ds.png' % int(target))
            if grab(win, path):
                print('%6.1f s  %s' % (time.time() - t0, path))
            n += 1
        print('exit code' if p.poll() is not None else 'closing',
              p.poll())
    finally:
        if p.poll() is None:
            p.kill()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
