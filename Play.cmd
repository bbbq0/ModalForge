@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe
if errorlevel 1 pause
popd
