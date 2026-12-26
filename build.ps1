$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$cmake='C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
if(-not (Test-Path -LiteralPath $cmake)) { $cmake=(Get-Command cmake.exe -ErrorAction Stop).Source }
New-Item -Force -ItemType Directory -Path build/temp,output,build/test | Out-Null; $env:TEMP=(Resolve-Path build/temp).Path; $env:TMP=$env:TEMP
& $cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE) {exit $LASTEXITCODE}
& $cmake --build build --config Release --parallel 4
exit $LASTEXITCODE
