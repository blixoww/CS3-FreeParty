#!/usr/bin/env bash
# Linux build: offline tests, mod DLL, installer and Linux archive, all into dist/.
#   ./build.sh          build
#   ./build.sh install  build, then copy the DLL into the local Steam game (development)
set -eu
cd -- "$(dirname -- "$0")"
BIN=${LLVM_MINGW:-tools/llvm-mingw/bin}
[ -x "$BIN/x86_64-w64-mingw32-clang++" ] || BIN="$HOME/Projets/CS2-FreeParty/build/llvm/bin"
CXX="$BIN/x86_64-w64-mingw32-clang++"
[ -x "$CXX" ] || { echo "Toolchain not found: unpack llvm-mingw in tools/llvm-mingw" >&2; exit 1; }
F="-std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -static -s"
mkdir -p dist build
"$CXX" $F -DWIN32_LEAN_AND_MEAN -DNOMINMAX -shared -Wl,--kill-at -o dist/xinput9_1_0.dll src/*.cpp -luser32 -lgdi32 -lkernel32 &
"$CXX" $F -DWIN32_LEAN_AND_MEAN -Isrc -o dist/tests.exe tests/tests.cpp src/rules.cpp src/config.cpp src/patch.cpp src/log.cpp src/game.cpp \
  src/aniscript.cpp src/hiteffect.cpp src/enemies_data.cpp -luser32 &
wait -n; wait -n
# Portrait and icon of the installer.
echo 'IDI_APP ICON "assets/custom.ico"' > build/icon.rc
"$BIN/x86_64-w64-mingw32-windres" -I installer -I build -i installer/installer.rc -o build/installer_res.o
"$CXX" $F -municode -mwindows installer/installer.cpp build/installer_res.o -o dist/CS3FreeParty-Setup.exe \
  -lole32 -lshell32 -lcomctl32 -ladvapi32 -luuid -lgdi32 -lmsimg32 -ldwmapi -luser32
bash tests/proton.sh
# Private copy, for this player's own computers: with the Cold Steel IV files (cs4/) and the drawings (images/).
# Both folders come from the games: never versioned, never in the archive below.
if [ -f cs4/bin/x64/CS3FreeParty-cs4/liste.txt ]; then
  perso=dist/CS3FreeParty-perso
  rm -rf "$perso" && mkdir -p "$perso"
  cp dist/CS3FreeParty-Setup.exe installer/CS3FreeParty.sh "$perso/"
  cp -r --reflink=auto cs4 "$perso/cs4"
  if [ -d images ]; then cp -r --reflink=auto images "$perso/images"; fi
fi
rm -f dist/CS3FreeParty-Linux.zip dist/installer.sh
zip -qj dist/CS3FreeParty-Linux.zip dist/CS3FreeParty-Setup.exe installer/CS3FreeParty.sh
ls -l dist
if [ "${1:-}" = install ]; then
  bin="$HOME/.local/share/Steam/steamapps/common/The Legend of Heroes Trails of Cold Steel III/bin/x64"
  # New file then rename: safe even while the game has the previous DLL open.
  cp dist/xinput9_1_0.dll "$bin/xinput9_1_0.dll.new" && mv -f "$bin/xinput9_1_0.dll.new" "$bin/xinput9_1_0.dll"
  # Full-body drawings, if there are any on this computer (tools/make_images.py; never versioned).
  if [ -d images ]; then mkdir -p "$bin/CS3FreeParty-images" && cp images/*.png "$bin/CS3FreeParty-images/"; fi
  echo "Copied into $bin"
fi
