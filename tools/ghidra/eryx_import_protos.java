// Prototypes for the exe's imports that Ghidra's archives leave untyped:
// OpenGL 1.1, GLU, GLUT, FMOD 3.73 and Cg 1.2.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_import_protos.java
//
// THE OWNER of every import prototype in this list (CLAUDE.md 7.2). The
// signatures are the SDK headers' own, written in plain C types so no
// SDK typedef has to exist in the database. Calling conventions are
// the ones the call sites prove [verified, disassembly]: GL, GLU, GLUT
// and FMOD are __stdcall (the callee pops; FMOD's names carry @N), Cg
// is __cdecl (the caller pops with ADD ESP).
//
// It refuses to run on any program but the exe, and prints how many it
// applied, how many imports it left alone, and which names in its list
// the program does not import.

import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.ApplyFunctionSignatureCmd;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.SourceType;
import java.util.*;

public class EryxImportProtos extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    // conv|ret name(type name, ...) - types are the keys of type() below.
    static final String[] PROTOS = {
        // OpenGL 1.1 (gl.h, APIENTRY = __stdcall)
        "s|void glBegin(uint mode)",
        "s|void glEnd()",
        "s|void glBindTexture(uint target, uint texture)",
        "s|void glVertex3f(float x, float y, float z)",
        "s|void glTexCoord2f(float s, float t)",
        "s|void glNormal3f(float nx, float ny, float nz)",
        "s|void glColor3f(float red, float green, float blue)",
        "s|void glColor4f(float red, float green, float blue, float alpha)",
        "s|void glEnable(uint cap)",
        "s|void glDisable(uint cap)",
        "s|void glCopyTexImage2D(uint target, int level, uint internalformat, "
            + "int x, int y, int width, int height, int border)",
        "s|void glTexImage2D(uint target, int level, int internalformat, int "
            + "width, int height, int border, uint format, uint type, void* "
                + "pixels)",
        "s|void glLoadMatrixf(float* m)",
        "s|void glGetFloatv(uint pname, float* params)",
        "s|void glTranslatef(float x, float y, float z)",
        "s|void glRotatef(float angle, float x, float y, float z)",
        "s|void glScalef(float x, float y, float z)",
        "s|void glMatrixMode(uint mode)",
        "s|void glLoadIdentity()",
        "s|void glViewport(int x, int y, int width, int height)",
        "s|void glPushAttrib(uint mask)",
        "s|void glPopAttrib()",
        "s|void glPushMatrix()",
        "s|void glPopMatrix()",
        "s|void glClear(uint mask)",
        "s|void glBlendFunc(uint sfactor, uint dfactor)",
        "s|void glHint(uint target, uint mode)",
        "s|void glClearDepth(double depth)",
        "s|void glClearColor(float red, float green, float blue, float alpha)",
        "s|void glShadeModel(uint mode)",
        "s|void glCallList(uint list)",
        "s|void glListBase(uint base)",
        "s|uint glGenLists(int range)",
        "s|void glLightModelfv(uint pname, float* params)",
        "s|void glLightfv(uint light, uint pname, float* params)",
        "s|void glColorMaterial(uint face, uint mode)",
        "s|void glTexParameteri(uint target, uint pname, int param)",
        "s|void glTexParameterf(uint target, uint pname, float param)",
        "s|void glGenTextures(int n, uint* textures)",
        "s|void glDepthMask(uchar flag)",
        "s|void glDepthFunc(uint func)",
        "s|void glPixelStorei(uint pname, int param)",
        "s|void glPixelTransferi(uint pname, int param)",
        "s|void glPolygonMode(uint face, uint mode)",
        "s|void glLineWidth(float width)",
        "s|void glOrtho(double left, double right, double bottom, double top, "
            + "double zNear, double zFar)",
        "s|void glFlush()",
        "s|void glTexEnvi(uint target, uint pname, int param)",
        "s|uchar* glGetString(uint name)",
        // GLU (glu.h)
        "s|void gluPerspective(double fovy, double aspect, double zNear, "
            + "double zFar)",
        "s|void gluLookAt(double eyeX, double eyeY, double eyeZ, double "
            + "centerX, double centerY, double centerZ, double upX, double "
                + "upY, double upZ)",
        // GLUT 3.7 (glut.h, GLUTAPI ... APIENTRY)
        "s|void glutSolidCube(double size)",
        "s|void glutWireCube(double size)",
        "s|void glutSolidTorus(double innerRadius, double outerRadius, int "
            + "sides, int rings)",
        // FMOD 3.73 (fmod.h, F_API = __stdcall)
        "s|schar FSOUND_Init(int mixrate, int maxsoftwarechannels, uint flags)",
        "s|void FSOUND_Close()",
        "s|schar FSOUND_SetVolume(int channel, int vol)",
        "s|schar FSOUND_SetCurrentPosition(int channel, uint offset)",
        "s|schar FSOUND_GetCurrentLevels(int channel, float* l_left, float* "
            + "l_right)",
        "s|int FSOUND_GetFrequency(int channel)",
        "s|uint FSOUND_GetCurrentPosition(int channel)",
        "s|int FSOUND_PlaySound(int channel, void* sptr)",
        "s|schar FSOUND_DSP_SetActive(void* unit, schar active)",
        "s|void* FSOUND_DSP_GetFFTUnit()",
        "s|schar FSOUND_Sample_SetMode(void* sptr, uint mode)",
        "s|void* FSOUND_Sample_Load(int index, char* name_or_data, uint "
            + "inputmode, int offset, int length)",
        // Cg 1.2 (cg.h, cgGL.h; CGENTRY = __cdecl)
        "c|void* cgCreateContext()",
        "c|void* cgCreateProgramFromFile(void* ctx, int program_type, char* "
            + "program_file, int profile, char* entry, char** args)",
        "c|void* cgGetNamedParameter(void* prog, char* name)",
        "c|void cgCompileProgram(void* prog)",
        "c|int cgIsProgramCompiled(void* prog)",
        "c|void cgGLSetOptimalOptions(int profile)",
        "c|void cgGLLoadProgram(void* prog)",
        "c|void cgGLEnableProfile(int profile)",
        "c|void cgGLDisableProfile(int profile)",
    };

    DataType type(String t) {
        switch (t) {
            case "void":   return VoidDataType.dataType;
            case "int":    return IntegerDataType.dataType;
            case "uint":   return UnsignedIntegerDataType.dataType;
            case "float":  return FloatDataType.dataType;
            case "double": return DoubleDataType.dataType;
            case "uchar":  return UnsignedCharDataType.dataType;
            case "schar":  return SignedCharDataType.dataType;
            case "char":   return CharDataType.dataType;
        }
        if (t.endsWith("*")) {
            String inner = t.substring(0, t.length() - 1).trim();
            return new PointerDataType(type(inner));
        }
        throw new IllegalArgumentException("unknown type " + t);
    }

    // "_FSOUND_Init@12" -> "FSOUND_Init"
    static String bare(String n) {
        if (n.startsWith("_")) n = n.substring(1);
        int at = n.indexOf('@');
        return at < 0 ? n : n.substring(0, at);
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        Map<String, FunctionDefinitionDataType> want = new HashMap<>();
        for (String p : PROTOS) {
            String conv = p.startsWith("s") ? "__stdcall" : "__cdecl";
            String sig = p.substring(2);
            int lp = sig.indexOf('('), sp = sig.lastIndexOf(' ', lp);
            String ret = sig.substring(0, sp).trim();
            String name = sig.substring(sp + 1, lp).trim();
            String args = sig.substring(lp + 1, sig.lastIndexOf(')')).trim();
            FunctionDefinitionDataType def =
                    new FunctionDefinitionDataType(name);
            def.setReturnType(type(ret));
            List<ParameterDefinition> ps = new ArrayList<>();
            if (!args.isEmpty()) {
                for (String a : args.split(",")) {
                    a = a.trim();
                    int s = a.lastIndexOf(' ');
                    ps.add(new ParameterDefinitionImpl(a.substring(s + 1),
                            type(a.substring(0, s).trim()), null));
                }
            }
            def.setArguments(ps.toArray(new ParameterDefinition[0]));
            def.setCallingConvention(conv);
            want.put(name, def);
        }

        int applied = 0, untouched = 0;
        Set<String> seen = new HashSet<>();
        FunctionIterator it =
                currentProgram.getFunctionManager().getExternalFunctions();
        while (it.hasNext()) {
            Function f = it.next();
            String n = bare(f.getName());
            FunctionDefinitionDataType def = want.get(n);
            if (def == null) { untouched++; continue; }
            seen.add(n);
            ApplyFunctionSignatureCmd cmd = new ApplyFunctionSignatureCmd(
                    f.getEntryPoint(), def, SourceType.USER_DEFINED);
            if (cmd.applyTo(currentProgram, monitor)) {
                applied++;
            } else {
                println("FAILED " + f.getName() + ": " + cmd.getStatusMsg());
            }
        }
        for (String n : want.keySet()) {
            if (!seen.contains(n)) println("not imported: " + n);
        }
        println("applied " + applied + " of " + want.size()
                + " prototypes; " + untouched + " other imports left alone");
    }
}
