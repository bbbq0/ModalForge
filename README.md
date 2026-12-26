# ModalForge (C++ / Direct3D 11)

A Windows workshop for hearing how objects vibrate. Strike the edge of a one-metre bronze tam-tam, roll a steel hoop across the table or slide an aluminum bar from polished stone onto rough leather. The same simulation drives a live stereo stream and offline WAV and PNG renders.

[Download the Windows x64 app](https://github.com/bbbq0/ModalForge/releases/latest/download/ModalForge-Windows-x64.zip) · [Watch the 8-second tour](https://github.com/bbbq0/ModalForge/releases/download/v1.0.0/ModalForge-tour.mp4) · [Explore the scenes](examples/)

![Workshop with a metric ruler and material tags. Amber marks the sounding gong and mint marks quieter sources.](docs/gallery/workbench.png)

## Try it

1. Extract the complete ZIP and run **Play.cmd**. Leave the folders together. The free-body mode solves and directional acoustic tables take time to prepare before the first window appears. Use normal stereo headphones and a moderate level.
2. After the initial drops, **right-click** the face, edge or rim of the gong. Tap **[** and **]** to adjust the impulse on any body. Compare a central strike with one near the suspension. Press **R** to restart. Grabbing, striking or tossing takes over from the scripted performance.
3. **Shift + left-drag** the aluminum bar along the surface. Cross the seam. Listen for a brighter rebound on stone and a muffled impact with a more prominent scrape on leather. Ordinary dragging can lift the object clear of the desk.
4. Hold **←** or **→** to move around the front of the table while the gong decays. Press **L** to change rooms, **B** to resize one or **T** to hear the direct sound alone.
5. Press **I** to see each object's material. Mint and amber indicate progressively stronger direct sound. **M** opens the running scene in the eigenmode inspector. Use **Choose live object** to inspect a body without striking it.

| Small timber lodge | Large limestone cavern |
|---|---|
| ![Timber lodge, looking across the table from the left](docs/gallery/lodge.png) | ![Cave viewed from the right](docs/gallery/cavern.png) |
| [Open the lodge scene](examples/lodge.scene) | [Open the cave scene](examples/cavern.scene) |

### Listen

[Bronze rim strike](docs/gallery/rim-strike.wav) · [Aluminum drops](docs/gallery/desk-drops.wav) · [Aluminum slides](docs/gallery/desk-slides.wav)

The two desk recordings put stone first and leather second. Each pair shares one playback gain. The second drop starts at 2 s and the second slide at 2.5 s. The recordings use direct sound with measured headphone filters.

### Workshop controls

| Input | Action |
|---|---|
| Right-click, [ and ] | Hit the picked location along the viewing ray. Set the requested impulse between 0.1 and 6 N·s. Very light bodies have a safety limit. |
| Left drag, wheel | Grab with a spring, adjust depth and release to throw. Shift-drag follows a horizontal plane and leaves gravity active. |
| ← →, Home | Travel on a limited arc up to 48° either side of center. Home returns to the initial view and head angles. |
| Comma, period, ↑ ↓ | Turn the head independently or tilt it vertically. |
| I, M, A | Show material tags, inspect modes or display acoustic paths, radiation and stereo levels. |
| L, B, T | Cycle castle, lodge, plaster gallery, concert curtains and cave. Cycle room sizes. Toggle reflections and late reverberation. |
| F, H, D | Compare surface radiation with a two-point pickup, binaural with stereo, and desk resonance on or off. |
| N, V | Toggle nonlinear gong forces or replay with one-way or two-way contact. |
| 1–9, P, C | Toss a numbered body, restart the spinning plate, toggle the plate contact trace. |
| Space, R | Pause or resume, replay the scene. |
| F11, Esc, F1 | Toggle borderless fullscreen, leave fullscreen or close the scene, hide or restore the top controls. |

The ruler measures **264 cm** across the playing surface. Every short tick is 1 cm. The two halves share one contact plane so crossing the seam introduces no artificial step. The tags follow short-time direct emission with a decay hold. A room tail can remain audible after a tag dims. The desk has its own radiation path.

## Inspect the modes

![The standalone inspector showing the 100 cm tam-tam and its first 80 modes](docs/gallery/catalog.png)

**Inspect.cmd** starts the standalone **ModalForge.exe**. **Choose object** and **Next** select a fork, plate, hoop, aluminum or wooden bar, ball, flexible strip, flat gong, 56 cm shell or 100 cm tam-tam. Open a closed OBJ or a revolved `.shell` profile to try another geometry. Drop an OBJ onto the window to import it. Thin connections must span enough grid cells for a connected solid.

- Left-click the mesh to strike it. Right-drag to rotate. Click an excitation bar or use the arrow keys to select a mode. **Enter** auditions it and **S** isolates it. Motion is magnified and slowed to 0.72 Hz for viewing. The audio uses the computed frequency.
- The standalone inspector and command-line audition use the linearized basis. Adjust size, material, damping and contact softness, export stereo WAV or use **D** for a desk drop. The drop tool accepts lengths from 30 to 1200 mm.
- In the workshop monitor, select any loaded body by name, click it in the scene or use the arrows beside its name. **Hear mode** pauses physics while auditioning the selected component. Use **Resume** to continue. **D** in this window tosses the watched body.
- **Orchestra.cmd**, **Shell.cmd** and **Gong.cmd** run the nonlinear 100 cm, 56 cm and flat gong experiments. **Spin.cmd** starts the wobbling dinner plate. **Rolling.cmd** starts a ball in a curved plate. **Tour.cmd** runs the room and listening-position demo.

## Render offline

Run PowerShell in the extracted folder or a built checkout. WAV-only rendering needs neither a graphics adapter nor a playback device.

```powershell
New-Item -ItemType Directory -Force output | Out-Null
$scene = '.\build\Release\ForgeScene.exe'
& $scene examples\workshop.scene --tags --render output\desk.wav --snapshot output\desk.png --at .88
& $scene examples\tour.scene --tags --render output\tour.wav --frames build\frames --fps 24
& $scene examples\tam-tam.scene --dry --render output\gong.wav --gong-trace output\modes.csv
& $scene examples\spin.scene --contacts output\points.csv --rolling output\patches.csv --feedback output\reactions.csv
.\build\Release\modal-cli.exe examples\fork.obj --material Brass --grid 32 --modes 40 --csv output\fork.csv --wav output\fork.wav
```

Use **--acoustics** for the acoustic panel, **--clean** to hide the top controls, **--fullscreen** at launch and **--wall Cave** to override the initial wall finish. **--tail 2** appends two seconds of simulation. **--help** lists the other switches. PNGs are 1280 × 720. The output frame rate must divide 240 and be at most 120. To combine frames and audio with FFmpeg, use a fresh frame folder and the same rate.

```powershell
ffmpeg -framerate 24 -i build/frames/frame-%06d.png -i output/tour.wav -c:v libx264 -pix_fmt yuv420p -c:a aac -b:a 256k output/tour.mp4
```

### Author a scene

Save this as a file in **examples**. Mesh paths are relative to the scene file. Use metres, seconds and degrees. Z points up and the desk surface is at zero. Use one instruction per line. Events run at the nearest physics tick.

```text
duration 4
split_desk
desk_sound 1
room 6.4 5.2 3.6 Timber Timber Timber
listener 0 -1.1 .68 0 -23 .0875 .065
body bar bar.obj Aluminum .38 24 -.55 -.16 .28 -14
at .70 impulse bar .92 .25 1 0 0 1.2
at .90 orbit 35
at 1.55 grab bar .50 .50 .50 -.40 0 .30
at 1.95 move .48 .15 .23
at 2.20 release
at 2.60 finish Cave
at 3.20 orbit 0
```

| Instruction | Fields |
|---|---|
| body | Unique name, mesh, material, longest dimension, grid resolution, center XYZ and yaw. Up to 16 bodies. |
| launch, spin | Name plus roll, pitch, initial velocity XYZ. For spin use name, world vertical and local axial rates in rad/s. |
| suspend, round_hoop, dish_bands | Body name. See the [workshop](examples/workshop.scene) and [rolling experiment](examples/rolling.scene). |
| room, listener | Width, depth, height, wall, floor and ceiling. Listener takes XYZ, yaw, pitch, head radius and pinna length. The last two apply to the analytic legacy path. |
| at … impulse, grab | Time, action, body, normalized local XYZ, then a world impulse vector or grab target. Move uses world XYZ. Release needs no arguments. |
| at … orbit, look, finish | Orbit angle, head yaw/pitch/roll, or Stone, Timber, Plaster, Drapes, Cave or Dry. |
| low_hz, gong_low_hz | Retained frequency floor from 0 to 20 Hz. Both default to 5. |
| gong_modes, mallet_ms | 16–96 elastic modes and Gaussian contact width from 0.03 to 1 ms. |

## How it works

1. **Precomputation.** The OBJ solver embeds a closed solid in a hexahedral grid. It assembles linear elasticity with lumped mass and solves the symmetric generalized eigenproblem $K\phi=\lambda M\phi$ using Eigen and Spectra. Six rigid motions are removed separately from the low-frequency filter. The plate solver uses a shear-corrected bending formulation. The revolved shell solver uses triangular membrane elements and curvature changes reconstructed from edge dihedral angles.
2. **Impacts and support.** Bullet advances rigid poses at 240 Hz. The solver groups impact candidates, checks closing speed, and interpolates surface mode shapes at the contact. Contact pressure damps motion according to each mode's participation at the support. The default partitioned coupling returns a reduced vibration reaction to Bullet with up to eight feedback modes per body. This approximates elastic contact.
3. **Synthesis.** A CPU oscillator bank advances damped complex amplitudes at 48 kHz. Each physics tick supplies 200 samples. The first 16 gong coordinates include quadratic and cubic membrane forces at 12 kHz. Higher modes stay linear. A smooth onset applied to the new radiating component suppresses the impulse click while the underlying velocity update and existing ring continue.
4. **Friction.** The rolling model tracks patches in both bodies' local coordinates. It samples a band-limited spatial roughness field and estimates the Hertz footprint. Sliding on the desk also drives a filtered stochastic component. Its amplitude follows the square root of dissipated tangential power estimated from Bullet's lateral impulse and slip. The cutoff follows speed and finish. A filtered driving force excites a 12-mode timber panel at the load-weighted contact position. The desk stays rigid in the mechanical solver.
5. **Radiation and space.** Modal surface velocities generate directional transfer tables. The rolled shell uses an approximate unbaffled pressure-jump solve. The renderer interpolates propagation delays, six first reflections and measured head filters along the listener path. An eight-line feedback network supplies the late field. The visual environment and acoustic presets share size and finish. The acoustic boundaries are a shoebox approximation, including in the cave.
6. **Rendering.** Direct3D 11 handles the scene, shadows, material shaders and lighting. Direct2D draws the instrument panels and projected labels. Eigenanalysis, Bullet and audio synthesis run on the CPU. The numerical models use estimated material and loss parameters. They omit plasticity, fracture, residual forming stress and flexible suspension cords.

The [pipeline notes](research/pipeline.md), [flat gong](research/gong.md) and [curved shell study](research/shell.md) document the underlying experiments. Historical measurements there describe the versions used in those studies.

## Build and check

Use Windows x64, Visual Studio 2022 with Desktop development with C++, the Windows SDK and CMake 3.20 or newer. The repository includes the required portions of Eigen 3.4.0, Spectra 1.1.0, Bullet 3.25 and the prepared KEMAR data. No CUDA toolkit is required.

```powershell
.\build.ps1
.\Play.cmd
.\build\Release\ForgeScene.exe examples\tour.scene --test-live --tags --acoustics
Start-Process .\build\Release\ModalForge.exe -ArgumentList '--catalog-test' -Wait
python tests/verify.py
python tests/workshop.py
.\release.ps1
```

The Python checks require NumPy. **Check-NVIDIA.cmd** requests an NVIDIA Direct3D adapter and checks a render and muted stream. The development machine used a Radeon RX 550X. The eight-second muted tour achieved 0.994× audio pace and no observed empty queue. Six of 958 buffers exceeded 8.33 ms. This measures streaming after scene preparation and does not guarantee performance on other machines.

## Reading and credits

- [O’Brien, Shen and Gatchalian, Synthesizing Sounds from Rigid-Body Simulations (2002)](https://graphics.berkeley.edu/papers/Obrien-SSR-2002-07/Obrien-SSR-2002-07.pdf) covers projecting impulses into precomputed modes.
- [James, Barbič and Pai, Precomputed Acoustic Transfer (2006)](https://www.graphics.cornell.edu/pubs/2006/JBP06.pdf) describes directional acoustic radiation.
- [Zheng and James, Toward High-Quality Modal Contact Sound (2011)](https://www.cs.cornell.edu/projects/Sound/mc/ModalContactSound2011.pdf) motivates contact damping and coupled vibration.
- [Fletcher, Nonlinear frequency shifts in quasispherical-cap shells (1985)](https://www.phys.unsw.edu.au/music/people/publications/Fletcher1985.pdf) and [Real-Time Gong Synthesis (2023)](https://www.research.ed.ac.uk/files/377937339/Bilbao23DAFx23RealTimeGong.pdf) discuss nonlinear gong behavior.
- Bill Gardner and Keith Martin, [HRTF Measurements of a KEMAR Dummy-Head Microphone](https://sound.media.mit.edu/resources/KEMAR.html), MIT Media Lab, 1994. Data copyright MIT Media Laboratory. See the [data notice](vendor/kemar/NOTICE.txt).
- Dependency notices accompany [Bullet](vendor/bullet3-3.25/LICENSE.txt), [Eigen](vendor/eigen-3.4.0/COPYING.README) and [Spectra](vendor/spectra-1.1.0/LICENSE).
