"""Compare matched center hits on the 56 cm and 100 cm bronze shells."""
from pathlib import Path
import subprocess,sys,wave
import numpy as np

out=Path("output")
out.mkdir(exist_ok=True)
sounds=[]
peaks=[]
for name,duration in [('small-soft',6),('tam-tam',6)]:
    scene=Path("examples/tam-tam.scene")
    path=scene
    dest=out
    if name=='small-soft':
        dest=Path('build/test')
        dest.mkdir(exist_ok=True,parents=True)
        path=dest/'small-soft.scene'
        path.write_text(scene.read_text().replace('tam-tam.shell Bronze 1.00','../../examples/bronze.shell Bronze 0.56'))
    wav=dest/(name+'.wav')
    if '--reuse' not in sys.argv or not wav.exists():
        subprocess.run(['build/Release/ForgeScene.exe',path,'--dry','--render',wav],check=True)
    with wave.open(str(wav)) as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(48000,2,2,48000*duration)
        y=np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float).reshape(-1,2)
    assert abs(y[:12000]).max()==0 and 500<abs(y).max()<32760
    assert np.std(y[-12000:])<np.std(y[13000:25000])
    sounds.append(y[:192000])
    # Dominant radiated frequency in a 2 second window after the onset.
    spec=np.sum(abs(np.fft.rfft(y[14400:110400]*np.hanning(96000)[:,None],n=480000,axis=0))**2,axis=1)
    peak=spec.argmax()/10
    peaks.append(peak)
    print(name,'strongest peak',peak,'Hz, peak amplitude',abs(y).max(),'RMS',round(np.std(y[13000:61000]),1))
assert 20<min(peaks) and max(peaks)<2000
joined=np.vstack(sounds)
with wave.open(str(out/'gong-size-comparison.wav'),'wb') as w:
    w.setparams((2,2,48000,0,'NONE',''))
    w.writeframes(np.rint(joined*25000/np.max(abs(joined))).astype('<i2').tobytes())
print('PASS')
