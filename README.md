# Beyond the walls of Eryx

**[Beyond the walls of Eryx](https://www.pouet.net/prod.php?which=31088)** by
**ASD** (Andromeda Software Development), released at the Intel Demo
Competition 2007, is a Windows PC demo drawn with fixed-function OpenGL, with
the music "Discordian Thoughts" by aMUSiC played through FMOD.

This repository is its reverse engineering and a reconstruction built from
it: a C++ port of the original's own code that runs on Windows (OpenGL 3.3)
and in a browser (WebGL 2). It is a transcription, not an emulator and not a
capture - it reads the release's own meshes, textures and music, and where
the demo hard-codes a number, so does the port. On Windows its frames are
checked against the original's, pixel for pixel, at the same moment of the
demo.

What is in it:

```
src/eryx/            the port: the demo's code, a fixed-function OpenGL layer
                     over OpenGL 3.3 / WebGL 2, and the Windows and web hosts
src/shim/            a stand-in glut32.dll that instruments the ORIGINAL
src/agent/           the pipe a test client drives the original through
src/gl1test/         the OpenGL layer checked against the driver
docs/                how the demo works - plain text, every claim tagged
                     with its evidence
tools/               Python tools used to take it apart and to check the port
reverse/exports/     the reverse-engineering database's names and types, as text
```

## What you need

The original release; it is **not** in this repository. It goes in
`reverse/ghidra/`:

```
ASD-Beyond the walls of Eryx.exe
ASD-Beyond the walls of Eryx - older machines.exe
cg.dll  cgGL.dll  fmod.dll  glut32.dll
meshes/  textures/  music/
```

The port needs only `meshes/`, `textures/` and `music/`. The two executables
differ only in whether they ask for a multisampled framebuffer -
`docs/overview.txt` section 3.

## How to build

### Windows

Visual Studio 2017 (toolset v141) with the Windows 10 SDK. Open
`src/eryx.sln`, or from a developer prompt:

```
MSBuild src\eryx.sln /p:Configuration=Release /p:Platform=x86
```

This builds `build\eryx\Release\eryx.exe` and copies the release's meshes,
textures and music, and the font, beside it. The release is read from
`reverse\ghidra\` by default; pass `/p:EryxRelease=D:\path\to\release\` to
read it from elsewhere. Run `eryx.exe` with no options for the original's
setup dialog - resolution, windowed or fullscreen, music, antialiasing.

### Browser

[Emscripten](https://emscripten.org) (emsdk, activated so `emcc` is on the
path) and any POSIX shell, such as Git Bash:

```
sh tools/build_web.sh
cd build/web && py -3.10 -m http.server 8000
```

then open <http://127.0.0.1:8000/>. The release is read from
`reverse/ghidra/` by default; set `ERYX_RELEASE` to read it from elsewhere.
The page must be served - a `file://` page cannot load the data.

## Playing it

Space pauses, `.` steps a frame, G held runs five times as fast, `]` and `[`
skip between the original's own start points, M mutes. C, or 1 to 3, turn on
a camera you can fly through the scene - paused or not - with the mouse and
W A S D Q E. The web page's KEYS tab lists them all.

## Reading it

`docs/overview.txt` is the demo's own facts and the map of the rest;
`docs/subsystems/port.txt` is the port - its shape, its build, how it is
checked and where it differs. `CLAUDE.md` is the working rules the reverse
engineering follows. The tools are Python 3.10 through the `py` launcher,
standard library only.

## Licence

Our code and documents are under the MIT licence - see `LICENSE`.

Third-party code in `src/third_party/`, each with its own licence: jpgd
(public domain or Apache 2.0), stb_vorbis and stb_truetype (public domain or
MIT), and the Liberation Mono Bold font (GPL 2 with the font exception),
which draws the demo's 3D numbers in place of Windows' Courier New.

A personal interoperability and preservation effort on a 2007 demoscene
release. **The original executables and their data are not redistributed** -
you supply your own copy.
