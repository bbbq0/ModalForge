# A formed bronze shell and a radiating worktop

## What changes in the sound

Compare the two 560 mm gongs in [the listening study](../output/shell-study.html). The curved example sounds higher and has a much smaller pitch excursion. The center hit primarily selects a radially symmetric low mode. Near the rim, a lower asymmetric pair participates. The numbers below track one modal displacement in each case, independent of the mixture heard at the ears.

| Impulse and position | Flat, early → late Hz | Shell, early → late Hz | Centroid, flat / shell Hz |
|---|---:|---:|---:|
| 3.2 N·s, center | 76.53 → 70.46 | 148.83 → 148.88 | 409 / 460 |
| 0.5 N·s, center | 70.46 → 70.29 | 148.88 → 148.88 | 421 / 475 |
| 3.2 N·s, 88% radius | 47.00 → 40.59 | 84.71 → 84.49 | 319 / 490 |
| 3.2 N·s, center, linear | 70.28 → 70.28 | 148.88 → 148.88 | 407 / 460 |

The shell's hard center shift is about 0.6 cent, very small next to the change in resting pitch. The flat disc moves by about 143 cents. The hard shell rim hit drops about 4.5 cents. These predictions depend on the chosen geometry. Initial curvature couples transverse motion to membrane strain. It permits a quadratic restoring force that can counteract cubic hardening. This is one reason to expect the sign and size of a glide to vary. See [Fletcher on pitch glide in spherical caps](https://www.phys.unsw.edu.au/music/people/publications/Fletcher1985.pdf) and [Real-Time Gong Synthesis](https://www.research.ed.ac.uk/files/377937339/Bilbao23DAFx23RealTimeGong.pdf) for background. The implementation here uses a reduced triangular FEM.

Both simulated instruments use the same bronze, impulse, 0.38 ms Gaussian mallet parameter, 80 modes, listener, dry propagation and KEMAR rendering. They differ in geometry, mass, discretization and radiation model. This compares two designs as built. It cannot isolate the effect of curvature alone. The flat disc weighs 7.88 kg versus 6.42 kg for the shell. Source gains depend on the modal bank, so the recordings do not predict absolute SPL.

## Geometry and numerical method

- **examples/bronze.shell** gives an ordered meridian. Start at radius zero. The center is 11.5 mm above the field's outer edge. Thickness tapers from 3.60 to 2.22 mm and increases to 2.80 mm around the rolled rim. The 12.6 mm bend turns back through approximately 180°. A body length of 0.56 m uses the supplied dimensions. Changing length scales thickness too.
- **src/shell.cpp** revolves the section and triangulates neighboring rings. Grid values 16–48 set the target sampling density. Profile stations are preserved. The mesh at 32 has 1,649 vertices and 4,947 translational degrees of freedom. Each facet has local material axes, a lumped mass and a plane-stress membrane. The bending tangent uses changes of edge dihedral angles projected onto the three components of curvature. Membrane stiffness scales with thickness and bending with its cube. The edge is free. Bullet's two suspension points constrain the rigid motion.
- **Reduction.** Solve the mass-normalized symmetric eigenproblem after assembly and discard six rigid motions. The shell's maximum relative residual was 5.44e−9. The local Green–Lagrange membrane strain includes linear displacement gradients and quadratic products of gradients. Project onto the first 16 coordinates. Statically relax the omitted response to the quadratic strains using a regularized stiffness solve. Retain 24 principal residual strain directions plus the 16 mixed terms. The 24 directions carry 97.68% of the residual Gram trace for this profile. This ratio measures compression of that matrix only.
- **src/audio.cpp** differentiates each half-squared strain term, including the cross terms between linear and quadratic strain. The linear oscillators already include the tangent stiffness. Split nonlinear impulses at 12 kHz around damped linear propagation at 48 kHz. The other 64 modes remain linear. The existing Bullet feedback uses up to eight modes per body by default. Extreme impulses have a numerical guard. The model omits nonlinear changes of bending stiffness, forming stress, anisotropy, plasticity, flexible cords and full high-frequency energy transfer.
- **Surface and radiation.** The renderer sweeps both faces and closes the lip. Bullet uses 224 convex parts. Strikes interpolate the nearest mid-surface triangle. The acoustic model in **src/shell_radiation.inl** estimates a potential jump on the unbaffled shell using a static boundary integral with regularized panel interactions and zero jump at the open edge. The directional sum uses each patch's normal and phase. This approximates frequency-dependent scattering, particularly at high frequencies.

## Verification and cost

**tests/shell.py** reads simulated coordinates at 6 kHz. The estimates use Hann windows 300 ms long, 20 ms and 2.55 s after contact, with interpolation about the spectral peak. Center tests follow mode 3. The 88% tests follow the stronger of the two lowest modes. Centroids use summed stereo power in 100 ms windows. A grid of 40 changed the resting center mode from 148.88 to 148.99 Hz and the early hard strike from 148.83 to 148.94 Hz. The lowest pair shifted from 84.49 to 81.63 Hz. The rim frequency is consequently less certain. Display precision indicates numerical differences within a given model. No recording or dimensional survey of a particular instrument was used.

Release x64, Radeon RX 550X graphics, CPU synthesis, muted live streaming with the room, measured ears and the acoustics overlay. The test exercises the audio queue, drawing and the mode monitor. Each audio buffer spans 8.33 ms.

| Run | Simulated seconds | Audio pace | Worst buffer | Over budget | Empty queue observations |
|---|---:|---:|---:|---:|---:|
| Flat | 4 | 1.004× | 1.63 ms | 0 / 483 | 0 |
| Shell | 4 | 1.007× | 2.76 ms | 0 / 484 | 0 |
| Seven bodies | 6 | 1.004× | 16.86 ms | 5 / 723 | 0 |

Wall time for the shell test including preparation and shutdown was 11.9 s. The workshop took 28.7 s including playback. The shell and radiation solves run at startup. Live pace refers only to streaming. These short runs do not guarantee glitch-free performance on other machines or under sustained load. No RTX 3080 timing was available.

## Where the bass comes from

The shared lower limit on damped frequencies is now 5 Hz. The rigid-mode test is independent. **examples/flex.obj** has a computed 10.65 Hz natural mode at grid 64 in Polymer, damped to 9.70 Hz. The old 20 Hz floor filtered that mode. The workshop's fork starts at 184 Hz, the brass and steel rings at 436 and 463 Hz, the wood bar at 531 Hz, the ceramic plate at 768 Hz and the aluminum bar at 933 Hz. Changing the filter alone leaves those first frequencies unchanged.

**src/soundboard.inl** adds 12 simply supported plate modes from 38.1 to 343 Hz. The shared substrate is a 2.64 × 1.62 m, 45 mm timber panel with estimated effective mass per area 39 kg/m², Young's modulus 10 GPa and Poisson ratio 0.30. Each detected desk impact drives the modes with its normal impulse and the sine mode shape at the contact position. Leather spreads the impulse over more time. Each mode radiates using the spatial Fourier transform of its shape, a relative gain and the room and listener paths. The desk reacts acoustically to impact events only. Resting loads and continuous rolling do not feed this panel. The desk remains a rigid support in Bullet, with no return force from the panel.

In **examples/bench-sound.scene** the 30–180 Hz band (exclusive upper edge) grew from 0.002% to 2.227% of stereo spectral energy. Across **examples/workshop.scene** the share went from 5.59% to 7.56%. Before the gong strike, over the first 0.7 s, it grew from below 0.001% to 16.60%. Compare the same scene with **--no-desk-sound**. A relative listening gain sets the panel level. Actual support and finish measurements would be needed to calibrate it.
