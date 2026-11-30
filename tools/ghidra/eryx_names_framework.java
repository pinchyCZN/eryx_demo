// Names and plate comments for the framework: the window and GL setup,
// the setup dialog, the frame loop, the clock, the Cg wrappers, and the
// demo object's methods. docs/subsystems/framework.txt describes them.
//
//     py -3.10 tools/run_script.py tools/ghidra/eryx_names_framework.java
//
// THE OWNER of every address in the tables below (CLAUDE.md 7.2). A
// later script that takes one over deletes it from here.
//
// It edits, never rebuilds: a symbol is renamed only if it still has a
// default name (FUN_, DAT_, LAB_ ...), already has the name given here,
// or has the maybe_ form of it (a promotion).
// Anything else is reported and left alone - somebody named it, and
// that is a decision to make by hand.

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;

public class EryxNamesFramework extends GhidraScript {

    static final String EXE = "ASD-Beyond the walls of Eryx.exe";

    // address | name | plate comment ("" for none)
    static final String[][] FUNCS = {
        {"00435580", "entry", ""},
        {"0040a350", "WinMain",
         "Shows setup dialog 0x65 if g_showSetupDialog, opens the window at\n"
         + "g_screenWidth x g_screenHeight, then the PeekMessage loop: each "
             + "idle\n"
         + "pass calls Demo_DrawFrame (while g_active) and SwapBuffers. Esc\n"
         + "(g_keys[VK_ESCAPE]) or a FALSE frame starts the ending fade\n"
         + "(g_ending, g_endingStartTime) rather than quitting."},
        {"00409d90", "GL_CreateWindow",
         "Registers class \"OpenGL\", optionally switches display mode, "
             + "creates\n"
         + "a window and a plain-PFD context, calls GL_InitMultisample, then\n"
         + "creates a SECOND window and sets g_msaaPixelFormat on it.\n"
         + "The second SetPixelFormat runs whether or not multisampling was "
             + "found:\n"
         + "with no WGL_ARB_multisample g_msaaPixelFormat is still 0 and "
             + "window\n"
         + "creation fails with \"Can't Set The PixelFormat.\" The first "
             + "window\n"
         + "and context are never destroyed. After ShowWindow it calls\n"
         + "GL_ResizeScene with the REQUESTED size, so the viewport is 1024 x\n"
         + "768 on a smaller windowed client (1018 x 739 observed): the frame\n"
         + "shows the viewport's bottom-left corner."},
        {"004010a0", "GL_InitMultisample",
         "wglChoosePixelFormatARB with DRAW_TO_WINDOW, SUPPORT_OPENGL, FULL\n"
         + "accel, COLOR 32, ALPHA 8, DEPTH 24, STENCIL 8, DOUBLE_BUFFER,\n"
         + "SAMPLE_BUFFERS 1, SAMPLES 4; on failure retries with SAMPLES 2.\n"
         + "Sets g_msaaSupported / g_msaaPixelFormat. The ONLY function that\n"
         + "differs in the older-machines build, whose list stops after\n"
         + "DOUBLE_BUFFER (docs/overview.txt 3)."},
        {"00401000", "GL_IsExtensionSupported",
         "Whole-word search of wglGetExtensionsStringARB (or GL_EXTENSIONS)."},
        {"00402480", "GL_KillWindow", ""},
        {"004023f0", "GL_ResizeScene",
         "glViewport, gluPerspective(45, w/h, 0.1, 100). WM_SIZE handler; the\n"
         + "demo replaces the projection every frame."},
        {"00409d20", "GL_Init",
         "cgGLSetOptimalOptions, shade model, clear colour/depth, depth test,\n"
         + "perspective hint, then Demo_Init."},
        {"00409990", "Demo_Init",
         "Requires \"fragment_program\" in GL_EXTENSIONS or exits. Builds the\n"
         + "demo object (g_demo, 0x15878 bytes, Demo_Construct), calls its "
             + "slot\n"
         + "3 (Demo_Load) with g_ctx, starts FMOD and loads the Ogg if\n"
         + "g_musicOn, starts playback, resets the clock."},
        {"00402ec0", "Demo_DrawFrame",
         "Per frame: dt from the clock (g_frameDt), music position, mouse,\n"
         + "FMOD levels; with g_partSelect == -1 (the release) clears, sets\n"
         + "additive blend and calls g_demo slot 1 (Demo_Render). Ends the "
             + "demo\n"
         + "at g_demoTime > 184.5 s; runs the Esc fade-out. Returns FALSE to "
             + "quit."},
        {"004042b0", "Setup_DialogProc",
         "Dialog 0x65: Music (0x3f3, ticked), Windowed (0x3f4, unticked),\n"
         + "resolution combo (0x3f5, default 1024x768). No anti-aliasing "
             + "control.\n"
         + "Reads radio buttons 0x3ea-0x3ec that the dialog does not contain "
             + "and\n"
         + "discards the results."},
        {"00408d00", "Setup_EnumDisplayModes",
         "Collects distinct >= 24-bit display modes into the dialog's list.\n"
             + "A method: ECX = &g_displayModes, whose std::vector of {width,\n"
             + "height} int pairs is at +4. Keeps a mode with h <= w and both\n"
             + "ratios <= 1.8. Called by WinMain with g_hWnd, still NULL: the\n"
             + "screen's DC; its GetDeviceCaps results are discarded."},
        {"00408e80", "WndProc",
         "Keys into g_keys; WM_ACTIVATE -> g_active; WM_SIZE -> "
             + "GL_ResizeScene;\n"
         + "mouse buttons; wheel; middle click copies the debug camera (\"Cam "
             + ":\",\n"
         + "\"Pnt :\") to the clipboard - an authoring aid."},
        {"0040a7c0", "Font_BuildOutlines",
         "glGenLists(256), then wglUseFontOutlinesA of \"Courier new\" (bold,\n"
             + "height -24, width 12) on g_ctx.hdc: characters 0 - 0x7a,\n"
             + "deviation 100.0, extrusion 0.1, WGL_FONT_POLYGONS, metrics\n"
             + "into g_ctx.glyphs. Called last in GL_CreateWindow."},
        {"004085e0", "Ctx_Construct",
         "g_ctx's constructor, from the CRT's static initialiser\n"
         + "0x00443b80: the defaults in docs/structs/ctx.txt 2, the members,\n"
         + "Cg_CreateContext."},
        {"00408bc0", "Ctx_Destruct", "g_ctx's destructor, at exit."},
        {"0040ae20", "Ctx_DetectGpu",
         "isATI from GL_VENDOR, gpuFactor and maybe_gpuQuirk from\n"
         + "GL_RENDERER substrings. Nothing ever reads the three fields\n"
         + "[observed, watchpoints over the whole demo]."},
        {"0040a550", "Ctx_Progress",
         "(double): calls g_ctx.onProgress with it, if set. Called by the\n"
         + "texture loaders and maybe_Mesh_Load3ds during the load."},
        {"00402470", "Load_PresentFrame",
         "g_ctx.onProgress in the release: SwapBuffers(g_hDC), the progress\n"
         + "value ignored - a loading screen that draws nothing."},
        {"004021f0", "Xform_Construct", "Eryx_Xform's constructor."},
        {"00408440", "maybe_Rec48_Construct",
         "One of g_ctx.records48: two std::vectors at +0x20 and +0x30.\n"
         + "No code reads or writes the records after construction."},
        {"00407090", "maybe_Rec48_Destruct", ""},
        {"0042f7d0", "Model3ds_Construct", "vtable 0x00448980, 300 bytes."},
        {"00430f00", "Model3ds_LoadFile",
         "Vtable slot 1. Reads the whole file, calls slot 2, parses with\n"
         + "Model3ds_Parse. Only meshes/man.3ds is ever asked for, and the\n"
         + "release does not have it."},
        {"00430050", "Model3ds_Parse",
         "A full 3D Studio .3ds reader: MAIN 0x4d4d, EDIT3DS 0x3d3d,\n"
         + "materials 0xafff, objects 0x4000, meshes 0x4100, keyframer\n"
         + "0xb000."},
        {"0040f330", "Tex_LoadJpeg",
         "(path, id): fopen, decode, glTexImage2D RGB into\n"
         + "g_ctx.textures; mipmaps if g_ctx.mipmaps. Reports Ctx_Progress."},
        {"0040fd60", "maybe_Tex_LoadJpegAlpha",
         "(path, alphaPath, id): as Tex_LoadJpeg with an alpha map; used\n"
         + "by maybe_Mesh_Load3ds for materials named BLEND."},
        {"00401250", "Vec4_OpAdd", "__thiscall (out, rhs): *out = this + rhs."},
        {"004012b0", "Vec4_OpSub", "__thiscall (out, rhs): *out = this - rhs."},
        {"00401310", "Vec4_OpCross",
                "__thiscall (out, rhs): *out = this x rhs."},
        {"00401370", "Vec4_OpScale",
         "__thiscall (out, float *s). Demo_Render scales savedCam[0] by 23."},
        {"00401520", "maybe_Gfx_DrawSpriteQuad",
         "(angle, sx, sy): the modelview with its rotation set to identity\n"
         + "(a billboard), glScalef(sx, sy, 0), glRotatef(angle, 0, 0, 1), a\n"
         + "GL_QUADS quad -1..1 with texcoords 0..1. The Esc fade draws its\n"
         + "black overlay with it at (0, 50, 50)."},
        {"00402590", "Clip_SetText",
         "Copies a string to the clipboard (CF_TEXT), then GlobalFrees the\n"
         + "memory it handed over. Demo_DrawFrame calls it when the Esc fade\n"
         + "completes, with the middle-click camera log at 0x00453100: an\n"
         + "Esc ending replaces the user's clipboard. Not flag-gated."},
        {"00407490", "maybe_Dev_WriteAssetList",
         "Behind flag 0x0045a31c (never set): \"-- JPG LIST\" and \"-- 3DS\n"
         + "LIST\" with sizes, totals and load time, to c://3dsjpglist.txt."},
        {"00408490", "maybe_Demo_Sub14990_Construct",
         "The member at g_demo+0x14990 (about 0xaa8 bytes): an empty vector\n"
         + "at +0x40, eight Vec4s at +0xa28; only +0x0 and +0x8 are ever used\n"
         + "(Demo_Render's mouse copy)."},
        {"0040c340", "Dev_FpsLogOpen",
         "Behind flag 0x0045a328 (never set): opens ctx.logStream on\n"
         + "c://logs//Breakpoing log 1.log and allocates duration * 10 "
                 + "records\n"
         + "of 0x18 bytes at ctx+0x1cdc; duration (180) at ctx+0x1ce0."},
        {"0040ab60", "Dev_FpsLogSample",
         "(value, time, tag): record[round(time * 10)]. Demo_DrawFrame\n"
         + "passes 1 / dt - frames per second."},
        {"0040e870", "Dev_FpsLogClose",
         "Smooths the records (weights 2 3 6 10 10 6 3 2 / 42), writes them,\n"
         + "closes the stream. From GL_KillWindow, behind the same flag."},
        {"0040ac00", "Bmp_ReadFile",
         "(path, void **info): the headers into *info, the pixels returned;\n"
         + "no \"BM\" check; both buffers leak."},
        {"0040ad40", "Bmp_ConvertRgb",
         "24-bit uncompressed only (else zeros): B G R -> R G B, rows kept\n"
         + "bottom-up with their 4-byte padding [verified, disassembly]."},
        {"0040af90", "Tex_CreateTarget",
         "(slot, w, h): an empty GL_RGB texture in ctx.textures, linear (or\n"
         + "mipmapped if ctx.mipmaps); its second glTexImage2D passes w as "
                 + "the\n"
         + "height - harmless, every call is square (128, 128, 1024)."},
        {"0040f6b0", "maybe_Tex_LoadJpegNormalMap",
         "A JPEG turned into a normal map from its red channel (3 x 3 Sobel,\n"
         + "wrapping edges), for a .3ds material's second map. MessageBox "
                 + "\"Jpg\n"
         + "!\" and exit on failure."},
        {"00411880", "maybe_Grid_SetCell",
         "Writes two doubles into the grid at demo+0xa60; Demo_Render passes\n"
         + "zeros. Nothing reads the grid."},
        {"004118f0", "maybe_Grid_Construct",
         "(w, h) = (100, 25) from Demo_Load: an RGB buffer and seven (w+2) x\n"
         + "(h+2) double arrays at demo+0xa60 - a fluid-solver layout "
                 + "[guess].\n"
         + "Never read."},
        {"00432d10", "maybe_Ripple_Construct",
         "(k, w, h) = (0.13, 128, 128) from Demo_Load: two double grids and\n"
         + "two RGB buffers at demo+0x9f0. Never used."},
        {"0041af20", "Tex_SetDefaultLinear",
         "GL_LINEAR filters on the bound texture (object 0), once at init."},
        {"0041b220", "Str_Crc32",
         "(buf, len): MSB-first CRC-32 (table 0x00453158), init 0, returns\n"
         + "crc ^ len."},
        {"0041b260", "Str_Crc32z", "Str_Crc32 over strlen; maybe_Mesh_Load3ds\n"
         + "uses it as a non-empty test."},
        {"0041b4f0", "GLee_Lazy_glActiveTextureARB",
         "Library (GLee-style lazy stub) [inferred]: wglGetProcAddress on\n"
         + "first call, stores it at 0x004535f0, jumps to it; RET 4 if "
                 + "absent."},
        {"0040a500", "JpgSrc_DeletingDtor",
                "JPEG decoder input file, vtable 0x00444c88."},
        {"00411a80", "Demo_EmptySlot0", "Vtable slot 0 of g_vtbl_Demo: RET 4."},
        {"0040a460", "Nop",
         "RET - the linker's one folded empty function: vtable slots 2 and\n"
         + "4 of g_vtbl_Demo, slots of the JPEG stream vtables 0x00444c78 and\n"
         + "0x00444c88, and 17 unwind funclets."},
        {"0040a700", "Font_TextWidth",
         "printf-style; the sum of each glyph's gmfCellIncX from the\n"
         + "GLYPHMETRICSFLOAT table at ctx+0x1c (24 bytes a glyph)."},
        {"0040a570", "Font_Print",
         "printf-style. Shifts by width * -0.5 and length * 0.03, then per\n"
         + "character glCallList(c + 1) and glTranslatef(-0.01, 0, 0).\n"
         + "glListBase(ctx+0x181c) is set but does not apply to glCallList:\n"
         + "the glyph lands right only because the font's lists start at 1\n"
         + "[observed]. Font_BuildOutlines builds characters 0 - 0x7a."},
        {"004014b0", "Timer_Seconds",
         "Accumulating QueryPerformanceCounter clock, seconds as a double."},
        {"00401440", "Timer_Reset", ""},
        {"0040a830", "Math_RandUnit", "rand() / 32767.0 - a double in [0, 1]."},
        {"00433f8a", "srand", ""},
        {"00433f94", "rand", ""},
        {"0040a980", "Cg_CreateContext",
         "Profiles: vertex arbvp1 (0x1806) at +0x13630, fragment arbfp1 "
             + "(7000)\n"
         + "at +0x13634 of the context."},
        {"0040a9b0", "Cg_LoadVertexProgram",
         "cgCreateProgramFromFile(CG_SOURCE). Returns NULL for a missing "
             + "file,\n"
         + "and nothing checks it - the release ships no cgeffects/ folder."},
        {"0040a9f0", "Cg_LoadFragmentProgram", "As Cg_LoadVertexProgram."},
        {"0040aa30", "Cg_GetNamedParameter", ""},
        {"0040aa70", "Cg_BindFragmentProgram", ""},
        {"0040aad0", "Cg_BindVertexProgram", ""},
        {"0040ab30", "Cg_EnableFragmentProfile", ""},
        {"0040ab40", "Cg_DisableVertexProfile", ""},
        {"0040ab50", "Cg_DisableFragmentProfile", ""},
        {"0041b140", "Cg_DisableProfiles",
         "The only Cg call a frame makes: Demo_DrawScene and Demo_Render each\n"
         + "call it once, on profiles no frame enables."},
        {"0041af50", "maybe_Cg_SetupFragmentEffect",
         "Creates a context and loads one fragment program into slot param_3.\n"
         + "Used for fragment_Blur256 and fragment_Blur_circular. Enables the\n"
         + "profile only to load, and disables both before returning - no\n"
         + "frame binds the program."},
        {"0041af90", "maybe_ProjTex_Setup",
         "Copies the depth buffer to a square texture "
             + "(GL_COMPARE_R_TO_TEXTURE,\n"
         + "LEQUAL) and loads the vertex/fragment pair\n"
         + "cgeffects/*_projection_anisotropic.cpp with parameters\n"
         + "ModelViewProj, ModelViewLightProj, ModelViewObject. A projected "
             + "or\n"
         + "shadow-map texture [inferred]; the programs are not in the "
             + "release.\n"
         + "Load-time only: its glCopyTexImage2D is the exe's only one, and\n"
         + "no draw binds the texture or the programs (docs/subsystems/\n"
         + "framework.txt 10)."},
        {"004102f0", "maybe_Mesh_Load3ds",
         "Loads a .3ds model through a loader object's slot 1, scales its\n"
         + "vertices, and loads each material's texture from meshes/ (with a\n"
         + "meshes/alpha map when the name holds \"BLEND\"). Called only by\n"
         + "maybe_ProjTex_Setup, for meshes/man.3ds, which the release lacks."},
        {"004094e0", "Demo_Construct",
         "vtable 0x00444858, size 0x15878. Builds 30 splines at +0x40,\n"
         + "{1, 0, 0, 0} Vec4 arrays, nine strings, three more splines and\n"
         + "the +0x14990 sub-object. No member it sets is read by a frame:\n"
         + "with `this` typed on every function Demo_Render reaches, those\n"
         + "functions read only what Demo_Load and Demo_Render themselves\n"
         + "write (docs/subsystems/framework.txt 9)."},
        {"00415960", "Demo_Load",
         "Vtable slot 3. Loads the 19 meshes, the four textures (map2.bmp\n"
         + "twice), fills a 48,000,000-byte table of Math_RandUnit doubles "
             + "from\n"
         + "srand(0x392fa), and loads the four cgeffects programs."},
        {"00419740", "Demo_Render",
         "Vtable slot 1, __thiscall. Advances the demo's own clock at "
             + "this+0x28\n"
         + "by dt * 1.8 * (1 + 0.16 * ramp); everything else reads that clock\n"
         + "times 1/1.8 as seconds. Sets the camera and calls Demo_DrawScene."},
        {"00418ff0", "Demo_DrawScene",
         "Orthographic projection (glOrtho), the textured ground quad, then "
             + "the\n"
         + "lit, additive and GL_LINE passes over the meshes."},
        {"00411600", "Ctx_SetCamera",
         "Stores eye, centre and up (nine doubles) as floats at ctx+0x1848."},
        {"0041b1b0", "Ctx_BeginFrame",
         "wglMakeCurrent of the window's context (g_pbuffer [2], [3]),\n"
         + "gluPerspective(fovAdd + 75, 1, zNear, zFar), modelview identity.\n"
         + "Demo_DrawScene replaces the projection before anything is drawn."},
    };

