"""Workshop audio checks. Run from the repository root after a release build."""
import subprocess, wave, sys, csv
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
    if '--reuse' not in sys.argv or not filename.exists() or ('--rolling' in options and not options[1].exists()):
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
        assert power(x)>10*power(control)
        assert power(x)<(6 if name=='stone-drag' else 35)**2
    before=dst/('PRE-'+name+'.wav')
    if before.exists() and '--baseline' in sys.argv:
        a=read(before)
        if name=='rim-noise':
            assert abs(np.diff(x,axis=0)).max()<.15*abs(np.diff(a,axis=0)).max()
            assert np.allclose(x[-24000:],a[-24000:],atol=1)
        if name.endswith('drop'):assert abs(np.diff(x,axis=0)).max()<abs(np.diff(a,axis=0)).max()
        if name.endswith('drag'):assert power(x)>power(a)
assert abs(np.diff(y['rim-noise'],axis=0)).max()<450
assert power(y['stone-drop'])>power(y['hide-drop'])
assert 16*power(y['stone-drag'])<power(y['hide-drag'])
# Distinguish finishes independently of loudness. Exclude rest and the
# initial grab. Verify that muting the desk removes most low slab motion.
stroke=slice(28800,81600)
hardSlide=y['stone-drag'][stroke];softSlide=y['hide-drag'][stroke]
airSlide=render('stone-drag-air','--no-desk-sound',scene='examples/stone-drag.scene')[stroke]
print('Slide energy above 3.2 kHz, dB relative to full band',band(hardSlide,3200),band(softSlide,3200))
assert -14<band(hardSlide,3200)<-4 and band(hardSlide,3200)>band(softSlide,3200)+10
assert power(hardSlide-airSlide)>power(airSlide)>0
assert band(hardSlide-airSlide,1500)<-8
# The compliant leather release should carry energy near the mid-band
# without turning the slide into either a bass rumble or a pure tone.
def share(x,lo,hi):
    p=(abs(np.fft.rfft(x,axis=0))**2).sum(axis=1)
    freq=np.fft.rfftfreq(len(x),1/48000)
    return p[(freq>=lo)&(freq<hi)].sum()/p.sum()
assert .30<share(softSlide,600,1500)<.65
assert .005<share(softSlide,3200,8000)<.06

# The marble starts with v=omega R on the countertop. No impact or
# tangential friction event can explain the sound during the roll.
rollscene=Path('examples/countertop-roll.scene')
trace=dst/'stone-roll-patches.csv'
contacts=dst/'stone-roll-contacts.csv'
stoneRoll=render('countertop-roll','--rolling',trace,'--contacts',contacts)
with contacts.open() as f:
    points=list(csv.DictReader(f))
assert len(points)>400 and all(p['sounding']=='0' for p in points)
with trace.open() as f:
    footprint=list(csv.DictReader(f))
assert len(footprint)>300 and max(float(p['slip_m_s']) for p in footprint)<.012
distance=np.ptp([float(p['by_m']) for p in footprint])
assert distance>.25
levels=np.std(stoneRoll[4800:67200].reshape(-1,2400,2),axis=(1,2))
assert levels.min()>1 and np.mean(levels[:4])>np.mean(levels[-4:])*2
assert not np.any(stoneRoll[-48000:])
assert np.array_equal(stoneRoll,render('stone-no-pulse','--no-acceleration',scene=rollscene))
assert not np.any(render('stone-no-desk','--no-desk-sound',scene=rollscene))
assert not np.any(render('stone-no-roll','--no-rolling',scene=rollscene))
assert np.std(render('stone-one-way','--one-way',scene=rollscene)[:48000])>1
stationary=dst/'stone-at-rest.scene'
stationary.write_text(rollscene.read_text().split('launch marble')[0].replace('ball.obj','../../examples/ball.obj'))
assert not np.any(render('stone-at-rest',scene=stationary))
print('Stone roll',len(footprint),'patches, mm',round(1000*distance,1),
      'lowest active 50 ms RMS',round(levels.min(),2),'no strikes, silent at rest')
(out/'countertop-roll.wav').write_bytes((dst/'POST-countertop-roll.wav').read_bytes())
# Heavy flat landings drove the timber panel with a one-sample step.
# Check both the slope relative to the thump and high-frequency energy.
landings=[]
for name,body in [('flat-key','bar.obj Aluminum .48 24 .58 -.35 .64 -35'),
                  ('flat-ring','ring.obj Brass .31 24 .85 .285 .83 0')]:
    scene=dst/(name+'.scene')
    scene.write_text('duration 1.5\nsplit_desk\ndesk_sound 1\nbody test ../../examples/'+body+'\n')
    drop=render(name,scene=scene)
    slope=abs(np.diff(drop,axis=0)).max()/abs(drop).max()
    print(name,'peak',abs(drop).max(),'step/peak',round(slope,3),'above 5 kHz dB',band(drop,5000))
    assert abs(drop).max()>300 and slope<.07 and band(drop,5000)<-45
    landings.append(drop)
