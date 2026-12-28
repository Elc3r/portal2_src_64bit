param(
    [Parameter(Mandatory = $true)][string]$SteamApi,
    [switch]$ValidateOnly
)
$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path $PSScriptRoot -Parent
$dll = Get-Item -LiteralPath $SteamApi
if ($dll.Name -ne 'steam_api64.dll') { throw 'Expected an existing steam_api64.dll.' }
$bytes = [IO.File]::ReadAllBytes($dll.FullName)
$peOffset = [BitConverter]::ToInt32($bytes, 60)
if ([BitConverter]::ToUInt16($bytes, $peOffset + 4) -ne 0x8664) { throw 'Steam API must be AMD64.' }
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'Visual Studio C++ Build Tools were not found.' }
$version = (Get-Content (Join-Path $vsRoot 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt')).Trim()
$toolRoot = Join-Path $vsRoot "VC\Tools\MSVC\$version\bin\Hostx64\x64"
$exports = & (Join-Path $toolRoot 'dumpbin.exe') /exports $dll.FullName
if ($LASTEXITCODE) { throw 'Cannot inspect Steam API exports.' }
$names = @($exports | ForEach-Object {
    if ($_ -match '^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)') { $Matches[1] }
})
$required = @(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'steamworks_exports.txt'))
$required += 'SteamAPI_Init', 'SteamAPI_GetSteamInstallPath', 'SteamClient'
$missing = @($required | Where-Object { $_ -cnotin $names })
if ($missing.Count) {
    throw "Incompatible steam_api64.dll (missing $($missing -join ', ')). Run setup_steam_api_win64.ps1 -SteamApi with redistributable_bin\win64\steam_api64.dll from Steamworks SDK 1.53a."
}
if ($ValidateOnly) { return }
$buildRoot = Join-Path $sourceRoot 'build\win64'
$libRoot = Join-Path $sourceRoot 'lib\public\x64'
$runtimeRoot = Join-Path $sourceRoot '..\game\bin\x64'
foreach ($directory in @($buildRoot, $libRoot, $runtimeRoot)) { New-Item -ItemType Directory -Force $directory | Out-Null }
$definition = Join-Path $buildRoot 'steam_api.def'
@('LIBRARY steam_api64.dll', 'EXPORTS') + $names | Set-Content -Encoding ASCII $definition
& (Join-Path $toolRoot 'lib.exe') /nologo /machine:x64 "/def:$definition" "/out:$(Join-Path $libRoot 'steam_api.lib')"
if ($LASTEXITCODE) { throw 'Steam API import library generation failed.' }
$destination = Join-Path $runtimeRoot 'steam_api64.dll'
if ($dll.FullName -ne [IO.Path]::GetFullPath($destination)) {
    Copy-Item -LiteralPath $dll.FullName -Destination $destination -Force
}
Write-Host "Prepared local Steam API from $($dll.FullName)."
