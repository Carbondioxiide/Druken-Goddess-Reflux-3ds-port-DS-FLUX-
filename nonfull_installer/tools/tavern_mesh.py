import re
from math import dist
from pathlib import Path
from struct import unpack_from
from unreal import MESHES
def mesh(name,materials=1):
 path=name if isinstance(name,Path) else next(MESHES.parents[2].rglob(f"SM_{name}.uexp"))
 data=path.read_bytes()
 buffers=list(re.finditer(rb"\x0c\0\0\0(.{4})\x0c\0\0\0\1",data,re.DOTALL))
 start=buffers[-1].start()
 count=unpack_from("<I",data,start+4)[0]
 section_start=start-74-40*materials
 if unpack_from("<I",data,section_start-4)[0]!=materials:
  raise ValueError(f"{name}: unexpected section count")
 positions=start+16
 channels=unpack_from("<I",data,positions+12*count+2)[0]
 uv=positions+20*count+34
 if unpack_from("<II",data,uv-8)!=(4,count*channels):
  raise ValueError(f"{name}: expected half-float UVs")
 vertices=[
  unpack_from("<3f",data,positions+12*i)
  +unpack_from("<2e",data,uv+4*i*channels)
  for i in range(count)
 ]
 index=uv+4*channels*count+22
 size=unpack_from("<I",data,index-4)[0]
 width,fmt=(4,"I") if count>65536 else (2,"H")
 sections=[]
 for i in range(materials):
  slot,first,triangles=unpack_from("<III",data,section_start+40*i)
  if slot>=materials or width*(first+triangles*3)>size:
   raise ValueError(f"{name}: invalid section")
  indices=unpack_from(f"<{triangles * 3}{fmt}",data,index+width*first)
  sections.append((slot,indices))
 return vertices,sections
def triangles(name,materials,cell):
 vertices,sections=mesh(name,len(materials))
 clusters={}
 for slot,indices in sections:
  tex=materials[slot]
  if not tex:
   continue
  for i in range(0,len(indices),3):
   tri=[]
   face=indices[i:i+3]
   simplify=cell and (
    name!="Pillar01" or all(211<vertices[j][2]<222 for j in face)
   )
   if name=="Shelf01" and slot==1:
    simplify= False
   for j in face:
    x,y,z,u,v=vertices[j]
    if simplify and not (name=="OvalMirrorFrame01" and slot==1):
     key=tuple(round(n/cell) for n in (x,y,z))
     x,y,z=clusters.setdefault(key,(x,y,z))
    tri.append((x,y,z,u,v))
   if len({v[:3] for v in tri})==3:
    yield tex,tri
def floor_grid():
 vertices,_=mesh("Floor01")
 a,b=vertices[30],vertices[35]
 du=(b[3]-a[3])/(b[0]-a[0])
 dv=(b[4]-a[4])/(b[0]-a[0])
 determinant=du*du+dv*dv
 def point(u,v):
  u-=a[3]
  v-=a[4]
  return (a[0]+(du*u+dv*v)/determinant,a[1]+(du*v-dv*u)/determinant,0)
 for x,y,z,u,v in vertices[30:38]:
  if dist(point(u,v),(x,y,z))>1:
   raise ValueError("Floor UV basis does not match the mesh")
 for u in range(-6,11):
  for v in range(-6,11):
   corners=[point(u+i,v+j) for i,j in [(0,1),(1,1),(1,0),(0,0)]]
   x,y,_=point(u+0.5,v+0.5)
   if -730<x<880 and -680<y<240:
    yield corners
