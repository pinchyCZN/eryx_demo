// Folds split-off function fragments back into their parents.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_fix_fragments.java \
//         PAIRS=004017be:00401720,0042324e:00423240
//
// For each FRAGMENT:PARENT pair: delete the fragment's function, clear
// the flow override on every jump into it, store a call-typed jump
// reference as a jump, and regrow the parent's body.
//
// IT HOLDS ONLY FOR A FRAGMENT THE PARENT FALLS INTO (Jpeg_Init's body,
// 0x0042324e). A fragment the parent reaches by a jmp - the code after
// an MSVC in-function catch block, resumed through "mov eax,
// continuation; ret" - is rebuilt by the Shared Return Calls analyzer,
// override and function both, the next time the area is analysed. Those
// keep their function and the name <parent>_part (library_names.tsv).

import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;

public class EryxFixFragments extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        Listing listing = currentProgram.getListing();
        for (String pair : "@PAIRS@".split(",")) {
            String[] p = pair.trim().split(":");
            Address frag = toAddr(Long.parseLong(p[0], 16));
            Address par = toAddr(Long.parseLong(p[1], 16));
            Function pf = getFunctionAt(par);
            if (pf == null) {
                println("no parent at " + par);
                continue;
            }
            Function ff = getFunctionAt(frag);
            String was = ff == null ? "-" : ff.getName();
            if (ff != null) {
                removeFunction(ff);
            }
            int cleared = 0, retyped = 0;
            ReferenceManager rm = currentProgram.getReferenceManager();
            for (Reference r : getReferencesTo(frag)) {
                Instruction ins = listing.getInstructionAt(r.getFromAddress());
                if (ins == null) {
                    continue;
                }
                if (ins.getFlowOverride() != FlowOverride.NONE) {
                    ins.setFlowOverride(FlowOverride.NONE);
                    cleared++;
                }
                // A jmp whose stored reference says CALL makes the
                // analyzer recreate the fragment; store it as a jump.
                FlowType ft = ins.getFlowType();
                if (ft.isJump() && r.getReferenceType().isCall()) {
                    rm.delete(r);
                    rm.addMemoryReference(ins.getAddress(), frag,
                            ft.isConditional() ? RefType.CONDITIONAL_JUMP
                                               : RefType.UNCONDITIONAL_JUMP,
                            SourceType.USER_DEFINED, r.getOperandIndex());
                    retyped++;
                }
            }
            CreateFunctionCmd.fixupFunctionBody(currentProgram, pf, monitor);
            pf = getFunctionAt(par);
            println(frag + " (" + was + ") -> " + pf.getName() + " body "
                    + pf.getBody().getMinAddress() + "-"
                    + pf.getBody().getMaxAddress() + ", overrides cleared "
                    + cleared + ", retyped " + retyped
                    + (pf.getBody().contains(frag) ? "" : "  NOT FOLDED"));
        }
    }
}
