#!/bin/bash
# Launch native x86-64 Portal 2 on Linux from the game directory.
set -eu

cd "$(dirname "$0")"

if [[ -d "$PWD/bin/linux64" ]]; then
    lib_dirs="$PWD/bin/linux64:$PWD/portal2/bin/linux64"
else
    lib_dirs="$PWD/bin:$PWD/portal2/bin"
fi
export LD_LIBRARY_PATH="${lib_dirs}${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if [[ -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" ]]; then
    export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}"
    export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
fi

ulimit -n 2048 2>/dev/null || true

executable="${GAMEEXE:-portal2_linux}"
# The engine requests a restart by returning 42.
status=42
while [[ "$status" -eq 42 ]]; do
    status=0
    ${GAME_DEBUGGER:-} "$PWD/$executable" -game portal2 -insecure "$@" || status=$?
done
exit "$status"
