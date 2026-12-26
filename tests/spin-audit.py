"""After tests/spin-audit.ps1, run from the project root with NumPy."""
import base64
import io
from pathlib import Path
import wave
import numpy as np

def pose(n):
    return np.genfromtxt(f'build/audit-{n}-pose.csv', delimiter=',', names=True).view(np.recarray)

def load(c, n=48):
    return np.fromfile(f'build/audit-{n}-{c}.pcm','<i2').reshape(-1,2)

def level(samples, a, b):
    y=samples[round(48000*a):round(48000*b)]
    w=np.hanning(len(y))
    spec=np.fft.rfft(y*w[:,None],axis=0)
    freq=np.fft.rfftfreq(len(y),1/48000)
    power=np.mean(abs(spec)**2,axis=1)
    return 10*np.log10(1e-16+2*power[freq>3000].sum()/len(y)/(w@w)/32768**2)

def encode(c):
    buf=io.BytesIO()
    with wave.open(buf,'wb') as f:
        f.setparams((2,2,48000,0,'NONE',''))
        f.writeframes(load(c).tobytes())
    return base64.b64encode(buf.getvalue()).decode('ascii')

p=pose(48)
with wave.open('output/spin-before.wav') as f:
    assert f.readframes(f.getnframes())==load('all').tobytes()
t=p.time_s
azimuth=np.unwrap(np.arctan2(p.ny,p.nx))/(2*np.pi)
intervals=[(.125,.5),(.5,1),(1,1.5),(1.5,2),(2,2.25),(2.25,2.5),(2.5,2.75),(2.75,3),(3,3.25),(3.25,3.5)]
def slope(mask):
    return np.polyfit(t[mask],azimuth[mask],1)[0]
rates=[]
for a,b in intervals:
    m=(t>=a)&(t<b)
    rates.append([a,b,np.mean(p.tilt_deg[m]),slope(m),np.mean(p.omega_rad_s[m])])
    print('%.3f-%.3f s   %.1f deg   %.2f Hz precession   %.2f rad/s angular speed'%tuple(rates[-1]))
mask=(t>=.25)&(t<1.5)&(p.radius_m>.12)
sectors=p.angle_rad[mask]*48/(2*np.pi)
print('Within 1% of one sector from vertex:',sum(abs(sectors-np.rint(sectors))<.01),'of',len(sectors))
counts=[]
for n in (48,96,192):
    q=pose(n)
    counts.append(int(np.sum(q.strike[q.time_s<.5]))-1)
print('Repeat impacts before 0.5 s',counts)
labels={'all':'Original','first':'First strike','again':'Later strikes','roll':'Rolling only','finite':'Rolling with 0.25 ms pulses','control':'Mix with 0.25 ms rolling pulses'}
db={c:[round(float(level(load(c),a,b)),1) for a,b in [(.125,.25),(.25,1.5)]] for c in labels}
print('Above 3 kHz in dBFS, 0.125-0.25 s and 0.25-1.50 s',db)
print('High band change, rolling alone and full mix',db['finite'][1]-db['roll'][1],db['control'][1]-db['all'][1])

def plot(curves,xlim,ylim,xmarks,ymarks,unit):
    def X(x):return 54+748*(x-xlim[0])/(xlim[1]-xlim[0])
    def Y(y):return 202-175*y/ylim
    items=['<svg viewBox="0 0 830 246" role="img">']
    for y in ymarks:
        items.append(f'<path stroke="#d3dfdf" d="M54 {Y(y)}h748"/><text x="45" y="{Y(y)+5}" text-anchor="end">{y}{unit}</text>')
    for x in xmarks:
        items.append(f'<text x="{X(x)}" y="229" text-anchor="middle">{x:g}s</text>')
    for points,color,dots in curves:
        if dots:
            for x,y in points:
                items.append(f'<circle fill="{color}" r="3.6" cx="{X(x):.2f}" cy="{Y(y):.2f}"/>')
        else:
            path=' '.join(f'{X(x):.2f},{Y(y):.2f}' for x,y in points)
            items.append(f'<polyline fill="none" stroke="{color}" stroke-width="3" points="{path}"/>')
    return ''.join(items)+'</svg>'

