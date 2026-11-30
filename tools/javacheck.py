#!/usr/bin/env python3
"""Compile tools/ghidra/*.java locally, to see the compiler's errors.

    py -3.10 tools/javacheck.py                    every script
    py -3.10 tools/javacheck.py tools/ghidra/X.java

Ghidra's inline-script runner reports a script that fails to compile
only as "The class could not be found" - the javac message is lost. A
FlatProgramAPI method name reused for a helper (find, getData, ...) is
the usual cause, and it is invisible from inside Ghidra. This compiles
each script against the installed Ghidra's jars into %TEMP% and prints
javac's own output. Nothing touches the database.

GHIDRA_INSTALL names the Ghidra installation (required) and JAVAC a
JDK 21 javac (default: javac on the path).
"""
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
GHIDRA = os.environ.get('GHIDRA_INSTALL', '')
JAVAC = os.environ.get('JAVAC') or shutil.which('javac') or 'javac'


def classpath():
    jars = []
    for sub in ('Framework', 'Features', 'Processors'):
        jars += glob.glob(os.path.join(GHIDRA, 'Ghidra', sub, '*', 'lib',
                                       '*.jar'))
    return os.pathsep.join(jars)


def check(path, cp, out):
    with open(path, encoding='ascii') as f:
        src = f.read()
    m = re.search(r'public\s+class\s+(\w+)', src)
    if not m:
        return False, 'no public class'
    work = os.path.join(out, m.group(1))
    os.makedirs(work, exist_ok=True)
    dst = os.path.join(work, m.group(1) + '.java')
    shutil.copyfile(path, dst)
    r = subprocess.run([JAVAC, '-nowarn', '-proc:none', '-d', work,
                        '-cp', cp, dst], capture_output=True, text=True)
    return r.returncode == 0, (r.stdout + r.stderr).strip()


def main(argv):
    files = argv or sorted(glob.glob(os.path.join(ROOT, 'tools', 'ghidra',
                                                  '*.java')))
    if not GHIDRA:
        sys.exit('set GHIDRA_INSTALL to the Ghidra installation folder')
    cp = classpath()
    if not cp:
        sys.exit('no Ghidra jars under %s - set GHIDRA_INSTALL' % GHIDRA)
    out = tempfile.mkdtemp(prefix='eryx_javacheck_')
    bad = 0
    for f in files:
        ok, msg = check(f, cp, out)
        print('%-40s %s' % (os.path.basename(f), 'ok' if ok else 'FAILED'))
        if not ok:
            print(msg)
            bad += 1
    shutil.rmtree(out, ignore_errors=True)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
