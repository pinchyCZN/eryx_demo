# PCDEMOS/eryx - Windows OpenGL demo reverse engineering

**`README.md` is what this project is. This file is the rules for
working in it**, and it is the one document here exempt from rule 10 -
see 10.2.

Rule numbers are fixed because the tools cite them. Where a number has
a gap, nothing is assigned to it.

## Project context

Reverse engineering Beyond the walls of Eryx by ASD (Andromeda Software
Development), a 2007 Windows PC demo, in Ghidra: naming it, typing it,
and reconstructing its visual effects in a port that runs on Windows
and in a browser.

**The mission is the EFFECTS, not the whole program.** The window
setup, the loaders, the music playback, the CRT and the third-party
libraries are means to an end. Attribute them, bound them, and leave
them. What we are after is each scene's rendering - its GL state, its
geometry, its camera, and the maths that drives them.

**One demo, two builds.** The release ships two executables. They
differ in ONE function and nothing else [verified, byte comparison and
disassembly - `docs/overview.txt` 3]:

```
reverse/ghidra/ASD-Beyond the walls of Eryx.exe
    466,944 bytes  SHA-1 d9a56f361a658cf30a719f163490115b4962dca4
    THE BASE. Every name, type and comment goes here.

reverse/ghidra/ASD-Beyond the walls of Eryx - older machines.exe
    466,944 bytes  SHA-1 227481e1f69f17de320ac890bd79e63b5e15b79e
    a comparison specimen. Not annotated.
```

Quote the file names as they are, spaces included. In prose the main
build is "the exe" and the other is "the older-machines build".

`docs/overview.txt` holds the demo's own facts - the sections, the
libraries, the data files it names, the two builds, and what is open.
**Read it before any effect note.**

### This is 32-bit MSVC C++ on Windows, and that shapes everything

- **Little-endian, flat 32-bit, based at `0x00400000`, relocations
  stripped and no ASLR flag** [verified, PE header]. One spelling per
  address, and the Ghidra address is the live address in the running
  process. DLL addresses are NOT - they load wherever Windows puts them.
- **It is COMPILED C++.** MSVC, linker version 7.10 (Visual Studio .NET
  2003) [verified, PE header], with a static CRT and the C++ standard
  library (iostreams, `std::` exceptions) [inferred, RTTI strings and
  no `msvcr*.dll` import]. So there IS a compiler runtime to fence off,
  and there ARE calling conventions the decompiler can lean on -
  `__thiscall` with `this` in `ECX`, `__stdcall` for Win32 and GL,
  `__cdecl` for the CRT.
- **RTTI names no class of the demo's own** [inferred, a string scan
  finds only CRT and `std::` type descriptors], yet the demo IS an
  object with a vtable: `g_demo`, built by `Demo_Construct`, whose
  slot 1 `Demo_Render` draws each frame [verified]. Its name is ours;
  methods are named `Demo_Verb` by rule 6.1. If the RTTI analyzer turns
  up a class of ASD's, its name is the demo's own word and wins.
