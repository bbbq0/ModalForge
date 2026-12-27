# ModalForge listening guide

**Unmute the player for the stereo demo.**

https://github.com/user-attachments/assets/d3dbe6dd-859a-40f0-8e0b-a22b854ef831

[Download the 1080p demo](https://github.com/bbbq0/ModalForge/releases/download/v1.1.1/ModalForge-portrait.mp4) · [720p copy](../docs/gallery/ModalForge-portrait.mp4) · [English transcript and timings](../docs/gallery/ModalForge-portrait.srt)

Use headphones with stereo enabled. Start at a comfortable level. Leave the volume alone through each comparison. The captions identify the controls you can use in the workshop. The camera, timing graphics and large switches are arranged for this film.

| Time | What to listen for | Try it in the app |
|---|---|---|
| 0:06 | One tap at the centre of the bronze gong. | Right-click to strike. |
| 0:16 | The brass fork plays its first two modes separately, then responds to a tap from above and one from the side. Only the motion is slowed. | Open the fork in the inspector. Choose a mode and use Solo. |
| 0:29 | The same aluminum bar slides 69 cm on [polished stone and rough leather](../research/countertop.md). | Shift-drag on each side of the desk. |
| 0:36 | The contacts of the 30 mm glass marble get closer together. | Lift the marble on the stone side, then release it. |
| 0:38.5 | A pure roll on the stone slab starts without a bounce. The gold dots trace the path. | Run **Countertop.cmd**. Try **D** and **R** to mute the tabletop and replay. |
| 0:43 | Follow the gold mark around the rim of a spinning 28 cm plate. | Open **Spin.cmd**. **C** toggles the contact panel. |
| 0:49 | The glass marble crosses a 38 cm dish. The dotted line follows its centre. | Open **Marble.cmd**. Press **O** to release it again. |
| 1:00 | Wood and aluminum collide in the air. Hear each version twice, then just the extra pressure transient. | In **examples/impact-pair.scene**, press **U** and **R** to compare two replays. |
| 1:11 | The listener travels through a 90° arc. The bronze gong moves from the right ear to the left and back. | Use the left and right arrow keys with headphones enabled. |
| 1:28 | A single suspended C5 key sounds dry, then in a small castle chamber and a large cave. | Open **examples/cave-return.scene**. Use **T** for reflections, **L** for walls and **B** for size. |
| 1:38 | All eight suspended bars play from C5 through C6 in the small chamber. Each label lights up at the strike. The labels fade as the final note rings out. | Run **Xylophone.cmd**, select the 4.2 m room with **B**, then press **R** to replay. |

## Audio and picture

All object sounds come from ModalForge. The room, motion and contact examples use two-way Bullet contact and the measured KEMAR headphone filters. The mode examples use the inspector’s own stereo reference and strike output. OpenAI Sound supplied the English narration. The edit alternates studio speech and listening passages. There is no music or effects bed.

The master uses 1080 × 1920 H.264 at 24 fps with 48 kHz stereo AAC. The GitHub file uses 720 × 1280 and the same edit. Both are encoded from the PCM mix. Every frame spans ten physics steps and 2,000 audio samples. Chapter introductions use silent camera studies and held frames. Playback runs at simulation speed during the listening trials. The fork mesh is magnified and animated slowly to reveal its shape. The top and side strikes use the same point.

The stone slide, leather slide and countertop roll use the dry simulator output at unity gain. Both ears are preserved. The curves use a shared logarithmic display scale. The edit verifies the PCM samples against the captures. These passages are quiet, especially the stone slide. Keep the volume comfortable for the narration that follows.

For the acceleration and room comparisons, both ears and all conditions in a set share one gain. The acceleration excerpts end before the bars reach the desk. The difference is the sample-by-sample subtraction of the two output signals, available as an editing comparison only. The expanded trace shows the initial 20 ms. The castle chamber measures 4.2 × 3.8 × 2.8 m and the cave measures 12 × 9 × 6 m. This comparison changes both size and wall finish. The solo key uses the same excitation in all three conditions. The final octave returns to the castle with one playback gain across all eight bars. For the spinning plate, the timber desk is audible and rolling gain is raised to 190. The wobble and rolling passages also use a gradual linked gain change for quiet detail. Levels between unrelated chapters do not represent absolute sound pressure.

The formulas on screen show the generalized eigenproblem, power dissipated by sliding and the linear velocity change from an impulse. See the [model notes](../research/acceleration.md) and [workshop algorithms](../README.md#how-it-works).

## Local production

The film uses a separate offline camera. **prepare.py** makes capture-only copies of the renderer and inspector code under **build/film/**. The regular app keeps its original display limits. **capture.cpp** records native portrait frames, signed stereo samples, projected contacts and pose tracks. **scenes.py** derives its shots from the current examples. **edit.py** keeps narration and simulation in separate time intervals. **compose.py** draws the timed overlay and **delivery.py** creates the small copy and checks the exports.

The filming scripts are for the Windows development machine. They need the built Release libraries, the Visual Studio 2022 x64 tools, Python with NumPy and Pillow, FFmpeg and the Windows fonts named in **compose.py**. Run from the project root and allow about 20 GB for intermediate captures. A new capture replaces the local film work files. Keep any takes you want to preserve separately first.

```powershell
python demo/prepare.py
python demo/scenes.py
.\demo\film-build.cmd
.\build\film\capture.exe bounce counter stone hide pair off gong orbit rack dry castle cave spin marble workshop fork
Start-Process -FilePath .\build\film\studio-fork.exe -ArgumentList '--demo' -WindowStyle Hidden -Wait
.\build\Release\ForgeScene.exe build/film/spin-listen.scene --render build/film/spin-listen.wav
```

The distributed video includes the narration. For a new edit, supply your own studio takes as stereo 48 kHz 16-bit WAV files under **build/film/speech/**. **build/film/narration.json** maps **vo0**, **vo1** and **vo3** to their filenames. The original takes are private. The included SRT and **edit.py** give the lines and timing for replacement speech. Set the source offsets in **edit.py** to match your takes.

```powershell
python demo/edit.py
python demo/compose.py --preview
python demo/compose.py
python demo/delivery.py
```
