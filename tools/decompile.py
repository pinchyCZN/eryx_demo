"""Decompile one function to a file, with a long timeout.

    py -3.10 tools/decompile.py ADDR [OUT]

The bridge's decompile_function gives up after 120 seconds over HTTP;
a large function can need about 90 seconds of
decompiler time and returns 124 KB of C. This runs Ghidra's
DecompInterface from an inline script with a 25-minute limit and a
512 MB payload, and writes the C to OUT (default: %TEMP%/eryx_ADDR.c -
rule 14, scratch output stays out of the repository). Read-only: it
changes nothing in the database.

The decompiler drops the operand of an x87 call such as _CIsin or
_CIcos - the argument travels on the FPU stack - so check those in
the disassembly.
"""
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gq  # noqa: E402

PROGRAM = os.environ.get('PROGRAM', 'ASD-Beyond the walls of Eryx.exe')

CODE = r'''
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import java.io.*;
public class EryxDecompile extends GhidraScript {
  public void run() throws Exception {
    println("program: " + currentProgram.getName());
    Function f = getFunctionAt(toAddr(ADDRL));
    if (f == null) { println("HIT no function at ADDRL"); return; }
    DecompInterface d = new DecompInterface();
    DecompileOptions o = new DecompileOptions();
    o.setMaxPayloadMBytes(512);
    o.setMaxInstructions(400000);
    d.setOptions(o);
    d.openProgram(currentProgram);
    long t0 = System.currentTimeMillis();
    DecompileResults r = d.decompileFunction(f, 1500, monitor);
    String c = r.decompileCompleted()
        ? r.getDecompiledFunction().getC()
        : ("FAILED " + r.getErrorMessage());
    PrintWriter w = new PrintWriter(new FileWriter("OUT"));
    w.print(c); w.close();
    long ms = System.currentTimeMillis() - t0;
    println("HIT " + f.getName(true) + " " + ms + " ms, "
            + c.length() + " chars");
  }
}
'''


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    addr = int(argv[0], 16)
    if len(argv) > 1:
        out = argv[1]
    else:
        out = os.path.join(tempfile.gettempdir(), 'eryx_%08x.c' % addr)
    out = os.path.abspath(out).replace('\\', '/')
    gq.TIMEOUT = 1800
    gq.check()
    code = CODE.replace('ADDRL', '0x%08xL' % addr).replace('OUT', out)
    # CLAUDE.md 7.1: the selector does not reach a script, so switch
    # first and check what the script says it ran against.
    gq.call('switch_program', {'program': PROGRAM})
    r = gq.call('run_script_inline', {'program': PROGRAM, 'code': code})
    said = re.findall(r'program: ([^"\\\r\n]*)', str(r))
    if not said or said[0].strip() != PROGRAM:
        print('FAILED: ran against %r, not %r'
              % (said[0] if said else None, PROGRAM))
        return 1
    hit = re.findall(r'HIT ([^"\\\r\n]*)', str(r))
    print(hit[0].strip() if hit else str(r)[-800:])
    print('wrote %s' % out)
    return 0 if hit and 'no function' not in hit[0] else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
