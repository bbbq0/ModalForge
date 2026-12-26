@echo off
setlocal
pushd "%~dp0"
if not exist output mkdir output
build\Release\ForgeScene.exe examples\workshop.scene --require-nvidia --snapshot output\nvidia.png --at 3.32 --render output\nvidia.wav > output\nvidia-test.txt 2>&1
if errorlevel 1 goto failed
build\Release\ForgeScene.exe examples\workshop.scene --require-nvidia --test-live >> output\nvidia-test.txt 2>&1
if errorlevel 1 goto failed
type output\nvidia-test.txt
echo NVIDIA test passed. Check the adapter name above.
popd
pause
exit /b 0
:failed
type output\nvidia-test.txt
echo NVIDIA test failed. See output\nvidia-test.txt.
popd
pause
exit /b 1
