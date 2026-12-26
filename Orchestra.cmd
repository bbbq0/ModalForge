@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\tam-tam.scene --acoustics
if errorlevel 1 pause
popd
