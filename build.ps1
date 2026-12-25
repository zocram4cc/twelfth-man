# Build xinput1_3.dll; copy it and 4cc.ini next to PES2017.exe to install.
# Same build as build.sh. The inline assembly needs g++ (MinGW-w64, 32-bit); Visual C++ will not do.
$ErrorActionPreference = 'Stop'

$gcc = 'i686-w64-mingw32-g++'
$msys = 'C:\msys64\mingw32\bin'
$oldPath = $env:PATH
Push-Location $PSScriptRoot
try {
    if (-not (Get-Command $gcc -ErrorAction SilentlyContinue)) {
        if (-not (Test-Path "$msys\$gcc.exe")) {
            throw "$gcc not found. Put a 32-bit MinGW-w64 g++ on PATH."
        }
        $env:PATH = "$msys;$env:PATH"
    }
    & $gcc '-std=c++17' '-O2' '-fno-exceptions' '-Wall' '-mstackrealign' '-shared' '-static' '-s' `
        '-o' 'xinput1_3.dll' 'twelfth_man.cpp' 'xinput1_3.def' '-Wl,--enable-stdcall-fixup'
    if ($LASTEXITCODE -ne 0) { throw "$gcc failed with exit code $LASTEXITCODE" }
}
finally {
    $env:PATH = $oldPath
    Pop-Location
}
