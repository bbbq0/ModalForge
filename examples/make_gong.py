"""Watertight 560 mm flat gong. Local +Z faces the player after a 90 degree roll."""
import math
from pathlib import Path
n=160
lines=['# ModalForge flat gong v1']
for z in (0,.0036):
    for j in range(n):
        a=j*2*math.pi/n
        lines.append(f'v {.28*math.cos(a):.9f} {.28*math.sin(a):.9f} {z}')
lines+=['v 0 0 0','v 0 0 .0036']
for i in range(1,n+1):
    j=i%n+1
    lines.extend([f'f {2*n+1} {j} {i}',f'f {2*n+2} {i+n} {j+n}',f'f {i} {j} {j+n} {i+n}'])
Path(__file__).with_name('gong.obj').write_text('\n'.join(lines)+'\n')
