PCDEMOS ERYX                                                   Tool Note


                       THE SHIM AND THE AGENT PIPE


Abstract

   The shim is a stand-in glut32.dll that runs the original demo from a
   copy of the release, patched in memory: without music, windowed,
   pausable, and with an agent on a named pipe that steps the demo on a
   fixed clock, dumps frames, reads and writes memory and hooks
   functions. The sources are src/shim/ and src/agent/; the client is
   tools/agentctl.py. src/agent/agent_core.c is the half the port's
   Debug build will share, so one client drives both and compares them.

Table of Contents

   1. The run folder and the build
   2. What the shim changes
   3. Commands
   4. Addresses, field paths and hooks
   5. Fixed-step mode
   6. Open questions

1.  The run folder and the build

    reverse/patched/run/          a copy of the whole release folder
      glut32_orig.dll             the release's glut32.dll, renamed copy
      glut32.dll                  build/shim/<config>/glut32.dll
      shim.log                    the shim's log of the last run

   Copy the release folder there and copy its glut32.dll to
   glut32_orig.dll. The release folder itself is never touched
   (CLAUDE.md 11).

   src/eryx.sln builds one project, shim, as Debug or Release, Win32,
   with Visual Studio 2017 (v141, Windows SDK 10.0.17134). Either build
   copies glut32.dll and its PDB into the run folder when
   glut32_orig.dll is there. From the command line:

    MSBuild src/eryx.sln /p:Configuration=Debug /p:Platform=x86

   F5 in Visual Studio starts the run folder's exe with that folder as
   the working directory, under the debugger, with the shim's symbols.

   The exe imports three names from glut32.dll - glutSolidCube,
   glutWireCube, glutSolidTorus [verified, its import table]; the shim
   forwards all three to glut32_orig.dll.

2.  What the shim changes

   On load it checks every byte it will change against the listing and
   patches nothing unless all of them match:

   +---------------------+------------+---------------------------------+
   | What                | Where      | Becomes                         |
   +=====================+============+=================================+
   | g_musicOn           | 0x004530f0 | 0: no FMOD, no music - unless   |
   |                     |            | ERYX_SHIM_MUSIC=1               |
   +---------------------+------------+---------------------------------+
   | Timer_Seconds entry | 0x004014b0 | JMP to the shim's copy, which   |
   |                     |            | can drop the time (pause) and   |
   |                     |            | serves the keys and the agent   |
   |                     |            | once a frame                    |
   +---------------------+------------+---------------------------------+
   | CheckDlgButton IAT  | 0x0044425c | Music unticked and disabled,    |
   |                     |            | Windowed ticked                 |
   +---------------------+------------+---------------------------------+
   | SwapBuffers IAT     | 0x00444014 | reads a frame back for DUMP     |
   +---------------------+------------+---------------------------------+
   | ShowWindow,         | 0x00444284 | fixed-step mode: the window     |
   | SetForegroundWindow,| 0x00444280 | shows without activating        |
   | SetFocus IATs       | 0x0044427c | (SW_SHOWNA), the other two do   |
   |                     |            | nothing, and the focus goes     |
   |                     |            | back to the window that had it  |
   +---------------------+------------+---------------------------------+
   | g_showSetupDialog,  | 0x004530fc | fixed-step mode only: 0, so no  |
   | fixed-step mode     |            | dialog - 1024 x 768 windowed,   |
   |                     |            | the release's own defaults      |
   +---------------------+------------+---------------------------------+
   | WinMain's g_active  | 0x0040a3f5 | fixed-step mode only: NOPs, so  |
   | test                |            | the demo draws in the background|
   +---------------------+------------+---------------------------------+
   | WinMain's Esc test  | 0x0040a407 | fixed-step mode only: JMP for   |
   |                     |            | JZ, so Esc never starts the     |
   |                     |            | ending                          |
   +---------------------+------------+---------------------------------+

   The fixed-step patches are checked and applied as a set; if one
   differs the log says so and the mode stays off.

   In fixed-step mode the shim opens no console - AllocConsole would
   bring it to the front - so its log is shim.log alone, and nothing of
   the run ever takes the focus: keys typed into another window, Esc
   included, stay there.

   Demo_DrawFrame calls Timer_Seconds twice a frame and takes the frame
   time as the difference; the hook serves the agent on the first call,
   recognised by its return address 0x00402eed. Timer_Reset writes the
   timer's total and counter directly and is left alone.

   Keys, while the demo window has focus: Space pauses and resumes the
   demo clock (and FMOD, if ERYX_SHIM_MUSIC let it play).

   Environment switches:

    ERYX_SHIM_FIXED=1     fixed-step mode, section 5
    ERYX_SHIM_NOVSYNC=1   swap interval 0 from the first swap
    ERYX_SHIM_WATCH=...   watchpoints armed before the load, 3.1
   ERYX_SHIM_MUSIC=1     let the dialog's Music box decide; NOT for
                          test runs, which are always without music

   agentctl.py launch sets the first two and removes the third.

