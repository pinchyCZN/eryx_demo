// The demo object: Eryx_Demo, what g_demo (0x0045a178) points at, and
// the two std::vector shapes its mesh slots are made of.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_types_demo.java
//
// THE OWNER of Eryx_Demo, Eryx_MeshSlot, Eryx_FaceList, the data type
// of g_demo, and the `this` of the functions in THIS - every function
// whose ECX is the demo object: Demo_Render, Demo_DrawScene, the map
// draws, and Obj_DrawById and the draws it calls, which Map_DrawObjects
// calls with ECX reloaded from its saved demo pointer (CLAUDE.md 7.2).
// Edits, never rebuilds: an existing
// type is reported and left; only a missing one is created. Every
// field is backed by Demo_Init's operator new (0x15878 bytes),
// Demo_Load, or a draw that reads it; the rest stays undefined.
// tools/loadcheck.py read every one of these out of the running
// original and matched the port's (docs/subsystems/port.txt 4).

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;

public class EryxTypesDemo extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";
    static final CategoryPath CAT = new CategoryPath("/Eryx");
    static final long G_DEMO = 0x0045a178L;

    static final String[] THIS = {
        "Demo_Render", "Demo_DrawScene", "Map_DrawCubes", "Map_DrawObjects",
        "Obj_DrawById", "Obj_DrawCube2", "Obj_DrawDimension", "Obj_DrawGate",
        "Obj_DrawTwirl", "Obj_DrawBridge", "Obj_DrawCompressor", "Obj_DrawDome",
        "Obj_DrawXeria", "Obj_DrawTarkus1", "Obj_DrawEryx", "Obj_DrawEntrance",
        "Obj_DrawRoach", "Obj_DrawLight", "Obj_DrawWall",
        "maybe_Obj_DrawWallFlipped", "Obj_DrawTerminal",
        "maybe_Obj_DrawTerminalWide", "Obj_DrawFinalle", "Obj_DrawBandPath",
        "Obj_DrawPipePath", "Obj_DrawVase", "Obj_DrawFish", "Obj_DrawTorusRow",
        "Obj_DrawComputer", "Obj_DrawEnosi"
    };

    DataTypeManager dtm;

    // ECX as the first parameter, `this`, of type ptr; the rest of the
    // signature kept where it is.
    boolean typeThis(Function f, DataType ptr) throws Exception {
        Register ecx = currentProgram.getRegister("ECX");
        Parameter[] ps = f.getParameters();
        if (ps.length > 0 && ecx.equals(ps[0].getRegister())
                && ps[0].getDataType().isEquivalent(ptr)) {
            return false;
        }
        f.setCustomVariableStorage(true);
        ps = f.getParameters();
        if (ps.length > 0 && ecx.equals(ps[0].getRegister())) {
            ps[0].setDataType(ptr, SourceType.USER_DEFINED);
            ps[0].setName("this", SourceType.USER_DEFINED);
        } else {
            f.insertParameter(0,
                    new ParameterImpl("this", ptr, ecx, currentProgram),
                    SourceType.USER_DEFINED);
        }
        return true;
    }

    DataType need(String name) {
        DataType t = dtm.getDataType(CAT, name);
        if (t == null) {
            throw new RuntimeException("missing type " + name
                    + " - run eryx_types_mesh.java first");
        }
        return t;
    }

    // An MSVC 7.1 std::vector<elem>: the allocator word, then first,
    // last and end - Mesh_LoadObj reads +4, +8 and +0xc.
    DataType vector(String name, DataType elem, String what) {
        DataType t = dtm.getDataType(CAT, name);
        if (t != null) {
            println("kept " + name);
            return t;
        }
        DataType p = new PointerDataType(elem);
        StructureDataType s = new StructureDataType(CAT, name, 16);
        s.replaceAtOffset(0x0, Undefined4DataType.dataType, 4, "alloc",
                "the allocator; empty");
        s.replaceAtOffset(0x4, p, 4, "first", null);
        s.replaceAtOffset(0x8, p, 4, "last", null);
        s.replaceAtOffset(0xc, p, 4, "end", "end of the storage");
        s.setDescription("[verified] origin=00410d40  " + what);
        println("created " + name);
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType demo(DataType slot) {
        DataType t = dtm.getDataType(CAT, "Eryx_Demo");
        if (t != null) {
            println("kept Eryx_Demo");
            return t;
        }
        DataType d = DoubleDataType.dataType;
        DataType i = IntegerDataType.dataType;
        DataType pd = new PointerDataType(d);
        DataType pb = new PointerDataType(ByteDataType.dataType);
        StructureDataType s = new StructureDataType(CAT, "Eryx_Demo", 0x15878);
        s.replaceAtOffset(0x0000, new PointerDataType(VoidDataType.dataType), 4,
                "vtbl", "g_vtbl_Demo (0x00444858)");
        s.replaceAtOffset(0x0004, i, 4, "loaded",
                "1 after Demo_Load (Demo_Init)");
        s.replaceAtOffset(0x0008, pd, 4, "randTable",
                "48,000,000 bytes of Math_RandUnit from srand(0x392fa); a"
                + " draw reads 100 at cell * 800");
        s.replaceAtOffset(0x0010, pb, 4, "mapGrey",
                "map2.bmp as R G B, a coloured pixel given its successor's"
                + " channels; Map_DrawCubes");
        s.replaceAtOffset(0x0014, pb, 4, "mapKeys",
                "map2.bmp as R G B; Map_DrawObjects' object keys");
        s.replaceAtOffset(0x0018, pd, 4, "heights",
                "480,000 bytes; Map_DrawCubes stores a double per cell");
        s.replaceAtOffset(0x0028, d, 8, "clock",
                "C: -5.0 at the end of Demo_Load; Demo_Render advances it");
        s.replaceAtOffset(0x0030, d, 8, "v30", "0.0 in Demo_Load");
        s.replaceAtOffset(0x0038, i, 4, "v38", "0 in Demo_Load");
        s.replaceAtOffset(0x0e64, i, 4, "texBase",
                "0; texture ids are texBase + 10, 11, 12");
        s.replaceAtOffset(0x1573c, new ArrayDataType(slot, 19, 16), 19 * 16,
                "meshes", "the 19 .obj files (formats/obj.txt 3)");
        s.setDescription("[verified] origin=004094e0  the demo object g_demo;"
                + " 0x15878 bytes from Demo_Init's operator new; fields from"
                + " Demo_Load (0x00415960) and its readers");
        println("created Eryx_Demo");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    // Members found once `this` was typed: offset, name, comment. An
    // undefined slot gets the member; one already there is renamed if
    // its name differs, and keeps its type.
    void edits(Structure s) {
        DataType d = DoubleDataType.dataType;
        DataType i = IntegerDataType.dataType;
        Object[][] e = {
            {0x0038, i, "frameCount",
                "Demo_Render adds 1 a frame; nothing reads it"},
            {0x0a30, new ArrayDataType(need("Eryx_Vec4"), 3, 16), "camCopy",
                "Demo_Render copies ctx eye, centre, up here;"
                + " nothing reads it"},
            {0x14990, new ArrayDataType(d, 3, 8), "mouse",
                "Demo_Render's copy of g_input; feeds only its debug camera"},
            {0x156d4, new PointerDataType(need("Eryx_Ctx")), "ctx",
                "&g_ctx, stored by Demo_Render; the font and texture calls"},
            {0x1586c, i, "objColumn",
                "Map_DrawObjects: the object's clamped x; nothing reads it"},
            {0x15870, i, "objRow",
                "Map_DrawObjects: its row; nothing reads it"},
        };
        int n = 0;
        for (Object[] r : e) {
            int off = (Integer) r[0];
            DataType type = (DataType) r[1];
            String name = (String) r[2];
            DataTypeComponent c = s.getComponentAt(off);
            if (c != null && c.getOffset() == off && c.getFieldName() != null) {
                if (!name.equals(c.getFieldName())) {
                    try {
                        c.setFieldName(name);
                        c.setComment((String) r[3]);
                        n++;
                    } catch (Exception x) {
                        println("rename failed at " + off + ": " + x);
                    }
                }
                continue;
            }
            s.replaceAtOffset(off, type, type.getLength(), name, (String) r[3]);
            n++;
        }
        println("Eryx_Demo members edited " + n + " of " + e.length);
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        dtm = currentProgram.getDataTypeManager();
        DataType face = need("Eryx_Face");
        DataType list = vector("Eryx_FaceList", face,
                "one .obj object: std::vector<Eryx_Face>");
        DataType slot = vector("Eryx_MeshSlot", list,
                "one mesh: std::vector of its objects' Eryx_FaceList");
        DataType demo = demo(slot);
        edits((Structure) demo);
        Address a = toAddr(G_DEMO);
        DataType want = new PointerDataType(demo);
        Data cur = getDataAt(a);
        if (cur != null && cur.getDataType().isEquivalent(want)) {
            println("g_demo already Eryx_Demo *");
        } else {
            clearListing(a, a.add(3));
            createData(a, want);
            println("g_demo typed Eryx_Demo *");
        }
        int typed = 0, same = 0;
        for (String n : THIS) {
            java.util.List<Function> fs = getGlobalFunctions(n);
            if (fs.size() != 1) {
                println("NO FUNCTION " + n);
                continue;
            }
            if (typeThis(fs.get(0), want)) {
                typed++;
            } else {
                same++;
            }
        }
        println("this typed on " + typed + ", already " + same + " of "
                + THIS.length);
    }
}
