$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$exe='./build/Release/ForgeScene.exe'
& $exe --legacy-audio examples/rolling.scene --one-way --render output/rolling.wav
if($LASTEXITCODE){throw 'One-way render failed'}
& $exe --legacy-audio examples/rolling.scene --rigid-patches --render output/rolling-rigid.wav --feedback output/rolling-rigid-feedback.csv
if($LASTEXITCODE){throw 'Rigid control failed'}
foreach($name in 'rolling','spin'){
    & $exe --legacy-audio examples/$name.scene --coupled --render output/$name-coupled.wav --feedback output/$name-feedback.csv
    if($LASTEXITCODE){throw "Two-way render failed for $name"}
}
python -B tests/coupled.py | Tee-Object output/coupling-results.txt
if($LASTEXITCODE){throw 'Comparison failed'}
