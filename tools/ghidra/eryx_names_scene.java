// Names and plate comments for the scene: Demo_DrawScene's passes, the
// map-driven cube field and object placement, the 25 object draws, the
// mesh loader and renderers, and the context's light and material
// helpers. docs/effects/level.txt and docs/formats/obj.txt describe
// them.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_names_scene.java
//
// THE OWNER of every address in the table below (CLAUDE.md 7.2).
// Renames only a default name, the same name, its maybe_ form, or the
// name in the row's fourth column - an earlier name THIS script gave.
// An Obj_ row whose plate is "id N ..." gets the shared object plate;
// any other plate text is used as written.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;

public class EryxNamesScene extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    static final String OBJ =
        "Map object id %s: %s. (phase, index, wire, shadow): solid pass\n"
        + "with a negative colour, wire pass faint blue, shadow pass\n"
        + "uncoloured (Map_DrawObjects sets grey 0.3). index selects 100\n"
        + "doubles of the random table at demo+8.";

    // address | name | plate comment [| a name this script gave before]
    static final String[][] FUNCS = {
        {"00412120", "Map_DrawCubes",
         "The cube field. For each map2.bmp pixel (400 x 50, the grey copy\n"
         + "at demo+0x10) brighter than 10, a glutSolidCube (wire: \n"
         + "glutWireCube) at (x, height, row - 25), stretched in y by\n"
         + "|b - 128| * 0.04 + 1, rising and tumbling on rand() from\n"
         + "srand(0x392fa). Only columns clock*1.2 - 35 .. + 45 draw.\n"
         + "Solid colours are negative; heights go to demo+0x18."},
        {"004180a0", "Map_DrawObjects",
         "(wire, shadow). For each colour-keyed pixel of the raw map2.bmp\n"
         + "copy (demo+0x14) in a time window, translates to the terrain\n"
         + "height and calls Obj_DrawById. Ids 9, 12, 21, 22 slide in x on\n"
         + "their own timing. shadow: squash (rotate 60 about z, stretch y),\n"
         + "grey 0.3 - drawn with GL_ZERO, GL_ONE_MINUS_SRC_COLOR."},
        {"00417ce0", "Obj_DrawById",
         "Dispatch on the map object id 1 - 25."},
        {"00413020", "Obj_DrawCube2", "id 1"},
        {"00415660", "Obj_DrawDimension",
         "Map object id 2: a dimension marker - a number in the outline\n"
         + "font between two arrows. Solid pass only (wire 0, shadow 0),\n"
         + "unlit. The number is its own build-up value clamp01(2 - phase),\n"
         + "through _gcvt with 5 digits (\"0.\", \"0.1272\", \"1.\"); colour\n"
         + "2 x the first three doubles of its random-table slice; the\n"
         + "arrows reach out (rand * 7 + 1) * value past the text, whose\n"
         + "width is Font_TextWidth's.",
         "maybe_Obj_DrawLines"},
        {"00414990", "Obj_DrawGate", "id 3"},
        {"00414b10", "Obj_DrawTwirl", "id 4"},
        {"00415320", "Obj_DrawBridge", "id 5"},
        {"00415480", "Obj_DrawCompressor", "id 6"},
        {"00414100", "Obj_DrawDome",
         "Map object id 7. Draws dome.obj object 0 itself, one GL_QUADS:\n"
         + "each vertex v becomes norm(v) * min(|v|, R) * wobble, R = 40\n"
         + "before C/1.8 = 140 s, then max(2((C - 56) - 27 x0 - 240), 0) + 16\n"
         + "per face (x0: its first vertex's normalised x) - it collapses to\n"
         + "a radius-16 sphere at 140 s and regrows. Flat normals from the\n"
         + "unmoved face, taken before any vertex is scaled. Solid\n"
         + "(-0.8,-0.8,-0.8), wire (0.28,0.27,0.27)."},
        {"004151b0", "Obj_DrawXeria", "id 8"},
        {"004165b0", "Obj_DrawTarkus1",
         "Map object id 9. tarkus1.obj object 0 (Mesh_Draw) and seven\n"
         + "tentacles: 20-point Catmull-Rom tubes (Spline_DrawTube, 5 sides)\n"
         + "grown by a wandering direction from random-table rates. Wire\n"
         + "pass: two gradient13.jpg beam quads, unlit, smooth - and\n"
         + "GL_CULL_FACE disabled and NOT re-enabled. Reads its slice's\n"
         + "doubles 102 - 108, past its own 100."},
        {"00412a80", "Obj_DrawEryx", "id 10"},
        {"00414a50", "Obj_DrawEntrance", "id 11"},
        {"00413d90", "Obj_DrawRoach",
         "Map object id 12. roach.obj object 2 (body) in every pass; object\n"
         + "1 (a leg) six times, solid and wire only, each swung by\n"
         + "20 cos(3C + 50 r1 + o) degrees. Wire pass: two gradient13.jpg\n"
         + "beam quads - GL_CULL_FACE disabled and NOT re-enabled. Object 0\n"
         + "is never drawn. phase unused."},
        {"00412d30", "Obj_DrawLight",
         "Map object id 13. light.obj object 0 spun 180 C degrees and\n"
         + "pulsed in y by 0.9 + 0.1 sin(3C); object 1 still. Wire pass: one\n"
         + "blob41b.jpg glow quad 6 x 10 at y 3, colour (0.6,0.6,0.65).\n"
         + "Two Math_Ease results are computed and unused."},
        {"00413c20", "Obj_DrawWall", "id 14"},
        {"00413cd0", "maybe_Obj_DrawWallFlipped",
         "id 15 - wall.obj with z mirrored, lowered 9.2"},
        {"00413180", "Obj_DrawTerminal", "id 16"},
        {"00413b80", "maybe_Obj_DrawTerminalWide",
         "id 17 - terminal.obj scaled (2, 1.5, -1)"},
        {"00414c30", "Obj_DrawFinalle",
         "Map object id 18. finalle.obj object 0 at y 8.6, turning -10 C\n"
         + "degrees about x. Solid pass also: the spiral portal - 12 sectors,\n"
         + "alternately black and grey-white, each a 100-pair GL_QUAD_STRIP\n"
         + "disc of radius 11.9 twisted 0.825 pi, bulging 8.4 * Math_Ease\n"
         + "toward +x, turning 1 rad per C - and, from C/1.8 = 180 s, 20\n"
         + "random-walk lightning strips (srand per strand), all drawn 12\n"
         + "times. Leaves rand seeded 0x5b7f, cull and lighting on. Skips\n"
         + "the shadow pass."},
        {"00411a90", "Obj_DrawBandPath",
         "Map object id 19: the purple bands. Solid pass only, unlit: a\n"
         + "GL_QUAD_STRIP 1 unit wide, up to 500 steps of 0.1 (n = 500 *\n"
         + "Math_Ease(clamp01(1 - phase/2))), turning 90 degrees about y\n"
         + "where the random table says. Colour (0.3, 0.6 r0, 0.8). Leaves\n"
         + "GL_CULL_FACE disabled.",
         "maybe_Obj_Draw19"},
        {"00416e00", "Obj_DrawPipePath",
         "Map object id 20: a snaking pipe. A Catmull-Rom tube of radius\n"
         + "0.2 (Spline_DrawTube, 7 sides, 3 in shadow) through up to 50\n"
         + "steps of 0.5, rising from y -3 over the first three, turning 45\n"
         + "degrees about y where the random table says; length 50 *\n"
         + "Math_Ease(clamp01(2 - phase)). Skips the wire pass.",
         "maybe_Obj_Draw20"},
        {"00415f10", "Obj_DrawVase",
         "Map object id 21. vase.obj object 0 and three tapering\n"
         + "Catmull-Rom strands growing from it (Spline_DrawTube, 6 sides),\n"
         + "wandering on random-table rates - the pink wire 'trees'. Solid\n"
         + "(-4,-4,-4), wire (0.25,0.2,0.2). Strands 3.4 lower in the shadow\n"
         + "pass."},
        {"004132d0", "Obj_DrawFish",
         "Map object id 22. Draws fish.obj object 0 itself, one GL_QUADS,\n"
         + "with each vertex's y bent by a swimming wave: y += 2 a sin(2C -\n"
         + "a - 2B - 8K), a from x, z and y (docs/effects/level.txt 4.2);\n"
         + "flat normals from the bent vertices. Bobs and rocks with C."},
        {"00411eb0", "Obj_DrawTorusRow",
         "Map object id 23. Seven glutSolidTorus(4, 6, 10, 40) 0.9 apart\n"
         + "along x, each spun about x at +-10 C degrees (+15 for the\n"
         + "fourth): a ribbed tunnel. Odd tori pulse in colour with sin(5C).\n"
         + "No build-up.",
         "maybe_Obj_DrawTorus"},
        {"004174c0", "Obj_DrawComputer",
         "Map object id 24. computer.obj object 0 by Mesh_DrawBuildUp, and\n"
         + "five Catmull-Rom cables (Spline_DrawTube, 8 sides) with pulsing\n"
         + "radii that rise into place with Math_Ease(clamp01(2.6 - phase))\n"
         + "and plunge at their ends by 128 (0.05 i)^8."},
        {"00413210", "Obj_DrawEnosi", "id 25"},
        {"00410d40", "Mesh_LoadObj",
         "__thiscall on a mesh slot. Reads a Wings 3D .obj with iostreams:\n"
         + "v x y z into Eryx_Vec4 {1, x, y, z}; f a// b// c// [d//] into\n"
         + "Eryx_Face (a triangle repeats its third corner); each o starts\n"
         + "a new object. Normal indices are not read. docs/formats/obj.txt."},
        {"0040baf0", "Mesh_Draw",
         "__thiscall on one mesh object. GL_QUADS, one normal per face:\n"
         + "-Cross(normalize(v0 - v1), normalize(v2 - v1)), not renormalised\n"
         + "- its length is the sine of the corner angle."},
        {"0040b760", "Mesh_DrawBuildUp",
         "As Mesh_Draw, with face i of N offset by (1 - f) * 15, f =\n"
         + "clamp01(*t - 3i/N): even faces back in z, odd faces up in y."},
        {"004116d0", "Ctx_SetMaterial",
         "Material ambient r g b, diffuse r g b (doubles) at ctx+0x18d8."},
        {"00411770", "Ctx_SetLight",
         "Light position x y z (Eryx_Vec4 at ctx+0x1820) and light-model\n"
         + "ambient r g b (doubles at ctx+0x1830)."},
        {"0040a8e0", "Ctx_ApplyMaterial",
         "glColorMaterial + glColor4f for ambient then diffuse; alpha at\n"
         + "ctx+0x1988."},
        {"0040a850", "Ctx_ApplyLight",
         "GL_LIGHT0 GL_POSITION (x, y, z, 0) - directional - and\n"
         + "GL_LIGHT_MODEL_AMBIENT; enables lighting and light 0."},
        {"00411810", "Ctx_ApplyCamera", "gluLookAt from ctx+0x1848."},
        {"0041b160", "Ctx_ResetState",
         "Disables blend, lighting, colour material, light 0, texture, fog;\n"
         + "colour white."},
        {"0041aed0", "Ctx_BindTexture",
         "Ids below 85000 are offset by a base at ctx+0x1385b8."},
        {"0040b0a0", "Bmp_LoadRgb",
         "(name, unused): Bmp_ReadFile then Bmp_ConvertRgb - a 24-bit BMP's\n"
         + "pixels as R G B, rows bottom first (docs/formats/map2.txt 1).\n"
         + "The second argument, a texture id, is never read: nothing is\n"
         + "uploaded.",
         "maybe_Bmp_LoadRgb"},
        {"00401460", "Math_Ease",
         "(x, p): (1 - ((1 + cos(pi x)) / 2) ^ ((p + 1) / 2)) ^ p, through\n"
         + "_CIpow. p = 1 is the cosine ease (1 - cos(pi x)) / 2.",
         "maybe_Math_Ease"},
        {"004019f0", "std_string_assign", "std::string::assign(ptr, len)"},
        {"004348a0", "_ftol", ""},
        {"00419f40", "Spline_DrawTube",
         "(spline, up, t0, t1, segments, sides). A tube along a Catmull-Rom\n"
         + "curve: trunc(segments + segments (t1 - trunc t1) / t1) steps of\n"
         + "dt = (trunc t1 - trunc t0) / segments, channels set to 2. Each a\n"
         + "GL_TRIANGLE_STRIP joining a ring at t (Spline_EvalPointRadius)\n"
         + "to one at t + dt (point by Spline_Eval, radius by\n"
         + "Spline_EvalPointRadius), each framed by b = norm(T x up), then\n"
         + "n = T x b, b = n x T. Ring tables g_tubeSin / g_tubeCos,\n"
         + "sides + 1 entries of -2 pi k / sides."},
        {"00402020", "Spline_Construct",
         "An Eryx_Spline: lists emptied, Spline_Clear, closed = 1."},
        {"00401d50", "Spline_Destruct", ""},
        {"00401cf0", "Spline_Clear", "count 0, channels 3, lists freed."},
        {"00431680", "Spline_EvalPointRadius",
         "(t, point, radius, third). Catmull-Rom at t, always closed:\n"
         + "within 2 of either end t += 10000 n (unrounded) and the\n"
         + "indices wrap mod n. The radius list if channels > 1, the third\n"
         + "if > 2. The fraction stays in ST; its square is stored float.\n"
         + "No points: all three (100, 0, 0).",
         "maybe_Spline_EvalPointRadius"},
        {"00431210", "Spline_Eval",
         "(t, out). The point at t. Open (closed == 0): indices clamped to\n"
         + "0 .. n - 1, past n the last point, below 0 the first. Closed:\n"
         + "as Spline_EvalPointRadius, but t += 10000 n is stored as a\n"
         + "float before the fraction is taken.",
         "maybe_Spline_Eval"},
        {"00402080", "std_vector_Vec4_push_back", ""},
        {"00401dc0", "std_vector_Vec4_Insert_n", ""},
        {"00401860", "std_uninitialized_fill_n_Vec4", ""},
        {"004013d0", "Vec4_RotateEuler",
         "(v, ax, ay, az): v = R(ax, ay, az) v in place, R from\n"
         + "Mat3_FromEuler."},
        {"00432730", "Mat3_FromEuler", "Euler XYZ rotation, 3 x 4 doubles."},
        {"00433320", "_CIpow", "MSVC 7.1 CRT x87 pow: ST1 ^ ST0."},
    };

    static boolean isDefault(String n) {
        return n.startsWith("FUN_") || n.startsWith("DAT_")
            || n.startsWith("LAB_") || n.startsWith("thunk_FUN_");
    }

    int renamed = 0, same = 0, kept = 0, plates = 0;

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        for (String[] r : FUNCS) {
            Address a = toAddr(Long.parseLong(r[0], 16));
            Function f = getFunctionAt(a);
            if (f == null) { println("NO FUNCTION at " + a); continue; }
            String cur = f.getName(), want = r[1];
            if (cur.equals(want)) {
                same++;
            } else if (isDefault(cur) || cur.equals("maybe_" + want)
                    || (r.length > 3 && cur.equals(r[3]))) {
                f.setName(want, SourceType.USER_DEFINED);
                renamed++;
            } else {
                println("kept " + a + " " + cur + " (wanted " + want + ")");
                kept++;
            }
            String plate = r[2];
            if ((want.startsWith("Obj_Draw") || want.startsWith("maybe_Obj_"))
                    && plate.startsWith("id ")) {
                plate = String.format(OBJ, r[2].replace("id ", ""), want);
            }
            if (!plate.isEmpty()) { setPlateComment(a, plate); plates++; }
        }
        println("renamed " + renamed + ", already named " + same
                + ", kept " + kept + ", plates " + plates + " from here");
    }
}
