"""Run from the project root after a Release build. Requires NumPy."""
from pathlib import Path
import csv,subprocess,wave,base64,io,sys
import numpy as np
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

def render(name,location,impulse,linear=False,count=80,grid=32):
    scene=(d/(name+'.scene'))
    scene.write_text((Path('examples/gong.scene').read_text().replace('gong.obj','../../examples/gong.obj')
        .replace('0.56 32',f'0.56 {grid}').replace('0.50 0.50 1 0 2.60',f'{.5+.5*location} 0.50 1 0 {impulse}')))
    wav=d/(name+'.wav')
    probe=d/(name+'.csv')
    args=[exe,scene,'--dry','--gong-modes',str(count),'--render',wav,'--gong-trace',probe]
    if linear:args+=['--linear-gong']
    if '--reuse' not in sys.argv or not (probe.exists() and wav.exists()):
        p=subprocess.run(args,capture_output=True,text=True,timeout=180)
        assert p.returncode==0 and f'bending {count} |' in p.stdout,(p.stdout,p.stderr)
    with wave.open(str(wav)) as w:
        assert w.getparams()[:4]==(2,2,48000,192000)
        y=np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float).reshape(-1,2)
    q=np.loadtxt(probe,delimiter=',',skiprows=1)[:,1:]
    assert np.isfinite(q).all() and q.shape==(24000,16)
    assert not abs(y[:12000]).max() and 1<abs(y).max()<32760
    assert np.linalg.norm(q[-1500:])<.25*np.linalg.norm(q[1500:3000])
    return q,y
def track(q,j,start):
    return estimate(q[round((.25+start)*6000):round((.55+start)*6000),j],6000,rest[j])
positions=[('Center',0),('Middle',.55),('Rim',.88)]
settings=[('Gentle',.5,False),('Medium',1.6,False),('Hard',3.2,False),('Linear',3.2,True)]
rest=[40.375,40.458,70.282,93.668,93.668]
data={}
table=[]
for pos,r in positions:
    for label,imp,linear in settings:
        q,y=render('gong-'+pos+label,r,imp,linear)
        data[pos,label]=q,y
        j=int(np.argmax(np.std(q[1500:3000,:5],axis=0)*np.array(rest)))
        print('%6s %6s %.2f Ns  mode %d  %6.2f -> %6.2f Hz   mode 3  %6.2f -> %6.2f Hz   peak %d'%(
            pos,label,imp,j+1,track(q,j,.02),track(q,j,2.55),track(q,2,.02),track(q,2,2.55),abs(y).max()),flush=True)
        for k in range(5):
            if np.std(q[:,k])<1.e-8:continue
            early=track(q,k,.02);late=track(q,k,2.55)
            table.append((pos,label,imp,k+1,rest[k],round(early,4),round(late,4)))
            if linear:assert abs(early-rest[k])<.1 and abs(late-rest[k])<.1
with (out/'gong-pitch.csv').open('w',newline='') as fp:
    w=csv.writer(fp)
    w.writerow(['strike','model_level','impulse_Ns','mode','rest_Hz','early_Hz','late_Hz'])
    w.writerows(table)
for label,_,_ in settings:
    sig=data['Center',label][1].mean(axis=1)
    lower,upper=[[estimate(sig[k:k+14400],48000,center) for k in (12960,134400)] for center in (70,296)]
    print('Center WAV',label,'low / upper partials',np.round(lower,2),np.round(upper,2))
    if label=='Hard':assert lower[0]-lower[1]>5 and upper[0]-upper[1]>4
freq=[track(data['Center',label][0],2,.02) for label,_,_ in settings]
assert freq[0]<freq[1]<freq[2] and freq[2]-freq[3]>1.
assert track(data['Center','Hard'][0],2,2.55)<freq[2]-1
assert np.linalg.norm(data['Center','Hard'][0][:,:2])<.01*np.linalg.norm(data['Rim','Hard'][0][:,:2])
for count in (40,96):
    q,y=render('gong-count'+str(count),0,3.2,count=count)
    print('Count',count,'mode 3',round(track(q,2,.02),3),'Hz')
    assert abs(track(q,2,.02)-freq[2])<.15
