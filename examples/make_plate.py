"""Build the closed dinner plate OBJ by revolving a millimetre section around Z."""
import math
from pathlib import Path

# Start at the center of the well, follow the lip and return via the foot.
profile = [(0,15),(55,15),(75,15),(81,15),(86,15.25),(91,16.0),
 (96,17.4),(101,19.3),(106,21.7),(111,24.5),(116,27.4),
 (121,30.2),(126,32.5),(131,34.2),(135.5,35),(137,34.96),
 (138.5,34.4),(139.6,33.0),(140,31.2),(139.6,29.6),(138.4,28.1),
 (136.6,27.1),(132,26.25),(127,24.8),(122,22.35),(117,19.55),
 (112,16.55),(107,13.7),(102,11.05),(97,8.85),(92,7.05),(87,5.9),
 (83,5.45),(81.5,5.05),(80.5,4.2),(80,1.1),(79.2,.22),(78.4,0),
 (73.2,0),(72.4,.22),(71.8,1.1),(71.3,3.8),(70,4.8),(68,5),(0,5)]
N=128
out=['# ModalForge dinner plate v1. Metres, Z up.']
rings=[]
for r,z in profile:
    out.append(f'# section_mm {r} {z}')
idx=1
for r,z in profile:
    ring=[]
    for j in range(N if r else 1):
        a=2*math.pi*j/N
        out.append(f'v {r*math.cos(a)/1000:.10f} {r*math.sin(a)/1000:.10f} {z/1000:.10f}')
        ring.append(idx)
        idx+=1
    rings.append(ring if r else ring*N)
for a,b in zip(rings,rings[1:]):
    for j in range(N):
        k=(j+1)%N
        corners=list(dict.fromkeys([a[j],b[j],b[k],a[k]]))
        out.append('f '+' '.join(map(str,corners)))
Path(__file__).with_name('plate.obj').write_text('\n'.join(out)+'\n',encoding='ascii')
