"""Closed unit-diameter solid. The header selects a smooth sphere collider."""
from math import sin, cos, pi
from pathlib import Path

segments, bands = 48, 24
lines = ['# ModalForge sphere v1','v 0 0 -0.5']
for j in range(1,bands):
    a=pi*(j/bands-.5)
    for i in range(segments):
        b=i*2*pi/segments
        lines.append(f'v {cos(b)*cos(a)/2:.10f} {sin(b)*cos(a)/2:.10f} {sin(a)/2:.10f}')
lines.append('v 0 0 0.5')
def node(i,j):
    if j==0: return 1
    if j==bands: return 2+segments*(bands-1)
    return 2+(j-1)*segments+i%segments
for j in range(bands):
    for i in range(segments):
        a,b,c,d=node(i,j),node(i+1,j),node(i+1,j+1),node(i,j+1)
        if j: lines.append(f'f {a} {b} {c}')
        if j<bands-1: lines.append(f'f {a} {c} {d}')
Path(__file__).with_name('ball.obj').write_text('\n'.join(lines)+'\n',encoding='ascii')
