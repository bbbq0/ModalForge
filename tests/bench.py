"""Contact and audio checks for the split workbench. Run after a Release build."""
from pathlib import Path
import subprocess, csv, wave
import numpy as np
d=Path('build/test')
d.mkdir(exist_ok=True,parents=True)
exe='build/Release/ForgeScene.exe'
def trial(name,description):
    path=d/(name+'.scene')
    path.write_text('duration 2\nsplit_desk\n'+description.replace(' bar.obj',' ../../examples/bar.obj').replace(' gong.obj',' ../../examples/gong.obj'))
    wav=d/(name+'.wav')
    trace=d/(name+'.csv')
    p=subprocess.run([exe,path,'--dry','--render',wav,'--contacts',trace],text=True,capture_output=True,timeout=150)
    assert p.returncode==0,p.stderr
    with wave.open(str(wav)) as w:
        a=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float)
    assert 75<abs(a).max()<32767
    with trace.open() as f:rows=list(csv.DictReader(f))
    return rows,a
def bench(side):
    # Match listener-relative distance, orientation, height and initial speed.
    x=-.65 if side=='stone' else .65
    rows,a=trial(side,f"""listener {x} -1.0 .5 0 -22 .0875 .065
body test bar.obj Aluminum .38 24 {x} -.36 .24 0
launch test 0 0 0 1.25 0
""")
    hits=[float(r['time_s']) for r in rows if r['sounding']=='1']
    travel=max(float(r['y_m']) for r in rows if float(r['impulse_Ns'])>0)
    second=hits[1]-hits[0] if len(hits)>1 else 0
    onset=int(hits[0]*48000)
    sig=a[onset:onset+1300].mean(axis=1)
    fft=abs(np.fft.rfft(sig))**2
    centroid=np.average(np.fft.rfftfreq(len(sig),1/48000),weights=fft)
    print(side,'hits',len(hits),'first rebound seconds',round(second,4),'furthest contact y',round(travel,4),'spectral centroid Hz',round(centroid,2),'peak',int(abs(a).max()))
    return second,travel,centroid,a
s,l=bench('stone'),bench('leather')
assert s[0]>l[0] and s[1]>l[1] and s[2]>l[2]
with wave.open('output/surfaces.wav','wb') as w:
    w.setparams((2,2,48000,0,'NONE',''))
    w.writeframes(np.vstack((s[-1],l[-1])).astype('<i2').tobytes())
rows,g=trial('gong','''body gong gong.obj Bronze .56 32 -.865 .56 .71 0
launch gong 90 0 0 0 0
suspend gong
at .30 impulse gong .59 .48 1 0 2.6 0
''')
assert not rows and abs(g[:14000]).max()==0
Path('output/gong.wav').write_bytes((d/'gong.wav').read_bytes())
print('Gong, no desk hits. Peak',abs(g).max(),'RMS after 1 s',np.sqrt(np.mean(g[62400:]**2)))
assert np.std(g[62400:])>1
print('PASS')
