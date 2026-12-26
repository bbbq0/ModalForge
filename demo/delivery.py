"""Create a smaller GitHub copy. The sound input is the original stereo mix."""
import json, sys, shutil, os, subprocess, wave
from pathlib import Path
import numpy as np
from PIL import Image

D=Path('build/film')
out=Path('output')
gallery=Path('docs/gallery')
ff=next(Path('build/video/imageio_ffmpeg/binaries').glob('ffmpeg*.exe'),None) or 'ffmpeg'
name='ModalForge-portrait'
master=out/(name+'.mp4')
compact=gallery/(name+'.mp4')
cues=json.loads((D/'cue.json').read_text())
def run(*args,**kw):return subprocess.run([str(ff),'-hide_banner','-loglevel','error','-y',*map(str,args)],check=True,**kw)
def encode():
    # Keep the same audio in both ears. Both encodes start with PCM.
    gallery.mkdir(exist_ok=True,parents=True)
    for k in (1,2):
        print('GitHub pass',k,flush=True)
        tail=['-an','-f','null',os.devnull] if k==1 else ['-map','0:v:0','-map','1:a:0','-c:a','aac','-b:a','224k','-ar','48000','-ac','2','-movflags','+faststart',compact]
        run('-i',master,'-i',D/'mix.wav','-vf','scale=720:1280:flags=lanczos,format=yuv420p',
           '-c:v','libx264','-b:v','530k','-pass',k,'-passlogfile',D/'web','-preset','fast','-threads','5',
           '-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',*tail)
    assert compact.stat().st_size<10_000_000,compact.stat().st_size
    shutil.copyfile(out/(name+'.srt'),gallery/(name+'.srt'))
    frame=Image.open(out/'ModalForge-poster.jpg')
    frame.resize((540,960),Image.Resampling.LANCZOS).save(gallery/'portrait.jpg',quality=92,optimize=True)
def check(path):
    def read(infile):
        return np.frombuffer(run('-i',infile,'-vn','-f','f32le','-acodec','pcm_f32le','-',stdout=subprocess.PIPE).stdout,'<f4').reshape(-1,2)
    ref=read(D/'mix.wav');pcm=read(path)
    assert len(ref)<=len(pcm)<len(ref)+1024 and np.isfinite(pcm).all()
    pcm=pcm[:len(ref)]
    assert len(ref)==sum(c['n'] for c in cues)*2000
    corr=np.sum(pcm*ref,0,dtype=float)/np.sqrt(np.sum(pcm*pcm,0,dtype=float)*np.sum(ref*ref,0,dtype=float))
    peak=np.max(abs(pcm))
    print(path,path.stat().st_size,'samples',len(pcm),'correlation',corr,'AAC peak',peak,flush=True)
    assert np.min(corr)>.985 and peak<1
    for c in cues:
        a=c['offset']*2000;b=a+c['n']*2000
        # Verify the timing and stereo identity of each individual cue.
        x=pcm[a:b];y=ref[a:b]
        similarity=np.sum(x*y,dtype=float)/np.sqrt(np.sum(x*x,dtype=float)*np.sum(y*y,dtype=float))
        assert similarity>.95,(c['name'],similarity)
        if c['name'] in ('stone','hide','counter'):
            first=round(c['start']*48000)
            raw=np.fromfile(D/(c['sound']+'.pcm'),'<i2').reshape(-1,2)[first:first+len(y)]
            assert len(raw)==len(y)
            # No boost, ducking or voice on the contact samples.
            assert np.array_equal(np.rint(y*32768).astype('<i2'),raw),c['name']
            delta=10*np.log10(np.sum(x*x,dtype=float)/np.sum(y*y,dtype=float))
            print(c['name'],'AAC gain error dB',round(delta,3))
            assert abs(delta)<.7
        if c['name']=='end':
            pitches=[]
            for j,note in enumerate([72,74,76,77,79,81,83,84]):
                first=7200+j*26400
                hit=x[first:first+18000]
                hz=int(np.argmax(abs(np.fft.rfft(hit,48000,axis=0)).max(axis=1)))
                assert abs(hz-440*2**((note-69)/12))<6,(note,hz)
                pitches.append(hz)
            print('Full octave Hz',pitches,flush=True)
        if c['name']=='orbit':
            ld=[]
            for t in (1.5,4.8,8.):
                i=round((t-c['start'])*48000)
                L,R=np.mean(x[i:i+9600]**2,0)
                ld.append(float(10*np.log10(L/R)))
            print('Gong L/R dB',np.round(ld,2),flush=True)
            assert ld[0]<-4 and ld[1]>4 and ld[2]<-4
    run('-xerror','-i',path,'-an','-f','null',os.devnull)
    data=path.read_bytes()
    assert 0<data.find(b'moov')<data.find(b'mdat')
    print('PASS',path.name,flush=True)
if __name__=='__main__':
    if '--verify-only' not in sys.argv:encode()
    for p in (master,compact):check(p)
