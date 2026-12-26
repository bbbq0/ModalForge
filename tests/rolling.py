"""Run from the project root after a Release build. Requires NumPy."""
from pathlib import Path
import csv, subprocess, wave
import numpy as np

out=Path("output")
tmp=Path("build/test")
tmp.mkdir(exist_ok=True,parents=True)
exe=Path("build/Release/ForgeScene.exe")
def run(scene,name,*options):
    dest=tmp/(name+".wav")
    patches=tmp/(name+"-forces.csv")
    events=tmp/(name+"-points.csv")
    proc=subprocess.run([exe,scene,"--one-way","--legacy-audio","--render",dest,"--rolling",patches,"--contacts",events,*options],
                        capture_output=True,text=True,check=True,timeout=180)
    return dest,patches,events,proc.stdout
def pcm(path):
    with wave.open(str(path)) as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(48000,2,2)
        return np.frombuffer(w.readframes(w.getnframes()),"<i2").reshape(-1,2).astype(float)
def read(path):
    with path.open() as f:return list(csv.DictReader(f))
def spectrum(x,lo=.25,hi=1.5):
    y=x[round(48000*lo):round(48000*hi)]
    win=np.hanning(len(y))
    spec=np.fft.rfft(y*win[:,None],axis=0)
    power=np.mean(abs(spec)**2,axis=1)
    freq=np.fft.rfftfreq(len(win),1/48000)
    return np.array([10*np.log10(1e-16+2*power[freq>edge].sum()/len(win)/(win@win)/32768**2) for edge in (0,3000)])

original=pcm(out/"spin-before.wav")
current=pcm(out/"spin.wav")
assert np.array_equal(original[:6700],current[:6700])
before,after=map(spectrum,(original,current))
print("Spin 0.25-1.50 s, dBFS (full, above 3 kHz)",before.round(2),"->",after.round(2))
assert after[1]-after[0]<before[1]-before[0]-6
print("Change after matching broadband levels, dB",round((after[1]-after[0])-(before[1]-before[0]),2))
assert not np.any(current[-24000:])
impacts=[float(row['time_s']) for row in read(out/'spin-contacts.csv') if row['sounding']=='1']
assert 1<=len(impacts)<20 and not any(.25<t<1.5 for t in impacts)
print('Spin impacts',impacts)
# Compare A/B runs of a moving, nonplanar pair. Identical solver contact
# logs include the impulse, closing speed, local points and impact decisions.
wav,patches,raw,info=run("examples/rolling.scene","wet")
quiet,empty,raw2,_=run("examples/rolling.scene","dry","--no-rolling")
assert raw.read_bytes()==raw2.read_bytes() and not read(empty)
assert "collision events 0 " in info and not np.any(pcm(quiet))
assert np.std(pcm(wav))>5 and np.max(np.abs(pcm(wav)))<32767
assert wav.read_bytes()==(out/"rolling.wav").read_bytes()
rows=[p for p in read(patches) if (p["a"],p["b"])==("ball","plate")]
assert len(rows)>900
def col(key):return np.array([float(r[key]) for r in rows])
n=np.array([col(k) for k in ("nx","ny","nz")])
np.testing.assert_allclose(np.linalg.norm(n,axis=0),1,atol=1.e-5)
assert n[2].min()<.97 and n[2].max()>.999
assert abs(np.median(col("load_N"))-9.81*.0839139)<.03
assert np.all(np.isfinite(col("force_rms_N"))) and np.min(col("radius_m"))>0
assert np.median(col("travel_m_s"))>.05 and np.median(col("slip_m_s"))<.01
print("Curved support",len(rows),"active blocks, median load",round(np.median(col("load_N")),4),
      "N, max slope",round(np.rad2deg(np.arccos(n[2].min())),1),"degrees")
print("RMS counts, on/off",round(np.std(pcm(wav)),2),np.std(pcm(quiet)))
# A sphere at rest on the desk must not create sound from contact pressure.
stationary=tmp/'stationary.scene'
stationary.write_text("duration 1\nbody ball ../../examples/ball.obj Polymer 0.052 14 0 0 .026 0\n")
wav,patches,raw,_=run(stationary,"still")
assert not np.any(pcm(wav)[24000:]) and all(float(r['time_s'])<.5 for r in read(patches))
# A generic non-plate mesh can also excite the texture path while sliding.
slider=tmp/'slider.scene'
slider.write_text("duration 1\nbody a ../../examples/bar.obj Steel 0.48 16 0 0 .025 0\nlaunch a 0 0 1.3 0 0\n")
wav,patches,raw,_=run(slider,"slide")
assert any(r["a"]=="a" and float(r["slip_m_s"])>.1 and float(r["force_rms_N"])>0 for r in read(patches))
print("Stationary sphere and sliding mesh PASS")
print("PASS")
