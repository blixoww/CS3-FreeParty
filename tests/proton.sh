#!/usr/bin/env bash
set -eu
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
game="$tmp/Trails III"
bin="$game/bin/x64"
mkdir -p "$bin"
cp installer/CS3FreeParty.sh "$game/"
cd "$game"
touch CS3FreeParty-Setup.exe "$bin/ed8_3_PC.exe"
export WINEDLLOVERRIDES='foo=b'
launch() {
    bash ./CS3FreeParty.sh "$@" bash -c 'echo "$WINEDLLOVERRIDES|$*"' proton waitforexitandrun "$bin/ed8_3_PC.exe" -arg
}
prefix='xinput9_1_0=n,b;foo=b|waitforexitandrun'
install="$prefix $game/CS3FreeParty-Setup.exe /folder Z:${game//\//\\}"
[[ $(launch) == "$install" ]]
touch "$bin/CS3FreeParty.ini" "$bin/xinput9_1_0.dll"
[[ $(launch) == "$prefix $bin/ed8_3_PC.exe -arg" ]]
[[ $(launch --setup) == "$install" ]]
touch -d yesterday "$bin/xinput9_1_0.dll"
[[ $(launch) == "$install" ]]
