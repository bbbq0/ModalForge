@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\rolling.scene
if errorlevel 1 pause
popd