    // address | name
    static final String[][] DATA = {
        {"00444858", "g_vtbl_Demo"},
        {"00458340", "g_msaaSupported"},
        {"00458344", "g_msaaPixelFormat"},
        {"004583a0", "g_hInstance"},
        {"0045a2e0", "g_hWnd"},
        {"0045a2d8", "g_hDC"},
        {"0045a2dc", "g_hRC"},
        {"0045a300", "g_fullscreen"},
        {"004530d8", "g_screenWidth"},
        {"004530dc", "g_screenHeight"},
        {"004530e8", "g_endFadeRate"},
        {"004530f0", "g_musicOn"},
        {"004530f4", "maybe_g_partSelect"},
        {"004530f8", "g_startPoint"},
        {"00444630", "g_startPoint1Time"},
        {"00444628", "g_startPoint2Time"},
        {"00444620", "g_startPoint3Time"},
        {"00444618", "g_startPoint4Time"},
        {"00444610", "g_startPoint5Time"},
        {"004530fc", "g_showSetupDialog"},
        {"004530e0", "g_setupFillModes"},
        {"0045a32c", "g_setupModeIndex"},
        {"0045a3b0", "g_displayModes"},
        {"004530fe", "g_active"},
        {"0045a1c0", "g_keys"},
        {"0045a2ed", "g_ending"},
        {"00458398", "g_endingStartTime"},
        {"0045a338", "g_frameDt"},
        {"0045a340", "g_demoTime"},
        {"0045a178", "g_demo"},
        {"0045af08", "g_ctx"},
        {"0045a2d0", "g_musicSample"},
        {"004583a4", "g_fftUnit"},
        {"0045a35c", "g_mouseLeft"},
        {"0045a35d", "g_mouseRight"},
        {"00457118", "holdrand"},
        // Demo_DrawFrame's own; only g_frameDt and g_demoTime reach a
        // frame (docs/subsystems/framework.txt 4).
        {"0045a348", "g_lastTimerSeconds"},
        {"0045a318", "g_frameCount"},
        {"0045a358", "g_frameCountB"},
        {"0045a350", "g_frameDtSum"},
        {"0045a320", "g_seekTime"},
        {"00458390", "g_musicSeconds"},
        {"0045ae38", "g_musicLevel"},
        {"0045ae78", "g_demoTimeCopy"},
        {"004583ac", "g_spectrumBuf"},
        {"0045a4b0", "g_spectrumCopy"},
        {"004530fd", "maybe_g_devMusicSync"},
        {"0045ad88", "g_endOverlay"},
        {"0045a308", "g_wheel"},
        {"0045a458", "g_input"},
        {"0045a460", "g_inputMouseY"},
        {"0045a468", "g_inputWheel"},
        {"0045a470", "g_inputArrowX"},
        {"0045a478", "g_inputArrowY"},
        {"0045a480", "g_inputMouseLeft"},
        {"0045a1a4", "g_pbuffer"},
        {"0045a2c0", "g_drawFrameFailed"},
        {"00453f10", "g_jpegAanScales"},
        {"00444cd0", "g_randUnitScale"},
        {"0068c628", "g_rawClock"},
        {"0068c620", "g_drawDemo"},
        {"004443d8", "g_epsilon1e8"},
        {"0068c648", "g_tubeSin"},
        {"0068d5e8", "g_tubeCos"},
    };

