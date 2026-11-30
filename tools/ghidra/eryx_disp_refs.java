// Read-only: every instruction with a constant operand - a displacement
// or an immediate - inside one of the given ranges.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_disp_refs.java \
//         RANGES=1878-18a8,1385bc-1e823c
//
// RANGES is comma-separated hex lo-hi (hi exclusive). Each hit prints
// the address, the function and the instruction. With small ranges
// this finds field uses through a pointer, which reference analysis
// does not record; a hit is a candidate, to be read, not a proof.
// Changes nothing in the database.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.scalar.Scalar;

public class EryxDispRefs extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only reads " + EXE);
            return;
        }
        String[] spec = "@RANGES@".split(",");
        long[] lo = new long[spec.length];
        long[] hi = new long[spec.length];
        for (int i = 0; i < spec.length; i++) {
            String[] p = spec[i].trim().split("-");
            lo[i] = Long.parseLong(p[0], 16);
            hi[i] = Long.parseLong(p[1], 16);
        }
        int hits = 0;
        InstructionIterator it =
                currentProgram.getListing().getInstructions(true);
        while (it.hasNext()) {
            Instruction ins = it.next();
            boolean hit = false;
            for (int op = 0; op < ins.getNumOperands() && !hit; op++) {
                for (Object o : ins.getOpObjects(op)) {
                    if (!(o instanceof Scalar)) {
                        continue;
                    }
                    long v = ((Scalar) o).getUnsignedValue();
                    for (int r = 0; r < lo.length; r++) {
                        if (v >= lo[r] && v < hi[r]) {
                            hit = true;
                        }
                    }
                }
            }
            if (hit) {
                Function f = getFunctionContaining(ins.getAddress());
                println("HIT " + ins.getAddress() + " "
                        + (f == null ? "?" : f.getName()) + "  " + ins);
                hits++;
            }
        }
        println("hits " + hits);
    }
}
