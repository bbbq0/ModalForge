"""Build the offline headphone comparison after tests/acoustics.py."""
from pathlib import Path
import base64, io, wave
import numpy as np
root=Path(__file__).resolve().parents[1]/'output'
html="""<!doctype html><html lang=en><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1">
<title>ModalForge · Headphone study</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:5vh 5vw;color:#f2f3eb;background:#0d191e;font:16px/1.48 system-ui;max-width:1140px}
small{letter-spacing:.17em;color:#f7c274;font-weight:600}h1{letter-spacing:-.04em;margin:.2em 0;font-size:clamp(30px,5vw,56px)}
p{max-width:76ch;color:#bfd0d5}section{padding:16px 0;border-top:1px solid #415055;display:grid;grid-template-columns:2fr 4fr;gap:24px}
h2{margin:0;font-size:19px}section p{font-size:14px;margin:.2em 0 .8em}svg{width:100%;display:block;background:#11242d;border-radius:6px}
audio{height:36px;width:100%}aside{display:flex;flex-wrap:wrap;gap:20px;margin:24px 0;font-size:14px}b{color:#72e1d4}em{color:#f7c274;font-style:normal}
@media(max-width:720px){section{display:block}svg{margin-top:8px}}
</style>
<small>MODALFORGE &nbsp; / &nbsp; LISTENING STUDY</small>
<h1>Two bars, four strikes</h1>
<p>Listen on headphones. A bar on the left rings, then one on the right. At 2.82 s the listener turns around and the same strikes repeat. Follow the first few milliseconds in each ear, then listen for the reflections between hits.</p>
<aside><b>Left ear</b><em>Right ear</em><span>Dashed line &nbsp;·&nbsp; Head turn</span><span>10 ms RMS &nbsp;·&nbsp; dBFS before playback gain</span></aside>
"""
for name,title,explain in [
    ('pickups','01 &nbsp; Virtual pickup','Dry reference with fixed modal weights.'),
    ('direct','02 &nbsp; Surface radiation','Dry sound with directional cancellation across the vibrating surface.'),
    ('stone','03 &nbsp; Stone walls','Six first reflections and a late tail in a 6.4 × 5.2 × 3.6 m room.'),
    ('drapes','04 &nbsp; Draped walls','Same room and timber floor and ceiling. The walls absorb more high frequencies.')]:
    with wave.open(str(root/('field-'+name+'.wav'))) as src:
        samples=np.frombuffer(src.readframes(src.getnframes()),'<i2').astype(float).reshape(-1,2)
    assert samples.shape==(288000,2) and np.max(abs(samples))*3<32767
    f=io.BytesIO()
    with wave.open(f,'wb') as w:
        w.setparams((2,2,48000,len(samples),'NONE',''))
        w.writeframes((samples*3).astype('<i2').tobytes())
    clip=base64.b64encode(f.getvalue()).decode('ascii')
    html+=f"""<section><div><h2>{title}</h2><p>{explain}</p>
    <audio aria-label="{name}" preload=metadata controls src="data:audio/wav;base64,{clip}"></audio></div>
    <svg viewBox="0 0 660 152" role="img" aria-label="{name} ear levels over six seconds" fill="#a8c3ca" font-size="12">"""
    for db in (20,50,80):
        y=(db-10)*1.35+6
        html+=f'<text x="6" y="{y+4}">−{db}</text><path stroke="#344b55" d="M38 {y}h600"/>'
    for t in range(7):
        html+=f'<text x="{35+t*100}" y="145">{t}s</text>'
    html+='<path stroke="#eee" stroke-dasharray="4 4" d="M320 4v120"/>'
    levels=10*np.log10(1.e-12+np.mean((samples.reshape(-1,480,2)/32768)**2,axis=1))
    for ch,col in enumerate(('#72e1d4','#f7c274')):
        points=' '.join(f'{38+i},{6+1.35*(-10-np.clip(v,-95,-10)):.1f}' for i,v in enumerate(levels[:,ch]))
        html+=f'<polyline fill="none" stroke="{col}" opacity=".84" stroke-width="1.6" points="{points}"/>'
    html+='</svg></section>'
html+="""<p>All players use identical 3× playback gain and two-way contact. The 48 kHz WAV files beside this page preserve the original levels. Head responses by Bill Gardner and Keith Martin, MIT Media Lab, 1994.</p>
<script>for(const a of document.querySelectorAll('audio'))a.onplay=()=>{for(const b of document.querySelectorAll('audio'))if(a!==b)b.pause()}</script></html>"""
(root/'acoustics.html').write_text(html,encoding='utf-8')
print("Created four synchronized six-second examples with a common scale.")
