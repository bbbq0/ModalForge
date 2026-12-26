$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$commands=@"
@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /MT /O2 /utf-8 /DNDEBUG /DNOMINMAX /DEIGEN_MPL2_ONLY /D_ENABLE_EXTENDED_ALIGNED_STORAGE /Isrc /Ibuild /Ivendor\bullet3-3.25\src /Ivendor\eigen-3.4.0 tests\coupled.cpp /Fo:build\coupled.obj /Fe:build\coupled.exe build\Release\dynamics.lib build\Release\modal.lib build\BulletDynamics\Release\BulletDynamics.lib build\BulletCollision\Release\BulletCollision.lib build\LinearMath\Release\LinearMath.lib
"@
Set-Content -LiteralPath build/compile-coupled.cmd -Value $commands -Encoding ascii
& ./build/compile-coupled.cmd
if($LASTEXITCODE){throw 'Coupling test build failed'}
& ./build/coupled.exe | Tee-Object output/coupling-benchmark.txt
if($LASTEXITCODE){throw 'Coupling test failed'}
