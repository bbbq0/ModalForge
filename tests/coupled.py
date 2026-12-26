"""Validate coupled recordings and make a matched gain listening comparison."""
from pathlib import Path
import csv, io, base64, wave
import numpy as np
out=Path('output')
def read(name):
    with wave.open(str(out/(name+'.wav'))) as f:
        assert (f.getframerate(),f.getnchannels(),f.getsampwidth())==(48000,2,2)
        return np.frombuffer(f.readframes(f.getnframes()),'<i2').reshape(-1,2).astype(float)
def pack(x):
    buf=io.BytesIO()
    assert np.max(abs(x))<32767
    with wave.open(buf,'wb') as w:
        w.setparams((2,2,48000,0,'NONE',''))
        w.writeframes(x.astype('<i2').tobytes())
    return buf.getvalue()
def level(x):
    return 10*np.log10(1e-16+np.mean((x/32768)**2))
def band(x):
    # Rectangular integration over the full clip, in both ears.
    f=np.fft.rfftfreq(len(x),1/48000)
    p=np.abs(np.fft.rfft(x,axis=0)/len(x))**2
    return 10*np.log10(2*np.mean(p[(f>=700)&(f<900)].sum(axis=0))/32768**2)
def trace(scene):
    with (out/(scene+'-feedback.csv')).open() as f:rows=list(csv.DictReader(f))
    assert len(rows)>0
    for row in rows:
        vals=np.array([float(v) for k,v in row.items() if k not in ('a','b')])
        assert np.all(np.isfinite(vals))
        assert float(row['min_normal_Ns'])>=0
        assert sum(float(row[k]) for k in ('rigid_Ns','texture_Ns','feedback_Ns'))>=-1e-8
    return rows

r=trace('rolling')
assert all(row['impact']=='0' for row in r)
assert max(float(row['peak_modal_m_s']) for row in r)>.0001
assert any(abs(float(row['feedback_Ns']))>1e-8 and row['a']=='ball' for row in r)
control=trace('rolling-rigid')
assert all(float(row['peak_modal_m_s'])==0 for row in control)
assert any(row['impact']=='1' and float(row['feedback_Ns'])!=0 for row in trace('spin'))
spin=read('spin-coupled')
assert np.max(abs(spin[-24000:]))<2 and np.max(abs(spin))<32767
names=('rolling','rolling-rigid','rolling-coupled')
signals=[read(name) for name in names]
assert all(x.shape==(240000,2) for x in signals)
for name,x in zip(names,signals):
    print(f'{name}: full {level(x):.2f} dBFS, first second {level(x[:48000]):.2f}, rest {level(x[48000:]):.2f}, 700-900 Hz {band(x):.2f}')
for i in (0,1):
    print(f'Coupled relative to {names[i]}: {level(signals[2])-level(signals[i]):+.2f} dB')
# Preserve level ratios. A short break separates the two 5 s clips.
comparison=pack(np.concatenate([signals[0]*16,np.zeros((19200,2)),signals[2]*16]))
(out/'coupling-AB.wav').write_bytes(comparison)
# Self-contained listening page. All three recordings have the same linear gain.
colors=['#146c6c','#a05416','#5a48ac']
titles=['One-way','Rigid patches','Two-way']
def curve(y, color):
    # A point every 25 ms. Meter floor -105 dBFS.
    points=[]
    for i,x in enumerate(y.reshape(200,1200,2)):
        points.append(f'{62+(i+.5)*4:.1f},{20+2.6*(-max(-105,level(x))-25):.1f}')
    return f'<polyline points="{" ".join(points)}" stroke="{color}" stroke-width="2" fill="none"/>'
grid=''.join(f'<path d="M62 {20+2.6*(n-25)}h800" stroke="#dae1dd"/><text x="50" y="{25+2.6*(n-25)}" text-anchor="end">−{n}</text>' for n in (30,50,70,90))
grid+=''.join(f'<text x="{62+n*160}" y="250" text-anchor="middle">{n}s</text>' for n in range(6))
cards=[]
for i,x in enumerate(signals):
    encoded=base64.b64encode(pack(16*x)).decode('ascii')
    cards.append(f'<section style="border-color:{colors[i]}"><h2 style="color:{colors[i]}">{titles[i]}</h2><p>{level(x):.2f} dBFS</p><audio controls preload="metadata" src="data:audio/wav;base64,{encoded}"></audio></section>')
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ModalForge | Rolling contact comparison</title>
<style>
*{box-sizing:border-box}body{margin:4vw auto;max-width:1050px;padding:0 4vw;background:#f5f5ee;color:#1d3339;font:17px/1.55 system-ui}
h1{font-size:clamp(30px,5vw,58px);line-height:1.06;letter-spacing:-.04em}h2{margin:0;font-size:21px}
main{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:12px;margin:2em 0}
section{padding:15px 12px;border-top:4px solid;background:white}audio{width:100%;height:38px}
p{margin:.5em 0 1em}svg{width:100%;background:white}text{font-size:15px;fill:#536b6e}
small{font-size:13px;letter-spacing:.1em;color:#146c6c}
@media(max-width:850px){main{display:block}section{margin:.6em 0}section p{margin:.1em 0}}
</style>
<small>MODALFORGE &nbsp;/&nbsp; CONTACT EXPERIMENT</small>
<h1>What changes when the ball can feel the plate vibrate?</h1>
<p>Listen to the attack in the first half second and the much quieter motion after one second. Each run starts with the same ball launch. The resulting paths diverge. The three players apply the same 16× listening boost. The levels below are RMS values from the original WAV files.</p>
<main>"""+''.join(cards)+"""</main>
<h2>Level over time · dBFS</h2>
<p>The cursor follows playback. The lines show 25 ms windows of the original stereo signal.</p>
<svg viewBox="0 0 910 265" role="img" aria-label="Sound level versus time">"""+grid+''.join(curve(x,c) for x,c in zip(signals,colors))+"""<path id="marker" d="M62 16V230" stroke="#203c47" stroke-width="2"/></svg>
<p><b>One-way</b> uses the original moving roughness force. <b>Rigid patches</b> adds a compliant contact solve and applies its reaction to the rigid bodies, with zero elastic modes in the solver. <b>Two-way</b> adds the first eight available modes per body to that solve. All three retain the same audible modal banks.</p>
<p>Compare rigid patches with two-way to hear the incremental effect of elastic feedback. The ball and dish move freely, so this also includes changes to their motion. The comparison does not establish which recording is more realistic.</p>
<script>
const players=[...document.querySelectorAll('audio')], marker=document.querySelector('#marker');
for(const audio of players){
 const sync=()=>marker.setAttribute('transform','translate('+(audio.currentTime*160)+' 0)');
 audio.onplay=()=>{for(const other of players)if(other!==audio)other.pause();sync()};
 audio.ontimeupdate=sync;audio.onseeked=sync;
}
</script></html>"""
(out/'coupling.html').write_text(page,encoding='utf8')

print('PASS')
