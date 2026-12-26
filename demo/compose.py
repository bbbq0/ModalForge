"""Portrait motion graphics, composed on native 9:16 Direct3D captures."""
from edit import *
from PIL import Image,ImageDraw,ImageFont,ImageFilter
import subprocess,os
W,H=1080,1920
mint='#7AF5D9';gold='#FFCB78';white='#FFFAEE';muted='#C3D2D2';ink='#07151B';steel='#57757A'
duration=sum(c['n'] for c in timeline)
rack_notes=[(float(a[1]),a[3]) for line in (D/'rack.scene').read_text().splitlines()
            if (a:=line.split()) and a[0]=='at' and a[2]=='impulse']
assert len(rack_notes)==8
def sat(v):return min(1.,max(0.,v))
def ease(t):return sat(t)**2*(3-2*sat(t))
def blend(a,b,t):return a+(b-a)*t
@lru_cache(None)
def font(k,n):
    files=dict(big='georgia.ttf',it='georgiai.ttf',mono='consola.ttf',eq='cambria.ttc',reg='segoeui.ttf',bold='seguisb.ttf',heavy='segoeuib.ttf',sym='seguisym.ttf')
    return ImageFont.truetype('C:/Windows/Fonts/'+files[k],n)
def text(x,y,s,size=40,fill=white,f='bold',anchor='lm',width=None):
    face=font(f,size)
    if width and face.getlength(s)>width:face=font(f,int(size*width/face.getlength(s)))
    pen.text((int(x),int(y)),s,font=face,fill=fill,anchor=anchor)
def line(a,b,fill=mint,w=3):pen.line((a,b),fill,width=w)
def dot(x,y,r,c):pen.ellipse((x-r,y-r,x+r,y+r),fill=c)
def ring(x,y,r,c,w=3):pen.ellipse((x-r,y-r,x+r,y+r),outline=c,width=w)
def rect(x,y,w,h,c,r=0,edge=None):pen.rounded_rectangle((x,y,x+w,y+h),r,fill=c,outline=edge,width=2)
def waveicon(x,y,sz=1,col=mint):
    for i,h in enumerate((12,23,16,28,19)):
        a=x+i*11*sz;rect(a,y-h*sz,5*sz,2*h*sz,col,2)
def headphones(x,y):
    pen.arc((x-22,y-22,x+22,y+22),180,360,mint,5)
    for s in [-1,1]:rect(x+s*19-5,y-1,10,20,mint,4)
def key(x,y,label):
    w=max(68,round(font('mono',32).getlength(label))+35)
    rect(x,y-28,w,56,'#12282E',11,steel)
    text(x+w/2,y-1,label,33,white,'mono','mm')
    return x+w+20
def callout(x,y,t,limit=.42):
    if t<0 or t>=limit:return
    a=1-t/limit
    ring(x,y,20+66*(1-a)**.62,gold,max(2,int(a*9)))
    dot(x,y,int(9*a)+3,gold)
def arrow(x,y,a,length,colour):
    c=math.cos(a);s=math.sin(a)
    X=x+c*length;Y=y+s*length
    line((x,y),(X,Y),colour,5)
    for q in (-1,1):line((X,Y),(X-c*20+q*s*12,Y-s*20-q*c*12),colour,5)
def choices(titles,selected,y=1472):
    cell=936/len(titles)
    for i,title in enumerate(titles):
        here=i==selected
        rect(72+i*cell,y-47,cell-10,94,mint if here else '#12242A',13)
        text(72+i*cell+(cell-10)/2,y-3,title,38,ink if here else muted,'heavy' if here else 'bold','mm',cell-45)
def toggle(x,y,label,on):
    rect(x,y-31,105,62,mint if on else steel,31)
    dot(x+(74 if on else 31),y,24,ink if on else white)
    text(x+132,y-2,label,42,mint if on else muted,'bold')
@lru_cache(None)
def buf(s):return np.memmap(D/(s+'.bgra'),np.uint8,'r').reshape(-1,H,W,4)
@lru_cache(None)
def track(s):return np.loadtxt(D/(s+'.csv'),delimiter=',',ndmin=2)
@lru_cache(None)
def hits(s):return np.loadtxt(D/(s+'.hits'),delimiter=',',ndmin=2)
def get(s,t):
    global row,idx
    idx=max(0,min(len(buf(s))-1,round(t*fps)))
    row=track(s)[idx]
    return Image.frombytes('RGB',(W,H),buf(s)[idx].tobytes(),'raw','BGRX')
