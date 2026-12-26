@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\marble.scene
if errorlevel 1 pause
popd
