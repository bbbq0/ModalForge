# Rolling contact and leather friction

The bare [countertop scene](../examples/countertop-roll.scene) starts with the marble already moving. [Listen to the roll](../docs/gallery/countertop-roll.wav) or compare [the two slides](../docs/gallery/desk-slides.wav). These WAV files and the matching parts of the portrait film use the simulator’s regular gain. The objects in all three shots are synthesized at 48 kHz.

## Why a marble can sound without sliding

The relative tangential velocity of a perfect rolling contact is zero. The point carrying the load still travels over the surface. Heights sampled on the sphere and the desk change the normal force through the Hertz contact stiffness. A moving, fluctuating load excites the slab even when tangential work vanishes. The small glass sphere itself has no audible elastic modes in this model.

The old renderer sent the moving load only to the shared timber panel below 345 Hz. The 30 mm marble test produced 446 moving samples in the contact log but an all-zero 16-bit waveform. The original glass drop could still sound because the impact had a separate route into the facing.

[rolling.inl](../src/rolling.inl) tracks each contact in both material frames, filters roughness by footprint and evaluates a 200-sample force history per Bullet tick. [scene.cpp](../src/scene.cpp) takes the dynamic normal component after contact correction, including when the body has no retained acoustic modes. It sends the opposite vertical force to the stone. The rolling contribution fades as slip dominates the rotational surface speed. The steady weight is excluded. The route also works with one-way coupling.

### Countertop mesh

The 1.32 × 1.62 m, 35 mm facing has **132 × 162 bilinear quadrilaterals** with a 10 mm spacing. [slab.inl](../src/slab.inl) uses a mixed formulation of a simply supported Kirchhoff plate. For bending rigidity $D=Eh^3/[12(1-\nu^2)]$, area mass $\mu=\rho h$, area mass matrix $M$ without density and membrane stiffness $K$, the reduced system satisfies

$$D K M^{-1} K \phi = \mu\,\omega^2 M\phi.$$

On a uniform rectangle the nodal sine vectors diagonalize the one-dimensional linear finite elements. Each direction contributes $\lambda=6(1-\cos\theta)/(\Delta^2(2+\cos\theta))$, where $\theta=m\pi/N$ for index $m$ and $N$ cells. The frequency is $\omega=\sqrt{D/\mu}(\lambda_x+\lambda_y)$. This lets the engine store the two axes separately. The 117 retained modes span 445 Hz to 6.44 kHz, with a maximum frequency deviation of 0.62% from the corresponding ideal continuum modes. The shared timber panel handles the low band.

[soundboard.inl](../src/soundboard.inl) interpolates the nodal shapes at successive contact positions and ramps each load projection between those positions over the audio block. It uses the Fourier integral of the bilinear shape to radiate into the direct and reflected paths. Impacts on stone also excite the mesh. The local pickup has a soft limit above 0.20 N·s to keep large landings from dominating the mix.

**Scope.** The finite-element mesh models vibration and sound. Bullet still uses a rigid tabletop. Deflection of this slab does not feed back into Bullet. The material, boundary conditions, contact radii and listening levels are estimates. The continuous normal route uses a fixed pickup factor of 128 times the existing rolling monitor gain, attenuated for loads above 0.35 N. This is common to live and offline synthesis and separate from the tangential slide model. None of these pickup factors changes the force used by the solver.

For background, see [Stoelinga and Chaigne, *Simulations and experiments regarding rolling objects*](https://dael.euracoustics.org/confs/acoustics2008/data/fa2005-budapest/paper/342-0.pdf). [Claire.H’s marble on a stone plate](https://freesound.org/people/Claire.H/sounds/182345/) ([CC BY 3.0](https://creativecommons.org/licenses/by/3.0/)) provided a listening reference for the low, changing resonance. Plate size, mounting and velocity differ from the scene.

## Right-hand leather

[friction.inl](../src/friction.inl) uses the frictional work already measured by Bullet. A patch of compliant fibres stretches as slip distance accumulates, releases after a varying 0.36–2.01 mm interval, and excites a damped response near 700 Hz. A finer brush texture and slower variations over 37 mm add detail. There is no audio loop. The model retains the existing friction coefficient, speed gate and work-weighted blend across the seam.

I compared three CC0 previews. [Hano van Dalen’s metal moving against leather](https://freesound.org/people/Hano_van_Dalen/sounds/767312/) has short, uneven catches with a distinct band around 700 Hz. [ALLANZ10D’s leather rubbing](https://freesound.org/people/ALLANZ10D/sounds/269761/) has more high-frequency brushing. [romulofs’ leather shoe](https://freesound.org/people/romulofs/sounds/127555/) illustrates a much stronger squeak. Their contact geometry differs from an aluminum bar on a flat desk. The parameters are listening estimates. A controlled friction test would be needed to measure the specific leather. No preview audio enters a release. [FILK’s test description](https://www.filkfreiberg.de/en/testing-certification/accredited-test-laboratory/physical-testing/10-tribological-properties/stick-slip-behavior) discusses material-pair dependence.

The 69 cm test stroke moved from −56.9 to −60.3 dBFS RMS over 0.60–1.70 s. In that interval, energy between 600 Hz and 1.5 kHz rose from 28% to 45% of the analyzed energy. See [the countertop notes](countertop.md) for the spectral method. The film’s previous 69× boost has been removed from both desk slides. The separate wobble and inside-the-dish shots keep their own listening levels.

## Checks

Run **python tests/workshop.py** after a Release build. In the dry test, the marble traveled 325 mm with slip below the 12 mm/s friction gate and no impact events. Every 50 ms window from 0.10 to 1.40 seconds had a nonzero signal. The final second was silent. Disabling acceleration noise gave identical samples. Disabling the desk or rolling gave silence. The one-way render also produced rolling sound. **demo/delivery.py** compares the three uncompressed excerpts against raw PCM, then measures their levels in both AAC exports.
