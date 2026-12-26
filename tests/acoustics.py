"""Spatial regression and listening clips. Run from the project root with NumPy."""
from pathlib import Path
import numpy as np
import subprocess, wave, struct, csv
scratch=Path('build/test')
scratch.mkdir(parents=True,exist_ok=True)
out=Path('output')
data=Path('vendor/kemar/kemar48.bin').read_bytes()
assert struct.unpack_from('<4sIII',data)==(b'MFK1',710,144,48000)
bank=np.frombuffer(data,dtype='<f4',offset=16).reshape(710,291)
assert np.isfinite(bank).all()
np.testing.assert_allclose(np.linalg.norm(bank[:,:3],axis=1),1,atol=1.e-5)
l,r=[bank[np.argmax(s*bank[:,0]),3:].reshape(2,-1) for s in (-1,1)]
np.testing.assert_allclose(l,r[::-1],atol=1e-6)
assert np.argmax(abs(r[0]))>np.argmax(abs(r[1]))+20
print('Checked 710 measured/mirrored KEMAR responses, ear symmetry and side delays.')
def render(name,*args,scene='examples/headphones.scene',save=True):
    path=(out if save else scratch)/('field-'+name+'.wav')
    p=subprocess.run(['build/Release/ForgeScene.exe',scene,'--render',path,*args],
                     text=True,capture_output=True,timeout=160)
    assert not p.returncode,p.stderr
    assert 'per body (max) 8' in p.stdout
    with wave.open(str(path)) as f:
        assert (f.getnchannels(), f.getframerate(),f.getsampwidth())==(2,48000,2)
        a=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(float).reshape(-1,2)
    assert 0<np.max(abs(a))<32767
    return a
def power(a):return 10*np.log10(1e-14+np.mean((a/32768)**2))
def report(title,a):
    print(title,'dBFS',round(power(a),2),'peak',int(np.max(abs(a))))
dry=render('direct','--dry')
picks=render('pickups','--dry','--pickup')
stone=render('stone')
curtains=render('drapes','--wall','Drapes')
stereo=render('stereo','--dry','--stereo',save=False)
for t,side in zip((.30,1.45,3.12,4.36),(1,-1,-1,1)):
    j=round(t*48000)
    early=dry[j+110:j+495]
    delta=power(early[:,0])-power(early[:,1])
    assert delta*side>3
    print(f'{t:g} s, direct left minus right {delta:.2f} dB')
assert not np.array_equal(dry,picks) and not np.array_equal(dry,stereo)
for n,x in [('Direct',dry),('Pickup',picks),('Stone',stone),('Drapes',curtains)]:
    report(n,x)
# Use a single controlled tap for tail and path tests. Changing the room
# must not perturb the mechanical simulation or alter the initial direct path.
text="""duration 2
listener 0 -0.84 0.46 0 -20 0.0875 0.065
body test ../../examples/bar.obj Aluminum 0.48 24 0.28 0.12 0.020 0
at 0.35 impulse test 0.91 0.16 1 0 0 -0.65
"""
def tap(name,room,*args):
    scene=scratch/(name+'.scene')
    scene.write_text(text+'room '+room+'\n')
    return render(name,*args,scene=scene,save=False)
base='6.4 5.2 3.6 Stone Timber Timber'
ref=tap('bare',base,'--dry')
hard=tap('masonry',base)
soft=tap('soft','6.4 5.2 3.6 Drapes Drapes Drapes')
large=tap('large','12 10 6 Stone Timber Timber')
assert np.array_equal(ref[:round(.355*48000)],hard[:round(.355*48000)])
assert np.max(abs(hard-ref))>5 and np.max(abs(large-hard))>5
tail=slice(round(.55*48000),round(.9*48000))
for label,x in [('dry',ref),('stone',hard),('draped',soft),('large',large)]:
    print(f'Late level {label} {power(x[tail]):.2f} dBFS')
assert power(hard[tail])>power(soft[tail])+3
assert power(hard[tail])>power(ref[tail])+3
assert np.max(abs(hard[-2400:]))<8
assert np.array_equal(dry,render('repeat','--dry','--coupled',save=False))
print('Explicit and default coupling matched. PASS')
