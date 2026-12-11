$ErrorActionPreference = 'Stop'
$cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $cmake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $cmake = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    }
}
if (-not $cmake) {
    throw 'Install Visual Studio with Desktop development with C++ and C++ CMake tools for Windows.'
}
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    & $cmake -S . -B build -A x64 -DBUILD_TESTING=ON
    if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
    & $cmake --build build --config Release
    if ($LASTEXITCODE -ne 0) { throw 'Windows build failed' }
    & $ctest --test-dir build -C Release --output-on-failure --no-tests=error
    if ($LASTEXITCODE -ne 0) { throw 'Tests failed' }
    New-Item -ItemType Directory -Path dist -Force | Out-Null
    Copy-Item build\Release\ThemeFlip.exe dist\ThemeFlip.exe -Force
    Copy-Item build\Release\ThemeFlipToggle.exe dist\ThemeFlipToggle.exe -Force
    Write-Host 'Success: dist\ThemeFlip.exe and dist\ThemeFlipToggle.exe' -ForegroundColor Green
} finally { Pop-Location }
