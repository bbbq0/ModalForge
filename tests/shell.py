"""Matched flat/shell gong strike and worktop tests. Run from ModalForge after build.ps1."""
from pathlib import Path
import csv,subprocess,wave,base64,io,sys
import numpy as np
import json
d=Path('build/test')
d.mkdir(exist_ok=True,parents=True)
out=Path('output')
out.mkdir(exist_ok=True)
exe=Path('build/Release/ForgeScene.exe')
def estimate(signal,sr,center):
    n=len(signal)
    bins=2**int(np.ceil(np.log2(16*n)))
    p=np.abs(np.fft.rfft(signal*np.hanning(n),bins))**2
    i0=round(bins*.7*center/sr)
    i=i0+np.argmax(p[i0:round(bins*1.6*center/sr)])
    a,b,c=np.log(p[i-1:i+2]+1e-48)
    return (i+.5*(a-c)/(a-2*b+c))*sr/bins if b>max(a,c) else i*sr/bins


def load(path):
    with wave.open(str(path)) as w:
        assert (w.getnchannels(),w.getframerate(),w.getsampwidth())==(2,48000,2)
        return np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float).reshape(-1,2)
def save(path,y):
    with wave.open(str(path),'wb') as f:
        f.setparams((2,2,48000,0,'NONE',''))
        f.writeframes(np.rint(y).astype('<i2').tobytes())
def trial(name,scene,options,probe=False):
    wav=d/(name+'.wav')
    args=[exe,scene,'--render',wav,*options]
    if probe:args+=['--gong-trace',d/(name+'.csv')]
    if '--reuse' not in sys.argv or not wav.exists():
        p=subprocess.run(args,text=True,capture_output=True,timeout=240)
        assert p.returncode==0,(p.stdout,p.stderr)
        (d/(name+'.txt')).write_text(p.stdout)
    y=load(wav)
    assert 0<np.max(abs(y))<32760
    return y
def spectrum(y):
    s=y[:len(y)//4800*4800].reshape(-1,4800,2)
    f=np.fft.rfftfreq(4800,1/48000)
    p=np.sum(abs(np.fft.rfft(s*np.hanning(4800)[None,:,None],axis=1))**2,axis=(0,2))
    return np.round(100*np.sum(p[(f>=30)&(f<180)])/np.sum(p),3),np.round(np.average(f,weights=p),1)
def strike(kind,where,impulse,linear=False,grid=32):
    file='bronze.shell' if kind=='shell' else 'gong.obj'
    name='ab-'+kind+'-'+where+str(impulse)+('L' if linear else '')+str(grid)
    path=d/(name+'.scene')
    path.write_text(Path('examples/gong.scene').read_text().replace('gong.obj','../../examples/'+file)
        .replace('0.56 32','0.56 '+str(grid))
        .replace('0.50 0.50 1 0 2.60',('0.50' if where=='center' else '0.94')+' 0.50 1 0 '+str(impulse)))
    y=trial(name,path,['--dry']+(['--linear-gong'] if linear else []),True)
    q=np.loadtxt(d/(name+'.csv'),delimiter=',',skiprows=1)[:,1:]
    assert np.isfinite(q).all() and q.shape==(24000,16) and y.shape==(192000,2)
    assert np.linalg.norm(q[-1500:])<.32*np.linalg.norm(q[1500:3000])
    rest=np.fromstring((d/(name+'.txt')).read_text().split('lowest Hz')[1].splitlines()[0],sep=' ')
    k=2 if where=='center' else int(np.argmax(np.std(q[1500:3000,:2],axis=0)))
    freq=rest[k]
    def at(t):return estimate(q[round((.25+t)*6000):round((.55+t)*6000),k],6000,freq)
    early,late=at(.02),at(2.55)
    assert np.std(q[1500:3500,k])>1.e-8
    if linear:assert abs(early-freq)<.1
    low,cent=spectrum(y)
    print(name,'mode',k+1,round(freq,2),round(early,2),'->',round(late,2),'Hz, centroid',cent,'peak',int(abs(y).max()),flush=True)
    return dict(kind=kind,where=where,impulse=impulse,linear=linear,grid=grid,mode=k+1,rest=round(freq,3),early=round(early,3),late=round(late,3),centroid=cent,
        hz=[round(at(.02+i*.04),3) for i in range(85)],sound=y)
clips=[]
for where,imp,linear in [('center',3.2,False),('center',.5,False),('rim',3.2,False),('center',3.2,True)]:
    for kind in ['flat','shell']:
        clips.append(strike(kind,where,imp,linear))
fine=strike('shell','center',3.2,False,40)
print('Mesh sensitivity, Hz',fine['early']-clips[1]['early'])
keys=list(clips[0])[:-2]
with (out/'shell-results.csv').open('w',newline='') as fp:
    w=csv.writer(fp);w.writerow(keys)
    for c in clips+[fine]:w.writerow([c[k] for k in keys])
def doublet(path,pair):
    data=np.vstack(pair);save(out/path,data*(25000/np.max(abs(data))))
doublet('flat-shell.wav',[c['sound'] for c in clips[:2]])
pair=[]
for enabled in [False,True]:
    y=trial('ab-worktop-'+str(enabled),'examples/bench-sound.scene',[] if enabled else ['--no-desk-sound'])
    pair.append(y)
    print('Table',enabled,'30 to 180 Hz energy percent, centroid Hz',*spectrum(y),'peak',int(abs(y).max()))
assert spectrum(pair[1])[0]>spectrum(pair[0])[0]
doublet('desk-resonance.wav',pair)
assert abs(fine['early']-clips[1]['early'])<.5
assert clips[0]['early']>clips[0]['late']+3
assert clips[1]['early']<clips[1]['late']-.02
assert abs(clips[1]['early']-clips[1]['late'])<.5
assert clips[5]['early']>clips[5]['late']+.07
assert spectrum(pair[1])[0]>1.
# Verify a genuine sub-20 Hz bending mode passes the default gate.
for floor in [5,20]:
    file=d/f'flex{floor}.csv'
    args=[exe.with_name('modal-cli.exe'),'examples/flex.obj','--material','Polymer','--grid','64','--modes','16','--csv',file]
    if floor==20:args+=['--low-hz','20']
    r=subprocess.run(args,capture_output=True,text=True,check=True)
    with file.open() as fp: row=next(csv.DictReader(fp))
    print('Floor',floor,'Hz, strip first mode',row['natural_hz'],'damped Hz',row['damped_hz'] or 'filtered')
    assert 5<float(row['natural_hz'])<20 and bool(row['damped_hz'])==(floor==5)
def pcm(y):
    buf=io.BytesIO()
    with wave.open(buf,'wb') as f:
        f.setparams((2,2,48000,0,'NONE',''))
        f.writeframes(y.astype('<i2').tobytes())
    return base64.b64encode(buf.getvalue()).decode('ascii')
data=dict(clips=[dict(c,sound=pcm(c['sound'])) for c in clips],
          desk=[dict(sound=pcm(y),low=spectrum(y)[0]) for y in pair],
          profile=np.loadtxt('examples/bronze.shell').tolist())
html=Path('tests/shell.html').read_text(encoding='utf-8').replace('PAYLOAD',json.dumps(data,allow_nan=False))
(out/'shell-study.html').write_text(html,encoding='utf-8')
print('PASS')
