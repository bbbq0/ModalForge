# Package the runnable Windows app from a release build.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force -Path dist,output | Out-Null
$items = @('README.md','Play.cmd','Inspect.cmd','Tour.cmd','Acoustics.cmd','Finishes.cmd','Orchestra.cmd','Gong.cmd','Shell.cmd','Plate.cmd','Spin.cmd','Rolling.cmd','Coupled.cmd','Check-NVIDIA.cmd','examples','src/workshop.hlsl','build/Release/ForgeScene.exe','build/Release/ModalForge.exe','build/Release/modal-cli.exe','vendor/kemar/NOTICE.txt','vendor/kemar/kemar48.bin','vendor/bullet3-3.25/LICENSE.txt','vendor/spectra-1.1.0/LICENSE','vendor/spectra-1.1.0/AUTHORS.md','research','docs/gallery')
$items+=Get-ChildItem vendor/eigen-3.4.0 -Filter 'COPYING*' | ForEach-Object { 'vendor/eigen-3.4.0/'+$_.Name }
foreach ($name in $items) { if (!(Test-Path -LiteralPath $name)) { throw "Missing $name" } }
tar.exe -a -cf dist/ModalForge-Windows-x64.zip @items
if($LASTEXITCODE){throw 'Packaging failed'}
Get-FileHash dist/ModalForge-Windows-x64.zip -Algorithm SHA256 | Format-List