teal='#006d70'
amber='#bf520b'
m=(t>=.125)&(t<.5)
h=m&(p.radius_m>.12)
step=plot([(zip(t[m],np.degrees(p.smooth_angle_rad[m])),teal,False),
           (zip(t[h],np.degrees(p.angle_rad[h])),amber,True)],
           (.125,.5),120,[.125,.2,.3,.4,.5],[0,30,60,90,120],'°')
curve=[((a+b)/2,f) for a,b,tilt,f,w in rates]
speed=plot([(curve,teal,False),(curve,teal,True)],(0,3.5),6,[0,.5,1,1.5,2,2.5,3,3.5],[0,2,4,6],' Hz')
rows=''.join(f'<tr><td>{label}<audio controls preload="none" src="data:audio/wav;base64,{encode(c)}"></audio></td><td>{db[c][0]:.1f}</td><td>{db[c][1]:.1f}</td></tr>' for c,label in labels.items())
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>ModalForge • The spinning plate</title>
<style>
body{background:#f8f8f3;color:#17303a;font:17px/1.55 system-ui;margin:4vw auto;padding:0 4vw;max-width:875px}
h1,h2{line-height:1.12;letter-spacing:-.035em}h1{font-size:clamp(34px,5vw,56px);margin:.25em 0}
h2{margin:1.4em 0 .4em;font-size:27px}small,a,b{color:#006d70}strong{color:#ad4909}
svg{width:100%;background:white;border-radius:10px}text{font-size:14px;fill:#486069}
table{border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums}td,th{text-align:right;border-bottom:1px solid #c5d3d3;padding:.65em .25em}td:first-child,th:first-child{text-align:left}
th{font-size:14px}audio{display:block;width:100%;max-width:420px;height:36px;margin-top:.35em}
@media(max-width:550px){body{font-size:14px}th{font-size:12px}audio{width:48vw}}
</style>
<small>MODALFORGE &nbsp; / &nbsp; ACOUSTICS LAB &nbsp; / &nbsp; CERAMIC 280 mm</small>
<h1>Original recording · Why the plate buzzed</h1>
<p>The first clang mainly comes from a single strike. Listen beyond 0.25 s to hear the rolling texture and the repeated strikes separately. Each track uses the same motion, damping, headphone processing and gain.</p>
<h2>Listen to the same five seconds</h2>
<p>The last two tracks spread each rolling impulse over 12 samples with a raised cosine of equal area. Only the rolling pulse changes. The numbers show levels above 3 kHz in dBFS. More negative values mean a quieter high band.</p>
<table><thead><tr><th>Signal · stereo 48 kHz</th><th>0.125–0.25 s</th><th>0.25–1.50 s</th></tr></thead><tbody>""" + rows + """</tbody></table>
<p>The longer pulse reduces the rolling high band by 7.5 dB, and the combined high band by 2.9 dB in the second window. This tests sensitivity to pulse width. The duration is illustrative, and the current player uses continuous excitation.</p>
<h2>The contact advances in steps</h2>
<p>Angle around the plate from the first impact to 0.5 s. <strong>Orange dots</strong> mark the strongest loaded Bullet contact. The <b>teal line</b> shows the geometric low point of a smooth circular lip at the same orientation, including during brief gaps in contact.</p>""" + step + """
<p>From 0.25 to 1.50 s, 291 of 293 loaded rim samples fall within 0.075° of a sector boundary. With 48, 96 and 192 collision sectors the number of repeat strikes before 0.5 s was 10, 2 and 1 respectively. Finer meshes change the trajectory and do not consistently remove the later buzz.</p>
<h2>Wobble rate falls, then rises</h2>
<p>Each dot shows the average precession rate from a line fitted to the unwrapped azimuth of the plate normal over a time window. Very small tilts make the angle unstable, so the graph stops before the plate lies flat.</p>""" + speed + """
<p>The lip gives way to the foot ring around 2.83 s. The wobble briefly slows, then speeds up again even as angular speed falls. This resembles the late acceleration measured by <a href="https://arxiv.org/abs/cond-mat/0401278">Caps et al.</a> for spinning disks. A raised foot and multiple support points change the final motion.</p>
<p><small>The original replay matched spin-before.wav sample for sample. The level calculation uses a Hann window per interval and averages the two channel powers. The isolated signals pass through nonlinear output stages separately, so levels do not add directly.</small></p></html>"""
Path('output/spin-audit.html').write_text(page, encoding='utf-8')
