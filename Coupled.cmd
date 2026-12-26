@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\rolling.scene --coupled
if errorlevel 1 pause
popd
