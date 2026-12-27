#!/usr/bin/env python3
"""Stage the Steamworks runtime and the local Portal 2 co-op CRC file."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from macos_arch import DEFAULT_GAME, add_arch, derived

# SDK 1.53a resolves the C++ interfaces through SteamInternal_ContextInit.
REQUIRED_EXPORTS = {
    'SteamAPI_GetHSteamPipe',
    'SteamAPI_GetHSteamUser',
    'SteamAPI_InitSafe',
    'SteamAPI_RegisterCallResult',
    'SteamAPI_RegisterCallback',
    'SteamAPI_RestartAppIfNecessary',
    'SteamAPI_RunCallbacks',
    'SteamAPI_SetMiniDumpComment',
    'SteamAPI_SetTryCatchCallbacks',
    'SteamAPI_Shutdown',
    'SteamAPI_UnregisterCallResult',
    'SteamAPI_UnregisterCallback',
    'SteamAPI_UseBreakpadCrashHandler',
    'SteamGameServer_GetHSteamPipe',
    'SteamGameServer_GetHSteamUser',
    'SteamGameServer_RunCallbacks',
    'SteamGameServer_Shutdown',
    'SteamInternal_ContextInit',
    'SteamInternal_CreateInterface',
    'SteamInternal_FindOrCreateGameServerInterface',
    'SteamInternal_FindOrCreateUserInterface',
    'SteamInternal_GameServer_Init',
}

# The previous 1.52 runtime has the same loader symbols. Check the versioned
# flat API too so an old development copy cannot silently enter the package.
SDK_EXPORTS = {'SteamAPI_SteamInput_v006', 'SteamAPI_SteamUGC_v016'}


def validate_runtime(source, arch):
    if not source.is_file():
        raise SystemExit(f'Missing Steam API runtime: {source}')
    if subprocess.run(['lipo', '-verify_arch', arch, source]).returncode:
        raise SystemExit(f'{source} must contain a {arch} slice')
    exports = subprocess.check_output(['nm', '-arch', arch, '-gjU', source], text=True)
    missing = (REQUIRED_EXPORTS | SDK_EXPORTS) - {name.removeprefix('_') for name in exports.splitlines()}
    if missing:
        raise SystemExit(f'{source} is missing {", ".join(sorted(missing))}. '
                         'Rebuild with --steam-api pointing to redistributable_bin/osx/libsteam_api.dylib '
                         'from Steamworks SDK 1.53a.')


def sha256(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def stage_client_dll(game_dir, development):
    # CL_CheckCRCs reads this file from Steam depot 624 even on macOS.
    # Only the development game needs a copy. Steam supplies it for installed builds.
    relative = Path('portal2/bin/client.dll')
    source = (game_dir or DEFAULT_GAME).expanduser() / relative
    destination = development / relative
    if not source.is_file():
        if game_dir:
            raise SystemExit(f'Missing Portal 2 co-op CRC file: {source}')
        if not destination.is_file():
            print(f'Warning: {source} not found. Pass --game-dir for local co-op development.', file=sys.stderr)
        return
    if destination.is_file() and sha256(source) == sha256(destination):
        return
    if destination.resolve() != destination:
        raise SystemExit(f'Refusing to overwrite a development symlink: {destination}')
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        staged = Path(tmp) / destination.name
        shutil.copy2(source, staged)
        staged.replace(destination)
    print(f'Staged co-op CRC file: {destination}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--steam-api', required=True, type=Path,
                        help='Steamworks SDK 1.53a redistributable_bin/osx/libsteam_api.dylib')
    parser.add_argument('--game-dir', type=Path, help='Steam Portal 2 directory for the development client.dll')
    add_arch(parser)
    args = parser.parse_args()
    source = args.steam_api.expanduser().resolve()
    validate_runtime(source, args.arch)
    root = Path(__file__).resolve().parent.parent
    stage_client_dll(args.game_dir, root.parent / 'game')
    products = derived(args.arch) / 'Build/Products'
    for directory in (root / 'lib/public/osx64', root.parent / 'game/bin', products / 'Debug', products / 'Release'):
        directory.mkdir(parents=True, exist_ok=True)
        destination = directory / 'libsteam_api.dylib'
        if destination.resolve() != source:
            shutil.copy2(source, destination)
        print(destination)
    print(f'Source SHA256: {sha256(source)}')


if __name__ == '__main__':
    main()
