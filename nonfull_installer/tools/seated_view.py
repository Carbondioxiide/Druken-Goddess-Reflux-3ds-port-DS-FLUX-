import re
import numpy as np
from PIL import Image,ImageChops,ImageFilter
from unreal import ROOT
def background():
 v=np.fromfile(ROOT/"assets/tavern.bin","<f").reshape(-1,6)[:-6].astype(float)
 v[:,:3]=np.column_stack((v[:,0],v[:,2]-157,-65-v[:,1]))
 start,end,counter_end=map(
  int,
  re.findall(r"(?:GALLERY_\w+|COUNTER_END) (\d+)",(ROOT/"source/tavern.h").read_text()),
 )
 textures=[
  np.asarray(Image.open(ROOT/ f"assets/{name}.png").convert("RGBA"))
  for name in ["tavern","gallery","counter"]
 ]
 depth=np.zeros((240,400))
 rgb=np.zeros((240,400,3),np.uint8)
 for index,tri in enumerate(v.reshape(-1,3,6)):
  if max(tri[:,2])<4:
   continue
  try:
   inv=np.linalg.inv(tri[:,:3].T)
  except np.linalg.LinAlgError:
   continue
  lo=[0,0]
  hi=[400,240]
  if min(tri[:,2])>4:
   p=tri[:,:2]/tri[:,2:3]*[216.5,-216.5]+[200,120]
   lo=np.maximum(0,np.floor(p.min(axis=0)).astype(int))
   hi=np.minimum(hi,np.ceil(p.max(axis=0)).astype(int))
  if np.any(np.array(hi)<=lo):
   continue
  yy,xx=np.mgrid[lo[1]:hi[1],lo[0]:hi[0]]
  weights=(
   np.stack([(xx+0.5-200)/216.5,(119.5-yy)/216.5,np.ones_like(xx)],axis=-1)
   @inv.T
  )
  z=weights.sum(axis=-1)
  keep=(weights.min(axis=-1)>=0)&(z>depth[yy,xx])&(z<0.25)
  if not keep.any():
   continue
  u,t,l=(weights[keep]@tri[:,3:]/z[keep, None]).T
  tex=textures[2 if end<=index*3<counter_end else int(start<=index*3<end)]
  samples=tex[((1-t)*tex.shape[0]).astype(int),(u*tex.shape[1]).astype(int)]
  ok=samples[:,3]>100
  j,i=yy[keep][ok],xx[keep][ok]
  rgb[j,i]=(samples[ok,:3]*l[ok, None]).astype(np.uint8)
  depth[j,i]=z[keep][ok]
 assert depth.min()>0
 room=Image.fromarray(rgb)
 light=room.point(lambda p:max(0,p-90)*2)
 return ImageChops.screen(
  room.filter(ImageFilter.GaussianBlur(1)),light.filter(ImageFilter.GaussianBlur(5))
 )
if __name__=="__main__":
 background().save(ROOT/"assets/seated.png")
