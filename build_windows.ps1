# Mario Teaches Typing NX — Windows PowerShell Build Script (devkitPro)
# Ported and Remastered by Bonano
param(
    [string]$DevkitPro = "C:\devkitPro",
    [switch]$EmbedRomFS
)

$ErrorActionPreference = "Stop"
$env:DEVKITPRO = $DevkitPro -replace '\\', '/'

$gpp     = Join-Path $DevkitPro "devkitA64\bin\aarch64-none-elf-g++.exe"
$nacp    = Join-Path $DevkitPro "tools\bin\nacptool.exe"
$elf2nro = Join-Path $DevkitPro "tools\bin\elf2nro.exe"

if (-not (Test-Path $gpp)) {
    throw "devkitA64 compiler not found at $gpp. Install devkitPro (switch-dev)."
}

New-Item -ItemType Directory -Force -Path "build" | Out-Null

$flags = @(
    "-D__SWITCH__", "-O2", "-std=gnu++17", "-Wall", "-Wno-missing-field-initializers",
    "-ffunction-sections", "-fdata-sections", "-fno-rtti", "-fno-exceptions",
    "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-fPIE",
    "-I$(Join-Path $DevkitPro 'libnx\include')", "-Isrc"
)

$objs = @()
foreach ($src in Get-ChildItem "src\*.cpp") {
    $obj = "build\$($src.BaseName).o"
    Write-Host "Compiling $($src.Name)..."
    & $gpp @flags -c $src.FullName -o $obj
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $objs += $obj
}

Write-Host "Linking MarioTypingNX.elf..."
& $gpp "-specs=$(Join-Path $DevkitPro 'libnx\switch.specs')" -g `
    -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE `
    @objs "-L$(Join-Path $DevkitPro 'libnx\lib')" -lnx -lm -o MarioTypingNX.elf
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Generating MarioTypingNX.nacp..."
& $nacp --create "Mario Teaches Typing NX" "Ported and Remastered by Bonano" "4.4.4" MarioTypingNX.nacp
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$nroArgs = @("MarioTypingNX.elf", "MarioTypingNX.nro", "--icon=icon.jpg", "--nacp=MarioTypingNX.nacp")
if ($EmbedRomFS) {
    $nroArgs += "--romfsdir=romfs"
    Write-Host "Packing MarioTypingNX.nro (with embedded romfs/)..."
} else {
    Write-Host "Packing clean MarioTypingNX.nro (loads DOS files from sdmc:/switch/MarioTypingNX/data/)..."
}

& $elf2nro @nroArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$f = Get-Item "MarioTypingNX.nro"
Write-Host "Done! Built $($f.Name) ($($f.Length) bytes)."