q44,y44=render('gong-finer',0,3.2,grid=44)
fine=track(q44,2,.02)
print('Finer 44 grid center, mode 3',round(fine,3),'Hz')
assert abs(fine-freq[2])<3.
print('Strike and mode checks passed.')
# Standalone listening surface. Raw 48 kHz samples, gain matched on demand.
import json
clips=[]
for pos,rad in positions:
    # Track one fixed mode per location, chosen by the linear response.
    m=int(np.argmax(np.std(data[pos,'Linear'][0][1500:3000,:5],axis=0)*np.array(rest)))
    for label,imp,linear in settings:
        q,y=data[pos,label]
        def sound(samples):
            buf=io.BytesIO()
            with wave.open(buf,'wb') as w:
                w.setparams((2,2,48000,0,'NONE',''))
                w.writeframes(samples.astype('<i2').tobytes())
            return base64.b64encode(buf.getvalue()).decode('ascii')
        clips.append(dict(pos=pos,rad=rad,label=label,imp=imp,mode=m+1,rest=rest[m],peak=int(abs(y).max()),
            points=[round(track(q,m,.02+.04*k),3) for k in range(85)],audio=sound(y)))
def wavfile(path,y):
    with wave.open(str(path),'wb') as w:
        w.setparams((2,2,48000,0,'NONE',''))
        w.writeframes(y.astype('<i2').tobytes())
