param(
    [string[]]$Targets = @('tier0', 'interfaces', 'tier1', 'mathlib', 'vstdlib', 'tier2', 'vpklib', 'filesystem_stdio', 'tier3', 'appframework', 'inputsystem', 'launcher', 'launcher_main', 'bitmap', 'vtf', 'dmxloader', 'datacache', 'shaderlib', 'materialsystem', 'studiorender', 'bzip2', 'videocfg', 'shaderapidx9', 'stdshader_dbg', 'stdshader_dx9', 'localize', 'vgui_controls', 'vgui_surfacelib', 'vgui_dll', 'vguimatsurface', 'matsys_controls', 'soundemittersystem', 'vaudio_minimp3', 'vaudio_speex', 'vscript', 'scenefilecache', 'hk_base', 'hk_math', 'ivp_compactbuilder', 'ivp_physics', 'havana_constraints', 'vphysics', 'jpeglib', 'valve_avi', 'engine', 'blobulator', 'particles', 'bonesetup', 'choreoobjects', 'raytrace', 'meshutils', 'responserules_runtime', 'libprotobuf', 'gcsdk', 'matchmakingbase', 'matchmaking', 'server', 'puzzlemaker_lib', 'client'),
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'
$sourceRoot = Split-Path $PSScriptRoot -Parent
$steamTargets = @('inputsystem', 'launcher', 'engine', 'matchmaking', 'server', 'client')
if (@($Targets | Where-Object { $_ -in $steamTargets }).Count) {
    $runtime = Join-Path $sourceRoot '..\game\bin\x64\steam_api64.dll'
    if (!(Test-Path -LiteralPath $runtime) -or !(Test-Path (Join-Path $sourceRoot 'lib\public\x64\steam_api.lib'))) {
        throw 'Prepare Steamworks SDK 1.53a with devtools/setup_steam_api_win64.ps1 -SteamApi <path to steam_api64.dll>.'
    }
    & (Join-Path $PSScriptRoot 'setup_steam_api_win64.ps1') -SteamApi $runtime -ValidateOnly
}
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'Visual Studio C++ Build Tools were not found.' }
$msbuild = Join-Path $vsRoot 'MSBuild\Current\Bin\MSBuild.exe'
$toolset = if (Test-Path (Join-Path $vsRoot 'VC\Tools\MSVC\14.4*')) { 'v143' } else { 'v142' }
$sdkRoot = "${env:ProgramFiles(x86)}\Windows Kits\10\Include"
$sdk = Get-ChildItem $sdkRoot -Directory | Where-Object { Test-Path (Join-Path $_.FullName 'um\Windows.h') } | Sort-Object { [version]$_.Name } | Select-Object -Last 1
if (!$sdk) { throw 'Windows 10/11 SDK was not found.' }
$logRoot = Join-Path $sourceRoot 'build\win64'
New-Item -ItemType Directory -Force $logRoot | Out-Null
if ('valve_avi' -in $Targets) {
    $ffmpeg = Join-Path $sourceRoot 'build\ffmpeg-win64\install'
    $setup = Join-Path $PSScriptRoot 'setup_ffmpeg_win64.py'
    $updated = (Get-Item $setup, (Join-Path $PSScriptRoot 'ffmpeg_build.py') | Sort-Object LastWriteTimeUtc -Descending)[0].LastWriteTimeUtc
    $dlls = @('avcodec-60', 'avformat-60', 'avutil-58', 'swresample-4', 'swscale-7')
    $required = @("$ffmpeg\include\libavformat\avformat.h")
    foreach ($dll in $dlls) {
        $required += "$ffmpeg\bin\$dll.dll", "$ffmpeg\bin\$($dll.Split('-')[0]).lib"
    }
    if ($required | Where-Object { !(Test-Path -LiteralPath $_) -or (Get-Item -LiteralPath $_).LastWriteTimeUtc -lt $updated }) {
        $log = Join-Path $logRoot 'ffmpeg.log'
        Write-Host "Building FFmpeg (MSVC x64). Log at $log"
        & $env:ComSpec /d /c "call `"$vsRoot\VC\Auxiliary\Build\vcvars64.bat`" && python -B `"$setup`" 2>&1" > $log
        if ($LASTEXITCODE) {
            Get-Content $log -Tail 16 | Write-Host
            throw "Failed to prepare FFmpeg. See $log"
        }
    }
    $runtime = New-Item -ItemType Directory -Force (Join-Path $sourceRoot '..\game\bin\x64')
    foreach ($dll in $dlls) {
        Copy-Item -LiteralPath "$ffmpeg\bin\$dll.dll" -Destination $runtime.FullName -Force
    }
}
$previousP4 = $env:VALVE_NO_AUTO_P4
$env:VALVE_NO_AUTO_P4 = '1'
Push-Location $sourceRoot
try {
    $generateArgs = @('/win64', '/2010', '/portal2', '/nop4add') + @($Targets | ForEach-Object { "+$_" })
    & '.\devtools\bin\vpc.exe' @generateArgs
    if ($LASTEXITCODE) { throw 'VPC project generation failed.' }
    foreach ($target in $Targets) {
        $projects = @(Get-ChildItem $sourceRoot -Recurse -Filter "${target}_win64*.vcxproj" | Where-Object { $_.FullName -notmatch '\\external\\' })
        if ($projects.Count -ne 1) { throw "Expected one generated project for $target; found $($projects.Count)." }
        $log = Join-Path $logRoot "$target.log"
        Write-Host "Building $target ($Configuration x64); log: $log"
        $buildTarget = if ($Rebuild) { '/t:Rebuild' } else { '/t:Build' }
        & $msbuild $projects[0].FullName $buildTarget "/p:Configuration=$Configuration" /p:Platform=x64 "/p:PlatformToolset=$toolset" "/p:WindowsTargetPlatformVersion=$($sdk.Name)" /p:TreatWarningAsError=false /m:4 /nologo /v:minimal *> $log
        if ($LASTEXITCODE) {
            Get-Content $log | Select-String 'error [A-Z]+[0-9]+|fatal error' | Select-Object -First 20 | ForEach-Object { Write-Host $_ }
            throw "Build failed for $target. See $log"
        }
        Write-Host "Built $target."
    }
} finally {
    Pop-Location
    $env:VALVE_NO_AUTO_P4 = $previousP4
}
