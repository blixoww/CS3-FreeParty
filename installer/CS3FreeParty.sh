#!/usr/bin/env bash
# Steam launch option: bash ./CS3FreeParty.sh %command%
set -eu
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
bin="$root/bin/x64"
setup="$root/CS3FreeParty-Setup.exe"
export WINEDLLOVERRIDES="xinput9_1_0=n,b${WINEDLLOVERRIDES:+;$WINEDLLOVERRIDES}"

force=false
if [[ ${1:-} == --setup ]]; then force=true; shift; fi

# Keep Steam's runtime, Proton version and prefix. Replace only the game command
# on first launch or after extracting a newer installer.
if [[ -f "$setup" && -f "$bin/ed8_3_PC.exe" &&
      ( $force == true || ! -f "$bin/CS3FreeParty.ini" || ! -f "$bin/xinput9_1_0.dll" || "$setup" -nt "$bin/xinput9_1_0.dll" ) ]]; then
    args=()
    for arg in "$@"; do
        case "${arg,,}" in
            *.exe)
                # Show the regular UI, including version and DLL conflict warnings.
                exec "${args[@]}" "$setup" /folder "Z:${root//\//\\}"
                ;;
        esac
        args+=("$arg")
    done
    echo "CS3 Free Party: Steam command contains no Windows executable" >&2
    exit 1
fi
exec "$@"
