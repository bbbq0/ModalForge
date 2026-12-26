"""Check isolated modes, contact timing, foot geometry, support load and ring-down."""
import csv, wave
from pathlib import Path
import numpy as np
folder=Path('output')
def pcm(name):
    with wave.open(str(folder/(name+'.wav')),'rb') as f:
        assert (f.getframerate(), f.getnchannels())==(48000,2)
        return np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').reshape(-1,2).astype(float)/32768

def rmsdb(x):
    return 10*np.log10(1.e-12+np.mean(x*x))

with (folder/'fork.csv').open() as f:
    modes=list(csv.DictReader(f))
for j in (1,2):
    x=pcm('mode-'+str(j))
    ref=float(modes[j-1]['damped_hz'])
    z=x[:,np.argmax(np.std(x,axis=0))]
    a=abs(np.fft.rfft(z*np.hanning(len(z))))
    freq=np.fft.rfftfreq(len(z),1/48000)
    peak=freq[np.argmax(a)]
    assert abs(ref-peak)<.51
    assert a[abs(freq-ref)>12].max()<.01*a.max()
    print('Audition',j,'peak Hz',peak,'mode Hz',ref)

with (folder/'plate-contacts.csv').open() as f:
    rows=list(csv.DictReader(f))
loaded=[p for p in rows if float(p['impulse_Ns'])>1e-5 and p['other']=='desk']
audible=[p for p in loaded if p['sounding']=='1']
assert 3<=len(audible)<100
def radius(p):
    return np.hypot(float(p['local_x_m'])-.14,float(p['local_y_m'])-.14)
assert radius(loaded[0])>.10
rest=[p for p in loaded if int(p['tick'])==719]
assert len(rest)>=3
r=np.array([radius(p) for p in rest])
support=sum(float(p['impulse_Ns']) for p in rest)*240
weight=1.3992*9.81
print('First load',loaded[0]['time_s'],'s. Last sounding impact',audible[-1]['time_s'],'s. Count',len(audible))
print('First radius mm',radius(loaded[0])*1000,'rest radius range mm',1000*min(r),1000*max(r))
print('Final loaded points',len(rest),'support N',support,'weight N',weight)
assert min(r)>.067 and max(r)<.084 and abs(support-weight)<.08*weight
supported=pcm('plate-drop')
free=pcm('plate-free')
assert supported.shape==free.shape==(144000,2)
first=int(loaded[0]['tick'])*200
np.testing.assert_array_equal(supported[:first],free[:first])
assert rmsdb(supported[first:first+4800])>-50
for t in (.2,.4,.65,.85,1,1.25,1.5,2):
    i=round(t*48000)
    a=rmsdb(supported[i:i+4800])
    b=rmsdb(free[i:i+4800])
    print(f'{t:.2f} s   supported {a:.1f} dBFS   free {b:.1f} dBFS')
assert rmsdb(supported[48000:72000])<rmsdb(free[48000:72000])-20
print('PASS')
# Plot discrete contact samples and the corresponding 20 ms RMS envelopes.
# Deduplicate points in histogram bins so persistent patches do not obscure impacts.
from html import escape
svg=['<svg xmlns="http://www.w3.org/2000/svg" width="1160" height="700" viewBox="0 0 1160 700">',
     '<rect width="1160" height="700" fill="#10171c"/>',
     '<g font-family="Segoe UI,Arial,sans-serif" fill="#edf3f5">']
gold='#ffbd6a'
teal='#6de6ca'
grey='#9baeba'
def label(x,y,s,size=15,color=grey,anchor='start',weight=400):
    svg.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" text-anchor="{anchor}" fill="{color}">{escape(str(s))}</text>')
def line(x1,y1,x2,y2,c='#304049',width=1):
    svg.append(f'<path d="M{x1} {y1} L{x2} {y2}" stroke="{c}" stroke-width="{width}"/>')
def dot(x,y,r,c):
    svg.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{c}"/>')
def px(t):
    return 108+(t-.2)*980/1.2
label(42,50,'Dinner plate  /  From rim to foot',29,'#f2f6f7',weight=600)
label(42,80,'280 mm ceramic plate   ·   240 physics steps/s   ·   Positive normal impulses only')
for t in np.arange(.2,1.401,.2):
    x=px(t)
    line(x,156,x,342)
    line(x,436,x,636)
    label(x,662,f'{t:.1f} s',anchor='middle')
label(42,126,'Contact radius from the plate center',19,'#f2f6f7',weight=600)
dot(745,121,4,teal)
label(759,126,'Support')
dot(892,121,5,gold)
label(905,126,'Triggered sound')
for mm in (60,80,100,120,140):
    y=342-(mm-60)*2.15
    line(108,y,1088,y)
    label(96,y+5,f'{mm} mm',14,anchor='end')
bins=set()
for p in loaded:
    t=float(p['time_s'])
    if not .2<=t<=1.4:continue
    bins.add((round(px(t)),round(342-(radius(p)*1000-60)*2.15)))
for x,y in sorted(bins):
    dot(x,y,1.8,teal)
for p in audible:
    dot(px(float(p['time_s'])),342-(radius(p)*1000-60)*2.15,5.5,gold)
label(157,176,'Rim    221 ms',15,gold)
label(688,282,'Foot ring    75–79 mm when settled',15,teal)
label(42,405,'Sound level over 20 ms windows',19,'#f2f6f7',weight=600)
line(711,400,744,400,teal,3)
label(755,405,'Supported')
line(902,400,935,400,gold,3)
label(946,405,'Free decay')
for db in (0,-20,-40,-60,-80,-100):
    y=436-db*2
    line(108,y,1088,y)
    label(96,y+5,f'{db} dBFS',13,anchor='end')
for data,c in ((free,gold),(supported,teal)):
    coords=[]
    for i in range(10,70):
        v=rmsdb(data[i*960:(i+1)*960])
        coords.append(f'{px(.02*i+.01):.1f},{436-2*max(-100,v):.1f}')
    svg.append(f'<polyline points="{" ".join(coords)}" stroke="{c}" stroke-width="3" fill="none"/>')
label(1088,687,'Time since release',13,anchor='end')
svg.append('</g></svg>')
(folder/'contact.svg').write_text('\n'.join(svg),encoding='utf-8')