3.  Commands

   Run as py -3.10 tools/agentctl.py ... from the repository root, in
   PowerShell or cmd - a sandboxed shell may not see the pipe. The
   pipe, \\.\pipe\eryx_shim, opens on the demo's first frame.

   +-------------------------------------+--------------------------------------------------+
   | Command                             | Does                                             |
   +=====================================+==================================================+
   | launch [--vsync]                    | starts the run folder's exe in fixed-step mode,  |
   |                                     | without vsync unless --vsync; waits for frame 0  |
   +-------------------------------------+--------------------------------------------------+
   | STATUS                              | frame, g_demoTime (clock=), pause, music, the    |
   |                                     | demo object's clock C (scene=) and the map       |
   |                                     | scroll C * 1.2 (scroll=), the load time, the     |
   |                                     | step, hooks, trace lines                         |
   +-------------------------------------+--------------------------------------------------+
   | READ addr=X len=N                   | up to 4096 bytes as hex; -f FMT unpacks, -x      |
   |                                     | prints raw                                       |
   +-------------------------------------+--------------------------------------------------+
   | WRITE addr=X value=HEX              | up to 128 bytes, code or data; replies was= for  |
   |                                     | the undo                                         |
   +-------------------------------------+--------------------------------------------------+
   | HOOK add addr=X [len=N] [tag=T]     | arm one of 16 patch hooks (section 4)            |
   | [cap=N] [when=...] [in=F[,G]]       |                                                  |
   | [log=...] [texdump=OP path=FILE]    |                                                  |
   +-------------------------------------+--------------------------------------------------+
   | HOOK del idx=N, HOOK clear,         |                                                  |
   | HOOK list                           |                                                  |
   +-------------------------------------+--------------------------------------------------+
   | TRACE [keep] [path=FILE]            | the hook hits since the last drain, oldest first;|
   |                                     | path= writes them all to FILE                    |
   +-------------------------------------+--------------------------------------------------+
   | PAUSE [on|off]                      | as Space; no argument toggles                    |
   +-------------------------------------+--------------------------------------------------+
   | TEXDUMP tex=N [path=FILE]           | a GL texture's size and format; with path= its   |
   |                                     | pixels                                           |
   +-------------------------------------+--------------------------------------------------+
   | STEP [n=N] [dt=S]                   | N frames at the fixed step, then held            |
   +-------------------------------------+--------------------------------------------------+
   | RUN_TO clock=X [exact]              | frames until g_demoTime reaches X; exact lands   |
   |                                     | on X by shortening the last step                 |
   +-------------------------------------+--------------------------------------------------+
   | RUN_TO scene=X                      | frames until the demo object's clock C reaches X |
   +-------------------------------------+--------------------------------------------------+
   | DUMP path=FILE, or dump F.png       | the last frame drawn; dump writes it as RGB PNG  |
   +-------------------------------------+--------------------------------------------------+
   | CANCEL                              | stops the running STEP or RUN_TO                 |
   +-------------------------------------+--------------------------------------------------+
   | WATCH add addr=X [len=1|2|4] [w]    | a data watchpoint, one of 4 (section 3.1)        |
   +-------------------------------------+--------------------------------------------------+
   | WATCH list, WATCH hits [slot=N],    | the slots; every instruction that hit, with its  |
   | WATCH del slot=N, WATCH clear       | count and first and last frame                   |
   +-------------------------------------+--------------------------------------------------+
   | QUIT                                | exits                                            |
   +-------------------------------------+--------------------------------------------------+

   STEP and RUN_TO need fixed-step mode. A RUN_TO cannot go back -
   relaunch. Map_DrawCubes and Map_DrawObjects reseed rand with 0x392fa
   every call (effects/level.txt 3), so runs that take the same steps
   draw the same frames.

   The trace keeps the newest 131,072 hits; beyond that dropped= counts
   the oldest lost. One reply carries about 300 lines, so TRACE says
   more=N when hits are left over and agentctl.py keeps draining until
   none are; TRACE path=FILE writes all of them in one go.

   A hook costs time on every hit. Obj_DrawById is hit three times per
   placed object per frame - 72 at g_demoTime 75 [observed]. Arm a
   heavy hook after the RUN_TO that reaches the frames you want.

