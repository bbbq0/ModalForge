@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\spin.scene
if errorlevel 1 pause
popd
