$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$source=Get-Content src/scene.cpp -Raw
if(!$source.Contains('constexpr int sectors=48;')){throw 'Update the sector-count substitution to match scene.cpp'}
$source='static int auditSectors=48;'+"`n"+$source.Replace('constexpr int sectors=48;','const int sectors=auditSectors;')
# Reproduce the archived 240 Hz excitation in the diagnostic executable only.
if(!$source.Contains('rollingPatches(*this,pre,patches);')){throw 'Contact code changed, check the baseline fixture.'}
$source=$source.Replace('rollingPatches(*this,pre,patches);',(Get-Content tests/legacy-rim.inl -Raw))
Set-Content -LiteralPath build/scene-audit.inl -Value $source -Encoding utf8
$commands=@"
@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /MT /O2 /utf-8 /DNDEBUG /DNOMINMAX /DEIGEN_MPL2_ONLY /D_ENABLE_EXTENDED_ALIGNED_STORAGE /Isrc /Ibuild /Ivendor\bullet3-3.25\src /Ivendor\eigen-3.4.0 tests\spin-audit.cpp /Fo:build\spin-audit.obj /Fe:build\spin-audit.exe build\Release\dynamics.lib build\Release\modal.lib build\BulletDynamics\Release\BulletDynamics.lib build\BulletCollision\Release\BulletCollision.lib build\LinearMath\Release\LinearMath.lib
"@
Set-Content -LiteralPath build/compile-audit.cmd -Value $commands -Encoding ascii
& ./build/compile-audit.cmd
if($LASTEXITCODE){throw 'Audit build failed'}
& ./build/spin-audit.exe
if($LASTEXITCODE){throw 'Audit failed'}
