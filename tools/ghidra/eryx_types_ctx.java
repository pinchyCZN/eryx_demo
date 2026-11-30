// The shared context: Eryx_Ctx, the global g_ctx at 0x0045af08 that
// the demo object, the font, the camera, the light, the material, Cg
// and the textures all live in (docs/structs/ctx.txt). Also Eryx_Xform,
// the transform sub-object at +0x1908.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_types_ctx.java
//
// THE OWNER of Eryx_Ctx, Eryx_Xform, the data type at 0x0045af08 and
// the ctx parameter types below (CLAUDE.md 7.2). Edits, never
// rebuilds: an existing type is reported and left; only a missing one
// is created. Every field is backed by a constructor default
// (0x004085e0, 0x004021f0) or a use; the rest stays undefined.

import ghidra.app.decompiler.*;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.pcode.HighFunctionDBUtil;
import ghidra.program.model.address.Address;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
import ghidra.program.model.util.CodeUnitInsertionException;
import java.util.*;

public class EryxTypesCtx extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";
    static final CategoryPath CAT = new CategoryPath("/Eryx");
    static final long CTX = 0x0045af08L;
    static final int CTX_SIZE = 0x2316e0;

    DataTypeManager dtm;

    DataType need(String name) {
        DataType t = dtm.getDataType(CAT, name);
        if (t == null) {
            throw new RuntimeException("missing type " + name
                    + " - run eryx_types_mesh.java first");
        }
        return t;
    }

    DataType arr(DataType t, int n) {
        return new ArrayDataType(t, n, t.getLength());
    }

    DataType bytes(int n) {
        return new ArrayDataType(Undefined1DataType.dataType, n, 1);
    }

    // The evidence line structmap.py check wants, on an SDK type.
    void tagSdk(DataType t, String what) {
        String d = t.getDescription();
        if (d == null || !d.startsWith("[")) {
            t.setDescription("[verified] origin=0040a7c0  " + what
                    + ", the SDK layout (wingdi.h)");
            println("tagged " + t.getName());
        }
    }

    // The SDK's GLYPHMETRICSFLOAT, from the archives if loaded.
    DataType glyph() {
        List<DataType> found = new ArrayList<>();
        dtm.findDataTypes("GLYPHMETRICSFLOAT", found);
        for (DataType t : found) {
            if (t.getLength() == 24) {
                tagSdk(t, "GLYPHMETRICSFLOAT");
                for (DataTypeComponent c : ((Structure) t).getComponents()) {
                    if (c.getDataType().getName().equals("POINTFLOAT")) {
                        tagSdk(c.getDataType(), "POINTFLOAT");
                    }
                }
                return t;
            }
        }
        StructureDataType p = new StructureDataType("POINTFLOAT", 0);
        p.add(FloatDataType.dataType, 4, "x", null);
        p.add(FloatDataType.dataType, 4, "y", null);
        StructureDataType s = new StructureDataType("GLYPHMETRICSFLOAT", 0);
        s.add(FloatDataType.dataType, 4, "gmfBlackBoxX", null);
        s.add(FloatDataType.dataType, 4, "gmfBlackBoxY", null);
        s.add(p, 8, "gmfptGlyphOrigin", null);
        s.add(FloatDataType.dataType, 4, "gmfCellIncX", null);
        s.add(FloatDataType.dataType, 4, "gmfCellIncY", null);
        s.setDescription("wingdi.h's GLYPHMETRICSFLOAT, the SDK layout");
        println("created GLYPHMETRICSFLOAT (SDK layout)");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType xform(DataType v) {
        DataType t = dtm.getDataType(CAT, "Eryx_Xform");
        if (t != null) { println("exists: Eryx_Xform"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Xform", 0x6c);
        DataType d = DoubleDataType.dataType;
        s.replaceAtOffset(0x00, v, 16, "pos", "(0, 0, 0)");
        s.replaceAtOffset(0x10, d, 8, "maybe_angle", "0.0");
        s.replaceAtOffset(0x18, v, 16, "v18", "(0, 0, 0)");
        s.replaceAtOffset(0x28, v, 16, "scale",
                "(1, 1, 1); Demo_DrawScene writes (1, 1, 1)");
        s.replaceAtOffset(0x38, v, 16, "axisX", "(1, 0, 0)");
        s.replaceAtOffset(0x48, v, 16, "axisZ", "(0, 0, 1)");
        s.replaceAtOffset(0x58, v, 16, "axisY", "(0, 1, 0)");
        s.replaceAtOffset(0x68, ByteDataType.dataType, 1, "flag68", "0");
        s.setDescription("[inferred] origin=004021f0  a transform: position,"
                + " angle, scale and three axes, from its constructor's"
                + " defaults; no reader of it has been found");
        println("created Eryx_Xform");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType ctx(DataType v, DataType xf, DataType gm) {
        DataType t = dtm.getDataType(CAT, "Eryx_Ctx");
        if (t != null) { println("exists: Eryx_Ctx"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Ctx", CTX_SIZE);
        DataType d = DoubleDataType.dataType;
        DataType i = IntegerDataType.dataType;
        DataType u = UnsignedIntegerDataType.dataType;
        DataType b = ByteDataType.dataType;
        DataType vp = new PointerDataType(VoidDataType.dataType);
        s.replaceAtOffset(0x0000, vp, 4, "maybe_progress",
                "0 at construction; Demo_Init sets 0x00402470; "
                        + "maybe_Mesh_Load3ds"
                + " calls it with a double");
        s.replaceAtOffset(0x0004, b, 1, "isATI",
                "GL_VENDOR holds \"ATI\" (0x0040ae20)");
        s.replaceAtOffset(0x0008, d, 8, "gpuFactor",
                "1.0, set from GL_RENDERER by 0x0040ae20 (1.2 .. 2.95)");
        s.replaceAtOffset(0x0010, i, 4, "maybe_gpuQuirk",
                "0x1450 on a GeForce FX 5200 or 6200 (0x0040ae20)");
        s.replaceAtOffset(0x0014, new PointerDataType(d), 4, "maybe_mouse",
                "Demo_Render stores its mouse argument (0x0045a458) here");
        s.replaceAtOffset(0x0018, new PointerDataType(VoidDataType.dataType), 4,
                "hdc",
                        "the window's HDC (GL_CreateWindow); "
                        + "Font_BuildOutlines");
        s.replaceAtOffset(0x001c, arr(gm, 256), 24 * 256, "glyphs",
                "wglUseFontOutlinesA's metrics; Font_TextWidth reads "
                        + "gmfCellIncX");
        s.replaceAtOffset(0x181c, u, 4, "fontListBase",
                "glGenLists(256); 1 in practice");
        s.replaceAtOffset(0x1820, v, 16, "lightPos", "(1, 0, 0); Ctx_SetLight");
        s.replaceAtOffset(0x1830, arr(d, 3), 24, "lightAmbient",
                "(1, 1, 1); GL_LIGHT_MODEL_AMBIENT");
        s.replaceAtOffset(0x1848, v, 16, "eye", "(0, 2, 0); Ctx_SetCamera");
        s.replaceAtOffset(0x1858, v, 16, "centre", "(0, 0, 0)");
        s.replaceAtOffset(0x1868, v, 16, "up", "(0, 0, 1)");
        s.replaceAtOffset(0x1878, arr(v, 3), 48, "v1878",
                "three Vec4s, (0, 0, 0)");
        s.replaceAtOffset(0x18a8, arr(v, 3), 48, "savedCam",
                "Demo_Render copies eye, centre, up here, then x -= 8 and"
                + " normalises the first");
        s.replaceAtOffset(0x18d8, arr(d, 3), 24, "matAmbient",
                "(0.1, 0.1, 0.1)");
        s.replaceAtOffset(0x18f0, arr(d, 3), 24, "matDiffuse",
                "(0.3, 0.6, 1.0)");
        s.replaceAtOffset(0x1908, xf, 0x6c, "xform", "Eryx_Xform (0x004021f0)");
        s.replaceAtOffset(0x1978, bytes(16), 16, "vec1978",
                "a std::vector; the destructor frees +0x197c");
        s.replaceAtOffset(0x1988, d, 8, "alpha", "1.0; Ctx_ApplyMaterial");
        s.replaceAtOffset(0x1990, i, 4, "maybe_blendDst",
                "0x303 GL_ONE_MINUS_SRC_ALPHA");
        s.replaceAtOffset(0x19b0, b, 1, "mipmaps",
                "0; the texture loaders add GL_LINEAR_MIPMAP_LINEAR and"
                + " GL_GENERATE_MIPMAP when set");
        s.replaceAtOffset(0x1bd4, bytes(16), 16, "vec1bd4",
                "a std::vector; the destructor frees +0x1bd8");
        s.replaceAtOffset(0x1bfc, bytes(0x4c), 0x4c, "spline",
                "Spline_Construct");
        s.replaceAtOffset(0x1c48, bytes(0x94), 0x94, "logStream",
                "std::ofstream (0x004082a0); the developer log");
        s.replaceAtOffset(0x1cdc, i, 4, "maybe_logCount",
                "the developer-log functions");
        s.replaceAtOffset(0x1ce0, d, 8, "maybe_logTime",
                "the developer-log functions");
        s.replaceAtOffset(0x1cec, vp, 4, "cgContext", "Cg_CreateContext");
        s.replaceAtOffset(0x1cf0, arr(vp, 1000), 4000, "cgPrograms",
                "CGprogram by slot");
        s.replaceAtOffset(0x2c90, arr(vp, 16000), 64000, "cgParams",
                "CGparameter [slot * 16 + i]");
        s.replaceAtOffset(0x13630, i, 4, "cgVertexProfile", "0x1806 arbvp1");
        s.replaceAtOffset(0x13634, i, 4, "cgFragmentProfile", "7000 arbfp1");
        s.replaceAtOffset(0x13638, arr(u, 300000), 1200000, "textures",
                "GL texture names; ids below 85000 are offset by textureBase");
        s.replaceAtOffset(0x1385b8, i, 4, "textureBase", "0");
        s.replaceAtOffset(0x1385bc, bytes(0x48 * 10000), 0x48 * 10000,
                "records48",
                "10000 records of 0x48 bytes (constructor 0x00408440)");
        s.replaceAtOffset(0x1e823c, bytes(300 * 1000), 300 * 1000, "models3ds",
                "1000 3DS model records of 300 bytes (0x004023b0);"
                + " maybe_Mesh_Load3ds");
        s.replaceAtOffset(0x231618, bytes(16), 16, "vec231618",
                "a std::vector; the destructor frees +0x23161c");
        s.replaceAtOffset(0x231628, i, 4, "i231628", "2");
        s.replaceAtOffset(0x23162c, b, 1, "b23162c", "0");
        s.replaceAtOffset(0x231630, d, 8, "fovAdd",
                "0; maybe_Ctx_BeginFrame's fov is 75 + this");
        s.replaceAtOffset(0x231638, d, 8, "zNear", "1.5; Demo_Render sets 0.1");
        s.replaceAtOffset(0x231640, d, 8, "zFar",
                "100.0; Demo_Render sets 1.0");
        s.replaceAtOffset(0x231648, i, 4, "maybe_targetSize", "512 (0x200)");
        s.replaceAtOffset(0x23164c, bytes(0x94), 0x94, "logStream2",
                "std::ofstream (0x004082a0)");
        s.setDescription("[verified] origin=004085e0  the shared context at"
                + " 0x0045af08, from its constructor, destructor (0x00408bc0)"
                + " and uses; size bounded by the CRT static at 0x0068c5e8");
        println("created Eryx_Ctx");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    // Findings recorded on an existing type, in place: offset, field
    // name, comment. A field whose name differs is renamed (its earlier
    // name was this script's own).
    static final String[][] EDITS = {
        {"0", "onProgress", "Ctx_Progress calls it with a double during the"
            + " load; Load_PresentFrame (SwapBuffers) in the release"
            + " [observed, watchpoint: load only]"},
        {"4", "isATI", "GL_VENDOR holds \"ATI\"; written once by"
            + " Ctx_DetectGpu, never read [observed, watchpoint]"},
        {"8", "gpuFactor", "1.2 .. 2.95 by GL_RENDERER; written once by"
            + " Ctx_DetectGpu, never read [observed, watchpoint]"},
        {"10", "maybe_gpuQuirk", "0x1450 on a GeForce FX 5200 or 6200;"
            + " written once, never read [observed, watchpoint]"},
        {"14", "maybe_mouse", "Demo_Render's mouse argument; written every"
            + " frame, never read [observed, watchpoint]"},
        {"1878", "v1878", "three Vec4s, zero; never accessed after"
            + " construction [verified, scan; observed, watchpoint]"},
        {"18a8", "savedCam", "Demo_Render writes eye, centre, up here every"
            + " frame (x - 8, normalised); never read [verified, scan]"},
        {"1385bc", "records48", "10000 x 0x48 (two std::vectors each);"
            + " never accessed after construction [verified, scan;"
            + " observed, watchpoint]"},
        {"1cdc", "fpsLog", "Dev_FpsLogOpen's records, 0x18 bytes each"
            + " {double time, double fps, int tag}; flag 0x0045a328 only"},
        {"1ce0", "fpsLogSeconds", "the log's length, 180.0; flag 0x0045a328"
            + " only"},
        {"231648", "maybe_targetSize", "512, written again every frame by"
            + " Demo_Render; never read [verified, scan]"},
    };

    void applyEdits(Structure st) {
        int n = 0;
        for (String[] e : EDITS) {
            DataTypeComponent c = st.getComponentAt(Integer.parseInt(e[0], 16));
            if (c == null) {
                println("no field at +0x" + e[0]);
                continue;
            }
            try {
                if (!e[1].equals(c.getFieldName())) {
                    c.setFieldName(e[1]);
                }
                if (!e[2].equals(c.getComment())) {
                    c.setComment(e[2]);
                    n++;
                }
            } catch (Exception ex) {
                println("edit +0x" + e[0] + " failed: " + ex.getMessage());
            }
        }
        println("edited " + n + " field comments");
    }

    int typed = 0;

    DecompInterface decomp;

    // The decompiler's parameters, committed so they can be typed. A
    // function whose parameters are already stored is left as it is.
    void commitParams(Function f) throws Exception {
        if (f.getParameterCount() > 0) {
            return;
        }
        if (decomp == null) {
            decomp = new DecompInterface();
            decomp.openProgram(currentProgram);
        }
        DecompileResults r = decomp.decompileFunction(f, 120, monitor);
        if (r.decompileCompleted()) {
            HighFunctionDBUtil.commitParamsToDatabase(r.getHighFunction(), true,
                    HighFunctionDBUtil.ReturnCommitOption.NO_COMMIT,
                    SourceType.USER_DEFINED);
        }
    }

    void param(long fn, String pname, DataType t) throws Exception {
        Function f = getFunctionAt(toAddr(fn));
        if (f == null) { println("NO FUNCTION at "
                + "" + Long.toHexString(fn)); return; }
        commitParams(f);
        for (Parameter p : f.getParameters()) {
            if (p.getName().equals(pname) || p.getName().equals("ctx")) {
                p.setDataType(t, SourceType.USER_DEFINED);
                p.setName("ctx", SourceType.USER_DEFINED);
                typed++;
                return;
            }
        }
        println("no " + pname + " in " + f.getName());
    }

    // The same, by position: for a __thiscall method, 0 is this.
    void paramAt(long fn, int ordinal, DataType t) throws Exception {
        Function f = getFunctionAt(toAddr(fn));
        if (f == null) { println("NO FUNCTION at "
                + "" + Long.toHexString(fn)); return; }
        commitParams(f);
        if (ordinal >= f.getParameterCount()) {
            println("no parameter " + ordinal + " in " + f.getName());
            return;
        }
        Parameter p = f.getParameter(ordinal);
        p.setDataType(t, SourceType.USER_DEFINED);
        p.setName("ctx", SourceType.USER_DEFINED);
        typed++;
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        dtm = currentProgram.getDataTypeManager();
        DataType v = need("Eryx_Vec4");
        DataType xf = xform(v);
        DataType c = ctx(v, xf, glyph());
        applyEdits((Structure) c);

        Address a = toAddr(CTX);
        Data have = getDataAt(a);
        if (have != null && have.getDataType().isEquivalent(c)) {
            println("0x0045af08 already Eryx_Ctx");
        } else {
            try {
                DataUtilities.ClearDataMode clear = DataUtilities.ClearDataMode
                        .CLEAR_ALL_DEFAULT_CONFLICT_DATA;
                DataUtilities.createData(currentProgram, a, c, -1, false,
                        clear);
                println("applied Eryx_Ctx at 0x0045af08");
            } catch (CodeUnitInsertionException e) {
                println("NOT APPLIED at 0x0045af08: " + e.getMessage());
            }
        }

        DataType cp = new PointerDataType(c);
        param(0x00419740L, "param_3", cp);   // Demo_Render
        param(0x00418ff0L, "param_1", cp);   // Demo_DrawScene
        paramAt(0x00415960L, 1, cp);         // Demo_Load: this, ctx
        param(0x0041b1b0L, "param_1", cp);   // maybe_Ctx_BeginFrame
        param(0x0041aed0L, "param_1", cp);   // Ctx_BindTexture
        param(0x0040a700L, "param_1", cp);   // Font_TextWidth
        param(0x0040a570L, "param_1", cp);   // Font_Print
        param(0x0041af90L, "param_1", cp);   // maybe_ProjTex_Setup
        println("typed " + typed + " ctx parameters");
    }
}
