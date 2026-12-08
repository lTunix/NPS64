#!/usr/bin/env python3
"""Extract a bounded exterior X/Z hull from the public-domain N64 shell STL."""
from pathlib import Path
import struct
root=Path(__file__).resolve().parents[1]
b=(root/'assets/models/n64-shell-front.stl').read_bytes()
n=struct.unpack_from('<I',b,80)[0];assert len(b)==84+n*50
points=sorted({(round(x,5),round(z,5)) for i in range(n) for j in range(3)
               for x,y,z in [struct.unpack_from('<3f',b,84+50*i+12+12*j)]})
def cross(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
lo=[];hi=[]
for p in points:
 while len(lo)>1 and cross(lo[-2],lo[-1],p)<=1e-5:lo.pop()
 lo.append(p)
for p in reversed(points):
 while len(hi)>1 and cross(hi[-2],hi[-1],p)<=1e-5:hi.pop()
 hi.append(p)
hull=lo[:-1]+hi[:-1]
while len(hull)>48:
 i=min(range(len(hull)),key=lambda k:abs(cross(hull[k-1],hull[k],hull[(k+1)%len(hull)])))
 hull.pop(i)
width=max(p[0] for p in points)-min(p[0] for p in points)
cx=(max(p[0] for p in points)+min(p[0] for p in points))/2
cy=(max(p[1] for p in points)+min(p[1] for p in points))/2
s='/* Generated from jmsaltzman public-domain shell; see assets/models/NOTICE.txt. */\n#pragma once\n'
s+=f'#define NPS64_SHELL_POINTS {len(hull)}\nstatic const float nps64_shell_profile[NPS64_SHELL_POINTS][2]={{\n'
s+=''.join(f'    {{{(x-cx)*1.44/width:.7f}f,{(y-cy)*1.44/width:.7f}f}},\n' for x,y in hull)+'};\n'
(root/'src/cartridge_profile.h').write_text(s)
print(f'Converted {n} source triangles into {len(hull)} exterior profile points')