- **The floating point is x87** [verified for the demo's code]. The
  one SSE2 code is the CRT's `__pow_pentium4`, which `_CIpow` picks at
  run time (`docs/subsystems/libraries.txt` 1). The decompiler's float
  handling is at its weakest here - rule 6.2.
- **A lot of this binary is not ASD's code.** The MSVC CRT and C++
  standard library, and an OpenGL extension loader that carries a long
  table of extension entry-point names (`glColorTableSGI`,
  `glSecondaryColor3bEXT`, ... ) [verified, strings; which library is
  open]. **Identify a library function, name it, and move on.** Function
  ID and a source match are cheaper than reading it.
- **The effects are fixed-function OpenGL 1.x**: immediate mode
  (`glBegin`/`glVertex3f`), display lists, `glLightfv`/`glColorMaterial`
  lighting, GLU for the
  projection and camera, GLUT for `glutSolidCube`, `glutWireCube` and
  `glutSolidTorus`, and `wglUseFontOutlinesA` for 3D text [verified,
  import table]. The import names give every GL call away for free;
  the work is in what the arguments are.
- **It also uses Cg**: four programs loaded from `cgeffects/*.cpp`
  (a projected-texture pair and two blurs) [verified, strings and
  decompile] - and **the release does not ship `cgeffects/`**. Nothing
  checks the NULL that `cgCreateProgramFromFile` returns, so in the
  release those programs do not exist [inferred]. **No frame uses Cg
  anyway** - the programs and their render targets are touched only at
  load [verified; observed under the shim]. `docs/subsystems/framework.txt`
  10.
- **The whole demo is one scrolling scene laid out in a bitmap.**
  `textures/map2.bmp` (400 x 50) is the level: its grey pixels raise a
  field of GLUT cubes and its exactly coloured pixels place 25 kinds of
  object, under an orthographic camera that scrolls its 400 columns in
  the demo's 185 s [verified]. `docs/effects/level.txt` and
  `docs/formats/map2.txt`. Three things that look like mistakes are the
  original's and stay: negative `glColor` values as the AMBIENT under
  white diffuse light (a tint subtracted from the light - [observed]),
  unnormalised face normals, and a `glTexCoord2f` issued after its
  vertex [verified].
- **The data is outside the exe**: `meshes/` (`.obj` meshes),
  `textures/` (three JPEGs and a BMP), `music/` (one Ogg Vorbis file,
  played through FMOD 3's `FSOUND_Sample_*` API) [verified, the release
  and the import table]. FMOD's `FSOUND_DSP_GetFFTUnit` and
  `FSOUND_GetCurrentLevels` are imported, but **nothing reacts to the
  music**: the values are fetched or copied and never read [verified,
  `docs/subsystems/framework.txt` 4]. The port only plays it.
- **The windowing is raw Win32 plus WGL**: a setup dialog
  (`DialogBoxParamA`), a resolution list built from
  `EnumDisplaySettingsA` (`"%d x %d  (16:9)"`), `ChangeDisplaySettingsA`
  for fullscreen, and a `PeekMessage` loop [inferred, imports and
  strings].

---

## Hard rules

### 1. Git is read-only

Enforced in `.claude/settings.json`. Read commands (`status`, `log`,
`diff`, `show`, `blame`, `ls-files`, `grep`, ...) are allowed.
Everything that mutates a repo, an index, a working tree, or a remote
is denied - including `add`, `commit`, `push`, `pull`, `fetch`,
`checkout`, `switch`, `restore`, `reset`, `rebase`, `merge`, `stash`,
`clean`, `tag`, `remote`, `config`, `init`.

**Commits, branches, and pushes are the user's job, never the agent's.**
When a change is ready to commit, say so and stop.

> This is a guardrail against accident, not a security sandbox. Do not
> route around it - no `sh -c`, no aliases, no helper script that shells
> out to git. If a git write is genuinely needed, ask for it.

A working-tree change is the only copy of itself until the user
commits it. To undo something, make targeted edits to the working
copy - never reach for a git command to do it.

### 2. Ghidra is the source of truth for the binary

Never guess at an address, offset, field, or signature. Read it out of
the database, or out of the generated maps that come from it (rule 7).
If the database is unreachable, stop and say so - do not substitute
recollection for a lookup.

The database is live and shared with the user's open Ghidra GUI.
Renames, retypes and comments are real edits to their project. Batch
them deliberately; do not churn.

```
project   eryx           reverse/ghidra/eryx.gpr in this repository
program   ASD-Beyond the walls of Eryx.exe                     the base
program   ASD-Beyond the walls of Eryx - older machines.exe    specimen
MCP       ghidra_eryx    tools are mcp__ghidra_eryx__*
server    discovered by project name - see 2.1, NOT a fixed port
```

#### 2.1. THE PORT TRAP - and the guard that closes it

**A PORT NUMBER DOES NOT IDENTIFY A GHIDRA PROJECT.** More than one
Ghidra is often open on this machine, each serving another project,
and GhidraMCP takes the first free port from 8089 up - so launch order
alone decides which project answers where, and closing one and
reopening another swaps them.

A read against the wrong database is a wasted call. **A WRITE AGAINST
THE WRONG DATABASE SILENTLY CORRUPTS SOMEBODY ELSE'S WORK**, and it is
the one mistake here that cannot be fixed by looking something up
again.

**On this machine the stock bridge falls straight into the trap.** Its
Unix-socket discovery finds nothing on Windows, so it connects to
`GHIDRA_MCP_URL`, defaulting to 8089 - whichever project started first.

So the MCP server here is not the bridge itself but
`tools/ghidra_mcp_guard.py` wrapped around it (`.mcp.json`). The guard:

- scans 8089-8104 and binds to the port reporting project `eryx`;
- re-checks that on every call (at most every 2 s) and follows eryx if
  Ghidra is restarted onto another port;
- REFUSES the call when no Ghidra reports eryx - it never falls back
  to another port;
- filters the bridge's own instance discovery to eryx, so
  `connect_instance` can only ever reach eryx, whatever it is asked.

**No port is pinned anywhere in this project**, and none needs to be.
A pin is correct only until two Ghidras start in a different order,
and a stale pin fails by connecting to the wrong database rather than
by erroring. **The MCP servers for this project are defined in this
project's `.mcp.json` and nowhere else** - not in the user-scope
config - so no other project's session inherits them.

Still, as the first MCP call of a session, confirm it:

```
mcp__ghidra_eryx__list_instances        the project field MUST say eryx
```

`tools/gq.py` is the same guarantee without the MCP: it scans the same
ports, picks the instance reporting project `eryx`, and refuses to run
against anything else. Use it for anything scripted over many
addresses.

```
py -3.10 tools/gq.py who                      prove which database
py -3.10 tools/gq.py find   list_             search the tool names
py -3.10 tools/gq.py sig    rename_data       what a tool takes
py -3.10 tools/gq.py call   get_metadata \
    "program=ASD-Beyond the walls of Eryx.exe"
py -3.10 tools/ghidra_mcp_guard.py BRIDGE --check     what the MCP binds to
```

`DEMO_GHIDRA_URL` overrides `gq.py`'s scan when the port is already
known; it is still refused if that port is not eryx.

#### 2.2. Strict program routing is on - name the program every time

`GHIDRA_MCP_REQUIRE_PROGRAM_SELECTORS=all`. Every call must carry
`program=`. A call that omits it is refused rather than silently
answered from whatever the server had open.

**This matters here: two programs are open and they are nearly the same
binary.** Past `0x004010a0` every address in the older-machines build
is the exe's minus `0x30` [verified]. A rename sent to the wrong one
succeeds, lands on a plausible-looking function, and is not noticed.

- **Work in `ASD-Beyond the walls of Eryx.exe`.** Copy the name exactly,
  spaces included; on a shell command line quote the whole
  `"program=..."` argument.
- **The older-machines build is read-only by convention.** Read and
  compare it; do not name, type or comment it. If its annotations are
  ever wanted, they are carried over from the exe in one deliberate
  pass, never accumulated by hand.

### 3. The import: get it right once

A mis-imported program poisons every address in the project, and the
cost of noticing late is every document written in between.

**The import must be:**

```
loader     Portable Executable (PE)
file       reverse/ghidra/ASD-Beyond the walls of Eryx.exe
language   x86:LE:32:default, compiler windows (Visual Studio)
image base 0x00400000                the PE header's own [verified]
```

Both programs are already imported this way [verified, get_metadata].
**The expected section map is in `docs/overview.txt` section 2**, read
from the PE header. Check the database's memory map against it and
correct the document from the database if they differ.

Analysis options worth having on, and why:

- **Windows x86 PE RTTI Analyzer** - recovers class names and vtables,
  if the demo has any of its own.
- **Function ID** - names statically linked CRT and STL functions, and
  is the cheapest fence around code that is not ASD's.
- **Demangler Microsoft** - for any mangled name that survives.

Do not apply a PDB: there is none, and a PDB from another build would
assert names that do not belong to these addresses.

### 4. Write down what you discover

A finding that exists only in a chat transcript is lost. Anything
learned about a struct, an effect, a subsystem, or a file format goes
into `docs/` **in the same session it was found**. See `docs/README.txt`.

### 5. Separate fact from inference

Every claim in `docs/` carries a tag: `[verified]`, `[inferred]`,
`[observed]`, `[guess]`. `docs/README.txt` section 2 defines them and
says why `[observed]` outranks `[inferred]` for anything visual.

**Renaming a Ghidra symbol is an assertion. Do not assert what you have
not earned.** A name you are not sure of carries `maybe_` and a plate
comment saying what is unconfirmed.

**A type carries its tag in its Ghidra description**, whose first line
is fixed:

```
[verified] origin=00435580  the CRT entry point
```

The exporter reads that line, so the tag and the origin address reach
`struct_map.txt` without a second copy anywhere. A type with no tag
shows up as `src=untagged` and `structmap.py check` reports it. That
report is the most common way a session ends with the work done and the
provenance lost - clear it before stopping.

### 6. Ghidra is a deliverable, not a reference

**This is the central rule of the project.** Low-level research that
turns up something the database does not have goes back INTO the
database, in the session that found it. A name read off a string, a
signature proved by a disassembly, a field whose width you just
established from a `mov dword ptr` - all of it lands in Ghidra. Leaving
it in a chat reply means the next session rediscovers it, and the
database stays the weakest copy of what we know.

So every analysis task closes with three things done, not one:

| Done | Where |
|---|---|
| **renamed** | the function, its parameters, its locals, the globals it touches |
| **retyped** | a struct applied at every site, not just the one being read |
| **documented** | a plate comment on the function; the note in `docs/` |

A function you read and understood and left as `FUN_00401a40` is work
thrown away. If the understanding is too thin to name it, say that in a
plate comment on it - that is still a deposit.

#### 6.1. Naming conventions

- **Free functions: `Subsystem_Verb`** - `Tex_LoadJpeg`,
  `Music_Start`, `Mesh_LoadObj`, `Scene_Draw`. One style, not two.
- **Class methods, if RTTI finds any classes, live in the class's
  namespace**: `Class::Method`. The class name is the demo's own and is
  never changed. **The method must really be IN the namespace**:
  renaming to the literal string `Class::Frame` through the bridge
  leaves it in the global namespace, and then Ghidra cannot type `this`.
  Move it with `Symbol.setNameAndNamespace` in a script.
- **Use the demo's names over descriptive ones.** The asset file names
  (`eryx.obj`, `xeria.obj`, `tarkus1.obj`) and any string the code
  prints are the demo's own words. A scene that draws `xeria.obj` is
  the xeria scene, not "the big ship". Where there is no name, describe
  it.
- **Unverified:** prefix `maybe_` and leave a plate comment stating what
  is unconfirmed. Dropping the prefix later is cheap; a confident wrong
  name costs a future session a wrong turn.
- **Globals:** `g_` prefix.
- **A type we name ourselves is prefixed `Eryx_`**, because Ghidra's
  Windows, OpenGL and CRT archives load hundreds of genuine types into
  the same database, and an unprefixed `Vertex` or `Mesh` of ours is
  indistinguishable from a real one. Anything that IS a real SDK type
  (an FMOD `FSOUND_SAMPLE`, a Cg `CGprogram`) is used as-is and never
  redefined.
- **Never overwrite an existing meaningful name without saying why**,
  and treat an import name, a Function ID match or an RTTI name as
  meaningful - they came from the binary's own metadata.

**The Ghidra server warns against all of the above and it is wrong for
this project.** It wants `TexLoadJpeg` over `Tex_LoadJpeg`, a verb from
a fixed list as the first word, and `snake_case` labels over `g_`.
Those warnings are advisory, the write succeeds, and the conventions
above are the ones we keep. Ignore the warning; do not rename to
satisfy it, and do not re-litigate this per session.

#### 6.2. PC specifics that will cost a session otherwise

- **`ECX` at a call is usually `this`.** A function that reads `ECX`
  before writing it is a `__thiscall` method; give it the type as its
  first parameter and the decompile stops inventing `in_ECX`.
- **A virtual call is `call [reg + N]` off the first dword of an
  object.** `N / 4` is the vtable slot. Resolve it through the vtable
  and name the slot's function before naming the call.
- **Constructors are where sizes come from.** The `operator new` size
  in the caller is the object's size. That is the strongest struct
  evidence there is. A plain C array in `.data` gets its size from the
  loop bounds that walk it.
- **Floats are x87 and the decompiler misreads them.** `fld`/`fstp`
  stacks produce phantom locals and wrong types, and a value can live
  across a call on the FPU stack where the decompiler loses it. Check
  the disassembly before trusting a float expression's shape, and keep
  `float` and `double` as the code has them.
- **`.data` is 2.3 MB of virtual size over 24 KB of file** [verified,
  section table]: large static arrays, zero at load. Mesh and vertex
  buffers are likely here [inferred]; a struct applied to one of them is
  the single biggest readability win in the decompile.
- **GL extension calls are indirect.** Extension entry points are
  fetched with `wglGetProcAddress` into pointers - DATA, and a call
  through one is an indirect call. Establish which entry point a
  pointer holds (the name string passed to `wglGetProcAddress`) and
  name the pointer and the call site after it. `FUN_004010a0` calls
  `wglChoosePixelFormatARB` this way [inferred, the WGL attribute
  constants it passes].
- **Display lists hide the geometry.** A `glNewList` ... `glEndList`
  block draws nothing when it runs; `glCallList` draws it later. Find
  where each list is built before reading where it is called.
- **Code and data in the CRT and library regions are not ASD's.** Do
  not plate-comment a CRT function's internals; name it and leave it.
- **"Subroutine does not return" is a claim to check, not a fact.**
  Auto-analysis marked the CRT's `_free` no-return and cut 177
  functions at their first `free()`; `tools/ghidra/eryx_fix_noreturn.java`
  repaired them. A decompile that stops at an ordinary call, or a
  function whose code ends in undefined bytes, is the symptom - fix the
  flag and rerun that script with the callee as TARGETS.
- **Every function is the demo's or a library's, and says which.**
  Library code carries a `LIB_<GROUP>` tag and its row in
  `tools/ghidra/library_names.tsv` (`docs/subsystems/libraries.txt`);
  add to that table, not to the demo naming scripts.

#### 6.3. Check the maps AND the comments before naming anything

Grep `reverse/exports/` and `docs/` for an address before assigning a
name, and search the plate comments too. A global's identity is often
already written in the comment of a function nobody has read yet, and
naming it again from scratch is how one symbol gets renamed three times
- once in the wrong direction - while the answer sits in a plate
comment the whole time.

Searching for an address is cheap and belongs *before* reasoning about
what something means, not after.

#### 6.4. Save the database when the work lands

**Edits are live but UNSAVED. Call `save_program` after any batch of
real changes** - a struct created or retyped, functions renamed, plate
comments written, a script applied. Not after every single call; after
the batch that constitutes the finding.

An unsaved database is one closed window away from losing a session's
work, and the loss is silent: Ghidra reopens looking exactly as it did
before, so there is nothing to notice. Nothing else in this project is a
copy of it - `reverse/exports/` is generated FROM the database, so an
export is not a backup.

**Save before re-exporting the maps**, so the text files can never
describe a state the database would not come back as.

The one caution: saving commits whatever the user's own GUI session has
in flight along with ours. That is normally what they want, but if a
batch turns out to be wrong, say so rather than saving over it.

### 7. Struct layout comes from the maps, never from arithmetic

`reverse/exports/eryx/` holds three files generated from the exe's
database by `tools/ghidra/demo_export_maps.java` (the older-machines
build exports to `reverse/exports/eryx_older/` when asked):

| File | What it holds |
|---|---|
| `struct_map.txt` | every struct, union, enum and typedef we defined |
| `symbol_map.txt` | named data globals - address, type, count, size |
| `function_map.txt` | every function carrying a name somebody chose |

They exist because reading a decompiled function means answering "what
is at `+0x18` of this thing" and "what is `0x00458340`" dozens of times,
and a flat text file answers both with one grep instead of one round
trip apiece.

```
py -3.10 tools/structmap/structmap.py -p eryx whatis 0x00458340
py -3.10 tools/structmap/structmap.py -p eryx off  Eryx_Mesh.verts
py -3.10 tools/structmap/structmap.py -p eryx at   Eryx_Mesh 0x18
py -3.10 tools/structmap/structmap.py -p eryx sym  Mesh_LoadObj
py -3.10 tools/structmap/structmap.py -p eryx check
```

- **Consult the maps first.** Grep by hex offset, field name, symbol or
  address.
- **Do NOT calculate offsets by hand** when the type is in the map.
  `off` and `at` print their working, so the arithmetic can be checked
  against the instruction in front of you.
- **Do not hand-edit the maps.** They are generated; the database is the
  source of truth and the next export discards the edit.
- **Re-export after any session that applied a type or a name**, and run
  `structmap.py check`. A map older than the database is the one way
  this system lies to you.

```
py -3.10 tools/export_maps.py                    every known program
py -3.10 tools/export_maps.py eryx               just one, by folder
```

#### 7.1. THE PROGRAM SELECTOR DOES NOT REACH A GHIDRA SCRIPT

Rule 2.2 makes `program=` mandatory on every call, so the habit is to
add it and trust it. **`run_ghidra_script` accepts it and ignores it.**
A script's `currentProgram` is whatever the Ghidra *tool* has active,
which is normally whatever was imported or clicked last - so the
selector names one program while the export describes another.

It is silent. The export succeeds, prints a plausible count, and the
only clue is the `program:` line the script itself prints. **With two
near-identical builds open, this trap is live from day one.**

So: `switch_program` first, then run the script, then check that printed
line against what you asked for. `tools/export_maps.py` does all three
and fails loudly when they disagree. Use it rather than calling
`run_ghidra_script` directly, and assume the same trap for any future
script under `tools/ghidra/`.

The same goes for `run_script_inline`. Ghidra reports a script that
fails to compile only as "class could not be found";
`py -3.10 tools/javacheck.py` (with `GHIDRA_INSTALL` set) shows the
real javac error. **Every
apply script under `tools/ghidra/` prints `program: NAME` as its
first line and refuses any program but the exe**, and runs through
`py -3.10 tools/run_script.py tools/ghidra/NAME.java`, which switches
first and fails unless that line names the exe. `tools/decompile.py`
checks the same line.

#### 7.2. ONE ADDRESS OR OFFSET HAS EXACTLY ONE OWNING SCRIPT

Apply scripts under `tools/ghidra/` **EDIT, they never REBUILD.** Two
ways of getting this wrong silently destroy work:

- **A script that constructs a fresh `StructureDataType` and adds it
  with `REPLACE_HANDLER` deletes every field the other scripts
  defined.** Look up the existing type and edit it; only construct when
  it does not exist.
- **Two scripts naming the same address fight.** Re-running an older one
  reverts a confirmed name back to its `maybe_` form. When a later
  script takes over an address or an offset, DELETE the entry from the
  earlier one and leave a comment saying who owns it now.

The symptom is silent: the script reports success and the count it
prints is its own, not the total. Print both - "14 from here, 38 named
in total".

**A missing struct is a stop, not a guess.** An honest `undefined4`
beats a confident wrong field. Map what the evidence supports, leave the
rest undefined, and say at the end of the task which types are missing.

### 8. Plain ASCII in everything we write

Every byte in a document, script, or comment we author must be `<= 0x7F`.
No em dashes, curly quotes, arrows, box-drawing, or ellipsis glyphs.
Write `->`, `-`, `...`, `x`, and `+`/`-`/`|` for diagrams.

```
py -3.10 tools/asciify.py --check    ASCII, width, table alignment
py -3.10 tools/asciify.py --fix      transliterate and rewrap
```

The demo's own strings are not covered by this - they are data, read out
of the binary, and get quoted as they are. Neither is anything under
`reverse/`.

### 9. Documents are RFC-style plain text, not markdown

Documents are `.txt`, all under `docs/`: project-level documents at the
top, effect reports in `effects/`, subsystem reports in `subsystems/`,
struct notes in `structs/`, file formats in `formats/`.

**A cross-reference is relative to `docs/`** - `effects/xeria.txt`,
`subsystems/music.txt` - never to the file's own directory.
`tools/checkrefs.py` resolves all of them and is in the closing
checklist. This file and `README.md` are the exceptions - Claude Code
requires the name `CLAUDE.md` and the harness renders it.

```
PCDEMOS ERYX                                               Analysis Note


                             THE MESH LOADER


Abstract

   Body text indented three spaces, wrapped at 72 columns.

Table of Contents

   1. First Section
      1.1. A Subsection

1.  First Section

   +--------------+-------+
   | Column       | Count |
   +==============+=======+
   | aligned with | 2217  |
   +--------------+-------+
```

What follows from that:

- **No markdown syntax in a `.txt` file.** No `#` headings, no
  `**bold**`, no backticks, no `*emphasis*`, no `[text](link)`, no
  `|`-delimited markdown tables. If it needs a renderer to look right,
  it is wrong.
- **Tables are drawn with `+---+` borders and space-aligned columns**,
  `+===+` under the header row. Every `|` row must be exactly as wide as
  the border above it.
- **Numbered sections** (`1.`, `1.1.`) with a Table of Contents.
- **Body indented three spaces, wrapped at 72 columns.** Tables may run
  to 120 including the indent, and so may a deeply indented listing.
- Blocks indented four or more spaces are preformatted - address maps,
  disassembly, diagrams - and are never rewrapped.
- Keep an **Open questions** section in every document. An honest gap is
  more useful than a confident guess.

`py -3.10 tools/rfcfmt.py --fix P` renders a markdown-ish draft as RFC
text. It is a one-way converter, not a round-trip formatter - it refuses
a file already in RFC form. Author new documents in RFC form directly,
and if you do use it, **read the output**: it strips inline markup, so a
passage about markdown comes out mangled.

The full conventions, the evidence tags and the templates are
`docs/README.txt`.

### 10. Record facts, not the journey - and record each one once

Documentation says **what the code does and why**. It does not narrate
the search that found it. Do not write "we first thought X, then found
Y" - write Y. No "this took three sessions", no restating what a
previous section established, no summary of the summary.

The one exception is a marked trap: if an approach looks obviously right
and is actually wrong, say so in a sentence. "`ECX` is live at entry, so
this is a method, not a free function" is a fact about the problem. "I
typed it as `__cdecl` first" is a diary entry.

**One fact, one home:**

| What | Where it lives |
|---|---|
| addresses, instruction-level evidence | the Ghidra plate comment |
| struct offsets, strides, sizes | the Ghidra type -> `struct_map.txt` |
| a type's evidence tag and origin address | the Ghidra type description |
| what an effect does, and its maths | `docs/effects/` |
| what a subsystem does | `docs/subsystems/` |
| a file or asset format | `docs/formats/` |
| the demo's own facts, status, open list | `docs/overview.txt` |
| why the C is shaped this way; divergences | the `src/` comment |
| project rules | this file |

Everything else **points at** that home - `see effects/xeria.txt 3.2` -
and does not restate it.

**Correct in place; never append.** When a fact changes, edit the
sentence that is now wrong. Leaving it standing with a correction beside
it produces two statements, one of them false, and the reader cannot
tell which.

**AN ANSWERED OPEN QUESTION IS DELETED, not annotated.** Move its fact
into the body and remove the bullet. `ANSWERED:` and `RESOLVED:`
prefixes in an Open questions list are the most common way this rule
gets broken.

#### 10.1. The test, and the check

This rule gets broken anyway, so it has a tool rather than another
paragraph.

```
py -3.10 tools/journalcheck.py          every hit, with its category
py -3.10 tools/journalcheck.py --count  just the totals
```

Its patterns were each measured against a real body of documentation
before being added. Ones that fired on legitimate prose were dropped
rather than kept with exceptions - a check with known false positives
stops being read.

#### 10.2. The journey has a home, so it stops leaking

**`notes/` is the only place the search may be written down.** It is
gitignored, no check reads it, and it may be deleted at any time.

It exists because the journey otherwise has nowhere to go. Rule 10 bans
it from `docs/` and rule 18 bans it from the code, so without a home it
goes into whichever is being written - and once `commentbudget.py`
bites on source, the leak moves into `docs/`. A note with a home does
not leak.

**A fact in `notes/` is a fact lost.** `checkrefs` does not resolve
its links and nobody greps it. The test is still rule 10's: the
BINARY goes to `docs/`, the history of our work on it goes here.

#### 10.3. Comments must sit against what they describe

`tools/commentcheck.py` reads every file under `src/` but
`third_party/`.

```
py -3.10 tools/commentcheck.py             every finding
py -3.10 tools/commentcheck.py --selftest  prove each rule fires
```

`journalcheck.py` polices what a comment SAYS. This polices where it
SITS and whether it still points at anything:

| Finding | What it means |
|---|---|
| **orphaned** | a block comment with nothing under it - something got inserted between it and what it described |
| **stacked** | two block comments in a row - a second explanation bolted beside the first, not replacing it |
| **dead-origin** | an `ORIGIN` address no export carries any more |
| **bare-address** | an address in a comment that is in no export, so a reader cannot check the claim |

**An orphaned comment is the characteristic AI failure here** and it
accrues silently: each insertion is locally reasonable and the
wreckage only shows up when someone reads the file top to bottom.

The address checks are the stronger half. An `ORIGIN` is the only
part of a comment that survives a rename, so a stale one is worse
than no comment - and a bare address in no export means rule 6 was
skipped: the finding was written into a comment and never into the
database.

**Run `--selftest` after touching the tool.** A linter that has never
been seen to fire is not a linter.

#### 10.4. Why there is no journal database

A store of comments keyed by file and function, with the code left
bare and a sweep at the end, has been considered and rejected:

- **Distance causes staleness; it does not cure it.** A comment
  beside the code is at least seen when the code changes. One in a
  database never is.
- **It breaks `ORIGIN`.** The address is the link back to the
  binary and has to be AT the code - rule 18.
- **It deletes the forcing function.** `commentbudget.py` works
  because comments cost lines in a file. A database is unbounded,
  which is the condition under which more gets written, not less.
- **Dangling rows are the orphan problem, moved somewhere nobody
  looks.**

The staging instinct behind it is sound, and `commentbudget.py
--reduce` is where it lives: a sweep that happens continuously
instead of one deferred to an end that never arrives.

**THE TEST A SENTENCE MUST PASS: does it describe the BINARY, or the
history of our work on the binary?** A reader who has never seen a
previous session should not be able to tell that there were any.

| Banned | Write instead |
|---|---|
| "this was called `Scene_Draw` for several sessions" | "`Scene_DrawXeria` draws the ship pass" |
| "ANSWERED: `stars.jpg` is the background" | delete the bullet; state it in the body |
| "the first string sweep missed them" | ".rdata holds 19 mesh file names" |
| "that cost four wrong names" | nothing - delete it |

Both columns carry the same fact. The left also carries us.

**CLAUDE.md itself is exempt and nothing else is.** A rule needs its
rationale, and "this cost three renames of one symbol" is what stops
the next person undoing it. That licence does not extend to
`docs/`.

### 11. Running the demo

**The agent MAY run the demo**, and should want to - this is a visual
artifact and `[observed]` evidence is the only kind that settles what
an effect looks like. It is a native Windows program, so it runs
directly; there is no emulator in the way.

**The release is in `reverse/ghidra/`**: both exes, their DLLs (`cg.dll`,
`cgGL.dll`, `fmod.dll`, `glut32.dll`) and the `meshes/`, `textures/` and
`music/` folders. The demo loads its data by relative path [inferred,
the strings are relative], so it runs from a folder holding the whole
release.

**Run it from a copy in `reverse/patched/run/`**, never from
`reverse/ghidra/`, and **ALWAYS WITH MUSIC OFF** - the user's standing
instruction for every test run:

```
py -3.10 tools/rundemo.py [--every S] [--until S]     from PowerShell
```

answers the setup dialog by window messages (Music unticked, Windowed
ticked, Run), screenshots the window every S seconds of wall time into
`%TEMP%/eryx_run/`, and closes the demo. Run it from PowerShell: the
sandboxed Bash cannot reach the desktop. Wall-clock captures have
about a second of timing slack - for anything exact, use the shim.

**THE SHIM IS THE INSTRUMENT** (`src/shim/`, a stand-in `glut32.dll`
built by `src/eryx.sln`): it forces the music off, ticks Windowed,
and serves the agent pipe `\\.\pipe\eryx_shim`.

```
py -3.10 tools/agentctl.py launch                 fixed step, held at frame 0
py -3.10 tools/agentctl.py RUN_TO clock=75 exact
py -3.10 tools/agentctl.py dump frame.png
py -3.10 tools/agentctl.py HOOK add addr=Obj_DrawById log=a3
```

`launch` starts it with no dialog, no music and a fixed clock, so a
frame is reproducible exactly. `tools/README-agent.txt` is its
reference. Run the client from PowerShell: the sandboxed Bash cannot
see the pipe. **Rebuild the shim after any change to `src/shim/` or
`src/agent/`** - `launch` refuses a run-folder DLL older than its
sources.

What the permission to run does not extend to:

- **THE ORIGINAL FILES ARE STOCK AND STAY STOCK.** Never write to
  anything under `reverse/ghidra/` - not to patch, not to "fix" a
  header, not to drop a DLL in. A tool that transforms an original
  writes to `reverse/patched/`, `reverse/extracted/` or `%TEMP%`, never
  over its input. A run that needs a modified folder runs from a copy
  in `reverse/patched/`.
- **A run produces `[observed]` evidence, not `[verified]`.** A
  screenshot says what it looked like; it does not say what the code
  does.
- A prediction that would need a run to confirm stays tagged as a
  prediction until the run happens. Do not quietly promote it.
- Say what you ran and how, so the result can be reproduced.

#### 11.1. Live reads and the debugger

Read the running demo with `ReadProcessMemory` - no ASLR, so a Ghidra
address is the live address - and use an external debugger only when a
read cannot answer: the demo runs on a clock that a breakpoint moves.

### 12. Never fake the look

**Match the original's CODE, not a capture of it.** When a reconstructed
effect looks wrong next to the real demo, the fix is to find the code
that produces the right result - never to add something that produces
the right pixels.

**WE DO NOT INVENT CODE TO MATCH VISUALS.** Banned, however tempting:
hardcoding a constant, colour or timing that "looks right" instead of
reading it out of the binary; inventing a light position, a material, a
blend mode, a fog colour or a camera path to stand in for one we have
not located; tuning a magic number until the output matches a
screenshot.

This rule carries particular weight here because **the look is simple
and the assets are ordinary files** - `.obj` meshes under fixed-function
lighting. It is easy to load a mesh, put a default light on it, and
call the scene understood. The light, the material, the shade model,
the camera and the timing are what the code says they are. Read the
code.

`[observed]` evidence is for deciding what to go and read, and for
catching a wrong colour. It is never a licence to implement the
observation directly.

### 13. Python is `py -3.10`

Run scripts through the launcher: `py -3.10`, which finds the
interpreter wherever it is installed. Do not assume `python` is on
PATH. Ask before assuming a pip install; nothing beyond the standard
library is required by anything in `tools/` today. (`capstone` is
installed for `py -3.10` and is handy for a quick disassembly outside
Ghidra; nothing in `tools/` depends on it.)

### 14. Scratch files go to the temp directory

Test exports, one-off scripts, and debug output go to the session
scratch directory or `%TEMP%`, resolved via the environment variable -
never a folder literally named `%TEMP%` inside the repo. Repo paths are
for persistent artifacts: `reverse/exports/*/*.txt`,
`reverse/extracted/*`, `docs/*.txt`, `src/`.

`structmap.py` honours `DEMO_EXPORTS` so a trial export can be checked
in a scratch directory before it replaces the real one.

---

## The reconstruction

**The port runs on Windows and in a browser**, built from the exe's
code. It is `src/eryx/` - `docs/subsystems/port.txt` is its shape, its
builds, how it is checked and its divergences. `src/shim/` and
`src/agent/` are tools for the ORIGINAL, and say `OURS` on every
function; linking `src/agent/agent_core.c` into the port's Debug build,
so one client drives both, is open (`port.txt` 8). The rules below are
in force for all of `src/`.

**`src/` IS THE RECONSTRUCTION. `tools/` IS THE ARCHAEOLOGY
BENCH.** They are split by the KIND of work, not by stage, and neither
feeds the other. Rules 15 to 20 apply to everything in `src/`, including
test programs.

**EFFECTS GO STRAIGHT INTO `src/`. There is no Python prototype
stage.** Python in `tools/` is for cracking formats and reading the
live process - the work Python is best at - and its results land in
`src/` and `docs/`.

**This is a REIMAGINING, not an emulation**, until the user says
otherwise. Running the original already reproduces the demo exactly.
The judgement calls are the point - but the line is narrow: **enhance
the sampling of the demo's own data, never substitute data of our
own.** Rule 12 still bans inventing a colour, a light or a constant.

Decisions taken by the user:

- **The exe is the base.** The port transcribes
  `ASD-Beyond the walls of Eryx.exe`; the older-machines build's single
  difference (no multisampling) is a setting, not a second code path.
- **A browser port is the target.** The code is shaped for the web from
  the start (rule 20's core/host split).
- **C++98, 32-bit.** The original is C++, so the port is; plain C is
  preferred where a piece is C-shaped. Whether ASD wrote a given part as
  C or C++ is settled case by case from the binary, and where they put
  a C++ wrapper over C code the port does the same.
- **Desktop is OpenGL 3.3 core; the browser is WebGL 2** (OpenGL ES 3.0,
  GLSL ES 3.00). The original's fixed-function GL 1.x goes through one
  shader layer of ours with the original's call shape (rule 15).
- **JPEGs: jpgd**, the decoder the exe itself links
  (`docs/subsystems/libraries.txt` 2), in `src/third_party/jpgd/`,
  changed in two places marked MODIFIED to call the exe's MMX IDCT and
  table scaling (`src/eryx/core/jpeg.cpp`). It decodes the release's
  JPEGs byte for byte as the exe does (`docs/subsystems/port.txt` 4).
- **ONLY WHAT THE RELEASE USES IS PORTED.** Code that is built and never
  reaches a frame, or that tries a file the release does not ship and
  carries on without it, is not transcribed and its file is not
  opened: the .3ds reader, Cg, the render targets, the pbuffer, the
  dead demo members, the unused context, the developer paths.
  `docs/overview.txt` 5.5 is the list. A dead part is not "fixed"; it
  is absent, and the one place that would have called it says so with
  a deliberate-divergence comment (rule 18). Rule 17's whole-function
  rule applies to the functions that ARE ported: a live function
  keeps its live statements, and drops only the calls into dead
  parts. Code that does draw stays faithful (rules 12, 15).

- **Music: stb_vorbis** for `music/` (Ogg Vorbis) on Windows, v1.25,
  unmodified, in `src/third_party/stb_vorbis/` with its licence (public
  domain or MIT); the browser decodes the Ogg itself (Web Audio).
  `src/third_party/` is other people's code: rule 18's ORIGIN/OURS
  test, `commentcheck.py`, `commentbudget.py` and `tabify.py` skip it.
  Copy in only the files a build needs.
- **Win32 first, then the web**, the code shaped for the web from the
  start (rule 20): both builds exist (`port.txt` 2, 2.1).
- **The renderer was modernised after the port**: gl1 keeps the
  original's calls and draws the shapes that never change - the GLUT
  cubes and torus, `Mesh_Draw`'s meshes - from GPU buffers, recorded at
  load (`port.txt` 3, 3.2). Frames stay the original's.
- **The 3D text's font: Liberation Mono Bold**, in
  `src/third_party/liberation_mono/` (GPL 2 with the font exception,
  shipped as its own file beside the exe, never compiled in), read by
  **stb_truetype** (`src/third_party/stb_truetype/`, public domain).
  It has Courier New's metrics, so only the letters' shapes differ
  from the original's (`docs/subsystems/port.txt` 3.3).

### 15. A transcription, not an impression

Rule 12 applies hardest of all here, because a window is exactly where
faking it is easiest and most tempting.

- **One function per Ghidra function, carrying the database's name.**
  A free function keeps its `Subsystem_Verb` name.
- **Every routine's header comment opens with `ORIGIN` and the
  address**, so any number in the file can be checked against the
  listing.
- **Transcribe the form the code uses, not the form the maths reduces
  to.** If the code computes a rotation as three separate sin/cos
  products, `src/` writes those products and `docs/` records the
  identity. The identity is a description, not a licence to
  substitute.
- **Keep the numeric types.** `float` stays `float` and `double` stays
  `double`; an `int` truncation from `__ftol` stays a truncation; a
  `short` that wraps keeps wrapping. MSVC's x87 code can compute at
  higher precision than the declared type - where that shows, note it.
- **GL calls stay GL calls** where the target has them, with the same
  arguments in the same order, and with `GL_` enum names rather than
  raw numbers. A state change the original makes is made, even if it
  looks redundant. Fixed-function state the target lacks (lights,
  materials, the matrix stack, immediate mode) goes through one layer
  of ours that keeps the original's call shape and says `OURS`.
- **Where a value is not known, refuse.** No placeholder colour that
  happens to look like the capture. Draw it visibly wrong and say so in
  the window title. A plausible value would be a rule 12 violation
  wearing a proof-of-concept hat.
- **Anything ours is labelled ours.** A viewer, a free camera or a
  scene skip that is not in the demo says so.
- **Load and decode once, at startup.** A frame must touch no file.

### 16. The target is readable code

The language standard is a user decision (above); whatever it is, it is
written as that period's code and nothing later, and the indentation
rule holds: **TABS INDENT, SPACES ALIGN** in every `.c`, `.cpp`, `.h`
and `.glsl` - one tab per nesting level, then spaces out to the column
a wrapped line lines up under (`tools/tabify.py`).

The goal is **code that reads like the effect**, not code that reads
like a decompiler. The decompiler's output is the starting point and
no more:

- Reconstruct the maths. A reciprocal multiply is a divide and should be
  written as one, with the original's form noted if the rounding
  differs.
- **A class the demo has stays a class**, with its RTTI name and the
  virtual methods in the original's vtable slot order. A field keeps
  the offset it has in the Ghidra type where the layout matters, and
  says it in a comment where it does not.
- Keep the original's numeric widths and overflow behaviour where the
  effect depends on them.

### 17. Import whole functions, not slices

**One C function per Ghidra function, carrying the database's name.**
Start from the decompiler's C and fix it up. Do not transcribe only the
part of a function the current task happens to need - a half-imported
function looks finished and is the hardest kind of gap to find later.

Inlined library code - an STL container's growth, a `std::string`
copy - is not ASD's function. Replace it with the plain C it amounts
to, and say so where it matters.

### 18. Comments: `docs/` is the default, `src/` is the exception

**The failure mode this rule exists to stop: a one-line fix carrying
five lines of comment.** That is not documentation, it is a changelog
written into the code.

Comment **whole functions**, not individual edits. A function gets a
header comment saying what it does. A three-line fix inside it gets
**zero** comments unless it is one of these:

| Keep | Why |
|---|---|
| **`ORIGIN` + the address** | address first, name second - names drift, addresses do not |
| **`OURS`** | a routine with no counterpart in the demo |
| **a landmine** | looks obviously right, is wrong. State the PROBLEM as a fact, never the story |
| **a deliberate divergence** | so nobody "fixes" it back |
| **`[open]` / not implemented** | what is missing and what it would take |
| **a magic constant's provenance** | the address it was read from, because rule 12 depends on being able to check it |
| **a non-obvious WHY** | something reading the code cannot give you |

Everything else goes to `docs/` with a one-line pointer, or nowhere. In
particular, delete on sight: the dev journal ("we first thought X",
"fixed the crash by"); restatement of the code; our own debug toggles;
inline disassembly listings, since the `ORIGIN` address IS the listing;
and anything stale, which is the highest priority of all because a
stale comment actively misleads where a missing one merely omits.

**EVERY FUNCTION DEFINITION IN `src/` SAYS WHICH IT IS.** A
transcription opens with `ORIGIN` and the address it came from; a
routine of ours opens with `OURS`. There is no third case, and
`tools/commentcheck.py` fails on one.

The point is not tidiness. Without it a reader cannot tell whether a
piece of arithmetic is the demo's or an invention, and rule 12 turns
on exactly that distinction. `ORIGIN` goes on the DEFINITION, not
only on the declaration in a header - someone reading the `.c` needs
the provenance in front of them.

**`FUN_` and `DAT_` in a `src/` comment are a reference, not a stale
name.** Do not "fix" `FUN_00401a40` to whatever the database now calls
that address. The name carries the address, and the address is the only
thing that survives - lose the `.rep` and a friendly name points at
nothing while `FUN_00401a40` still points at the binary. Writing both is
fine; writing the friendly name *instead* is the loss.

The gate, because the criteria above are a judgement and judgement is
generous toward one's own fresh work (`tools/commentbudget.py` and
`tools/README-commentbudget.txt`):

```
py -3.10 tools/commentbudget.py            net comment <= net code
py -3.10 tools/commentbudget.py --reduce   a sweep: comment must DROP
py -3.10 tools/commentbudget.py --blocks   runs over 12 lines
py -3.10 tools/commentbudget.py --inline   no in-body comments in OURS code
```

Run the first before calling any change done. Going over it is the
signal to move the explanation to `docs/`, never to delete something
true. It reads `git diff`, so it measures against the last commit.

> **The surrounding file is not the standard.** A dense neighbour reads
> as house style; it is evidence of the problem, not licence.

### 19. Discoveries flow BOTH ways

**The database and `src/` describe the same program. A fact learned on
one side is recorded on the other, in the same session.**

The failure this prevents is easy to walk into: work moves to the port,
a struct in `src/` turns out to be wrong, the agent goes back to Ghidra,
finds the missing field, fixes the C and not the database - and from
then on the two disagree with nothing saying which is right.

| Learned while... | Also required |
|---|---|
| fixing `src/` against the binary | apply the field, name or type in Ghidra |
| reading Ghidra for a port question | write it into `docs/` AND the code |
| a struct gains or loses a member | update the Ghidra struct to match |
| a function's real name is settled | rename it in the database too |

This does not mean `src/` must mirror the database's layouts. The
reconstruction may hold a different, simpler struct, as long as the
difference is deliberate and written down. What is banned is the two
drifting apart by accident.

### 20. The core knows nothing about a host

`src/` issues GL calls into a context it is handed and does nothing
else - no window calls, no input polling, no file paths outside one
loader module. A HOST owns the window, the GL context, the input and
the clock, and calls the core once per frame.

**Shape every scene as `frame(scene, tick)`, never a loop.** The
original's `WinMain` loops on `PeekMessage` and draws once per idle
pass [inferred, imports]; find that per-frame entry and keep its
shape. Only the host loops.

**EFFECTS ARE RESOLUTION-PARAMETRIC, and the rule that keeps that
honest is: scale the pixel geometry, never the table domains.** Where
the demo indexes a table or a texture by a screen-derived value,
divide by the scale BEFORE the lookup, so every index stays in the
range the demo uses. A render-target size the demo hard-codes (a
`glCopyTexImage2D` size, say) is a constant with an address like any
other.

The demo's own resolution stays exact and is the reference every other
size is checked against.

---

## Repository layout

```
eryx/
  README.md              what this is
  CLAUDE.md              this file - the rules, for an agent working here
  .mcp.json              this project's MCP servers  [not committed]
  .mcp.json.example      the same, with paths as placeholders
  .claude/settings.json  permissions (read-only git)
  notes/                 the journey - gitignored, rule 10.2
  src/
    eryx.sln               Visual Studio 2017; the shim and the port
    eryx/                  THE PORT - docs/subsystems/port.txt
      host/                  the Windows host (window, setup dialog in
                             eryx.rc, loop, clock, keys, waveOut music)
                             and the browser's (host_web.cpp, music_web.cpp,
                             music.js, the page index.html)
      core/                  glapi (GL 3.3 / GLES3), gl1 (fixed function,
                             retained shapes), glut (GLUT 3.7's shapes),
                             file, jpeg, crt, music (decode), outline (the
                             font's glyphs), profile
      demo/                  the transcription, and viewer.cpp, ours: the
                             camera
    shim/                  glut32.dll for the ORIGINAL - rule 11
    agent/                 the agent pipe core, shared with the port
    gl1test/               gl1 against the driver - port.txt 3.1
    third_party/           other people's code
      stb_vorbis/            stb_vorbis.c v1.25 + LICENSE, for the music
      stb_truetype/          stb_truetype.h v1.28 + LICENSE, for the font
      liberation_mono/       LiberationMono-Bold.ttf + its licence
      jpgd/                  jpgd, MODIFIED in two marked places
  build/                 what eryx.sln makes  [not committed]
  docs/                  everything we discover - RFC-style plain ASCII .txt
    README.txt             doc conventions, evidence tags, templates
    overview.txt           THE DEMO'S facts, the two builds, status, open list
    effects/               one file per scene's effect  <- the mission
    subsystems/            one file per subsystem
    structs/               one file per reconstructed type
    formats/               file and asset formats
  reverse/
    ghidra/                the release and the Ghidra project  [not committed]
      ASD-Beyond the walls of Eryx.exe
      ASD-Beyond the walls of Eryx - older machines.exe
      cg.dll cgGL.dll fmod.dll glut32.dll
      meshes/ textures/ music/
      eryx.gpr / eryx.rep/
    patched/               derived copies  [not committed]
      run/                   a release copy to run the demo in
    captures/              live captures, the test data  [not committed]
    extracted/             carved data  [not committed]
    exports/               GENERATED from the database - see rule 7
      eryx/                  the exe
      eryx_older/            the older-machines build, if exported
        struct_map.txt / symbol_map.txt / function_map.txt
  tools/
    ghidra_mcp_guard.py    the MCP bridge, bound to eryx - rule 2.1
    gq.py                  find and talk to the right Ghidra - rule 2.1
    sym.py                 symbol <-> address, from the exported maps
    maptypes.py            the original's types, from the exported maps
    export_maps.py         the maps - rule 7.1
    decompile.py           decompile one function to a file, long timeout
    run_script.py          run a tools/ghidra/ script, program-checked - 7.1
    gread.py               read doubles, floats, ints, strings from the DB
    javacheck.py           compile tools/ghidra/*.java locally - see errors
    rundemo.py             run the demo muted and windowed, screenshot it
    loadcheck.py           the port's loaded data against the original's
    framecheck.py          a port frame against the original's, same clock
    sampler.py             where the port's frame time goes - port.txt 3.2
    build_web.sh           the browser build (emscripten) - port.txt 2.1
    webdrive.mjs           the browser build in a headless Chromium
    agentctl.py            the agent pipe client, shim or --port - rule 11
    README-agent.txt       the shim, its patches, switches and verbs
    checkrefs.py           every doc cross-reference resolves
    journalcheck.py        no dev-journal writing in docs  [rule 10]
    asciify.py             ASCII and width rule: --check / --fix
    rfcfmt.py              markdown draft -> RFC text
    rewrap.py              re-wrap over-wide prose at 72 (not --fix)
    tabify.py              tabs indent, spaces align - rule 16
    commentcheck.py        comments against what they describe - 10.3
    commentbudget.py       net comment <= net code - rule 18
    README-commentbudget.txt
    ghidra/
      demo_export_maps.java  the database -> the three maps
      eryx_import_protos.java    owner: GL/GLU/GLUT/FMOD/Cg prototypes
      eryx_names_framework.java  owner: framework names and plates
      eryx_names_scene.java      owner: scene, object and mesh names
      eryx_types_mesh.java       owner: Eryx_Vec4, Eryx_Face, Vec4_*
      eryx_types_ctx.java        owner: Eryx_Ctx at g_ctx, Eryx_Xform
      eryx_range_refs.java       read-only: every reference into a range
      eryx_disp_refs.java        read-only: constant operands in ranges
      eryx_unnamed.java          read-only: every FUN_, with callers
      eryx_names_library.java    owner: LIB_ tags and library names,
                                 from library_names.tsv
      eryx_fix_noreturn.java     repair: fall-throughs after a call
      eryx_fix_fragments.java    repair: fold a split-off body back
      eryx_glee_stubs.java       owner: GLee_Lazy_ stubs, g_pfn_ pointers
      eryx_types_demo.java       owner: Eryx_Demo at g_demo, its mesh slots
    structmap/
      structmap.py           query and validate the maps
```

Outside this repository, and used by it:

```
the Ghidra MCP bridge   bridge_mcp_ghidra.py - run through the guard
emscripten (emsdk)      the browser build - tools/build_web.sh
chrome-headless-shell   Chrome for Testing, for tools/webdrive.mjs
```

## Working method

Anything run more than twice becomes a script in `tools/`, with a header
comment saying what it does and how to run it. Ghidra scripts go in
`tools/ghidra/` and are run as described in rule 7.

### Closing a session

```
py -3.10 tools/gq.py who                        rule 2.1 - the right DB
py -3.10 tools/asciify.py --check
py -3.10 tools/checkrefs.py                     doc refs still resolve
py -3.10 tools/journalcheck.py                  rule 10 - facts, not us
save_program program="ASD-Beyond the walls of Eryx.exe"   rule 6.4 - FIRST
py -3.10 tools/export_maps.py eryx
py -3.10 tools/structmap/structmap.py -p eryx check
py -3.10 tools/commentcheck.py                  once src/ has code
py -3.10 tools/commentbudget.py                 once src/ has code
```

The save comes before the export, so the maps can never describe a state
the database would not come back as.

Then say what was renamed, retyped and documented, and what is still
open. If `check` reports an untagged type, the session is not finished.

## Legal note

A personal interoperability and preservation effort on a 2007
demoscene release. The original executables and their data are not
redistributed. Notes and any reconstructed source are our own work
product.
