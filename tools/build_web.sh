#!/bin/sh
# PCDEMOS eryx - the emscripten build: the port for the browser.
#
#     sh tools/build_web.sh [outdir]          default build/web
#
# Needs emsdk's emcc on the path (emsdk_env); EMCC=/path/to/emcc.bat
# overrides the search. ERYX_RELEASE names the release folder the data
# is read from - read, never written (CLAUDE.md 11); by default
# reverse/ghidra.
#
# Run it even when not shipping a web build: emcc is clang with
# -std=c++98 -pedantic, far stricter than MSVC, which has no C++98
# switch at all - so this is the only real C++98 check (CLAUDE.md 16).
#
# The release's meshes, textures and music and the font are PRELOADED
# at the relative paths the Windows build opens, so nothing under src/
# knows which host it is under; core/file.cpp finds a name in another
# case there, as Windows would. -s LZ4=1 compresses the package as it is
# built; the loader decompresses each file as it is read.
#
# emcc writes eryx.js, eryx.wasm and eryx.data; the page is a plain,
# tracked file copied beside them: src/eryx/host/index.html. The page
# and host_web.cpp are one host. docs/subsystems/port.txt 2.

set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/web}
REL=${ERYX_RELEASE:-$ROOT/reverse/ghidra}

for d in meshes textures music; do
    if [ ! -d "$REL/$d" ]; then
        echo "no $REL/$d - set ERYX_RELEASE to the release folder" >&2
        exit 1
    fi
done

cd "$ROOT"

# The Windows emsdk ships emcc.bat, which a POSIX shell will not find
# from the name emcc, so the last resort is to look along the path.
if [ -z "$EMCC" ]; then
    if command -v emcc >/dev/null 2>&1; then
        EMCC=emcc
    else
        OLDIFS=$IFS
        IFS=:
        for d in $PATH; do
            if [ -f "$d/emcc.bat" ]; then EMCC="$d/emcc.bat"; break; fi
            if [ -f "$d/emcc" ]; then EMCC="$d/emcc"; break; fi
        done
        IFS=$OLDIFS
    fi
fi
if [ -z "$EMCC" ]; then
    echo "emcc not found - install emsdk and run its env script" >&2
    exit 1
fi

# The core but the music's decode (the browser decodes), the demo but
# loadtest.cpp (glGetTexImage), and the browser host; host_win32.cpp and
# music_win32.cpp never go in.
CORE=$(ls src/eryx/core/*.cpp | grep -v '/music\.cpp$')
DEMO=$(ls src/eryx/demo/*.cpp | grep -v '/loadtest\.cpp$')
SRCS="src/eryx/host/host_web.cpp src/eryx/host/music_web.cpp $CORE $DEMO"
PRELOAD="--preload-file $REL/meshes@meshes"
PRELOAD="$PRELOAD --preload-file $REL/textures@textures"
PRELOAD="$PRELOAD --preload-file $REL/music@music"
PRELOAD="$PRELOAD --preload-file src/third_party/liberation_mono/LiberationMono-Bold.ttf@fonts/LiberationMono-Bold.ttf"

mkdir -p "$OUT"
cp src/eryx/host/index.html "$OUT/index.html"
cp src/third_party/liberation_mono/License.txt "$OUT/LiberationMono-License.txt"
cp src/third_party/liberation_mono/COPYING "$OUT/LiberationMono-COPYING.txt"

# Other people's code is not held to C++98 -pedantic: jpgd is C++11,
# its SSE2 path off; stb_truetype is C, built quietly as the Windows
# build builds it.
OBJ="$ROOT/build/web_obj"
mkdir -p "$OBJ"
$EMCC -c src/third_party/jpgd/jpgd.cpp -std=c++11 -O2 -w -DJPGD_USE_SSE2=0 -o "$OBJ/jpgd.o"
$EMCC -c src/eryx/core/truetype.c -O2 -w -o "$OBJ/truetype.o"

$EMCC $SRCS "$OBJ/jpgd.o" "$OBJ/truetype.o" \
    -std=c++98 -pedantic -Wall -Wextra \
    -O2 \
    -s USE_WEBGL2=1 -s MIN_WEBGL_VERSION=2 -s MAX_WEBGL_VERSION=2 \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s STACK_SIZE=1048576 \
    -s EXIT_RUNTIME=0 \
    -s LZ4=1 \
    --js-library src/eryx/host/music.js \
    $PRELOAD \
    -o "$OUT/eryx.js"

echo "wrote $OUT/index.html and eryx.js, .wasm, .data"
echo "serve it - a file:// page cannot read the preloaded data:"
echo "  cd $OUT && py -3.10 -m http.server 8000"