def punch(img,scale=1,cy=.5,cx=.5):
    if scale==1:return img
    w=round(W/scale);h=round(H/scale);x=round(cx*(W-w));y=round(cy*(H-h))
    return img.resize((W,H),Image.Resampling.BILINEAR,box=(x,y,x+w,y+h))
def shadeMask(stops):
    return Image.fromarray(np.interp(np.arange(H),*zip(*stops)).astype('uint8').reshape(-1,1)).resize((W,H))
black=Image.new('RGB',(W,H),'#020D12')
shade=shadeMask([(0,246),(180,220),(370,173),(585,0),(1200,0),(1390,140),(1510,216),(1700,240),(1919,253)])
shallow=shadeMask([(0,250),(172,219),(357,191),(510,35),(650,0),(1180,0),(1370,90),(1530,190),(1640,235),(1919,254)])
def heading(label,number,chapter):
    waveicon(72,117,.84)
    text(135,114,'ModalForge',39,white,'heavy')
    text(1006,115,('%02d   /   07     %s'%(number,chapter.upper())),30,mint,'mono','rm')
    line((72,175),(1008,175),'#46706D',2)
    text(67,269,label,94,white,'big','lm',938)
def caption(c,t):
    for a,b,phrase in c['subs']:
        if a<=t<b:
            parts=phrase.split('|')
            for i,p in enumerate(parts):
                text(540,1580+(i-(len(parts)-1)*.5)*70,p,54,white,'bold','mm',943)
def notes(line1,line2,control='',y=1418):
    left=key(72,y,control) if control else 72
    text(left,y,line1,42,white,'bold','lm',1004-left)
    text(72,y+80,line2,36,muted,'reg','lm',949)
def trace(v,cursor,y=1684,label=None,colour=mint,log=False,maxamp=None):
    xx=np.max(abs(v),axis=1)
    count=186
    b=len(xx)//count
    peak=xx[:count*b].reshape(count,b).max(axis=1)
    xref=maxamp if maxamp else max(.00001,float(peak.max()))
    vals=np.clip(peak/xref,0,1)
    if log:vals=np.maximum(0,1+20*np.log10(vals+1.e-7)/66)
    else:vals=vals**.52
    line((74,y),(1004,y),steel,2)
    for k,val in enumerate(vals):
        x=75+5*k;h=max(2,round(val*60))
        line((x,y-h),(x,y+h),colour if k/count<cursor else '#526D72',3)
    x=75+round(925*sat(cursor))
    line((x,y-68),(x,y+68),white,3)
    if label:text(72,y-105,label,29,muted,'mono')
def timer(c,f):
    now=(c['offset']+f)/fps
    x=int(936*now*fps/duration)
    line((72,1822),(1008,1822),'#294348',4)
    line((72,1822),(72+x,1822),mint,4)
def stereo(c,f):
    xv=c['audio'];q=xv[max(0,(f-2)*block):(f+1)*block]
    lev=20*np.log10(np.mean(q*q,axis=0)**.5+1e-8)
    for j in range(2):
        x=74+494*j
        text(x,1664,'L' if j==0 else 'R',32,white,'mono')
        for i in range(32):
            col=(mint if j==0 else gold) if (lev[j]+53)*32/42>i else '#29444A'
            rect(x+40+12*i,1644,8,40,col,2)
        text(x,1736,'LEFT EAR' if j==0 else 'RIGHT EAR',28,muted,'mono')
def scope(x,y,xx,yy,s):
    # Track projected contact, including when the rim travels away.
    line((x,y),(xx,yy),gold,3);dot(x,y,9,gold)
    text(xx+14,yy,s,31,white,'bold')
