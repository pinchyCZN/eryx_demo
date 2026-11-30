// The mesh types and the prototypes of the functions that take them:
// Eryx_Vec4 (the demo's vector), Eryx_Face (one face as loaded from an
// .obj), Eryx_Vec4List and Eryx_Spline (the tube objects' spline), and
// the Vec4, mesh-draw and spline helpers. docs/formats/obj.txt,
// docs/effects/level.txt 4.3.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_types_mesh.java
//
// THE OWNER of these types and of the prototypes below, and so of the
// five Vec4_ function names (applying a signature sets the name too)
// (CLAUDE.md 7.2). The Spline_ signatures keep the name the function
// has: eryx_names_scene.java owns those names. Edits, never rebuilds:
// a type that already exists is left as it is and reported; only a
// missing one is created.

import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.ApplyFunctionSignatureCmd;
import ghidra.program.model.data.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;

public class EryxTypesMesh extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";
    static final CategoryPath CAT = new CategoryPath("/Eryx");

    DataTypeManager dtm;

    DataType findType(String name) {
        return dtm.getDataType(CAT, name);
    }

    DataType vec4() {
        DataType t = findType("Eryx_Vec4");
        if (t != null) { println("exists: Eryx_Vec4"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Vec4", 0);
        s.add(IntegerDataType.dataType, 4, "w",
              "1 = a point or vector, 2 = normalised; 0 = invalid");
        s.add(FloatDataType.dataType, 4, "x", null);
        s.add(FloatDataType.dataType, 4, "y", null);
        s.add(FloatDataType.dataType, 4, "z", null);
        s.setDescription("[verified] origin=00410d40  the demo's vector; "
                + "w tags state, x y z are floats. Written by Mesh_LoadObj"
                + " with w = 1; Vec4_Normalize sets w = 2.");
        println("created Eryx_Vec4");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType face(DataType v) {
        DataType t = findType("Eryx_Face");
        if (t != null) { println("exists: Eryx_Face"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Face", 0);
        s.add(new ArrayDataType(v, 4, 16), 64, "v",
              "the corners; a triangle repeats its third as the fourth");
        s.setDescription("[verified] origin=00410d40  one .obj face, "
                + "64 bytes; Mesh_Draw sends all four as a GL_QUADS quad.");
        println("created Eryx_Face");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType vecList(DataType v) {
        DataType t = findType("Eryx_Vec4List");
        if (t != null) { println("exists: Eryx_Vec4List"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Vec4List", 0);
        s.add(Undefined4DataType.dataType, 4, "alloc", "the allocator's slot");
        s.add(new PointerDataType(v), 4, "first", null);
        s.add(new PointerDataType(v), 4, "last", null);
        s.add(new PointerDataType(v), 4, "end", "the capacity's end");
        s.setDescription("[verified] origin=00402080  a std::vector of "
                + "Eryx_Vec4, 16 bytes: std_vector_Vec4_push_back grows "
                + "last toward end.");
        println("created Eryx_Vec4List");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    DataType spline(DataType l) {
        DataType t = findType("Eryx_Spline");
        if (t != null) { println("exists: Eryx_Spline"); return t; }
        StructureDataType s = new StructureDataType(CAT, "Eryx_Spline", 0);
        s.add(l, 16, "points", "the Catmull-Rom control points");
        s.add(l, 16, "radii", "the tube radius per point, in x");
        s.add(l, 16, "third", "a third channel; channels > 2 only");
        s.add(l, 16, "fourth", "freed by Spline_Destruct, never filled");
        s.add(IntegerDataType.dataType, 4, "channels",
              "lists Spline_EvalPointRadius evaluates; 3 from Spline_Clear, "
              + "2 from Spline_DrawTube");
        s.add(ByteDataType.dataType, 1, "closed",
              "1 from Spline_Construct; 0: Spline_Eval clamps the ends");
        s.add(new ArrayDataType(Undefined1DataType.dataType, 3, 1), 3,
              null, null);
        s.add(IntegerDataType.dataType, 4, "count", "the points");
        s.setDescription("[verified] origin=00402020  the tube objects' "
                + "spline, 0x4c bytes (Spline_Construct, Spline_Clear, "
                + "Obj_DrawPipePath's pushes).");
        println("created Eryx_Spline");
        return dtm.addDataType(s, DataTypeConflictHandler.KEEP_HANDLER);
    }

    void protoKeepName(long addr, String conv, DataType ret,
                       String[] pn, DataType[] pt) throws Exception {
        Function f = getFunctionAt(toAddr(addr));
        if (f == null) {
            println("NO FUNCTION at " + Long.toHexString(addr));
            return;
        }
        proto(addr, f.getName(), conv, ret, pn, pt);
    }

    void proto(long addr, String name, String conv, DataType ret,
               String[] pn, DataType[] pt) throws Exception {
        Function f = getFunctionAt(toAddr(addr));
        if (f == null) {
            println("NO FUNCTION at " + Long.toHexString(addr));
            return;
        }
        FunctionDefinitionDataType d = new FunctionDefinitionDataType(name);
        d.setReturnType(ret);
        ParameterDefinition[] ps = new ParameterDefinition[pn.length];
        for (int i = 0; i < pn.length; i++) {
            ps[i] = new ParameterDefinitionImpl(pn[i], pt[i], null);
        }
        d.setArguments(ps);
        d.setCallingConvention(conv);
        ApplyFunctionSignatureCmd c = new ApplyFunctionSignatureCmd(
                f.getEntryPoint(), d, SourceType.USER_DEFINED);
        if (!c.applyTo(currentProgram, monitor)) {
            println("FAILED " + name + ": " + c.getStatusMsg());
        } else {
            applied++;
        }
    }

    int applied = 0;

    // ECX as the first parameter, `this`, of type t, by custom storage:
    // an auto-parameter cannot be retyped (as in eryx_types_demo.java).
    void typeThis(long[] addrs, DataType t) throws Exception {
        Register ecx = currentProgram.getRegister("ECX");
        for (long a : addrs) {
            Function f = getFunctionAt(toAddr(a));
            if (f == null) continue;
            f.setCustomVariableStorage(true);
            Parameter[] ps = f.getParameters();
            if (ps.length > 0 && ecx.equals(ps[0].getRegister())) {
                ps[0].setDataType(t, SourceType.USER_DEFINED);
                ps[0].setName("this", SourceType.USER_DEFINED);
            } else {
                f.insertParameter(0,
                        new ParameterImpl("this", t, ecx, currentProgram),
                        SourceType.USER_DEFINED);
            }
        }
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        dtm = currentProgram.getDataTypeManager();
        DataType v = vec4();
        face(v);
        DataType vp = new PointerDataType(v);
        DataType dp = new PointerDataType(DoubleDataType.dataType);
        DataType fp = new PointerDataType(FloatDataType.dataType);
        DataType vd = VoidDataType.dataType;

        proto(0x00432b10L, "Vec4_Sub", "__cdecl", vp,
              new String[] {"a", "b", "out"}, new DataType[] {vp, vp, vp});
        proto(0x00432a90L, "Vec4_Add", "__cdecl", vp,
              new String[] {"a", "b", "out"}, new DataType[] {vp, vp, vp});
        proto(0x00432b90L, "Vec4_Cross", "__cdecl", vp,
              new String[] {"a", "b", "out"}, new DataType[] {vp, vp, vp});
        proto(0x00432c30L, "Vec4_Scale", "__cdecl", vp,
              new String[] {"a", "s", "out"}, new DataType[] {vp, fp, vp});
        proto(0x00432ca0L, "Vec4_Normalize", "__thiscall", vp,
              new String[] {}, new DataType[] {});
        DataType sp = new PointerDataType(spline(vecList(v)));
        DataType fl = FloatDataType.dataType;
        DataType in = IntegerDataType.dataType;
        protoKeepName(0x00402020L, "__thiscall", vd,
              new String[] {}, new DataType[] {});
        protoKeepName(0x00401cf0L, "__thiscall", vd,
              new String[] {}, new DataType[] {});
        protoKeepName(0x00431210L, "__thiscall", vd,
              new String[] {"t", "out"}, new DataType[] {fl, vp});
        protoKeepName(0x00431680L, "__thiscall", vd,
              new String[] {"t", "point", "radius", "third"},
              new DataType[] {fl, vp, vp, vp});
        protoKeepName(0x00419f40L, "__cdecl", vd,
              new String[] {"sp", "up", "t0", "t1", "segments", "sides"},
              new DataType[] {sp, vp, dp, dp, in, in});
        typeThis(new long[] {0x00402020L, 0x00401cf0L, 0x00431210L,
                             0x00431680L}, sp);
        println("applied " + applied + " prototypes from here");
    }
}
