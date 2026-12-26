"""Prepare the MIT Media Lab compact KEMAR set for the 48 kHz renderer."""
from pathlib import Path
import numpy as np
import wave, io, re, struct, zipfile, hashlib
root=Path(__file__).resolve().parent
source=root/'compact.zip'
assert hashlib.sha256(source.read_bytes()).hexdigest()=='0bcd69f8e8760cf8eacff4a89594ceca7d44fb94f28ecf0bf19970003bbfb3e0'
# 32-lobe Hann-windowed sinc, zero beyond the measured interval.
d=np.arange(144)[:,None]*44100/48000-np.arange(128)[None,:]
w=np.sinc(d)*np.where(abs(d)<32,.5+.5*np.cos(np.pi*d/32),0)*44100/48000
rows=[]
with zipfile.ZipFile(source) as z:
    for path in sorted(z.namelist()):
        match=re.search(r'H(-?\d+)e(\d+)a.wav$',path)
        if not match:continue
        elev,az=map(int,match.groups())
        with wave.open(io.BytesIO(z.read(path))) as f:
            assert f.getparams()[:4]==(2,2,44100,128)
            x=np.frombuffer(f.readframes(128),'<i2').reshape(-1,2)/32768.
        h=w@x
        a,e=np.deg2rad([az,elev])
        v=[np.cos(e)*np.sin(a),np.cos(e)*np.cos(a),np.sin(e)]
        rows.append(np.r_[v,h.T.ravel()])
        if az not in (0,180):rows.append(np.r_[[-v[0],v[1],v[2]],h.T[::-1].ravel()])
data=np.array(rows,dtype='<f4')
assert data.shape[1]==291 and np.isfinite(data).all()
with (root/'kemar48.bin').open('wb') as f:
    f.write(struct.pack('<4sIII',b'MFK1',len(data),144,48000))
    f.write(data.tobytes())
print(data.shape)
