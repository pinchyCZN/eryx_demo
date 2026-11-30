#!/usr/bin/env python3
"""Start the Ghidra MCP bridge bound to the eryx project, and nothing else.

    py -3.10 tools/ghidra_mcp_guard.py BRIDGE [bridge args]   (.mcp.json)
    py -3.10 tools/ghidra_mcp_guard.py BRIDGE --check         who it would use

BRIDGE is the path to bridge_mcp_ghidra.py. CLAUDE.md 2.1 says why.

A PORT DOES NOT IDENTIFY A GHIDRA PROJECT. Each Ghidra takes the first
free port from 8089 up, so launch order decides which project answers
where. On this machine the bridge's Unix-socket discovery finds nothing,
so a stock bridge falls back to 8089 - whichever project started first -
and a write sent there lands in somebody else's database.

So this loads the bridge as a module and, before its main() runs:

  - sets GHIDRA_MCP_URL to the port currently reporting project eryx,
    or to a dead port if none does, so the bridge's own fallback to
    8089 can never be taken;
  - replaces its tcp_request so EVERY request is sent to whichever port
    reports eryx at that moment - re-checked at most every RECHECK
    seconds - whatever URL the bridge thinks it is connected to. A
    Ghidra closed and reopened in a different order is followed; no
    eryx anywhere is a refused call, never a fallback;
  - filters its Unix-socket discovery to eryx, so connect_instance and
    list_instances cannot reach another project by that route either.

connect_instance is therefore harmless: whatever it is asked for, it
can only ever reach eryx.

The program inside the project is a separate selector, and the bridge
enforces it with GHIDRA_MCP_REQUIRE_PROGRAM_SELECTORS=all (rule 2.2).
"""
import http.client
import importlib.util
import json
import os
import sys
import threading
import time

EXPECT_PROJECT = 'eryx'
PORTS = range(8089, 8105)
# Nothing listens here; a request to it fails at once. Used when no
# Ghidra reports eryx, so the bridge has no live URL to fall back on.
DEAD_URL = 'http://127.0.0.1:9'
RECHECK = 2.0

_lock = threading.Lock()
_cache = {'url': None, 'at': 0.0}


def _log(msg):
    sys.stderr.write('ghidra_mcp_guard: %s\n' % msg)
    sys.stderr.flush()


def _probe(port):
    """The project name a port reports, or None."""
    try:
        c = http.client.HTTPConnection('127.0.0.1', port, timeout=1.0)
        try:
            c.request('GET', '/mcp/instance_info')
            r = c.getresponse()
            if r.status != 200:
                return None
            d = json.loads(r.read().decode('utf-8', 'replace'))
        finally:
            c.close()
    except Exception:
        return None
    if isinstance(d, dict) and isinstance(d.get('data'), dict):
        d = d['data']
    return d.get('project') if isinstance(d, dict) else None


def scan():
    """(url of eryx or None, [(port, project), ...] of everything seen)."""
    seen = []
    found = None
    for port in PORTS:
        p = _probe(port)
        if p is None:
            continue
        seen.append((port, p))
        if p == EXPECT_PROJECT and found is None:
            found = 'http://127.0.0.1:%d' % port
    return found, seen


def resolve():
    """eryx's URL now. Re-verified every RECHECK s; rescanned on change."""
    with _lock:
        url, at = _cache['url'], _cache['at']
        if url and time.time() - at < RECHECK:
            return url
        if url and _probe(int(url.rsplit(':', 1)[1])) == EXPECT_PROJECT:
            _cache['at'] = time.time()
            return url
        found, seen = scan()
        if found != url:
            _log('eryx is now at %s (seen: %s)' % (found, seen))
        _cache['url'], _cache['at'] = found, time.time()
        if not found:
            raise ConnectionError(
                'REFUSED: no Ghidra reports project %r (seen: %s). Open the '
                'eryx project in Ghidra; this bridge will not talk to any '
                'other.' % (EXPECT_PROJECT,
                            ', '.join('%d=%s' % s for s in seen) or 'none'))
        return found


def load_bridge(path):
    spec = importlib.util.spec_from_file_location('bridge_mcp_ghidra', path)
    mod = importlib.util.module_from_spec(spec)
    sys.modules['bridge_mcp_ghidra'] = mod
    spec.loader.exec_module(mod)
    return mod


def guard(b):
    orig_tcp = b.tcp_request
    orig_discover = b.discover_instances

    def tcp_request(base_url, method, endpoint, *a, **kw):
        url = resolve()
        b._active_tcp = url
        return orig_tcp(url, method, endpoint, *a, **kw)

    def discover_instances():
        return [i for i in orig_discover()
                if i.get('project') == EXPECT_PROJECT]

    b.tcp_request = tcp_request
    b.discover_instances = discover_instances


def main(argv):
    if not argv:
        sys.exit(__doc__)
    bridge, rest = argv[0], argv[1:]

    found, seen = scan()
    if '--check' in rest:
        for port, p in seen:
            print('%d  %-20s %s' % (port, p,
                                    '<- used' if p == EXPECT_PROJECT else
                                    'refused'))
        print('bind     %s' % (found or 'NONE - every call will be refused'))
        return 0 if found else 1

    os.environ['GHIDRA_MCP_URL'] = found or DEAD_URL
    _cache['url'], _cache['at'] = found, time.time()
    _log('project %r at %s; also seen: %s' % (
        EXPECT_PROJECT, found or 'NOT RUNNING',
        ', '.join('%d=%s' % s for s in seen if s[1] != EXPECT_PROJECT)
        or 'none'))

    b = load_bridge(bridge)
    guard(b)
    sys.argv = [bridge] + rest
    b.main()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
