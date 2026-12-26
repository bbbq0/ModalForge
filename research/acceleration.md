# Rigid acceleration sound and the cave

## What should I listen for?

Press **U** to disable or enable the pulse for all objects, including the marble. Press **R** to replay from the initial conditions. Existing room tails are allowed to decay when the switch changes.

In [the short comparison](../docs/gallery/impact-attack.wav), listen to the start of the wood and aluminum collision. The order is acceleration off, acceleration on, then the difference of the two stereo renders. The last excerpt is a subtraction after the common output limiter. It is a useful estimate of what changed. [The full comparison](../docs/gallery/impact-pair-ab.wav) includes the landings. One playback gain applies across each file.

In [the room comparison](../docs/gallery/cave-ab.wav), listen to the same suspended C5 bar in the previous cave, then the revised cave. The second excerpt starts at 3 seconds. Both rooms use the same 12 × 9 × 6 m dimensions, timber floor and ceiling, listener and strike. The acceleration channel is off in both. [Castle then cave](../docs/gallery/castle-cave.wav) uses the current build for both halves.

## From impulse to pressure

The original acceleration source handled a glass sphere only. The default scene renderer now accepts every dynamic body, including suspended keys and shells. At a resolved collision, both participants receive the same normal impulse magnitude $J$ with opposite signs. In two-way mode this is the impulse after elastic feedback. The code uses the pre-integration pose for each body. With a local contact lever $\ell$ and signed impulse vector $\mathbf J$, the velocity increments used for sound are

$$
\Delta v=\mathbf J/m,\qquad \Delta\omega=I^{-1}(\ell\times\mathbf J).
$$

These quantities never feed another impulse into Bullet. The fixed desk has zero rigid acceleration. It has a separate vibrating panel, with extra high-frequency facing modes for the glass marble. A collision with another moving object has two sources with independent positions, masses, inertia tensors, orientation, distance and time of flight. This permits directional cancellation. A mallet hit uses its applied impulse and a finite beater width. Grabs, hand tosses, gravity, static support and continuous rolling friction do not generate a stream of acceleration pulses.

Define $C=(\frac12\mathrm{tr}(I)\,\mathrm{Id}-I)/m$ in the body frame. It matches the diagonal inertia used in the rigid-body model. Approximate the mass distribution by a centered Gaussian with this covariance. Give its compact dipoles total volume weight $a^3=3V/(4\pi)$, using physical solid volume, including the shell thickness. The radius of a spherical body comes directly from its dimensions. For a ray leaving the source in local direction $n$, use a normalized Gaussian acceleration window $g_\sigma$ with

$$
\sigma^2=(0.21\,\tau)^2+1/f_s^2+\max(a^2/4,n^\top Cn)/c^2.
$$

Here $\tau$ is the Hertz time from the contact solver, $c=343$ m/s and $f_s=48000$ Hz. The radius term limits the bandwidth of the compact source. A beater substitutes its time width for $0.21\,\tau$. The window spreads the impulse in time and has unit integral.

Integrating the local velocity $\Delta v+\Delta\omega\times x$ against the cloud with retarded time $t+n^\top x/c$ gives the following approximation to the outgoing pressure at unit distance, before listening gain.

$$
p_n(t)=\frac{\rho_0 a^3}{2c}\left[(n^\top\Delta v)\, g_\sigma'(t)
+\frac{n^\top(\Delta\omega\times Cn)}{c}\,g_\sigma''(t)\right].
$$

Rotation contributes only for anisotropic distributions and suitable directions. Spheres keep the original compact dipole, with no angular term. A common causal delay centers the pulse at five times the largest width. The renderer integrates this derivative across each audio sample by differencing the primitive at the two endpoints. The endpoints vanish, so there is no DC step. It advances each event once per block, after every ray has read it. Projection runs only for active pulses. The pressure is mixed with the FEM result before distance, propagation delay, headphone filtering and room effects. Mode solo suppresses acceleration to keep individual modes audible in isolation.

