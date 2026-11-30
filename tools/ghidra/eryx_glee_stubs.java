// The GL extension loader's lazy stubs and the pointers they fill.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_glee_stubs.java
//
// Every extension entry point is a pointer in .data that starts out
// holding the address of its stub. The stub is
//
//     push  "glName"
//     call  [wglGetProcAddress]        ; IAT 0x00444144
//     test  eax, eax / jz out
//     mov   [pointer], eax             ; A3 imm32
//     jmp eax  (or re-push the args and call eax)
//
// For each stub in 0x0041b000 - 0x0041f7f0: disassemble it, make it a
// function named GLee_Lazy_<name> tagged LIB_GLEXT, and label the
// pointer g_pfn_<name>. OWNER of those stubs and pointers, except a
// stub that already has a chosen name (eryx_names_framework.java and
// library_names.tsv own five). Then prints every pointer that code
// outside the stubs reads - the extensions the demo really calls.

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.data.PointerDataType;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.Memory;
import ghidra.program.model.symbol.*;
import java.util.*;

public class EryxGleeStubs extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";
    static final long LO = 0x0041b000L, HI = 0x0041f7f0L;
    static final byte[] CALL_GPA = {(byte) 0xff, 0x15, 0x44, 0x41, 0x44, 0x00};

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        Memory mem = currentProgram.getMemory();
        Listing listing = currentProgram.getListing();
        int stubs = 0, made = 0, named = 0, kept = 0, ptrs = 0;
        List<Address[]> pairs = new ArrayList<>();
        for (long a = LO; a < HI - 11; a++) {
            Address at = toAddr(a);
            if ((mem.getByte(at) & 0xff) != 0x68) {
                continue;
            }
            boolean hit = true;
            for (int i = 0; i < 6 && hit; i++) {
                hit = mem.getByte(toAddr(a + 5 + i)) == CALL_GPA[i];
            }
            if (!hit) {
                continue;
            }
            Address str = toAddr(mem.getInt(toAddr(a + 1)) & 0xffffffffL);
            String name = readAscii(mem, str);
            if (name == null) {
                continue;
            }
            Address ptr = null;
            for (long b = a + 11; b < a + 64; b++) {
                if ((mem.getByte(toAddr(b)) & 0xff) == 0xa3) {
                    ptr = toAddr(mem.getInt(toAddr(b + 1)) & 0xffffffffL);
                    break;
                }
            }
            stubs++;
            if (listing.getInstructionAt(at) == null) {
                new DisassembleCommand(at, null, true)
                        .applyTo(currentProgram, monitor);
            }
            Function f = getFunctionAt(at);
            if (f == null) {
                f = createFunction(at, null);
                made++;
            }
            if (f != null) {
                String want = "GLee_Lazy_" + name;
                if (f.getName().startsWith("FUN_")) {
                    f.setName(want, SourceType.USER_DEFINED);
                    named++;
                } else if (!f.getName().equals(want)
                        && !f.getName().endsWith("_" + name)) {
                    kept++;
                }
                f.addTag("LIB_GLEXT");
            }
            if (ptr != null) {
                Symbol s = getSymbolAt(ptr);
                if (s == null || s.getSource() == SourceType.DEFAULT
                        || s.getName().startsWith("PTR_")
                        || s.getName().startsWith("DAT_")) {
                    createLabel(ptr, "g_pfn_" + name, true,
                            SourceType.USER_DEFINED);
                    ptrs++;
                }
                Data d = listing.getDataAt(ptr);
                if (d == null || !d.isDefined()) {
                    listing.clearCodeUnits(ptr, ptr.add(3), false);
                    listing.createData(ptr, new PointerDataType());
                }
                pairs.add(new Address[] {ptr, at});
            }
        }
        println("stubs " + stubs + ", functions made " + made + ", named "
                + named + ", kept " + kept + ", pointers labelled " + ptrs);
        int used = 0;
        for (Address[] p : pairs) {
            List<String> who = new ArrayList<>();
            for (Reference r : getReferencesTo(p[0])) {
                Function c = getFunctionContaining(r.getFromAddress());
                if (c != null && !c.getEntryPoint().equals(p[1])) {
                    who.add(c.getName());
                }
            }
            if (!who.isEmpty()) {
                used++;
                println("USED " + p[0] + " " + getSymbolAt(p[0]).getName()
                        + " <- " + new TreeSet<>(who));
            }
        }
        println("pointers read outside their stub: " + used);
    }

    String readAscii(Memory mem, Address a) throws Exception {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < 80; i++) {
            int c = mem.getByte(a.add(i)) & 0xff;
            if (c == 0) {
                break;
            }
            if (c < 0x21 || c > 0x7e) {
                return null;
            }
            sb.append((char) c);
        }
        return sb.length() > 2 ? sb.toString() : null;
    }
}