3.1.  Watchpoints

   WATCH uses the CPU's four debug registers (src/shim/watch.c): a
   watched address traps on every read and write (or writes only,
   with w) by the demo's thread, and a vectored exception handler
   counts the instruction after the access. The pipe thread is not
   watched, so READ never hits. Data breakpoints are 1, 2 or 4 bytes,
   aligned; for a double, watch its high dword.

   To catch the load too, set ERYX_SHIM_WATCH before the launch - hex
   addresses, comma-separated, each with an optional :LEN and w:

    $env:ERYX_SHIM_WATCH = '45af0c,45af14,5934c4:4'
    py -3.10 tools/agentctl.py launch
    py -3.10 tools/agentctl.py RUN_TO clock=184 exact
    py -3.10 tools/agentctl.py WATCH hits

   They are armed when the window first shows, before GL_Init loads
   anything. A field with no hits from the load to 184 s is never
   touched [observed] - structs/ctx.txt 4 is the first use.

   THE HANDLER MUST NEVER TOUCH WATCHED MEMORY: the access traps again
   inside the handler, recursively, until the stack is gone. That is
   why WATCH reports no values; READ them.

4.  Addresses, field paths and hooks

   Addresses are hex, or a name from the Ghidra exports with an
   optional +OFF (tools/sym.py), in addr= and in abs operands. A field
   path - Eryx_Face@ADDR.v - resolves through the exported maps
   (tools/maptypes.py), so only what is typed in Ghidra.

   Every hook in the shim is a patch hook: the instructions covering
   the first 5 bytes are moved to a stub that saves every register,
   the flags and the x87/SSE state, logs, and runs them. The agent
   refuses a site whose first instructions branch, call or return.
   NOTHING MAY JUMP INTO THE MIDDLE OF THE BYTES IT REPLACES - check
   the site's cross-references in Ghidra first. log= and when= take
   eax ... edi, efl; a0 ... a9 (the stack arguments at an entry, one
   dword each - a double takes two); ra; a b, w, l, f or d read at
   operand+offset (absd+45a340 is g_demoTime); a2s for a string; tex0
   ... tex7; vp0 ... vp3; the GL matrices; and st0 ... st7, the x87
   registers at the hooked instruction.

   A number in when= is hex only with 0x: when=ra=0x00402eed. Without
   the prefix it is not read as hex, and the condition silently never
   matches.

   when= takes up to 8 tests joined by & (and) and | (or); && and ||
   work too. & binds tighter than |, there are no brackets, and the
   tests run left to right. A test is one of

    operand=N  operand!=N  operand<N  operand>N  operand<=N  operand>=N
    operand:LO..HI        LO <= value < HI
    operand               the value is not zero

   An integer operand compares as unsigned 32 bits; a float operand (an
   f or d read, st0 ...) as a double.

   in=F narrows a hook to hits whose ra is inside function F, by name
   from the maps - agentctl.py turns it into ra:START..END from F's
   size in function_map.txt and puts it into every |-group of the
   when=. in=F,G is either function; in=0x412120..0x413020 is an
   explicit range. It counts against the 8 tests.

   One hook per address. A hook logs at most cap= hits, 200 unless
   given, and then goes quiet with nothing in the trace to say so;
   cap=0 is no limit. Hits that when= rejects do not count.

   A hook can sit on a DLL entry point too: opengl32's start with the
   5-byte hot-patch prologue, and the address is the IAT entry's
   contents at run time. There espf+4 ... is the first float argument,
   by value.

5.  Fixed-step mode

   With ERYX_SHIM_FIXED=1 there is no dialog, and the shim holds the
   demo inside Timer_Seconds at the start of every frame, serving the
   pipe and the window, until a STEP or RUN_TO gives it a step. Each
   step adds dt (1/60 s unless dt= changes it) to Timer_Seconds'
   total, so g_demoTime moves by exactly dt a frame from 0 and the demo
   object's clock C by 1.8 dt (more from 160 s) from -5 [observed:
   C = 13.0 at g_demoTime 10 and 130.0 at 75]. Unpaused, it runs free
   at dt per frame, paced to the wall clock.

   The load is not affected: it runs before the first frame. The shim
   logs its length, from the shim's load to the first frame (0.40 s
   [observed]).

6.  Open questions

   o Whether a Debug-build F5 session can step through the shim while
     the demo holds the window; not tried.
   o The demo ends itself at g_demoTime 184.5 through _exit; in
     fixed-step mode a STEP that crosses it gets no reply.
