"""Workshop audio checks. Run from the repository root after a release build."""
import subprocess, wave, sys
from pathlib import Path
import numpy as np

exe = Path('build/Release/ForgeScene.exe')
dst = Path('build/test')
dst.mkdir(exist_ok=True,parents=True)
out = Path('output')
out.mkdir(exist_ok=True)

def read(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,48000)
        return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float)

def render(name,*options,scene=None):
    filename=dst/('POST-'+name+'.wav')
    if '--reuse' not in sys.argv or not filename.exists():
        proc=subprocess.run([exe,scene or 'examples/'+name+'.scene','--dry','--render',filename,*options],
                        capture_output=True,text=True,timeout=180)
        assert proc.returncode==0,proc.stdout+proc.stderr
    x=read(filename)
    assert abs(x).max()<32760
    return x

def save(name,*parts):
    x=np.vstack(parts)
    with wave.open(str(out/name),'wb') as f:
        f.setparams((2,2,48000,0,'NONE',''))
        f.writeframes(np.rint(x*19000/np.max(abs(x))).astype('<i2').tobytes())

def power(y):
    return float(np.mean(y*y))
def band(x,lo):
    e=np.sum(abs(np.fft.rfft(x,axis=0))**2,axis=1)
    return round(10*np.log10(np.sum(e[int(lo*len(x)/48000):])/e.sum()+1e-18),2)
cases=['rim-noise','stone-drop','hide-drop','stone-drag','hide-drag']
y={}
for name in cases:
    x=y[name]=render(name)
    print(name,'RMS',round(np.std(x),2),'peak',int(abs(x).max()),'max step',int(abs(np.diff(x,axis=0)).max()),'above 5 kHz dB',band(x,5000),flush=True)
    assert power(x)>1
    if 'drag' in name:
        assert np.max(abs(x[-4800:]))<4
        control=render(name+'-silent','--no-rolling',scene='examples/'+name+'.scene')
        assert power(x)>10*(power(control)+1)
    before=dst/('PRE-'+name+'.wav')
    if before.exists() and '--baseline' in sys.argv:
        a=read(before)
        if name=='rim-noise':
            assert abs(np.diff(x,axis=0)).max()<.15*abs(np.diff(a,axis=0)).max()
            assert np.allclose(x[-24000:],a[-24000:],atol=1)
        if name.endswith('drop'):assert abs(np.diff(x,axis=0)).max()<abs(np.diff(a,axis=0)).max()
        if name.endswith('drag'):assert power(x)>100*power(a)
assert abs(np.diff(y['rim-noise'],axis=0)).max()<450
assert power(y['stone-drop'])>power(y['hide-drop'])
assert power(y['stone-drag'])<power(y['hide-drag'])
save('desk-drops.wav',y['stone-drop'],y['hide-drop'])
save('desk-slides.wav',y['stone-drag'],y['hide-drag'])
save('rim-strike.wav',y['rim-noise'])

# KEMAR orbit. The same off-center bar rings with and without the listener move.
for moving in [False,True]:
    scene=dst/('head-'+str(moving)+'.scene')
    scene.write_text('duration 1.3\nbody chime ../../examples/bar.obj Aluminum .38 24 .55 .40 .90 0\n'
                     'at .01 impulse chime .92 .55 1 0 0 1\n'+('at .04 orbit 40\n' if moving else ''))
    z=render(scene.stem,scene=scene)
    if not moving:ref=z
    else:
        assert np.array_equal(ref[:1600],z[:1600])
        assert power(z[3000:]-ref[3000:])>.005*power(ref[3000:])
        print('Orbit relative stereo difference',round(np.sqrt(power(z-ref)/power(ref)),3))
print('PASS')
