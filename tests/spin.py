"""Validate contact migration, landing and sound. Run from the project root.
Pass --render to regenerate the close-up and desk audio/traces in build/test.
Without arguments this checks the archived spin WAV and trace.
"""
import argparse
import csv
import math
import subprocess
import wave
from pathlib import Path

import numpy as np

def verify(scene, trace, audio, archived=False):
    radius=.19 if scene=='workshop' else .14
    duration=5 if archived else (6.5 if scene=='spin' else 9)
    points = {}
    with trace.open(newline="") as f:
        for row in csv.DictReader(f):
            if row["body"] != "plate" or row["other"] != "desk":
                continue
            tick, impulse = int(row["tick"]), float(row["impulse_Ns"])
            if impulse < 1e-5 or impulse <= points.get(tick, (0,))[0]:
                continue
            x = float(row["local_x_m"]) - radius
            y = float(row["local_y_m"]) - radius
            points[tick] = impulse, math.hypot(x, y), math.atan2(y, x)
    rim = [(k, p[2]) for k, p in points.items() if p[1] > .86*radius]
    # Sum short signed steps. Don't infer whole rotations across long gaps in support.
    turns = sum(math.remainder(b-a, math.tau) for (t,a),(u,b) in zip(rim,rim[1:])
                if u-t < 15) / math.tau
    assert .10 < rim[0][0]/240 < .18
    assert len(rim) > 400 and abs(turns) > 2.0
    assert (2.0 if archived else 3.0) < rim[-1][0]/240 < duration-.5
    assert max(points) >= duration*240 - 2
    last = [p[1] for t,p in points.items() if t > max(points)-120]
    assert len(last) >= 100 and min(last) > .48*radius and max(last) < .62*radius
    with wave.open(str(audio), "rb") as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (2, 2, 48000)
        pcm = np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").reshape(-1,2).astype(float)
    assert len(pcm) == duration*48000
    assert np.max(abs(pcm)) < 32767
    if scene=="spin":
        assert not np.any(pcm[:5400])  # plate is in free flight
    else:
        # The hoop drives the slab before the plate lands. Compare the roll
        # to the first drops at the same mix gain, then isolate it by muting
        # continuous rolling while keeping impact and room sound enabled.
        landing = rim[0][0] * (48000 // 240)
        roll = pcm[:landing]
        drops = pcm[landing:landing + 7200]
        assert 0 < np.std(roll) < .2 * np.std(drops)
        assert np.max(abs(roll)) < .25 * np.max(abs(drops))
        muted = audio.with_name("workshop-no-rolling.wav")
        subprocess.run(["build/Release/ForgeScene.exe", "examples/workshop.scene",
                        "--no-rolling", "--render", muted], check=True, timeout=180)
        with wave.open(str(muted), "rb") as f:
            control = np.frombuffer(f.readframes(landing + len(drops)), "<i2").reshape(-1, 2)
        assert not np.any(control[:landing])
        assert np.std(control[landing:]) > .5 * np.std(drops)
    assert np.std(pcm[48000:120000]) > (20 if archived else .1)
    if scene=="spin":assert np.max(abs(pcm[-24000:])) <= 1
    print(f"{scene}: {len(rim)} rim ticks, first {rim[0][0]/240:.3f} s, "
          f"last {rim[-1][0]/240:.3f} s, {turns:.2f} net turns, "
          f"final support radius {np.mean(last)*1000:.1f} mm.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", action="store_true")
    if parser.parse_args().render:
        folder = Path("build/test")
        folder.mkdir(parents=True, exist_ok=True)
        for name in ("spin", "workshop"):
            audio, trace = folder/(name+".wav"), folder/(name+"-contacts.csv")
            subprocess.run(["build/Release/ForgeScene.exe", "examples/"+name+".scene",
                            "--render", audio, "--contacts", trace], check=True, timeout=180)
            verify(name, trace, audio)
    else:
        verify("spin", Path("output/spin-contacts.csv"), Path("output/spin.wav"), archived=True)
    print("PASS")
