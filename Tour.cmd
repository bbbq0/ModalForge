@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\tour.scene --tags
if errorlevel 1 pause
popd
