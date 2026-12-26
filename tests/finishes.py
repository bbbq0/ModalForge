"""Check the 9-second finishes scene after exporting the two CSVs and WAV."""
import csv,wave
import numpy as np
from pathlib import Path
d=Path('build/test')
with (d/'finishes-roll.csv').open() as f:
    pts=[r for r in csv.DictReader(f) if r['a']=='hoop' and r['b']=='desk' and float(r['time_s'])<2.1]
ts=np.array([float(r['time_s']) for r in pts])
x=np.array([float(r['bx_m']) for r in pts])
slip=np.array([float(r['slip_m_s']) for r in pts])
assert x.min()<-1 and x.max()>.65
cross=ts[np.argmax(x>=0)]
assert np.median(slip)<.02
with (d/'finishes-contacts.csv').open() as f:
    rows=list(csv.DictReader(f))
assert all(r['body']!='gong' or r['other']!='desk' for r in rows)
assert not any(r['body']=='hoop' and r['other']=='desk' and r['sounding']=='1' and abs(float(r['time_s'])-cross)<.15 for r in rows)
print('Ring crosses at %.4f s without a new impact. Median slip %.5f m/s.'%(cross,np.median(slip)))
with wave.open('output/finishes.wav') as f:
    assert (f.getframerate(),f.getnchannels(),f.getnframes())==(48000,2,9*48000)
    y=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(float).reshape(5,-1)
    peaks=np.max(abs(y),axis=1)
    print('Setting peaks',peaks)
    assert np.all((peaks>100)&(peaks<32767))
print('PASS')
