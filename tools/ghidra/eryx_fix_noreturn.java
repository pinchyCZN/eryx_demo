// Repairs the damage of a function wrongly marked no-return: every call
// to it had its fall-through left undisassembled, so the code after the
// call was missing from its caller and from the decompile.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_fix_noreturn.java \
//         TARGETS=0043356a,0043357d,00433dd6
//
// For each call to a TARGET: clear any flow override on the call,
// disassemble from the instruction after it if that is undefined, and
// fix the containing function's body. Prints counts. The targets must
// already be marked returning (set_function_no_return false). _free
// (0x0043356a, a thunk of 0x0043357d) was marked no-return by
// analysis; it returns.

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class EryxFixNoreturn extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        Listing listing = currentProgram.getListing();
        ReferenceManager rm = currentProgram.getReferenceManager();
        int calls = 0, overrides = 0, disasm = 0;
        Set<Function> touched = new HashSet<>();
        for (String t : "@TARGETS@".split(",")) {
            Address target = toAddr(Long.parseLong(t.trim(), 16));
            Function tf = getFunctionAt(target);
            if (tf != null && tf.hasNoReturn()) {
                println("still no-return: " + target + " - clear it first");
                return;
            }
            for (Reference r : rm.getReferencesTo(target)) {
                if (!r.getReferenceType().isCall()) {
                    continue;
                }
                Instruction ins = listing.getInstructionAt(r.getFromAddress());
                if (ins == null) {
                    continue;
                }
                calls++;
                if (ins.getFlowOverride() != FlowOverride.NONE) {
                    ins.setFlowOverride(FlowOverride.NONE);
                    overrides++;
                }
                Address next = ins.getMaxAddress().next();
                if (next != null && listing.getInstructionAt(next) == null
                        && listing.getDefinedDataAt(next) == null) {
                    DisassembleCommand cmd = new DisassembleCommand(next,
                            null, true);
                    if (cmd.applyTo(currentProgram, monitor)) {
                        disasm++;
                    }
                }
                Function f = getFunctionContaining(ins.getAddress());
                if (f != null) {
                    touched.add(f);
                }
            }
        }
        int fixed = 0;
        for (Function f : touched) {
            if (CreateFunctionCmd.fixupFunctionBody(currentProgram, f,
                    monitor)) {
                fixed++;
            }
        }
        println("calls " + calls + ", overrides cleared " + overrides
                + ", fall-throughs disassembled " + disasm + ", functions "
                + touched.size() + " (" + fixed + " bodies fixed)");
    }
}