def mode_panel(mode,f):
    pic=Image.new('RGB',(W,H),'#10161A')
    j=mode*36+max(0,min(35,f-4))
    original=Image.open(D/'modes'/('frame-%04d.png'%j)).convert('RGB')
    def paste(bounds,y,w):
        a=original.crop(tuple(2*j for j in bounds))
        pic.paste(a.resize((w,round(a.height*w/a.width)),Image.Resampling.LANCZOS),((1080-w)//2,y))
    paste((115,155,695,450),482,1080)
    paste((32,592,771,769),1110,960)
    return pic
def bg(c,f,t,q):
    s=c['name']
    if s=='open':return get('workshop',t)
    if s=='end':return get('rack',t)
    if s=='fork':return get('fork',3.9*q)
    if s in ('mode1','mode2','top','side'):return mode_panel(['mode1','mode2','top','side'].index(s),f)
    if s=='texture':
        a=get('stone',1.08);b=get('hide',1.08)
        img=Image.new('RGB',(W,H))
        img.paste(a.crop((270,0,810,H)),(0,0))
        img.paste(b.crop((270,0,810,H)),(540,0))
        return punch(img,1+.09*ease(q))
    if s=='fall':return punch(get('bounce',.19),1.48+.24*ease(q),.42)
    if s=='rim':return punch(get('spin',.665),1+.20*(1-ease(q)),.48)
    if s=='wobble':return get('spin',t)
    if s=='roll':return get('marble',max(0,t-c['pad']))
    if s=='impact':return punch(get('pair',.125),1.03+.27*ease(q),.45,.60)
    if s.startswith(('on','off','delta')):
        return get('pair',min(.29,max(0,t-c['pad'])))
    if s=='around':return get('orbit',2.97+.26*q)
    if s=='walk':return get('orbit',3.23-2.14*ease(q))
    if s=='rooms':
        if t<1.55:return get('rack',2*t)
        return get('dry' if t<3.6 else 'castle' if t<5.35 else 'cave',t-1.55 if t<3.6 else t-3.6 if t<5.35 else t-5.35)
    return get(s,t+c['start']-c['pad'])
def paint(c,f):
    global pen
    s=c['name'];t=f/fps;q=f/(c['n']-1)
    img=bg(c,f,t,q)
    modes=s in ('mode1','mode2','top','side')
    img=Image.composite(black,img,shallow if modes or s in ('bounce','stone','hide') else shade)
    pen=ImageDraw.Draw(img)
    common=True
    if s in ['open','end']:
        waveicon(78,147,1.03)
        text(161,142,'PHYSICS  /  SOUND',32,mint,'mono')
        text(70,302,'ModalForge',165,white,'big','lm',940)
        title='Real-time sound from 3D objects' if s=='open' else 'Full octave in the castle chamber'
        text(79,452,title,50,white if s=='open' else mint,'reg','lm',920)
        if s=='open':
            rect(325,1344,430,104,ink,48)
            headphones(380,1396)
            text(426,1394,'HEADPHONES',37,mint,'mono')
        else:
            # Use actual projected centres and scheduled impulses for all keys.
            for j,(onset,note) in enumerate(rack_notes):
                age=t-onset
                x,y=row[2+j*2:4+j*2]
                callout(x,y,age,.40)
                active=0<=age<.55
                rect(x-37,1245,74,64,gold if active else ink,12)
                text(x,1276,note,38,ink if active else muted,'heavy' if active else 'mono','mm')
            text(540,1455,'Try the workshop',72,white,'big','mm')
            text(540,1576,'github.com/bbbq0/ModalForge',46,mint,'mono','mm')
            text(540,1709,'C++    /    BULLET    /    48 kHz STEREO',29,muted,'mono','mm')
        common=False
    elif s=='gong':
        heading('A single strike',1,'Tap')
        text(73,384,'Bronze gong   /   1.00 m',41,mint)
        callout(row[2],row[3],t-.25)
        notes('Strike the centre','A 2.6 N·s impulse excites the curved shell.','Right-click')
    elif s=='fork':
        heading('One brass fork',2,'Modes')
        text(74,377,'432 mm    /    1,312 finite elements',40,mint)
        x=key(72,1345,'M')
        text(x,1345,'Eigenmode inspector',42,white)
        text(1006,1340,'Kφ = ω²Mφ',57,gold,'eq','rm')
    elif modes:
        j=['mode1','mode2','top','side'].index(s)
        heading(['Mode one','Mode two','Tap from above','Tap from the side'][j],2,'Modes')
        text(74,377,['257.7 Hz','306.8 Hz','Vertical impulse','Lateral impulse'][j],46,mint)
        text(1007,378,'SOLO' if j<2 else 'ALL MODES',32,gold,'mono','rm')
        text(540,1050,'SLOW MOTION   /   ORIGINAL PITCH',31,muted,'mono','mm')
        text(74,1467,'Kφ = ω²Mφ',63,white,'eq')
        text(1006,1470,'40 MODES',30,mint,'mono','rm')
    elif s=='texture':
        heading('Feel the surface',3,'Drag')
        text(74,381,'Aluminum   /   69 cm stroke',40,mint)
        line((540,562),(540,1320),white,2)
        for x,label in [(270,'STONE'),(810,'LEATHER')]:
            rect(x-119,716,238,76,ink,14)
            text(x,752,label,35,white,'mono','mm')
        text(540,1354,'P = max(0, −Fₜ · vₛ)',59,gold,'eq','mm')
    elif s in ('stone','hide'):
        heading('Polished stone' if s=='stone' else 'Rough leather',3,'Drag')
        text(74,375,'Shift + drag    /    app volume',39,mint)
        x,y=row[2:4]
        if .4<t+.08<1.9:
            ring(x,y,28,white,4);dot(x,y,10,gold)
            line((960,579),(960,1488),steel,3);line((960,1488),(960,y),gold,5);dot(960,y,11,white)
        trace(c['audio'],q,1680,'SLIDING FRICTION    /    dB',log=True,maxamp=.016)
        common=False
    elif s in ('fall','bounce'):
        heading('Glass on stone',4,'Contact')
        if s=='fall':
            text(74,380,'30 mm marble    /    35 g',38,mint)
            text(540,1340,'Release height    38 cm',44,gold,'bold','mm')
        else:
            j=0
            for k in hits('bounce'):
                if t>=k[0]/240:j+=1
                callout(k[3],k[4],t-k[0]/240,.19)
            notes('Bounce  %02d'%j,'Each mark below is a contact impulse.')
            for k in hits('bounce'):
                x=75+923*k[0]/240/2.07
                line((x,1724),(x,1675-92*math.sqrt(k[5]/.171)),mint if t>=k[0]/240 else steel,6)
            line((74,1724),(1006,1724),muted,2)
            common=False
    elif s=='counter':
        heading('A rolling marble',4,'Roll')
        text(74,383,'Glass on stone    /    app volume',40,mint)
        path=track('counter')[:idx+1]
        x,y=row[2:4]
        for k,w in enumerate(path[::2]):
            if math.hypot(w[2]-x,w[3]-y)>60:dot(w[2],w[3],5,gold)
        notes('Rolling without a drop','The moving load bends the stone slab.')
        trace(c['audio'],q,1680,'NORMAL CONTACT    /    dB',log=True,maxamp=.016)
        common=False
    elif s in ('rim','wobble'):
        heading('A spinning plate',4,'Contact')
        text(74,383,'Ceramic   /   280 mm',40,mint)
        if s=='wobble':
            path=track('spin')[max(0,idx-9):idx+1]
            if t<4.655:
                for k,p in enumerate(path):
                    if p[-1]>0:dot(p[-3],p[-2],3+k*.76,gold)
                if row[-1]>0:
                    ring(row[-3],row[-2],22,ink,6);ring(row[-3],row[-2],20,gold,4)
            dot(84,1452,10,gold)
            text(114,1450,'Rim contact' if t<4.655 else 'Resting on the foot ring',42,white)
    elif s=='roll':
        heading('Inside the dish',4,'Roll')
        text(74,383,'Glass on ceramic',40,mint)
        p=track('marble')[max(0,idx-22):idx+1]
        for k,w in enumerate(p[:-4]):dot(w[4],w[5],2+k*.32,'#167881')
        notes('Rolling contact','The moving load excites the dish.','O')
    elif s=='impact':
        heading('The first 20 ms',5,'Impact')
        text(74,383,'Wood meets aluminum',40,mint)
        sc=1.03+.27*ease(q);x=648+(638-648)*sc;y=864+(896-864)*sc
        if t>1.1:
            ring(x,y,22,gold,5)
            for a,col in [(1.34,gold),(-1.80,mint)]:
                arrow(x+32*math.cos(a),y+32*math.sin(a),a,110*ease((t-1.1)*2),col)
        rect(209,1252,662,201,ink,16)
        text(540,1321,'Δv = J / m',77,gold,'eq','mm')
        text(540,1400,'OPPOSITE IMPULSES',30,muted,'mono','mm')
        if t>2.9:
            n=int(ease((t-2.9)*2)*200)
            rect(82,533,915,138,ink,14)
            text(108,602,'PULSE',30,gold,'mono')
            p=source('delta')[6400:6900,0]
            p=p/(abs(p).max()+1.e-6)
            line((240,602),(970,602),steel,2)
            linepoints=[(242+3.6*k,602+58*p[int(2.49*k)]) for k in range(n)]
            if n>2:pen.line(linepoints,gold,width=4)
    elif s.startswith(('off','on','delta')):
        k=['off','pair','delta'].index(c['sound'])
        heading('Acceleration noise',5,'Impact')
        if k<2:
            x=key(73,394,'U');toggle(x,394,'On' if k else 'Off',k==1)
        else:text(72,390,'Difference only',44,gold)
        text(1002,394,'REPLAY 0'+str(int(s[-1])+1),30,muted,'mono','rm')
        callout(638,892,t-.349,.26)
        choices(['Off','On','On − Off'],k,1435)
        trace(c['audio'][int(.349*rate):int(.369*rate)],sat((t-.349)*2),1685,'FIRST 20 ms    /    EXPANDED VIEW',gold if k==2 else mint,maxamp=.48)
        common=False
    elif s in ('around','walk','orbit'):
        heading('Walk around it',6,'3D sound')
        text(74,380,'Measured KEMAR head filters',40,mint)
        if s=='orbit':
            a=row[1];x=blend(124,956,(a+45)/90)
            for event in (1.48,4.8,8.0):callout(row[2],row[3],t+1.08-event)
            text(540,1408,'Listener position',39,white,'bold','mm')
            line((124,1496),(956,1496),steel,4)
            for x0 in (124,540,956):line((x0,1487),(x0,1505),muted,3)
            dot(x,1496,17,mint)
            for x0,word in [(124,'−45°'),(540,'0°'),(956,'+45°')]:text(x0,1550,word,32,muted,'mono','mm')
            stereo(c,f)
        else:
            x=key(72,1390,'←  →')
            text(x,1390,'Orbit the table',41,white)
        common=False
    elif s=='rooms':
        heading('Hear the room',7,'Space')
        text(74,380,'Xylophone     /     C5     /     523 Hz',39,mint)
        choices(['Dry','Castle','Cave'],(-1 if t<1.55 else 0 if t<3.6 else 1 if t<5.35 else 2),1346)
    elif s in ('dry','castle','cave'):
        k=['dry','castle','cave'].index(s)
        heading(['Direct sound','Castle chamber','Limestone cave'][k],7,'Space')
        x=key(74,383,['T','B','L'][k])
        text(x,381,['Reflections off','4.2 × 3.8 × 2.8 m','12 × 9 × 6 m'][k],40,mint)
        callout(row[2],row[3],t-.19)
        choices(['Dry','Castle','Cave'],k,1430)
        trace(c['audio'],q,1686,'DECAY    /    SAME STRIKE AND GAIN',log=True,maxamp=.64)
        common=False
    if common and not c['voice']:trace(c['audio'],q)
    caption(c,t)
    if s!='end':timer(c,f)
    # Fade through deep blue only between subjects, never on the transient.
    if s not in ('mode2','top','side','off1','on1','delta1','walk'):
        opacity=min(1.,.23+f/5)
        if s=='open':opacity=.25+.75*ease(f/10)
        if opacity<1:img=Image.blend(black,img,opacity)
    if s=='end' and q>.83:img=Image.blend(img,black,ease((q-.83)/.17))
    return img

def preview():
    from PIL import ImageOps
    shots=[]
    for i,c in enumerate(timeline):
        f=min(c['n']-1,round(c['n']*.5))
        if c['name']=='roll':f=53
        a=paint(c,f)
        a.thumbnail((270,480))
        shots.append(a)
    for i in range(0,len(shots),12):
        group=shots[i:i+12];im=Image.new('RGB',(1080,480*math.ceil(len(group)/4)),ink)
        for j,a in enumerate(group):im.paste(a,((j%4)*270,(j//4)*480))
        im.save(D/('sheet%d.jpg'%(i//12)),quality=95)
def movie():
    ff=next(Path('build/video/imageio_ffmpeg/binaries').glob('ffmpeg*.exe'),None) or 'ffmpeg'
    args=[str(ff),'-hide_banner','-loglevel','error','-y','-f','rawvideo','-s','1080x1920','-pixel_format','rgb24','-r','24','-i','-','-i',str(D/'mix.wav'),'-c:v','libx264','-preset','veryfast','-threads','5','-crf','16','-maxrate','7200k','-bufsize','14000k','-vf','scale=out_color_matrix=bt709,format=yuv420p','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709','-c:a','aac','-b:a','320k','-ar','48000','-movflags','+faststart','-metadata','title=ModalForge | Sound from 3D objects',str(O/'ModalForge-portrait.mp4')]
    with subprocess.Popen(args,stdin=subprocess.PIPE) as enc:
        for c in timeline:
            print(c['name'],c['offset'],flush=True)
            for f in range(c['n']):
                a=paint(c,f)
                if c['name']=='open' and f==26:a.save(O/'ModalForge-poster.jpg',quality=94)
                enc.stdin.write(a.tobytes())
        enc.stdin.close()
        if enc.wait():raise RuntimeError('ffmpeg failed')
if __name__=='__main__':
    if '--preview' in sys.argv:preview()
    else:movie()
