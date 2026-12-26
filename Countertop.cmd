@echo off
pushd "%~dp0"
build\Release\ForgeScene.exe examples\countertop-roll.scene --dry
if errorlevel 1 pause
popd
