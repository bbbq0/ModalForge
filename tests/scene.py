"""Integration checks. Run in the root with NumPy and the Release binaries."""
import re, subprocess, wave
from pathlib import Path
import numpy as np
base = Path("examples")
folder = Path("build/test")
folder.mkdir(exist_ok=True)
exe = Path("build/Release/ForgeScene.exe")
def run(*args, reject=False):
    p = subprocess.run([exe, "--one-way", "--legacy-audio", *args], capture_output=True, text=True, timeout=120)
    if reject:
        assert p.returncode != 0
    else:
        assert p.returncode == 0, p.stdout + p.stderr
    return p.stdout

def read(p, seconds):
    with wave.open(str(p),"rb") as w:
        assert (w.getframerate(),w.getsampwidth(),w.getnchannels()) == (48000,2,2)
        assert w.getnframes() == seconds*48000
        x = np.frombuffer(w.readframes(w.getnframes()),dtype="<i2").reshape(-1,2).astype(float)
        assert 150 < abs(x).max() < 32767
        return x

def variant(text, name):
    p = folder/(name+".scene")
    p.write_text(text.replace(" bar.obj ", " ../../examples/bar.obj "))
    return p

def audio(p, name, seconds, *args):
    wav = folder/(name+".wav")
    status = run(p, "--render", wav, *args)
    return read(wav,seconds),status

x,info = audio(base/"legacy-workshop.scene","workshop",6)
print(info)
assert int(re.search("object pairs hit (\\d+)",info).group(1))>0
y,_=audio(base/"legacy-workshop.scene","replay",6)
np.testing.assert_array_equal(x,y)
assert np.max(abs(x[:5500])) == 0
print("Deterministic waveform replay and initial free fall verified.")
sound,_=audio(base/"headphones.scene","head",6)
def cues(x):
    offsets=[]
    for t in (.3,1.45,3.12,4.36):
        a=x[round(t*48000):round(t*48000)+1500]
        offsets.append(int(np.argmax(np.correlate(a[:,0],a[:,1],"full"))-1499))
        rms=np.std(a,axis=0)
        assert (rms[0]-rms[1])*offsets[-1]<0 and max(rms)>1.4*min(rms)
    assert offsets[0]<-10 and offsets[1]>10 and offsets[2]>10 and offsets[3]<-10
    return offsets
lags=cues(sound)
print("Ear lag L-R, samples",lags)
src=(base/"headphones.scene").read_text()
smaller,_=audio(variant(src.replace("0.0875","0.065"),"smaller"),"small",6)
print("Smaller head",cues(smaller))
assert abs(cues(smaller)[0])<abs(lags[0])
stereo,_=audio(base/"headphones.scene","stereo",6,"--stereo")
assert np.std(stereo-sound)>100
test="duration 1\nbody a bar.obj Steel 0.48 16 0 0 .020 0\n"
moving=test+"at 0.05 grab a .5 .5 .5 0 0 .3\nat .25 move .2 0 .45\nat .45 release\n"
dropped,log=audio(variant(moving,"drag"),"drop",1)
print(log)
assert "external impulses 0" in log and np.std(dropped[30000:])>5
run(variant(test+"at .25 impulse unknown 0 0 0 0 0 1","invalid"),"--render",folder/"bad.wav",reject=True)
print(run("--test-live"))
print("PASS")
