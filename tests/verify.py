"""Run from the project root with Python 3 and NumPy. Only writes under build/test."""
import csv, math, subprocess, wave
from pathlib import Path
import numpy as np

out = Path('build/test')
out.mkdir(exist_ok=True)
exe = Path('build/Release/modal-cli.exe')
def run(obj='examples/bar.obj', *opts, reject=False):
    p = subprocess.run([exe, obj, *map(str,opts)], capture_output=True, text=True)
    if reject:
        assert p.returncode == 1, p
        print('Rejected:',p.stderr.strip())
        return
    assert p.returncode==0 and 'rigid 6' in p.stdout, p.stderr
    assert float(p.stdout.split('residual ')[1].split()[0]) < 1e-6
    return p.stdout

def test(name, *opts, obj='examples/bar.obj'):
    file=out/name
    status=run(obj,'--csv',file.with_suffix('.csv'),'--wav',file.with_suffix('.wav'),*opts)
    with file.with_suffix('.csv').open() as f: rows=list(csv.DictReader(f))
    with wave.open(str(file.with_suffix('.wav')),'rb') as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(48000,2,2,192000)
        x=np.frombuffer(w.readframes(192000),dtype='<i2').reshape(-1,2)/32768.
    rms=lambda a: np.sqrt(np.mean(a*a))
    assert .001<rms(x[:4800])<.85 and rms(x[-4800:])<.01*rms(x[:4800])
    assert abs(x).max()<.9999 and np.max(abs(x[:,0]-x[:,1]))>.001
    # Each channel's strongest sustained FFT peak should coincide with a damped FEM mode.
    f=np.array([float(r['damped_hz']) for r in rows if r['damped_hz']])
    peaks=np.argmax(abs(np.fft.rfft(x[:48000],axis=0)),axis=0)
    assert all(min(abs(f-peak))<3 for peak in peaks), peaks
    print(name, 'first Hz',rows[0]['natural_hz'],'peaks Hz',peaks,'peak',round(abs(x).max(),4),'rms100ms',round(rms(x[:4800]),5))
    return np.array([float(r['natural_hz']) for r in rows]),x

base,x=test('base')
longer,_=test('long','--length',.96)
soft,_=test('soft','--young',69e9/4)
heavy,_=test('heavy','--density',2700*4)
for scaled in (longer,soft,heavy): np.testing.assert_allclose(base/2,scaled,rtol=1e-8)
center,y=test('center','--hit',.5,.5,1)
np.testing.assert_allclose(base,center)
assert np.linalg.norm(x-y)>.5*np.linalg.norm(x)
for name in ('fork','ring'): test(name,'--grid',24,obj='examples/'+name+'.obj')
# Poisson ratio zero isolates pure axial motion with stress-free ends.
exact=math.sqrt(69e9/2700)/(2*.48)
errors=[]
for n in (8,16,24,32):
    modes,_=test('axial'+str(n),'--poisson',0,'--grid',n)
    discrete=exact*np.sinc(.5/n)
    assert min(abs(modes-discrete))/discrete < 1e-8
    errors.append(abs(discrete/exact-1))
print('Axial exact Hz',exact,'relative errors',errors)
assert errors[-1]<.0005 and np.all(np.diff(errors)<0)
broken=out/'open.obj'
broken.write_text('v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n')
run(broken,reject=True)
run('examples/bar.obj','--length',.001,'--wav',out/'ultra.wav',reject=True)
run('examples/bar.obj','--direction',0,0,0,reject=True)
print('PASS')
