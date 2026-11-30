#!/usr/bin/env python3
"""Run a Ghidra script from tools/ghidra/ against the exe, safely.

    py -3.10 tools/run_script.py tools/ghidra/NAME.java [KEY=VALUE ...]

CLAUDE.md 7.1: a script's currentProgram is whatever the Ghidra tool has
active, not what program= names. So this switch_program's first, runs
the script inline, and requires the script's own first output line to
read "program: <the exe>" - a script that ran anywhere else is reported
as a FAILURE, whatever else it printed.

Every script under tools/ghidra/ prints that line first and refuses to
touch a program that is not the exe. KEY=VALUE pairs replace @KEY@ in
the source before it is sent.

PROGRAM overrides the target (the older-machines build, for a
read-only script).
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gq  # noqa: E402

PROGRAM = os.environ.get('PROGRAM', 'ASD-Beyond the walls of Eryx.exe')


def run(path, subs=None):
    with open(path, encoding='ascii') as f:
        code = f.read()
    for k, v in (subs or {}).items():
        code = code.replace('@%s@' % k, v)
    gq.TIMEOUT = 1800
    gq.check()
    gq.call('switch_program', {'program': PROGRAM})
    out = gq.call('run_script_inline', {'program': PROGRAM, 'code': code})
    try:
        d = json.loads(out)
        text = d.get('console_output') or d.get('output') or out
    except (ValueError, AttributeError):
        text = out
    said = re.findall(r'program: ([^\r\n"]*)', text)
    ok = bool(said) and said[0].strip() == PROGRAM
    return ok, text


def main(argv):
    if not argv:
        sys.exit(__doc__)
    subs = dict(a.split('=', 1) for a in argv[1:])
    ok, text = run(argv[0], subs)
    lines = [l for l in text.splitlines() if l.strip()]
    print('\n'.join(lines))
    if not ok:
        print('FAILED: the script did not report running against %r'
              % PROGRAM)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