# Use a common boost on the demonstration file. Preserve all relative levels.
ys=[data['Center',name][1] for name in ('Linear','Hard')]+[data[pos,'Hard'][1] for pos in ('Middle','Rim')]
for y in ys:y[-480:]*=np.linspace(1,0,480)[:,None]
joined=np.vstack(ys)
gain=min(8.,26000/np.max(abs(joined)))
wavfile(out/'gong-compare.wav',joined*gain)
print('Comparison WAV gain',round(gain,4))
html="""<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width, initial-scale=1">
<title>ModalForge · Gong study</title>
<style>
*{box-sizing:border-box}body{margin:4vh auto;max-width:1060px;padding:0 4vw;background:#0e191f;color:#edf3f2;font:16px/1.5 system-ui}small{letter-spacing:.16em;color:#f1b666}
h1{font-size:clamp(30px,5vw,51px);margin:8px 0;letter-spacing:-.04em}p{max-width:78ch;color:#afc4cc}
main{display:grid;grid-template-columns:30% 70%;background:#14272e;border-radius:16px;padding:2vw;align-items:center}
svg{width:100%;display:block}button{background:#213a43;border:1px solid #36545d;border-radius:9px;color:#e6eeec;padding:.6rem 1rem;cursor:pointer;font:inherit;margin:4px}
button:hover{border-color:#ffca74}button[aria-pressed=true]{background:#f9c57e;color:#12222a;border-color:transparent}#where{text-align:center}#where button{padding:.4rem .66rem;font-size:14px}#info{color:#8be4d0;font-size:19px}audio{width:100%;margin:16px 0}summary{cursor:pointer;color:#f9c57e}a{color:#8be4d0}text{font-size:14px;fill:#acc3cd}#chart{margin:12px 0}section{margin:22px 0}#play{color:#9fe2d6}
@media(max-width:700px){main{display:block}#disc{max-width:190px;margin:auto}button{font-size:14px}}
</style>
<small>MODALFORGE  /  BRONZE  ·  560 MM</small><h1>How a gong bends pitch</h1>
<p>Choose a strike location, then compare three impulses. The linear control uses the same 3.2 N·s strike as Hard. Each button plays a dry binaural render.</p>
<main><div><svg id=disc viewBox="0 0 240 240"><defs><radialGradient id=gold><stop stop-color="#573316"/><stop offset=".23" stop-color="#ae7137"/><stop offset=".28" stop-color="#f9cf80"/><stop offset=".77" stop-color="#b87431"/><stop offset=".84" stop-color="#533117"/><stop offset=".99" stop-color="#916230"/><stop offset="1" stop-color="#fbcc7a"/></radialGradient></defs>
<circle cx="120" cy="120" r="106" fill="url(#gold)"/><g id=lines></g>
<path d="M120 120h106" stroke="#fff" opacity=".58" stroke-dasharray="4 3"/><circle id=hit cx=120 cy=120 r=7 fill="#80ffdc" stroke="#14272e" stroke-width="3"/></svg>
<div id=where></div></div><div style="padding:1vw"><div id=info></div>
<svg id=chart viewBox="0 0 580 245" role=img aria-label="Frequency of a selected bending mode in hertz versus time after impact"></svg>
<div id=stats></div></div></main>
<section id=controls></section>
<label><input type=checkbox id=match> Match playback peaks to compare tone</label>
<audio id=player controls></audio>
<p id=play></p>
<details open><summary>Reading the traces</summary><p>The gold line tracks one low bending mode, chosen from the five lowest by its early velocity in the linear control. The dashed line is its small-amplitude frequency. Changing the strike point can change which mode is strongest. The microphone also hears other modes and their directional radiation.</p>
<p>Each estimate uses a 300 ms Hann window on one displacement coordinate sampled at 6 kHz. The x-axis marks the window midpoint. The model has 80 flexural modes, 16 with geometric coupling, and a 0.38 ms mallet width. The marks are simulation results for a flat plate.</p></details>
<script>
const clips=DATA;
const el=id=>document.getElementById(id),p=el('player');
let locationIndex=0,strength=2;

function buttons(id,names,callback){names.forEach((name,k)=>{let b=document.createElement('button');b.textContent=name;b.onclick=()=>{callback(k);update(true)};el(id).appendChild(b)})}
buttons('where',['Center','55%','88%'],i=>locationIndex=i);
buttons('controls',['Gentle · 0.5','Medium · 1.6','Hard · 3.2','Linear · 3.2'],i=>strength=i);
function encoded(c){
 if(!el('match').checked)return c.audio;
 const bytes=Uint8Array.from(atob(c.audio),v=>v.charCodeAt(0));
 const a=new DataView(bytes.buffer);
 for(let i=44;i<bytes.length;i+=2)a.setInt16(i,Math.round(a.getInt16(i,true)*11000/c.peak),true);
 let s='';for(let i=0;i<bytes.length;i+=8192)s+=String.fromCharCode(...bytes.subarray(i,i+8192));
 return btoa(s)
}
el('match').onchange=()=>update(!p.paused);
function update(start){
 const ix=locationIndex*4,c=clips[ix+strength],all=clips.slice(ix,ix+4).flatMap(v=>v.points);
 const lo=Math.floor(Math.min(...all,c.rest)-.5),hi=Math.ceil(Math.max(...all,c.rest)+.5);
 const x=t=>53+t*144,y=f=>205-184*(f-lo)/(hi-lo);
 el('hit').setAttribute('cx',120+106*c.rad);
 el('lines').innerHTML=Array.from({length:27},(_,i)=>'<circle cx="120" cy="120" r="'+(8+i*3.5)+'" fill="none" stroke="#492817" opacity=".23"/>').join('');
 el('info').textContent=c.pos+' · mode '+c.mode+' · '+c.imp+' N·s';
 for(let [id,k] of [['where',locationIndex],['controls',strength]])Array.from(el(id).children).forEach((b,i)=>b.setAttribute('aria-pressed',i===k));
 let svg='';
 for(let i=0;i<=4;i++){
   let v=lo+(hi-lo)*i/4;svg+='<text x="4" y="'+(y(v)+5)+'">'+v.toFixed(1)+'</text><path stroke="#294752" d="M53 '+y(v)+'h505"/>';
 }
 for(let i=0;i<=3;i++)svg+='<text x="'+(x(i)-4)+'" y="231">'+i+' s</text>';
 svg+='<path stroke="#a8c4ca" stroke-dasharray="5 5" d="M53 '+y(c.rest)+'h505"/>';
 svg+='<polyline fill="none" stroke="#f9c57e" stroke-width="3" points="'+c.points.map((v,k)=>x(.17+.04*k)+','+y(v)).join(' ')+'"/>';
 el('chart').innerHTML=svg+'<path id="playhead" d="M0 18v188" stroke="#70efd2" opacity="0"/>';
 el('stats').textContent=c.points[0].toFixed(2)+' → '+c.points[63].toFixed(2)+' Hz   ·   Rest '+c.rest.toFixed(2)+' Hz';
 el('play').textContent=c.label+' strike at '+Math.round(c.rad*100)+'% of the radius. The strike begins at 0.25 s.';
 p.src='data:audio/wav;base64,'+encoded(c);if(start)p.play();
}
p.ontimeupdate=()=>{let t=p.currentTime-.25,s=el('playhead');s.setAttribute('opacity',t<0||t>3.5?0:.9);s.setAttribute('transform','translate('+(53+144*t)+',0)')};
update(false);
</script></html>"""
(out/'gong-study.html').write_text(html.replace('DATA',json.dumps(clips)),encoding='utf-8')
