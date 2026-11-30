// Read-only: every reference into an address range, as offsets.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_range_refs.java \
//         START=0045af08 END=0068c620
//
// Prints one line per referenced offset: the offset from START, the
// number of references, the widest operand size seen at the
// referencing instructions, and up to three referencing functions.
// Used to type a large global from its direct uses (CLAUDE.md 7).
// Changes nothing in the database.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.*;
import java.util.*;

public class EryxRangeRefs extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only reads " + EXE);
            return;
        }
        long start = Long.parseLong("@START@", 16);
        long end = Long.parseLong("@END@", 16);
        Address a0 = toAddr(start), a1 = toAddr(end - 1);
        ReferenceManager rm = currentProgram.getReferenceManager();
        Listing listing = currentProgram.getListing();
        TreeMap<Long, int[]> count = new TreeMap<>();
        TreeMap<Long, TreeSet<String>> who = new TreeMap<>();
        AddressIterator it = rm.getReferenceDestinationIterator(
                new AddressSet(a0, a1), true);
        while (it.hasNext()) {
            Address to = it.next();
            long off = to.getOffset() - start;
            for (Reference r : rm.getReferencesTo(to)) {
                Instruction ins = listing.getInstructionAt(r.getFromAddress());
                int size = 0;
                if (ins != null) {
                    for (int i = 0; i < ins.getNumOperands(); i++) {
                        for (Object o : ins.getOpObjects(i)) {
                            if (o instanceof Address
                                    || o instanceof Scalar) {
                                size = Math.max(size,
                                        ins.getOperandType(i) != 0
                                        ? opSize(ins) : 0);
                            }
                        }
                    }
                }
                int[] c = count.computeIfAbsent(off, k -> new int[2]);
                c[0]++;
                c[1] = Math.max(c[1], size);
                Function f = getFunctionContaining(r.getFromAddress());
                String from = f == null ? r.getFromAddress().toString()
                                        : f.getName();
                who.computeIfAbsent(off, k -> new TreeSet<>()).add(from);
            }
        }
        for (Map.Entry<Long, int[]> e : count.entrySet()) {
            TreeSet<String> w = who.get(e.getKey());
            StringBuilder s = new StringBuilder();
            int n = 0;
            for (String x : w) {
                if (n++ == 3) { s.append(" ..."); break; }
                s.append(" ").append(x);
            }
            println(String.format("REF +0x%x n=%d size=%d%s", e.getKey(),
                    e.getValue()[0], e.getValue()[1], s));
        }
        println("offsets " + count.size());
    }

    // The memory operand's width, from the mnemonic's operand text.
    int opSize(Instruction ins) {
        String t = ins.toString();
        if (t.contains("qword")) return 8;
        if (t.contains("dword")) return 4;
        if (t.contains("word")) return 2;
        if (t.contains("byte")) return 1;
        if (t.startsWith("FLD") || t.startsWith("FST") || t.startsWith("FADD")
                || t.startsWith("FSUB") || t.startsWith("FMUL")
                || t.startsWith("FCOM") || t.startsWith("FDIV")) return 8;
        return 4;
    }
}
