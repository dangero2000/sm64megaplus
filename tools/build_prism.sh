#!/usr/bin/env bash
# Builds the Prism speech library (lib/prism submodule) and stages the
# artifacts the game links against into lib/prism-bin/.
#
# Prism's Windows backends require MSVC (ATL + C++/WinRT headers), so this
# builds with Visual Studio Build Tools even though the game itself builds
# with MinGW. The resulting DLL exposes a plain C ABI, which MinGW links
# against via a generated import library.
#
# Requirements (Windows):
#   - Visual Studio 2022 (or Build Tools) with the C++ workload and ATL
#   - Windows 10/11 SDK (provides midl.exe)
#   - CMake
#   - MSYS2 MINGW64 shell for gendef/dlltool (pacman -S mingw-w64-x86_64-tools-git)
#
# Usage: tools/build_prism.sh   (from anywhere; artifacts land in lib/prism-bin/)
set -e
cd "$(dirname "$0")/.."

if [ ! -f lib/prism/CMakeLists.txt ]; then
    echo "lib/prism is empty. Run: git submodule update --init --recursive" >&2
    exit 1
fi

# Locate the newest MSVC host x64 toolchain (for lib.exe/cl.exe on PATH).
MSVC_BIN=""
for root in "/c/Program Files (x86)/Microsoft Visual Studio/2022" "/c/Program Files/Microsoft Visual Studio/2022"; do
    candidate=$(ls -d "$root"/*/VC/Tools/MSVC/*/bin/Hostx64/x64 2>/dev/null | sort -V | tail -1)
    [ -n "$candidate" ] && MSVC_BIN="$candidate"
done
if [ -z "$MSVC_BIN" ]; then
    echo "Could not find MSVC (Visual Studio 2022 / Build Tools with C++ workload)." >&2
    echo "Prism cannot be built with MinGW; install VS Build Tools with ATL." >&2
    exit 1
fi
export PATH="$PATH:$MSVC_BIN"

# Locate midl.exe from the newest Windows SDK; CMake's registry lookup for it
# is unreliable outside a Visual Studio developer shell.
MIDL=$(ls "/c/Program Files (x86)/Windows Kits/10/bin/"*/x64/midl.exe 2>/dev/null | sort -V | tail -1)
if [ -z "$MIDL" ]; then
    echo "Could not find midl.exe (install a Windows 10/11 SDK)." >&2
    exit 1
fi
if command -v cygpath >/dev/null 2>&1; then
    MIDL=$(cygpath -m "$MIDL")
fi

cmake -S lib/prism -B build/prism -G "Visual Studio 17 2022" -A x64 \
    -DBUILD_SHARED_LIBS=ON -DPRISM_ENABLE_TESTS=OFF -DPRISM_ENABLE_DEMOS=OFF \
    -DMIDL_COMPILER="$MIDL"
cmake --build build/prism --config Release -j

mkdir -p lib/prism-bin
cp build/prism/Release/prism.dll lib/prism-bin/
cd lib/prism-bin
gendef prism.dll
dlltool -d prism.def -D prism.dll -l libprism.dll.a
rm -f prism.def
echo ""
echo "Prism staged: lib/prism-bin/prism.dll, lib/prism-bin/libprism.dll.a"
