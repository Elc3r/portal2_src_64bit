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
elif [[ "${PORTAL2_NO_STEAM_OVERLAY:-0}" != "1" ]] \
    && [[ -f "$PWD/bin/libsteam_api.so" || -f "$PWD/bin/linux64/libsteam_api.so" ]] \
    && [[ ":${LD_PRELOAD:-}:" != *gameoverlayrenderer.so* ]]; then
    overlay_so="${STEAM_OVERLAY_SO:-}"
    if [[ -z "$overlay_so" ]]; then
        for candidate in \
            "${HOME}/.local/share/Steam/steamrt64/gameoverlayrenderer.so" \
            "${HOME}/.steam/root/steamrt64/gameoverlayrenderer.so" \
            "${HOME}/.steam/steam/steamrt64/gameoverlayrenderer.so" \
            "${HOME}/.steam/debian-installation/steamrt64/gameoverlayrenderer.so" \
            "${HOME}/.local/share/Steam/ubuntu12_64/gameoverlayrenderer.so" \
            "${HOME}/.steam/root/ubuntu12_64/gameoverlayrenderer.so" \
            "${HOME}/.steam/steam/ubuntu12_64/gameoverlayrenderer.so" \
            "${HOME}/.steam/debian-installation/ubuntu12_64/gameoverlayrenderer.so"; do
            if [[ -f "$candidate" ]]; then
                overlay_so="$candidate"
                break
            fi
        done
    fi
    if [[ -n "$overlay_so" && -f "$overlay_so" ]]; then
        export LD_PRELOAD="${overlay_so}${LD_PRELOAD:+:$LD_PRELOAD}"
        export SteamAppId="${SteamAppId:-620}"
        export SteamGameId="${SteamGameId:-$SteamAppId}"
        export SteamOverlayGameId="${SteamOverlayGameId:-$SteamAppId}"
        # Steam's OpenGL overlay hooks GLX (X11/XWayland), not Wayland/EGL.
        if [[ -z "${SDL_VIDEODRIVER:-}" && -n "${DISPLAY:-}" ]]; then
            export SDL_VIDEODRIVER="x11"
        fi
    fi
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
