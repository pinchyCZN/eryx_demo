// Read-only: every machine-named function (FUN_...), one line each.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_unnamed.java
//
// Prints address, size, the number of callers, up to three named
// callers (or "-"), up to two named callees, and up to two strings it
// references - enough to sort the unnamed code by owner (the demo, the
// CRT, a library) before reading any of it. Changes nothing.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.StringDataInstance;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class EryxUnnamed extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    static boolean machine(String n) {
        return n.startsWith("FUN_");
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only reads " + EXE);
            return;
        }
        Listing listing = currentProgram.getListing();
        ReferenceManager rm = currentProgram.getReferenceManager();
        FunctionIterator it =
                currentProgram.getFunctionManager().getFunctions(true);
        int n = 0;
        while (it.hasNext()) {
            Function f = it.next();
            if (!machine(f.getName())) {
                continue;
            }
            n++;
            Set<Function> callers = f.getCallingFunctions(monitor);
            List<String> named = new ArrayList<>();
            for (Function c : callers) {
                if (!machine(c.getName()) && named.size() < 3) {
                    named.add(c.getName());
                }
            }
            List<String> callees = new ArrayList<>();
            for (Function c : f.getCalledFunctions(monitor)) {
                if (!machine(c.getName()) && callees.size() < 2) {
                    callees.add(c.getName());
                }
            }
            List<String> strs = new ArrayList<>();
            for (Address a : f.getBody().getAddresses(true)) {
                for (Reference r : rm.getReferencesFrom(a)) {
                    Data d = listing.getDataAt(r.getToAddress());
                    if (d != null && d.hasStringValue() && strs.size() < 2) {
                        String s = String.valueOf(d.getValue());
                        strs.add("\"" + (s.length() > 24 ? s.substring(0, 24)
                                : s) + "\"");
                    }
                }
                if (strs.size() >= 2) {
                    break;
                }
            }
            println(String.format("FN %s %5d c=%d by=%s calls=%s str=%s",
                    f.getEntryPoint(), f.getBody().getNumAddresses(),
                    callers.size(), named.isEmpty() ? "-"
                    : String.join(",", named),
                    callees.isEmpty() ? "-" : String.join(",", callees),
                    strs.isEmpty() ? "-" : String.join(",", strs)));
        }
        println("unnamed " + n);
    }
}
