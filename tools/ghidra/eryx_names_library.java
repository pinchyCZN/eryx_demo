// Owner tags and names for the code that is not the demo's: the C++
// standard library, the CRT, exception funclets, the JPEG decoder, the
// .3ds reader and its maths - from tools/ghidra/library_names.tsv.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_names_library.java \
//         TSV=<this repository>/tools/ghidra/library_names.tsv
//
// THE OWNER of every function listed in the table (CLAUDE.md 7.2), and
// of the LIB_* function tags. Each row is ADDR, GROUP, NAME, EVIDENCE,
// tab-separated. Every row gets the tag LIB_<GROUP> (DEMO and UNKNOWN
// rows get none); a row with a NAME renames the function if its name
// is still FUN_..., its maybe_ form, or the NAME itself. EVIDENCE goes
// into the plate comment of a named row only.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
import java.io.*;
import java.nio.charset.StandardCharsets;

public class EryxNamesLibrary extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        int tagged = 0, renamed = 0, same = 0, kept = 0, missing = 0;
        BufferedReader in = new BufferedReader(new InputStreamReader(
                new FileInputStream("@TSV@"), StandardCharsets.US_ASCII));
        String line;
        while ((line = in.readLine()) != null) {
            if (line.isEmpty() || line.startsWith("#")) {
                continue;
            }
            String[] c = line.split("\t", -1);
            if (c.length < 2) {
                continue;
            }
            Function f = getFunctionAt(toAddr(Long.parseLong(c[0], 16)));
            if (f == null) {
                missing++;
                continue;
            }
            String group = c[1].trim();
            for (FunctionTag t : f.getTags()) {
                if (t.getName().startsWith("LIB_")
                        && !t.getName().equals("LIB_" + group)) {
                    f.removeTag(t.getName());
                }
            }
            if (!group.equals("DEMO") && !group.equals("UNKNOWN")) {
                f.addTag("LIB_" + group);
                tagged++;
            }
            String want = c.length > 2 ? c[2].trim() : "";
            if (want.isEmpty()) {
                continue;
            }
            String cur = f.getName();
            if (cur.equals(want)) {
                same++;
            } else if (cur.startsWith("FUN_") || cur.equals("maybe_" + want)) {
                f.setName(want, SourceType.USER_DEFINED);
                renamed++;
            } else {
                println("kept " + f.getEntryPoint() + " " + cur
                        + " (wanted " + want + ")");
                kept++;
                continue;
            }
            if (c.length > 3 && !c[3].trim().isEmpty()) {
                setPlateComment(f.getEntryPoint(), group.equals("DEMO")
                        ? c[3].trim()
                        : "Library " + group + " (not the demo's code): "
                          + c[3].trim());
            }
        }
        in.close();
        println("tagged " + tagged + ", renamed " + renamed + ", already named "
                + same + ", kept " + kept + ", no function " + missing);
    }
}
