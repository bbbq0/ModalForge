"""Frame-locked edit. Run from the ModalForge project root."""
from pathlib import Path
from functools import lru_cache
import numpy as np
import wave, math, sys, json

D=Path('build/film')
O=Path('output')
O.mkdir(exist_ok=True)
fps,rate,block=24,48000,2000
def read(p):
    with wave.open(str(p),'rb') as f:
        assert (f.getnchannels(),f.getframerate(),f.getsampwidth())==(2,rate,2)
        return np.frombuffer(f.readframes(f.getnframes()),'<i2').reshape(-1,2).astype(np.float32)/32768
def write(p,arr):
    with wave.open(str(p),'wb') as f:
        f.setparams((2,2,48000,0,'NONE',''))
        f.writeframes(np.round(arr*32767).clip(-32767,32767).astype('<i2').tobytes())

@lru_cache(None)
def source(s):
    if s.startswith('vo'):
        with open(D/'narration.json',encoding='utf-8-sig') as f: name=json.load(f)[s]
        x=read(D/'speech'/name)
        # Narration stays at the centre. Simulation channels are never folded.
        return np.repeat(x.mean(1)[:,None],2,axis=1)
    if s=='spin':return read(D/'spin-listen.wav')
    if s=='delta':return source('pair')-source('off')
    return np.fromfile(D/(s+'.pcm'),'<i2').reshape(-1,2).astype(np.float32)/32768

timeline=[]
subtitles=[]
def clip(name,num,sound,start=0,gain=1,pad=0,*,duration=None,voice=False,subs=(),fade=.04):
    n=num*block
    audio=np.zeros((n,2),np.float32)
    j=round(pad*rate)
    src=source(sound)
    sample=round(start*rate)
    m=min(n-j,len(src)-sample,round(duration*rate) if duration else n)
    assert m>0,name
    x=src[sample:sample+m].copy()
    if name=='roll':
        gain=np.interp(np.arange(m)/rate,[0,.2,.55,1,1.6,2.4,3.1,3.9],[7,7,9,24,56,55,66,85])[:,None]
    if name=='wobble':
        gain=np.interp(np.arange(m)/rate,[0,.44,.75,1.65,2.75,3.4,3.9,4.05,5.5],[.52,.52,1.8,4,4,1.6,.62,.50,.5])[:,None]
    x*=gain
    nf=min(round(fade*rate),m//3)
    x[-nf:]*=(np.cos(np.linspace(0,np.pi/2,nf))**2)[:,None]
    ns=min(400,nf)
    x[:ns]*=np.linspace(0,1,ns)[:,None]
    audio[j:j+m]=x
    offset=sum(a['n'] for a in timeline)
    for a,b,line in subs:subtitles.append((offset/fps+a,offset/fps+b,line))
    assert np.max(abs(audio))<.98,(name,np.max(abs(audio)))
    timeline.append(dict(name=name,n=num,voice=voice,offset=offset,pad=pad,start=start,sound=sound,audio=audio,subs=subs))
def vo(name,n,sound,start,subs,gain=4.7):
    clip(name,n,sound,start,gain,voice=True,subs=subs)
vo('open',142,'vo0',0,[(.22,1.65,'Put on headphones.'),(1.83,3.96,'ModalForge turns a 3D model'),(3.96,5.75,'into something you can play.')])
clip('gong',100,'gong',gain=.67,fade=.40)
vo('fork',148,'vo0',6.43,[(.25,3.20,'This brass fork bends|in several ways.'),(3.48,6.03,'Listen to two of its|vibration modes.')])
for i,n in enumerate(('mode1','mode2','top','side')):
    clip(n,42,'modes/stereo',i*1.5,1.15,pad=1/6,duration=1.5)
vo('texture',136,'vo0',13.18,[(.25,2.10,'Now drag the same bar'),(2.10,3.63,'across polished stone,'),(3.68,5.43,'then rough leather.')])
# Simulator levels for both desk finishes. Only the on-screen trace is scaled.
for s in ('stone','hide'):clip(s,56,s,start=.08)
vo('fall',68,'vo1',.10,[(.20,2.72,'Hear how the bounces|get closer together.')])
clip('bounce',50,'bounce',gain=4.22)
clip('counter',60,'counter')
vo('rim',59,'vo1',3.56,[(.3,2.34,'Then follow the rim|of the plate.')])
clip('wobble',132,'spin',fade=.19)
clip('roll',101,'marble',pad=1/6,fade=.24)
vo('impact',175,'vo1',6.49,[(.29,1.98,'When these bars collide,'),(1.98,3.24,'both accelerate.'),(3.54,5.41,'Listen for the extra tick,'),(5.51,7.05,'then hear it on its own.')])
for s,name in [('off','off'),('pair','on'),('delta','delta')]:
    # First airborne contact only. Leave a tail of silence clear of the desk.
    for rep in [0,1]:clip(name+str(rep),27,s,start=0,gain=2.0,pad=.22,duration=.30,fade=.035)
vo('around',43,'vo1',14.30,[(.21,1.68,'The gong stays here.')])
vo('walk',58,'vo1',17.33,[(.19,2.33,'We’re moving around the table.')])
clip('orbit',214,'orbit',start=1.08,gain=2.3,fade=.33)
vo('rooms',184,'vo3',0,[(.22,1.47,'One wooden key.'),(1.55,3.63,'First, with the room switched off.'),(3.79,5.24,'Then, in a castle.'),(5.46,7.57,'And finally, in a cave.')],5.6)
for s in ('dry','castle','cave'):clip(s,79,s,gain=1.52,pad=.04,fade=.07)
# All eight bars, plus the full decay after C6. No speech over the scale.
clip('end',138,'rack',gain=8.50,fade=.22)
def srt_time(t):
    m=round(t*1000)
    return f'{m//3600000:02}:{(m//60000)%60:02}:{(m//1000)%60:02},{m%1000:03}'
def export():
    for x in timeline:print('%6.2f %-10s  peak %5.1f  rms %5.1f'%(x['offset']/fps,x['name'],20*np.log10(abs(x['audio']).max()),10*np.log10(np.mean(x['audio']**2))))
    y=np.concatenate([x['audio'] for x in timeline])
    write(D/'mix.wav',y)
    print('Seconds',len(y)/rate)
    (O/'ModalForge-portrait.srt').write_text('\n'.join(f'{i+1}\n{srt_time(a)} --> {srt_time(b)}\n{s.replace("|",chr(10))}\n' for i,(a,b,s) in enumerate(subtitles)),encoding='utf-8')
    (D/'cue.json').write_text(json.dumps([{k:v for k,v in item.items() if k!='audio'} for item in timeline],indent=1))
if __name__=='__main__':export()