    static boolean isDefault(String n) {
        return n.startsWith("FUN_") || n.startsWith("DAT_")
            || n.startsWith("LAB_")
            || n.startsWith("PTR_") || n.startsWith("_DAT_") || n.startsWith("thunk_FUN_");
    }

    int renamed = 0, same = 0, kept = 0, plates = 0;

    void name(Address a, String want, boolean isFunc) throws Exception {
        String cur;
        if (isFunc) {
            Function f = getFunctionAt(a);
            if (f == null) { println("NO FUNCTION at " + a); return; }
            cur = f.getName();
            if (cur.equals(want)) { same++; return; }
            if (!isDefault(cur) && !cur.equals("entry")
                    && !cur.equals("maybe_" + want)) {
                println("kept " + a + " " + cur + " (wanted " + want + ")");
                kept++; return;
            }
            if (cur.equals("entry") && want.equals("entry")) { same++; return; }
            f.setName(want, SourceType.USER_DEFINED);
        } else {
            Symbol s = currentProgram.getSymbolTable().getPrimarySymbol(a);
            cur = s == null ? null : s.getName();
            if (want.equals(cur)) { same++; return; }
            if (cur != null && !isDefault(cur)
                    && !cur.equals("maybe_" + want)) {
                println("kept " + a + " " + cur + " (wanted " + want + ")");
                kept++; return;
            }
            if (s != null && s.getSource() == SourceType.DEFAULT) {
                createLabel(a, want, true, SourceType.USER_DEFINED);
            } else if (s != null) {
                s.setName(want, SourceType.USER_DEFINED);
            } else {
                createLabel(a, want, true, SourceType.USER_DEFINED);
            }
        }
        renamed++;
    }

    public void run() throws Exception {
        println("program: " + currentProgram.getName());
        if (!EXE.equals(currentProgram.getName())) {
            println("REFUSED - this script only edits " + EXE);
            return;
        }
        for (String[] r : FUNCS) {
            Address a = toAddr(Long.parseLong(r[0], 16));
            name(a, r[1], true);
            if (!r[2].isEmpty()) { setPlateComment(a, r[2]); plates++; }
        }
        for (String[] r : DATA) {
            name(toAddr(Long.parseLong(r[0], 16)), r[1], false);
        }
        int total = 0;
        FunctionIterator it =
                currentProgram.getFunctionManager().getFunctions(true);
        while (it.hasNext()) {
            Function f = it.next();
            if (f.getSymbol().getSource() == SourceType.USER_DEFINED) total++;
        }
        println("renamed " + renamed + ", already named " + same
                + ", kept " + kept
                + ", plates " + plates + " from here; " + total
                + " user-named functions in total");
    }
}