[Chadwick, Zheng and James](https://www.cs.cornell.edu/projects/Sound/proxy/FasterAccelerationNoise_SCA2012.pdf) use precomputed acoustic responses of proxy ellipsoids. [The Stanford sphere notes](https://graphics.stanford.edu/courses/cs448z-21-spring/HW_Sp21/HW1/CS448Z_2021sp_HW1_RBD_AccelNoise.pdf) describe the compact sphere model. ModalForge uses a cheaper analytic approximation. It cannot resolve diffraction around individual fork tines, local scattering within a bowl, constraint reactions at suspension pins or exact near-field pressure. The contact gate selects the strongest approaching impact per pair and suppresses rapid retriggers. Pressure gain is a listening calibration. No level here is an absolute SPL prediction.

## Cavern

The direct path and first six image paths retain their normal geometry. The cave also sends the combined first reflections through six more paths. Each uses a distinct direction in the room, a delay that scales with the mean free path $4V/S$, distance attenuation and stronger high-frequency loss. The extra paths are filtered for the listener's current head orientation. Each receives one headphone filter and none feed back into the reflection input.

The late field uses eight feedback lines. The cave increases the diffuse send and boosts the low-band decay target by a factor of 1.48, capped at five seconds. Rock absorbs more of the upper band. For the standard 6.4 m room, low/high targets changed from 1.52/0.64 s to 2.46/0.45 s. In the 12 m room they changed from 2.59/1.10 s to 4.17/0.78 s. These are band targets for the feedback network. [Fazenda and colleagues](https://durham-repository.worktribe.com/OutputFile/1371865#page=28) measured considerable variation across caves and frequency bands. The preset approximates an open chamber with side cavities. It uses neither a measured cave impulse response nor a wave solve on the visual mesh.

## Checks on this build

The [pair scene](../examples/impact-pair.scene) produces an isolated air collision at 129.17 ms. The on and off contact and feedback CSVs were byte-identical. RMS is computed across both ears with equal gain. The first window starts at the physics event time.

| Comparison | Measured change |
|---|---:|
| First 20 ms, enabled relative to disabled | +1.082 dB |
| First 20 ms, difference waveform relative to disabled | −3.920 dB |
| Entire 1.6 s pair scene, enabled relative to disabled | +0.008 dB |
| Entire 9 s workshop, enabled relative to disabled | +0.009 dB |
| C5 tail from 0.80 to 1.60 s, revised cave relative to previous cave | +9.34 dB |
| Same window, revised cave relative to castle | +6.04 dB |

Two equal and opposite 0.04 N·s impulses at the center of a wooden bar canceled. Moving their application points to opposite ends gave a measurable pulse at the off-axis listener. Dry room outputs matched exactly across wall finishes. Changing from cave to dry and back during the decay left no stale return.

## Timing

The live test uses a Ryzen 5 PRO 3400G and Radeon RX 550X, 3840 × 2160 fullscreen with a 1280 × 720 scene. It generates audio for all 16 bodies, runs Bullet and draws the scene. The test mutes the PCM before submitting to the audio device. Each submission spans two physics steps, or 400 stereo frames. The budget is 8.33 ms. Times exclude model setup.

| Nine-second live run | Mean worker time | Buffers over budget | Empty queue observations | Projection per buffer |
|---|---:|---:|---:|---:|
| Castle, off | 4.18 ms | 1 / 1083 | 0 | 0 µs |
| Castle, on | 4.31 ms | 1 / 1082 | 0 | 1.97 µs |
| Cave, on | 4.50 ms | 0 / 1084 | 0 | 1.92 µs |

The projection column times the active pulse projection and mix into direct and reflected channels, averaged over all buffers. The worker column includes physics, the full synthesizer, the headphone and room paths, lock waits and scheduling. The difference between whole runs includes load variation. The six-buffer queue can absorb an occasional slow block. A separate earlier test before optimizing the headphone filters observed two empty queues. The final tests provide no worst-case latency guarantee.

A balanced single-process benchmark repeated the workshop four times per acceleration setting after setup, plus two cave runs. Every run produced 70 collisions. Each enabled run produced 83 body pulses including scripted strikes. The median run mean was 3.83 ms off and 3.86 ms on, a difference of about 0.9%. The observed run means ranged from 3.77 to 4.18 ms off and 3.84 to 9.13 ms on, including one long outlier. The two cave runs averaged 3.98 ms. A repeat with the optional benchmark target checked the collision count every 400 frames. It gave 4.07 ms off, 3.80 ms on and 3.99 ms in the cave, with a slow outlier of 8.98 ms in the disabled group. The difference between enabled and disabled changed sign. The timed projection work in the live test is a better measure of this component than the variation between whole runs.

## Reproduce

From the project root after a Release build, run these commands.

~~~powershell
python tests/impacts.py
cmake --build build --config Release --target impact-bench
.\build\Release\impact-bench.exe
$scene = '.\build\Release\ForgeScene.exe'
& $scene examples\workshop.scene --test-live --fullscreen --no-acceleration
& $scene examples\workshop.scene --test-live --fullscreen
& $scene examples\workshop.scene --test-live --fullscreen --wall Cave
~~~

The Python test writes matched-gain clips to **output/** and raw comparisons to **build/test/impacts/**. Its optional **--previous** argument accepts a pre-change ForgeScene executable under the same project tree to regenerate the old/new cave clip. The extra C++ target checks the collision timeline on replay and times the simulation without rendering graphics or opening a sound device. It also reports the cost of a single fixed-width pulse for seven directions per body.
