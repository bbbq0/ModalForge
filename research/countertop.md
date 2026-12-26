# Polished stone under a sliding object

[Listen to the same aluminum bar on stone and leather](../docs/gallery/desk-slides.wav). The second stroke starts at 2.5 s. Both travel 69 cm and use one playback gain. Listen for a faint, irregular scratch with a short ringing component on the left side of the desk. The leather makes a louder, lower rubbing sound.

## Reference recording

I used the public preview of [jchiledred’s ceramic bowl on a granite countertop](https://freesound.org/people/jchiledred/sounds/538249/) (Freesound 538249, 2020, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)) for listening and spectral analysis. All sound in the app and the film is synthesized. The recording contains two prominent knocks, around 0.2 and 0.6 seconds. The much quieter slide between and after them has both low resonances and brief high-frequency detail. The analysis excludes the knocks.

A ceramic bowl, a metal bar and a countertop have different modes. The surface finish, normal load, slide speed, table support, room and microphone are unknown. These measurements guide the balance of the sound. They cannot identify a unique material stiffness, friction coefficient, asperity spacing or absolute loudness. The preview is lossy, so the top octave deserves particular caution.

## Implementation

The model follows the idea of short contacts between surface peaks in [Dang, Perret-Liaudet, Scheibert and Le Bot, *Direct numerical simulation of the dynamics of sliding rough surfaces*](https://arxiv.org/abs/1310.5252). It uses a statistical drive to keep the audio loop inexpensive.

1. **Contact work.** [rolling.inl](../src/rolling.inl) sums positive friction work per unit time over sustained desk contacts. Sliding power is bounded by friction, load and slip speed. A gate suppresses resting jitter. The renderer smooths the square root of the limited power and tracks the point, slip speed and fraction of work on each finish.
2. **Microcontacts.** [friction.inl](../src/friction.inl) advances a seeded sequence by slip distance. Effective gaps range from 0.20 to 1.70 mm with a mean of 0.95 mm. These represent groups of encounters within a contact patch. Each event is split across adjacent audio samples and passed through two one-pole filters with coefficient 0.64. A slower 9 mm grain modulates strength. New events stop when the slide stops.
3. **Sound paths.** The first difference of the smoothed pulses gives the bright, local pressure contribution at the object. The same pulses drive bending modes between 345 Hz and 1.5 kHz in the existing 35 mm stone facing. [soundboard.inl](../src/soundboard.inl) evaluates the mode shapes at the moving load in slab coordinates. Both components reach the listener through the scene's delay and ear filters. **D** disables desk radiation. The airborne component remains. Playback gains do not feed impulses into Bullet.
4. **Other surfaces.** The force-weighted blend changes across the seam. Leather uses a [compliant release and brushing model](desk-contact.md). A single timber desk keeps its original sound. Impacts and normal rolling loads excite the stone facing up to 6.5 kHz.

## Measurement

Energy shares below use summed channel power in Hann windows of 1,536 samples at 48 kHz with a 384-sample hop. Bins below 90 Hz are excluded. The two granite rows are separate quiet intervals of the same recording. The simulations use 0.60 to 1.70 seconds of the dry slide including the KEMAR filters.

| Source | 90 Hz–1.5 kHz | 1.5–3.2 kHz | 3.2–8 kHz | Above 8 kHz |
|---|---:|---:|---:|---:|
| Bowl on granite, 0.40–0.60 s | 63.4% | 9.3% | 14.3% | 13.1% |
| Bowl on granite, 0.85–1.37 s | 67.0% | 4.8% | 13.2% | 14.9% |
| Aluminum on stone, previous | 47.5% | 51.6% | 0.8% | 0.1% |
| Aluminum on stone, revised | 69.3% | 12.1% | 11.1% | 7.5% |
| Aluminum on leather, previous | 82.2% | 17.6% | 0.2% | <0.1% |
| Aluminum on leather, revised | 77.7% | 21.1% | 1.3% | <0.1% |

The stone slide changed from −74.4 to −74.2 dBFS RMS in the analysis window. Leather changed from −56.9 to −60.3 dBFS. The film plays both slides at these simulator levels. Values are rounded. Run **python tests/workshop.py** from a Release build to check spectral separation, the desk mute, the level difference and silence after stopping. The regression thresholds use a single Fourier transform over the active interval, so the exact percentages can differ slightly.
