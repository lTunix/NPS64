#!/usr/bin/env python3
"""Compile a privately downloaded console model; never redistribute its source pack."""
import struct,zlib
from pathlib import Path
import argparse
ap=argparse.ArgumentParser(description='Bake a locally obtained Dorran N64 FBX into the NPS64 runtime mesh.')
ap.add_argument('source',type=Path)
ap.add_argument('--output',type=Path,default=Path('src/console_mesh.h'))
args=ap.parse_args()
b=args.source.read_bytes()
if not b.startswith(b'Kaydara FBX Binary') or struct.unpack_from('<I',b,23)[0]!=7400:
 raise ValueError('Expected binary FBX 7400')
def node(pos):
 end,n,pl=struct.unpack_from('<III',b,pos);ln=b[pos+12];name=b[pos+13:pos+13+ln].decode();p=pos+13+ln;v=[]
 for _ in range(n):
  t=chr(b[p]);p+=1
  if t in 'YCFDIL':
   fmt={'Y':'h','C':'?','F':'f','D':'d','I':'i','L':'q'}[t];v.append(struct.unpack_from('<'+fmt,b,p)[0]);p+=struct.calcsize(fmt)
  elif t in 'SR':
   sz=struct.unpack_from('<I',b,p)[0];p+=4;v.append(b[p:p+sz].decode(errors='replace') if t=='S' else b[p:p+sz]);p+=sz
  else:
   sz,enc,nb=struct.unpack_from('<III',b,p);p+=12;raw=b[p:p+nb];p+=nb
   if enc:raw=zlib.decompress(raw)
   v.append(struct.unpack('<'+str(sz)+{'f':'f','d':'d','l':'q','i':'i','b':'?','c':'b'}[t],raw))
 children=[]
 while p+13<end and any(b[p:p+13]):
  c,p=node(p);children.append(c)
 return (name,v,children),end
nodes=[];p=27
while any(b[p:p+13]):n,p=node(p);nodes.append(n)
import math,io
from PIL import Image
obj=next(c for n,v,c in nodes if n=='Objects'); cons=next(c for n,v,c in nodes if n=='Connections')
def child(n,key):return next((v for k,v,c in n[2] if k==key),None)

texture=Image.open(io.BytesIO(next(child(n,'Content')[0] for n in obj if n[0]=='Video'))).convert('RGB')
texture=texture.resize((512,512),Image.Resampling.NEAREST)
models={n[1][0]:n for n in obj if n[0]=='Model'};links={v[1]:v[2] for k,v,c in cons if v[0]=='OO'}
def triangulate(poly):
 # Ear clipping in the polygon's dominant plane, preserving source winding.
 n=[sum((a[(k+1)%3]-b[(k+1)%3])*(a[(k+2)%3]+b[(k+2)%3]) for a,b in zip(poly,poly[1:]+poly[:1])) for k in range(3)]
 axis=max(range(3),key=lambda k:abs(n[k]));axes=[k for k in range(3) if k!=axis];p=[(v[axes[0]],v[axes[1]]) for v in poly]
 def cross(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
 sign=1 if sum(a[0]*b[1]-b[0]*a[1] for a,b in zip(p,p[1:]+p[:1]))>0 else -1
 ids=list(range(len(p)));out=[]
 while len(ids)>3:
  for j,b in enumerate(ids):
   a=ids[j-1];c=ids[(j+1)%len(ids)]
   if sign*cross(p[a],p[b],p[c])<1e-10:continue
   if any(all(sign*cross(p[x],p[y],p[t])>=-1e-10 for x,y in [(a,b),(b,c),(c,a)]) for t in ids if t not in (a,b,c)):continue
   out.append((a,b,c));ids.pop(j);break
  else:
   # Remove collinear points, common in the author's port rings.
   for j,b in enumerate(ids):
    if abs(cross(p[ids[j-1]],p[b],p[ids[(j+1)%len(ids)]]))<1e-9:ids.pop(j);break
   else:raise ValueError('non-simple polygon')
 if len(ids)==3:out.append(tuple(ids))
 return out
tris=[]
for g in obj:
 if g[0]!='Geometry':continue
 m=models[links[g[1][0]]];ps=next(c for k,v,c in m[2] if k=='Properties70');props={v[0]:v[4:] for k,v,c in ps}
 trans=props.get('Lcl Translation',[0]*3);rot=[math.radians(a) for a in props.get('Lcl Rotation',[0]*3)];scale=props.get('Lcl Scaling',[1]*3)
 raw=child(g,'Vertices')[0];verts=[]
 for i in range(0,len(raw),3):
  x,y,z=[raw[i+j]*scale[j] for j in range(3)]
  a=rot[0];y,z=y*math.cos(a)-z*math.sin(a),y*math.sin(a)+z*math.cos(a)
  a=rot[1];x,z=x*math.cos(a)+z*math.sin(a),-x*math.sin(a)+z*math.cos(a)
  a=rot[2];x,y=x*math.cos(a)-y*math.sin(a),x*math.sin(a)+y*math.cos(a)
  x,y,z=x+trans[0],y+trans[1],z+trans[2];verts.append((-x/100,y/100,-z/100))
 uvn=next(n for n in g[2] if n[0]=='LayerElementUV')
 uv=child(uvn,'UV')[0];uvi=child(uvn,'UVIndex')[0]
 poly=[];poly_uv=[]
 for k,vi in enumerate(child(g,'PolygonVertexIndex')[0]):
  poly.append(verts[vi if vi>=0 else -vi-1]);ui=uvi[k];poly_uv.append((uv[2*ui],1-uv[2*ui+1]))
  if vi<0:
   for triangle in triangulate(poly):
    vs=[poly[t] for t in triangle]
    a,b,c=vs;u=[b[t]-a[t] for t in range(3)];v=[c[t]-a[t] for t in range(3)]
    normal=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];length=math.sqrt(sum(x*x for x in normal))
    light=1.05+.30*max(0,sum(normal[t]*[-.3,.8,-.5][t] for t in range(3))/max(length,1e-9))
    tris.append(([(*vs[j],*poly_uv[triangle[j]]) for j in range(3)],light))
   poly=[];poly_uv=[]
print('triangles',len(tris));print('bounds',[(min(p[a] for vs,c in tris for p in vs),max(p[a] for vs,c in tris for p in vs)) for a in range(3)])
f=args.output.open('w')
f.write('/* NPS64 runtime model and material, Low-poly Pixely Consoles! by Dorran.\n * Application use only; see assets/models/CONSOLE-NOTICE.txt. */\n#ifndef NPS64_CONSOLE_MESH_H\n#define NPS64_CONSOLE_MESH_H\ntypedef struct {float p[3][5];float light;} Nps64ConsoleFace;\nstatic const Nps64ConsoleFace nps64_console_mesh[]={\n')
for vs,light in tris:
 f.write('{ {'+','.join('{'+','.join(f'{x:.7f}f' for x in p)+'}' for p in vs)+'},'+f'{light:.6f}f'+'},\n')
f.write('};\n#define NPS64_CONSOLE_TEX_SIZE 512\nstatic const struct {unsigned color;unsigned count;} nps64_console_texture_runs[]={\n')
runs=[]
for r,g,b in zip(*[iter(texture.tobytes())]*3):
 color=0xff000000|(r<<16)|(g<<8)|b
 if runs and runs[-1][0]==color:runs[-1][1]+=1
 else:runs.append([color,1])
for color,count in runs:f.write('{0x%08xu,%du},\n'%(color,count))
f.write('};\n#endif\n');f.close()
print('texture runs',len(runs))