save('leather-landings.wav',*landings)

# Check the radiated sound, including the measured head filters.
scale=render('xylophone')
for i,note in enumerate([72,74,76,77,79,81,83,84]):
    start=7200+i*26400
    strike=scale[start:start+18000]
    spectrum=np.abs(np.fft.rfft(strike,48000,axis=0)).max(axis=1)
    pitch=np.argmax(spectrum)
    expected=440*2**((note-69)/12)
    print('MIDI',note,'peak Hz',pitch,'expected',round(expected,2))
    assert abs(pitch-expected)<3 and np.max(abs(strike))>250
(out/'xylophone-dry.wav').write_bytes((dst/'POST-xylophone.wav').read_bytes())
save('desk-drops.wav',y['stone-drop'],y['hide-drop'])
# Keep the desk comparison at real simulator gain, as in the film.
with wave.open(str(out/'desk-slides.wav'),'wb') as f:
    f.setparams((2,2,48000,0,'NONE',''))
    f.writeframes(np.vstack([y['stone-drag'],y['hide-drag']]).astype('<i2').tobytes())
save('rim-strike.wav',y['rim-noise'])

# KEMAR orbit. The same off-center bar rings with and without the listener move.
for moving in ('still','orbit','tilt'):
    scene=dst/('head-'+moving+'.scene')
    command={'still':'','orbit':'at .04 orbit 40\n','tilt':'at .04 look 0 -8 0\n'}[moving]
    scene.write_text('duration 1.3\nbody chime ../../examples/bar.obj Aluminum .38 24 .55 .40 .90 0\n'
                     'at .01 impulse chime .92 .55 1 0 0 1\n'+command)
    z=render(scene.stem,scene=scene)
    if moving=='still':ref=z
    else:
        assert np.array_equal(ref[:1600],z[:1600])
        assert power(z[3000:]-ref[3000:])>.005*power(ref[3000:])
        print(moving,'relative stereo difference',round(np.sqrt(power(z-ref)/power(ref)),3))
# A 30 mm glass sphere has no audible elastic modes in this model.
# Check the moving footprint on the concave plate and late audible rolling.
patches=dst/'marble-roll.csv'
roll=render('marble','--rolling',patches)
with patches.open() as f:
    points=[p for p in csv.DictReader(f) if p['a']=='marble' and p['b']=='plate']
assert len(points)>400 and float(points[-1]['time_s'])>2.0
xy=np.array([[float(p['bx_m']),float(p['by_m'])] for p in points])
assert np.linalg.norm(xy,axis=1).max()<.18 and np.ptp(xy,axis=0).max()>.12
late=roll[48000:3*48000]
assert 1<np.std(late)<500
print('Marble contacts',len(points),'travel span mm',np.round(np.ptp(xy,axis=0)*1000,1),'rolling RMS',round(np.std(late),2))
# Matched 30 mm drops. Keep the same listening gain for both finishes.
# With the soundboard off, the marble's acceleration should still be audible.
drops={}
def marble_drop(name,x,height=.38,look='',args=()):
    scene=dst/(name+'.scene')
    scene.write_text(f'duration 1.7\nsplit_desk\ndesk_sound 1\n'
                     f'body marble ../../examples/ball.obj Glass .030 10 {x} -.16 {height} 0\n'+look)
    return render(name,*args,scene=scene)

for finish,x in [('stone',-.60),('leather',.60)]:
    a=drops[finish]=marble_drop('glass-'+finish,x)
    direct=marble_drop('glass-'+finish+'-direct',x,args=('--no-desk-sound',))
    if finish=='stone':hard=direct
    assert not np.any(a[:12000]) and not np.any(direct[-4800:])
    assert np.max(abs(direct))>12 and power(a-direct)>0
    print('Glass on',finish,'peak',int(abs(a).max()),'direct peak',int(abs(direct).max()),
          'above 2 kHz dB',band(a,2000))
assert band(drops['stone'],2000)>band(drops['leather'],2000)+6
assert abs(drops['stone']).max()>abs(drops['leather']).max()
soft=marble_drop('glass-short',-.60,.055,args=('--no-desk-sound',))
assert abs(soft).max()<abs(hard).max()*.5
save('marble-drops.wav',drops['stone'],drops['leather'])

# Head pitch cannot advance past the camera's upper and lower stops.
# Two out-of-range scripted looks must yield identical headphone output.
for suffix,inside,beyond in [('up',45,90),('down',-82,-90)]:
    def pitch_drop(tilt):
        return marble_drop('pitch-'+str(tilt),-.6,look=f'at .01 look 0 {tilt} 0\n')
    limit=pitch_drop(inside)
    assert np.array_equal(limit,pitch_drop(beyond))
    assert not np.array_equal(limit,drops['stone'])
    print('Scripted pitch stop',suffix,'checked')

print('PASS')
