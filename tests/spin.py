"""Validate contact migration, landing and sound. Run from the project root.
Pass --render to regenerate the close-up and desk audio/traces in build/test.
Without arguments this checks the packaged spin WAV and trace.
"""
import argparse
import csv
import math
import subprocess
import wave
from pathlib import Path

import numpy as np

def verify(scene, trace, audio):
    points = {}
    with trace.open(newline="") as f:
        for row in csv.DictReader(f):
            if row["body"] != "plate" or row["other"] != "desk":
                continue
            tick, impulse = int(row["tick"]), float(row["impulse_Ns"])
            if impulse < 1e-5 or impulse <= points.get(tick, (0,))[0]:
                continue
            x = float(row["local_x_m"]) - .140
            y = float(row["local_y_m"]) - .140
            points[tick] = impulse, math.hypot(x, y), math.atan2(y, x)
    rim = [(k, p[2]) for k, p in points.items() if p[1] > .12]
    # Sum short signed steps. Don't infer whole rotations across long gaps in support.
    turns = sum(math.remainder(b-a, math.tau) for (t,a),(u,b) in zip(rim,rim[1:])
                if u-t < 15) / math.tau
    assert .10 < rim[0][0]/240 < .18
    assert len(rim) > 400 and abs(turns) > 2.0
    assert 2.0 < rim[-1][0]/240 < 4.0
    assert max(points) >= (5 if scene == "spin" else 6)*240 - 2
    last = [p[1] for t,p in points.items() if t > max(points)-120]
    assert len(last) >= 100 and min(last) > .068 and max(last) < .085
    with wave.open(str(audio), "rb") as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate()) == (2, 2, 48000)
        pcm = np.frombuffer(f.readframes(f.getnframes()), dtype="<i2").reshape(-1,2).astype(float)
    assert len(pcm) == (5 if scene == "spin" else 6)*48000
    assert not np.any(pcm[:5400]) and np.max(abs(pcm)) < 32767
    assert np.std(pcm[48000:120000]) > 20
    assert np.max(abs(pcm[-24000:])) <= 1
    print(f"{scene}: {len(rim)} rim ticks, first {rim[0][0]/240:.3f} s, "
          f"last {rim[-1][0]/240:.3f} s, {turns:.2f} net turns, "
          f"final support radius {np.mean(last)*1000:.1f} mm, quiet tail.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--render", action="store_true")
    if parser.parse_args().render:
        folder = Path("build/test")
        folder.mkdir(parents=True, exist_ok=True)
        for name in ("spin", "workshop"):
            audio, trace = folder/(name+".wav"), folder/(name+"-contacts.csv")
            subprocess.run(["build/Release/ForgeScene.exe", "examples/"+("legacy-workshop" if name=="workshop" else name)+".scene",
                            "--one-way", "--legacy-audio", "--render", audio, "--contacts", trace], check=True, timeout=180)
            verify(name, trace, audio)
            assert audio.read_bytes() == Path("output", name+".wav").read_bytes()
    else:
        verify("spin", Path("output/spin-contacts.csv"), Path("output/spin.wav"))
    print("PASS")
