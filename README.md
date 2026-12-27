# ModalForge

Strike a bronze gong, roll a glass marble across stone or play a suspended xylophone. ModalForge computes the sound from the motion and vibration of the objects. The same C++ simulation drives the Windows workshop and offline stereo renders.

**[Download for Windows x64](https://github.com/bbbq0/ModalForge/releases/latest/download/ModalForge-Windows-x64.zip)** · [What’s new in 1.1](https://github.com/bbbq0/ModalForge/releases/tag/v1.1.1) · [Example scenes](examples/) · [Build from source](#build-and-check)

## Hear the workshop

**Unmute the player and use stereo headphones.** The narrator pauses so you can hear each simulation. The slides and marble roll play at their normal app levels.

https://github.com/user-attachments/assets/d3dbe6dd-859a-40f0-8e0b-a22b854ef831

[Download the 1080p demo](https://github.com/bbbq0/ModalForge/releases/download/v1.1.1/ModalForge-portrait.mp4) · [720p copy](docs/gallery/ModalForge-portrait.mp4) · [English captions](docs/gallery/ModalForge-portrait.srt) · [Listening guide](demo/README.md)

<details>
<summary>Find a sound in the 1 min 44 s demo</summary>

| Time | What to listen for |
| --- | --- |
| 0:06 | A single strike on the suspended bronze gong |
| 0:16 | Individual modes of the brass fork and two strike directions |
| 0:29 | The same bar sliding over polished stone and rough leather |
| 0:36 | A bouncing marble, then a continuous roll on stone at 0:38.5 |
| 0:43 | The plate wobbling on its rim, then the marble rolling inside at 0:49 |
| 1:00 | The same impact with acceleration noise off, on and isolated |
| 1:11 | The gong moving between your ears as the listener orbits |
| 1:28 | One wooden key in a dry mix, a small castle chamber and a cave |
| 1:38 | The full octave on the suspended xylophone |

</details>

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

### Roll a glass marble

Run **[Marble.cmd](Marble.cmd)** for a close-up. The teal marble is **30 mm** across and weighs about **35 g**. The plate is **380 mm** across. In **Play.cmd** the plate starts nearly upright, bounces on the rim, wobbles and settles face up. At 5.50 s the demonstration moves the marble from the right of the desk to a release point inside the plate. The remaining motion is simulated.

- **O** resets just the marble and starts another roll. If the plate is moving, the app waits up to five seconds for it to lie face up. If it lands upside down, press **P** and then **O**. **P** restarts the plate and returns the marble to its starting spot.
- **C** hides or shows the plate contact panel and the dots on the desk. The panel traces the plate's support on the desk. For the marble's track use the offline rolling CSV.
- **M** opens the mode inspector. Choose **plate / Ceramic** to see the audible response, or **marble / Glass** to inspect its vibration shapes. The first computed glass resonance is about **80.6 kHz**. The inspector disables audition and solo for these ultrasonic modes. A bounce still makes sound. The sudden acceleration of the sphere radiates a short pressure pulse, and the struck surface vibrates.

[Compare marble drops on stone and leather](docs/gallery/marble-drops.wav) · [Hear the close-up](docs/gallery/marble.wav) · [View the dish](docs/gallery/marble.png) · [Open the scene](examples/marble.scene)

The comparison uses a 38 cm starting height and one playback gain for both drops. Stone comes first. The leather drop starts at 1.7 s. In the workshop, press **I** to locate the glass marble. Drag it over either side, lift it and release. Press **D** to turn the desk response off and isolate the airborne tap. **T** removes room reflections.

### Hear the stone slab

Run [Countertop.cmd](Countertop.cmd) or [listen to the stereo render](docs/gallery/countertop-roll.wav). The 30 mm marble starts on the left half of the desk, rolling at 0.36 m/s without a drop. Press **R** to replay. Press **D**, then **R** to mute the tabletop. Restore **D**, disable impact noise with **U** and replay again. The moving normal force alone drives the sound in this test. The same response is active on the stone half in **Play.cmd**.

The 35 mm slab uses 21,384 quadrilateral elements and 117 bending modes above the shared timber panel. The mesh follows the contact across the slab. Bullet treats the desk as a rigid support. See [normal loading and leather friction](research/desk-contact.md) for the model, references and checks.

```powershell
.\build\Release\ForgeScene.exe examples/countertop-roll.scene --dry --render output/countertop-roll.wav --rolling output/stone-track.csv
```

### Play the xylophone

Right-click a wooden key on the right or hold **Shift** and press **1** through **8**. The keys run from C5 to C6, with the natural notes in between. Press **I** to show note badges. Amber marks an active key. Use **[** and **]** to change the strike strength. Key hits use a lighter beater scaled to the bar mass. A gain factor of 0.32 lowers the scene keys and inspector auditions by about 10 dB. The keyboard hits the center, while a mouse hit uses the picked point. Open **M** and select a pitch by name to see how the bar bends.

**Xylophone.cmd** plays the [eight-key scene](examples/xylophone.scene) in isolation. Every key is a separate simulated object with two suspension pins near the upper bending node. Taking control interrupts scripted playback. Press **R** to replay.

### Listen

[Bronze rim strike](docs/gallery/rim-strike.wav) · [Aluminum drops](docs/gallery/desk-drops.wav) · [Aluminum slides](docs/gallery/desk-slides.wav) · [Leather landings](docs/gallery/leather-landings.wav) · [Xylophone in the workshop](docs/gallery/xylophone.wav)

The aluminum comparisons put stone first and leather second. Each file uses a shared playback gain so you can compare the two halves. The second drop starts at 2 s and the second slide at 2.5 s. Both slides follow a smooth 69 cm stroke. The leather landings isolate a flat aluminum bar and a brass ring. Desk clips use direct sound with measured headphone filters. The xylophone includes the room response.

### Hear the collision separately

Open [impact-pair.scene](examples/impact-pair.scene) with ForgeScene. The wooden and aluminum bars hit each other in midair at about 129 ms. Press **U** and then **R** to replay with rigid acceleration noise switched off. Press **U** and **R** again to restore it. This switch affects future impacts, including mallet strikes. It leaves FEM ringing, desk vibration, continuous friction and the mechanical contact solver alone. A mode solo mutes the additional pulse.

[Listen to the first hit](docs/gallery/impact-attack.wav) in three short excerpts. The first has acceleration off, the second has it on, and the third plays the difference between those two outputs. [Hear both complete drops](docs/gallery/impact-pair-ab.wav) with acceleration off, then on at 1.6 s. Each comparison keeps the same gain on both channels and every excerpt.

### Hear the cave

Select **Cave** with **L**, use **B** to choose the 12 m room, then try the wooden keys. **A** shows direct and first-reflection arrival times and the low and high decay targets. **T** switches to dry. **Stone** is the castle preset.

[Compare the previous and revised cave](docs/gallery/cave-ab.wav) or [compare the castle and the cave](docs/gallery/castle-cave.wav). Both clips use the [same isolated strike](examples/cave-return.scene) with acceleration off. The second room starts at 3 s. Listen for the darker sound behind the note after the first half second.

### Workshop controls

| Input | Action |
|---|---|
| Right-click, [ and ] | Hit the picked location along the viewing ray. Set the requested impulse between 0.1 and 6 N·s. Very light bodies have a safety limit. |
| Shift + 1–8 | Strike the corresponding xylophone bar at the center of its face. |
| Left drag, wheel | Grab with a spring and adjust depth. Release to let go. Shift-drag slides along the desk. |
| Right-click during a left drag | Throw the held body along the horizontal viewing direction. The throw combines the object's velocity with a lift and a push set by [ and ]. Suspended instruments stay attached. |
| ← →, Home | Travel on a limited arc up to 48° either side of center. Home returns to the initial view and head angles. |
| Comma, period, ↑ ↓ | Comma and period turn the head independently. ↑ and ↓ change headphone pitch in 5° steps and pivot the view around the work. The bar shows the listener angle. Pitch stops with the camera at both ends. One press in the opposite direction moves it back immediately. Scripted look angles use the same scene-specific limits. |
| I, M, A | Toggle all object, desk and instrument tags including pitch names. M opens modes. A displays acoustic paths, radiation and stereo levels. |
| L, B, T | Cycle castle, lodge, plaster gallery, concert curtains and cave. Cycle room sizes. Toggle reflections and late reverberation. |
| F, H, D | Compare surface radiation with a two-point pickup, binaural with stereo, and desk resonance on or off. |
| U | Toggle acceleration noise for new impacts. The default is on. |
| N, V | Toggle nonlinear gong forces or replay with one-way or two-way contact. |
| 1–9, P, O, C | Toss a numbered body, restart the spinning plate, roll the marble, toggle the plate panel and contact trace. |
| Space, R | Pause or resume, replay the scene. |
| F11, Esc, F1 | Toggle borderless fullscreen with an HD scene and native-resolution interface, leave fullscreen or close the scene, hide or restore the top controls. |

The status strip shows **F** for the source model, **D** for the desk soundboard, **N** for the gong model and **U** for acceleration noise. Try **F** while a source is ringing, **D** before dropping a bar, and **N** before a strong gong strike. The desk still supports objects and damps them with **D** off. **T** switches to a dry room with acoustic tiles and direct sound. **B** changes its visible size. Dry sound has no reflected paths.

The ruler measures **264 cm** across the playing surface. Every short tick is 1 cm. The two halves share one contact plane so crossing the seam introduces no artificial step. The tags follow short-time direct emission with a decay hold. A room tail can remain audible after a tag dims. The desk has its own radiation path.

## Inspect the modes

![The standalone inspector showing the 100 cm tam-tam and its first 80 modes](docs/gallery/catalog.png)

**Inspect.cmd** starts the standalone **ModalForge.exe**. **Choose object** and **Next** select a fork, plate, hoop, aluminum or wooden bar, ball, flexible strip, flat gong, 56 cm shell, 100 cm tam-tam, wooden xylophone blank or 30 mm glass marble. Open a closed OBJ or a revolved `.shell` profile to try another geometry. Drop an OBJ onto the window to import it. Thin connections must span enough grid cells for a connected solid.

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
& $scene examples\impact-pair.scene --dry --no-acceleration --render output\off.wav
& $scene examples\impact-pair.scene --dry --render output\on.wav
& $scene examples\cave-return.scene --render output\cave.wav
& $scene examples\xylophone.scene --render output\xylophone.wav
& $scene examples\marble.scene --render output\marble.wav --rolling output\marble.csv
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
| at … roll | Release the first glass sphere into the first dish_bands plate. For example, `at 5.50 roll` waits up to three seconds for support. |
| acceleration | Use `acceleration 1` or `acceleration 0` for the initial state. The command line switch `--no-acceleration` overrides this setting. |
| pair_gain | Two previously declared body names, then modal hit and rolling listening gains. Acceleration uses the physical impulse independently. The workshop uses `pair_gain plate marble 9 1200`. Both default to one. Keep the gains modest on heavy contacts. |
| tune_key | Body name and MIDI note number from 60 to 96. Use Wood and xylophone.obj. The FEM tune replaces the initial length, scales the bar proportionally and suspends it. |
| room, listener | Width, depth, height, wall, floor and ceiling. Listener takes XYZ, yaw, pitch, head radius and pinna length. The last two apply to the analytic legacy path. |
| at … impulse, grab | Time, action, body, normalized local XYZ, then a world impulse vector or grab target. Move uses world XYZ. Release needs no arguments. |
| at … orbit, look, finish | Orbit angle, head yaw/pitch/roll, or Stone, Timber, Plaster, Drapes, Cave or Dry. |
| low_hz, gong_low_hz | Retained frequency floor from 0 to 20 Hz. Both default to 5. |
| gong_modes, mallet_ms | 16–96 elastic modes and Gaussian contact width from 0.03 to 1 ms. |

## How it works

1. **Precomputation.** The OBJ solver embeds a closed solid in a hexahedral grid. It assembles linear elasticity with lumped mass and solves the symmetric generalized eigenproblem $K\phi=\lambda M\phi$ using Eigen and Spectra. Six rigid motions are removed separately from the low-frequency filter. The plate solver uses a shear-corrected bending formulation. The revolved shell solver uses triangular membrane elements and curvature changes reconstructed from edge dihedral angles.
2. **Impacts and support.** Bullet advances rigid poses at 240 Hz. The solver groups impact candidates, checks closing speed, and interpolates surface mode shapes at the contact. Contact pressure damps motion according to each mode's participation at the support. The default partitioned coupling returns a reduced vibration reaction to Bullet with up to eight feedback modes per body. This approximates elastic contact. The four invisible side rails slope outward 0.8 m per metre above the desk, starting at its edges. The tuned keys ignore these rails and can still collide with other objects. Voxel faces are grouped in spatial bins for fast exact closest-point queries.
3. **Synthesis.** A CPU oscillator bank advances damped complex amplitudes at 48 kHz. Each physics tick supplies 200 samples. The first 16 gong coordinates include quadratic and cubic membrane forces at 12 kHz. Higher modes stay linear. A smooth onset applied to the new radiating component suppresses the impulse click while the underlying velocity update and existing ring continue.
4. **Sliding, rolling and impacts.** The rolling model follows patches on both bodies, sampling spatial roughness under the estimated Hertz footprint. For sliding, $P=\max(0,-J_t\cdot v_{\rm slip})/\Delta t$ estimates dissipated power from the lateral impulse. The engine limits this by friction and load, gates slow motion and smooths the drive $\sqrt{P/(1+P/(6\,{\rm W}))}$ with $P$ in watts. Random grain samples advance with distance traveled. On polished stone, short contacts drive both the local scratch and the stone slab’s bending modes. On leather, a compliant contact stretches and releases between patches of softer brushing. See the [granite recording and sliding model](research/countertop.md). Impacts on the timber panel use a normalized raised cosine over 68 samples for stone and 184 for leather. The longer pulse softens the initial thud. The desk stays mechanically rigid.
5. **Radiation and space.** Modal surface velocities generate directional transfer tables. The rolled shell uses an approximate unbaffled pressure-jump solve. The renderer interpolates propagation delays, six first reflections and measured head filters along the listener path. An eight-line feedback network supplies the late field. The visual environment and acoustic presets share size and finish. The first six images use rectangular boundaries. In the cave, six additional diffuse returns use different directions and extra path lengths from 1.47 to 5.73 times the mean free path $4V/S$. They use the combined reflected signal before headphone filtering and each gets its own delay and head filter. A stronger late send, increased high-frequency absorption and a 1.48 multiplier on the low decay time approximate rough rock and connected chambers. The two decay times in the panel are feedback targets. The model does not trace the rendered rock geometry.
6. **Bar tuning.** Each key shares the eigenvectors of one normalized blank. Its length starts at $L=\sqrt{\lambda_1 E/\rho}/(2\pi f)$, where $f=440\cdot 2^{(n-69)/12}$ for MIDI note $n$. One correction accounts for damping. The simulation recalculates mass, inertia, all pitches and directional radiation for that length. A thin-screen approximation estimates the pressure jump across the broad faces. The wood uses an isotropic material model.
7. **Marble and dish.** The glass sphere uses analytic mass and inertia, continuous collision detection and resolved angular velocity. The dish uses a central well and 48 sectors with ten radial bands. The contact solver projects the contact onto the smooth revolved profile for rolling excitation. Ceramic restitution is 0.65 before surface combination. Lower angular damping lets the rim wobble longer. A release starts 6 mm above the well at 0.36 m/s with matching spin. The moving load excites the plate, with a low-frequency approximation of transmission through its support to the timber panel. The pair gains raise quiet contacts for listening and taper the extra rolling gain under heavy loads. They do not change the mechanical impulses. Output levels are relative and have no absolute SPL calibration.
8. **Rigid acceleration noise.** The code uses the normal impulse $J$ and Hertz contact duration from the collision solver. For effective mass $m_{\mathrm{eff}}$, radius $R_{\mathrm{eff}}$, elastic modulus $E_{\mathrm{eff}}$ and closing speed $v$, the duration is approximately $\tau=2.87(m_{\mathrm{eff}}^2/(R_{\mathrm{eff}}E_{\mathrm{eff}}^2 v))^{1/5}$. A smoothed acceleration pulse integrates to $J/m$ for mass $m$. In the compact-sphere approximation, far-field pressure is proportional to $\rho_0 a^3 \dot{A}\cos(\theta)/(2cr)$, where $A$ is normal acceleration, $a$ is sphere radius and $r$ is distance. The audio engine projects this dipole onto each propagation path, then applies delay and the head filters. The [impact notes](research/acceleration.md) describe the shape and torque approximation, listening tests and timings. No ultrasonic mode is shifted down. Glass hits and other stone impacts also excite damped bending modes above the shared desk panel's 345 Hz cutoff. The stone facing uses an effective 35 mm slab up to 6.5 kHz. Leather uses a more heavily damped timber backing up to 3.6 kHz and a longer contact pulse. These are approximate material and listening parameters. **D** mutes both desk contributions.
9. **Rendering.** Direct3D 11 projects shadows from the overhead lamp, lanterns, windows, hearth and individual candles present in the room. The renderer updates a depth atlas with the geometry and applies filtered visibility to the direct light. A separate depth pass reconstructs nearby surfaces for screen-space ambient occlusion. This darkens the indirect light in creases and around contact points. The diffuse room tint approximates bounce light. Off-screen geometry cannot contribute to screen-space occlusion. Direct2D draws the instrument panels and projected labels at the live pixel resolution. The 3D color, depth and ambient occlusion targets fit within 1280 × 720 at the window's aspect ratio. The GPU scales the resolved scene to the borderless window, then the app draws the interface at display resolution. Picking uses the same camera projection and client aspect. Offline frames stay at 1280 × 720. Eigenanalysis, Bullet and audio synthesis run on the CPU. The numerical models use estimated material and loss parameters. They omit plasticity, fracture, residual forming stress and flexible suspension cords.

The [pipeline notes](research/pipeline.md), [flat gong](research/gong.md) and [curved shell study](research/shell.md) document the underlying experiments. Historical measurements there describe the versions used in those studies.

## Build and check

Use Windows x64, Visual Studio 2022 with Desktop development with C++, the Windows SDK and CMake 3.20 or newer. The repository includes the required portions of Eigen 3.4.0, Spectra 1.1.0, Bullet 3.25 and the prepared KEMAR data. No CUDA toolkit is required.

```powershell
.\build.ps1
.\Play.cmd
.\build\Release\ForgeScene.exe examples\workshop.scene --test-live --fullscreen
Start-Process .\build\Release\ModalForge.exe -ArgumentList '--catalog-test' -Wait
python tests/verify.py
python tests/workshop.py
python tests/impacts.py
python tests/spin.py --render
.\release.ps1
```

The Python checks require NumPy. The x64 Visual Studio build checks for AVX support at runtime to accelerate the headphone filters. Other machines use the SSE implementation. **Check-NVIDIA.cmd** requests an NVIDIA Direct3D adapter and checks a render and muted stream. On the development Radeon RX 550X, the original 4K renderer ran at 4.6 fps for a frozen scene and 4.7 fps during live physics and audio. The same benchmark measured 16.4 fps at 1920 × 1080 and 30.1 fps at 1280 × 720.

With the HD cap, a nine-second fullscreen workshop test on the 3840 × 2160 display measured **32.2 fps**. The muted playback test runs synthesis and writes silence to the audio device. Audio ran at 1.002× real time. Four of 1,083 buffers took longer than 8.33 ms. The queue never emptied. Preparation time is separate. Performance depends on the machine and its load.

## Reading and credits

- [O’Brien, Shen and Gatchalian, Synthesizing Sounds from Rigid-Body Simulations (2002)](https://graphics.berkeley.edu/papers/Obrien-SSR-2002-07/Obrien-SSR-2002-07.pdf) covers projecting impulses into precomputed modes.
- [James, Barbič and Pai, Precomputed Acoustic Transfer (2006)](https://www.graphics.cornell.edu/pubs/2006/JBP06.pdf) describes directional acoustic radiation.
- [Chadwick, Zheng and James, Faster Acceleration Noise for Multibody Animations (2012)](https://www.cs.cornell.edu/projects/Sound/proxy/FasterAccelerationNoise_SCA2012.pdf) motivates the additional impact signal. The [Stanford sphere impact notes, section 3](https://graphics.stanford.edu/courses/cs448z-21-spring/HW_Sp21/HW1/CS448Z_2021sp_HW1_RBD_AccelNoise.pdf) give the compact dipole and Hertz time scale.
- [Fazenda and colleagues, measurements in five caves](https://durham-repository.worktribe.com/OutputFile/1371865#page=28) report differing decay times by frequency and location. The cave here is a synthetic preset.
- [Zheng and James, Toward High-Quality Modal Contact Sound (2011)](https://www.cs.cornell.edu/projects/Sound/mc/ModalContactSound2011.pdf) motivates contact damping and coupled vibration.
- [Fletcher, Nonlinear frequency shifts in quasispherical-cap shells (1985)](https://www.phys.unsw.edu.au/music/people/publications/Fletcher1985.pdf) and [Real-Time Gong Synthesis (2023)](https://www.research.ed.ac.uk/files/377937339/Bilbao23DAFx23RealTimeGong.pdf) discuss nonlinear gong behavior.
- Bill Gardner and Keith Martin, [HRTF Measurements of a KEMAR Dummy-Head Microphone](https://sound.media.mit.edu/resources/KEMAR.html), MIT Media Lab, 1994. Data copyright MIT Media Laboratory. See the [data notice](vendor/kemar/NOTICE.txt).
- Dependency notices accompany [Bullet](vendor/bullet3-3.25/LICENSE.txt), [Eigen](vendor/eigen-3.4.0/COPYING.README) and [Spectra](vendor/spectra-1.1.0/LICENSE).
