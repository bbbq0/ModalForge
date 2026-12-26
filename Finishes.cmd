@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\finishes.scene --acoustics
if errorlevel 1 pause
popd
