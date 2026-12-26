# Bending and pitch glide of the flat bronze gong

The earlier compact brick mesh gave 42.99, 138.61, 174.03 and 224.35 Hz for its first four elastic modes. With only two elements through the thickness, the displacement interpolation can store too much energy in shear during thin-plate bending. A lowest frequency near 43 Hz by itself was misleading. The next almost-degenerate bending partner and other low modes were missing from that part of the spectrum.

## Flexural basis

**src/gong.cpp** uses the occupied XY cells of the uniform flat disc. Each four-node element interpolates normal deflection w and two independent slopes. It integrates plane-stress bending with stiffness D = Eh³ / (12(1−ν²)). The MITC4 transverse shear components are tied at opposite edge midpoints and interpolated across the element. Mass includes rotary inertia. The free transverse problem has three rigid motions, one translation and two tilts. The in-plane motions are treated separately. The mesh exported to the rest of the application uses the plate field (−z θx, −z θy, w).

| Grid | Mode 1 Hz | Mode 2 Hz | Mode 3 Hz | Mode 4 Hz |
|---|---:|---:|---:|---:|
| 24 | 40.53 | 41.50 | 71.22 | 94.76 |
| 32 | 40.38 | 40.46 | 70.28 | 93.67 |
| 44 | 40.61 | 40.76 | 70.79 | 94.39 |

The rim is stair-stepped on the FEM grid. This splits nearly degenerate pairs and limits convergence. The 32 grid is the interactive choice. The elastic eigenvalue λ is converted to angular frequency by ω = √(λ E/ρ) / L. The rigid-mode test and the sound-band filter are distinct. Reducing the audio floor from 20 to 5 Hz has no effect on this geometry. Adding modes extends the top of the modeled spectrum, from about 2.06 kHz at 80 modes to 2.43 kHz at 96. The scene's 40-mode limit for other objects remains unchanged.

## Geometric nonlinearity

For a flat plate, membrane strain includes the von Kármán terms (wₓ²/2, wᵧ²/2, wₓwᵧ). Precomputation forms these terms for every pair of the first 16 bending shapes. It solves for the least-energy in-plane displacement with three gauge freedoms removed, condensing the membrane field quasi-statically. The residual strain Gram matrix is weighted by inverse modal frequencies for compression. Its first 24 stress directions retain about 99.91% of the weighted trace for this mesh. That percentage measures the compression, not accuracy against an instrument.

For q in metres multiplying the mass-normalized dimensionless mode shapes, the stretching potential is

    U = E L³ / 2 Σᵣ (qᵀ Kᵣ q)²
    q̈_stretch = −2 E / (ρ L²) Σᵣ (qᵀ Kᵣ q) Kᵣ q

**src/audio.cpp** applies that force at 12 kHz between half steps of the exact linear oscillator evolution. The damping and radiation run at 48 kHz. A bound on the velocity increment guards extreme repeated strikes. The nonlinear modes can exchange energy. Higher modes stay linear. In a scene, the nonlinear modal velocity and displacement are converted back to the contact solver's units for the next 240 Hz Bullet interval. The within-interval contact correction retains the linearized dynamics. The two overhead pin constraints affect the rigid pose. The elastic basis is free-edge and does not include compliant cords, a forged lip, residual stress or shell curvature.

For context see [Rossing and Fletcher, Nonlinear vibrations in plates and gongs](https://newt.phys.unsw.edu.au/music/people/publications/Rossingetal1983.pdf) and [Ducceschi and colleagues, modal and finite difference models for gongs](https://perso.ensta.fr/~touze/PDF/ducceschi_smac2013.pdf). Flat plates often harden at large amplitudes. Curved gongs can glide in the opposite direction. The reported mode trends depend on the strike point, mode interactions and geometry.

## Contact and acoustic output

The impulse is projected on the local mode shapes with a Gaussian contact-time filter. The default width is 0.38 ms. Slower mallets suppress upper partials. The default strike impulse is 2.6 N·s. The isolated app and comparison use a front-facing listener and the same measured KEMAR responses as the workshop.

**src/acoustics.cpp** estimates the velocity-potential jump of a thin open disc with constant rectangular panels. The static finite-part kernel is integrated analytically and solved once for all bending modes. The far field includes the phase across the disc, the dipole factor and the modal acceleration. This reduces the artificial cancellation produced by treating the gong as two closely spaced, opposite monopole sheets. The jump approximation is quasi-static. It omits full frequency-dependent diffraction and fluid loading. The radiation transfer functions use the small-signal modal frequencies during the glide. See [unbaffled plate boundary formulation](https://www.acoustics.asn.au/conference_proceedings/ICSVS-1997/pdf/scan/sv970057.pdf). Levels use a listening calibration and soft limiter.

## Checks and interpretation

**tests/gong.py** measures one coordinate at a time with a Hann-windowed, interpolated Fourier peak. Early and late windows cover 0.02–0.32 s and 2.55–2.85 s after impact. For the 3.2 N·s center strike mode 3 starts at 76.53 Hz on grid 32 and 77.13 Hz on grid 44. The 40- and 96-mode runs agree on this frequency because the same 16 modes participate in stretching. A 0.5 N·s center strike gives 70.46 Hz early. The linear control stays near 70.28 Hz. The radiated stereo mix has several prominent partials. Its peak near 300 Hz moves separately from the one near 70 Hz. The chart and the live plot label individual modes, not a single perceived pitch.

Run **python tests/gong.py** to regenerate the study. The --reuse switch is for postprocessing unchanged trial renders only. The linear and nonlinear comparisons share the same new plate basis and acoustic model. Archived workshop movies predate these changes. No acoustic recording of this specific gong was available for calibration.
