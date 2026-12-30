import itertools
import json
from functools import lru_cache
from math import cos,dist,pi,sin,sqrt
from os.path import relpath
from pathlib import Path
from struct import pack,unpack_from
from PIL import Image,ImageChops,ImageDraw,ImageFilter,ImageOps
from tavern_mesh import floor_grid,mesh,triangles
from unreal import MESHES,ROOT,dds_image
assets=ROOT/"assets"
atlas=Image.new("RGBA",(1024,1024))
regions={}
textures=MESHES.parent/"Texture"
sources=set()
scale=0.90
fam_y=-249
wall_drop=25
@lru_cache(maxsize=12)
def streamed(p):
 sources.add(p)
 header=p.with_suffix(".uexp").read_bytes()[:160]
 w,h=unpack_from("<II",header,header.index(b"PF_")-16)
 if b"PF_DXT5" in header:
  return dds_image(p.read_bytes(),w,h,16,77)
 if b"PF_DXT1" not in header:
  raise ValueError(f"Unknown room texture format: {p}")
 return dds_image(p.read_bytes(),w,h,8,71).convert("RGB")
def original(name):
 return streamed(textures/ f"T_{name}_C.ubulk")
def extra(name):
 return streamed(next(MESHES.parents[2].rglob(name+".ubulk")))
def shade(im,color):
 return ImageChops.multiply(im.convert("RGB"),Image.new("RGB",im.size,color))
def put(name,x,y,image):
 assert x+image.width<=atlas.width and y+image.height<=atlas.height
 for u,v,w,h in regions.values():
  assert x+image.width<=u or u+w<=x or y+image.height<=v or v+h<=y,name
 atlas.paste(image,(x,y))
 regions[name]=(x,y,image.width,image.height)
put("brick",0,512,shade(original("BrickWall01").resize((256,256)),"#885675"))
put("chest",0,768,shade(original("TreasureBox01").resize((128,128)),"#b65372"))
put("sconce",128,768,shade(original("WallCandle01").resize((128,128)),"#ce7797"))
put("stripes",0,896,shade(original("Wall02").resize((128,128)),"#781e43"))
put("divider",128,896,shade(original("WoodWall01").resize((128,128)),"#a66490"))
knight=["Pants","Body","Helmet","Glove","Sword"]
for i,part in enumerate(knight):
 source=next((MESHES.parents[4]/"_Fab/GKnight").rglob(f"T_GothicKnight_{part}_D.ubulk"))
 put(part,512+i*96,0,streamed(source).convert("RGB").resize((96,96)))
strand=Image.new("L",(32,512))
links=ImageDraw.Draw(strand)
for _,tri in triangles("ChainShelf01",["chain"],0):
 if tri[0][0]>0:
  links.polygon([((x-25.5)*8,511-z*3.24) for x,y,z,u,v in tri],255)
chain=original("ChainShelf01").convert("RGBA").resize(strand.size)
chain.putalpha(strand)
put("chain",992,0,chain.resize((32,256)))
put("iron",256,512,shade(original("Door01").resize((256,256)),"#a6abde"))
put("pink",256,768,shade(original("Door02").resize((256,256)),"#ec90cb"))
glow=original("Bowl01").crop((128,128,896,896))
put("backlight",480,0,shade(glow.resize((32,32)),"#ffcff5"))
put("grille",0,336,shade(original("ShelfFence01").resize((96,96)),"#833b74"))
lamp=original("Lamp01")
glass=ImageChops.subtract(lamp.getchannel("R"),lamp.getchannel("G")).point(
 lambda n:min(255,n*3)
)
lantern=Image.composite(shade(glow.resize(lamp.size),"#ffdeff"),shade(lamp,"#af689d"),glass)
put("lantern",96,336,lantern.resize((144,144)))
for layer,side in enumerate(("Front","Rear")):
 for i in range(12):
  name= f"SideBottle_{side}{i + 1:02}"
  strip=streamed(textures/ f"T_{name}.ubulk").crop((102,258,926,767))
  put(name,80*(i%6),96*layer+48*(i//6),strip.resize((80,48)))
 for i,kind in enumerate(
  ("TopBottle","TopBottle","TopBottle","LowGlass","LowBottle","LowBottle")
 ):
  name= f"Center{kind}_{side}"+("" if i==3 else f"{i + 1 if i < 3 else i - 3:02}")
  strip=streamed(textures/ f"T_{name}.ubulk")
  if i<3:
   strip=strip.crop((72,329,957,736))
  j=i+6*layer
  put(name,128*(j%4),192+48*(j//4),strip.resize((128,48)))
def relief(name,x,y,w,h):
 verts,sections=mesh(name)
 depth=Image.new("L",(w*3,h*3))
 draw=ImageDraw.Draw(depth)
 bounds=[(min(axis),max(axis)) for axis in zip(*verts)]
 def norm(p,i):
  lo,hi=bounds[i]
  return (p[i]-lo)/(hi-lo)
 idx=sections[0][1]
 faces=[[verts[k] for k in idx[i:i+3]] for i in range(0,len(idx),3)]
 for tri in sorted(faces,key=lambda t:sum(p[2] for p in t)):
  draw.polygon(
   [(norm(p,0)*3*w,(1-norm(p,1))*3*h) for p in tri],
   int(40+210*sum(norm(p,2) for p in tri)/3),
  )
 depth=depth.resize((w,h),Image.Resampling.LANCZOS)
 carved=shade(
  ImageOps.autocontrast(original("Shelf01").convert("RGB"),cutoff=2).resize((w,h)),
  "#dc739e",
 )
 carved=ImageChops.multiply(carved,depth.convert("RGB"))
 carved.putalpha(depth.point(lambda n:255 if n>28 else 0))
 put(name,x,y,carved)
relief("ReliefFront01",240,336,176,120)
relief("ReliefSide02L",416,336,48,176)
relief("ReliefSide01",464,336,48,72)
relief("ReliefLeaf01",0,432,80,80)
put("table",512,256,shade(original("Table01").resize((256,256)),"#be93ac"))
put("wood",768,256,shade(original("Pillararch01").resize((256,256)),"#94657e"))
put(
 "floor",
 512,
 512,
 ImageOps.colorize(original("Floor01").convert("L").resize((128,128)),"#392e39","#f7cde5"),
)
stand=MESHES.parents[2]/"Character/Fam/Texture/T_FAM_STAND/T_FAM_STAND1_I_TYPEA.uexp"
sources.add(stand)
raw=stand.read_bytes()
if b"PF_BC7" not in raw[:115] or len(raw)!=115+2220*4312+28:
 raise ValueError("Unexpected Fam standing texture format")
fam=dds_image(raw[115:-28],2220,4312,16,98).crop((0,100,2220,4215))
put("fam",768,512,fam.resize((256,476),Image.Resampling.LANCZOS))
put("ceiling",512,704,shade(original("Ceilingarch01").resize((128,64)),"#965d86"))
put("beam",640,512,shade(original("Ceilingbeam01").resize((64,128)),"#bc8c9d"))
put("pillar",704,512,shade(original("Pillar01").resize((64,128)),"#94657e"))
put("shelf",640,640,shade(original("Shelf01").resize((64,64)),"#b37e92"))
put(
 "partition",
 704,
 640,
 ImageChops.offset(original("WoodWall01").resize((64,64)),0,round(wall_drop*64/385)),
)
mat=textures/"T_MAT_BASE.uexp"
sources.add(mat)
put("mat",640,704,dds_image(mat.read_bytes()[113:-28],2160,792,8,71).resize((128,48)))
chair=original("Counterchair01")
put("chair",512,896,chair.resize((128,128)))
put("pot",512,640,extra("T_Cauldron2_C").resize((48,40)))
put("scroll",560,640,extra("T_Parchment_C").resize((40,40)))
put("metal",600,640,chair.crop((555,420,732,594)).resize((40,40)))
put("lamp",640,752,original("Lamp01").crop((8,13,220,123)).resize((128,16)))
for i,code in enumerate(["wldobay","wldodgk","wleheey","wleidix"]):
 book=extra(f"Book_{code}_Mid_2K_BaseColor")
 crop=[(23,18,684,439),(6,37,416,651),(39,39,694,423),(20,375,429,985)][i]
 put(f"book{i}",768+64*i,988,shade(book.crop(crop).resize((64,36)),"#dda7b1"))
put(
 "wall",
 512,
 768,
 ImageChops.offset(
  shade(original("Wall02").resize((128,128)),"#944754"),0,round(wall_drop*128/385)
 ),
)
put("gram",640,768,shade(original("Gramophone01").resize((128,128)),"#ad869d"))
put("light",512,680,shade(glow.resize((8,8)),"#ffc9df"))
put(
 "pages",
 520,
 680,
 shade(
  extra("Book_wleidix_Mid_2K_BaseColor").crop((95,221,623,299)).resize((48,24)),"#ffd9cf"
 ),
)
put("stand",568,680,shade(extra("T_Goblet1_C").resize((32,24)),"#67577f"))
put("wax",600,680,original("MI_Candle01").resize((32,24)))
hourglass=[
 "HourglassWoodenbase01",
 "HourglassWood01",
 "HourglassSand01",
 "HourglassHolder01",
 "HourglassPoles01",
 "HourglassGlass01",
]
fruit=["Plum01","Pear01","Bowl01","Orange01","Apple01","Banana01","Banana02","Grape01"]
for i,name in enumerate(hourglass+fruit):
 tint="#523a48" if name=="HourglassGlass01" else "#d4a9ca"
 put(name,640+i%4*32,896+i//4*32,shade(original(name).resize((32,32)),tint))
atlas.save(assets/"tavern.png")
room_regions=regions
atlas=Image.new("RGB",(1024,1024))
regions={}
for i,sheet in enumerate([1,2,3,5]):
 put(
  f"picture{sheet}",
  384*(i%2),
  384*(i//2),
  shade(original(f"Picture0{sheet}").resize((384,384)),"#ff91bc"),
 )
put(
 "gilt",
 768,
 0,
 shade(extra("T_OvalMirrorFrame_usdz_OvalMirrorFrame_baseColor").resize((256,256)),"#ffba9a"),
)
entry=original("Door03")
put("entry",768,256,shade(entry.resize((256,256)),"#ffe2f8"))
keyway_crop=(0.28,0.106,0.378,0.199)
put(
 "keyways",
 800,
 768,
 entry.crop(tuple(round(q*n) for q,n in zip(keyway_crop,entry.size*2))).resize((96,96)),
)
put("entry_roof",896,896,original("Ceiling02").resize((128,128)))
put(
 "glass",
 896,
 768,
 shade(extra("T_OvalMirrorFrame_usdz_Mirror_baseColor").resize((128,128)),"#562137"),
)
grain=ImageOps.autocontrast(original("ConcreteWall01").convert("L"),cutoff=1)
plaster=ImageOps.colorize(grain.resize((800,256)),"#241721","#44303d")
wood=ImageOps.colorize(
 ImageOps.autocontrast(original("WoodWall01").convert("L")).resize((256,256)),
 "#110706",
 "#361515",
)
put("gallery",0,768,plaster)
put("panel",768,512,wood)
atlas.save(assets/"gallery.png")
regions.update(room_regions)
scene_regions=regions
atlas=Image.new("RGB",(512,512))
regions={}
for i,code in enumerate(["wldobay","wldodgk","wleheey","wleidix"]):
 put(
  "Book_"+code+"_Mid",
  128*(i%2),
  128*(i//2),
  shade(extra(f"Book_{code}_Mid_2K_BaseColor").resize((128,128)),"#ffced2"),
 )
for i,name in enumerate(fruit):
 put(
  "bowl_"+name,
  256+64*(i%4),
  64*(i//4),
  shade(original(name).resize((64,64)),"#ffdaed"),
 )
for i,(name,texture) in enumerate(
 [
  ("SM_Knife1","T_Knife1_C"),
  ("Syringe_low","Syringe_low_Syringe_Mat_BaseColor"),
  ("Bone_14","Bone_14_Base_color"),
  ("SM_Candle7","T_Candle7_C"),
  ("SM_bottle_object_13","T_bottles_2_Base_color"),
  ("SM_Bottle6","T_MagicPotion_BaseColor"),
  ("Mesh_Stylized_Mushroom_HoneyCap","Texture_UE4_Mushrooms_6-10_Textures_BaseColor"),
  ("British_Old_Empire_Money_16th_-_Set","Old_British_Empire_Coins_BaseColor"),
 ]
):
 path=next(MESHES.parents[4].rglob(texture+".ubulk"))
 put(
  name,
  256+64*(i%4),
  128+64*(i//4),
  shade(streamed(path).resize((64,64)),"#ffcfce"),
 )
for i,name in enumerate(("Candle1","Candle2","Goblet1","Parchment","Cauldron2","Broom")):
 put("SM_"+name,64*i,256,shade(extra("T_"+name+"_C").resize((64,64)),"#ffbfce"))
for i,name in enumerate(hourglass):
 put(
  "sand_"+name,
  64*i,
  320,
  shade(
   original(name).resize((64,64)),"#553944" if name=="HourglassGlass01" else "#ffced2"
  ),
 )
put("phonograph",384,256,shade(original("Gramophone01").resize((128,128)),"#d6a5bd"))
for i,(name,tint) in enumerate([("ivory","#d9d9d9"),("pip","#1a1a1a"),("blue","#3e587b")]):
 put(name,i*8,384,shade(glow.resize((8,8)),tint))
table=original("Table01")
top_crop=(0.67,0.04,0.723,0.96)
top=table.crop(tuple(round(q*size) for q,size in zip(top_crop,table.size*2)))
put("bar_top",0,416,shade(top.transpose(Image.Transpose.TRANSPOSE).resize((512,96)),"#be93ac"))
atlas.save(assets/"counter.png")
counter_regions=regions
regions=scene_regions
regions.update(counter_regions)
(ROOT/"docs/tavern-textures.txt").write_text(
 "\n".join(sorted(relpath(p,MESHES.parents[2]) for p in sources))+"\n"
)
vertices,barriers=[],[]
spots={}
def spot(key,start,x,y,z):
 spots[key]=(start,len(vertices)-start,x*scale,y*scale,z*scale)
def vertex(tex,p,u,v,light):
 x,y,w,h=regions[tex]
 px,py,z=p
 u,v=(max(0,min(1,q)) for q in (u,v))
 height=z if tex=="fam" else z*scale
 tw,th=(512,512) if tex in counter_regions else (1024,1024)
 vertices.append(
  pack(
   "<6f",
   px*scale,
   py*scale,
   height,
   (x+0.6+u*(w-1.2))/tw,
   1-(y+0.6+v*(h-1.2))/th,
   light,
  )
 )
def quad(tex,a,b,c,d,light=1):
 for p,s,t in [(a,0,1),(b,1,1),(c,1,0),(a,0,1),(c,1,0),(d,0,0)]:
  vertex(tex,p,s,t,light)
def wall(a,b,tex,low=0,high=385,block=True,repeats=1,light=1):
 if block:
  barriers.append((*a,*b))
 p=a
 for i in range(1,repeats+1):
  q=tuple(u+(v-u)*i/repeats for u,v in zip(a,b))
  quad(tex,(*p,low),(*q,low),(*q,high),(*p,high),light)
  p=q
def slab(x,y,r,b,z,tex,light=1):
 quad(tex,(x,y,z),(r,y,z),(r,b,z),(x,b,z),light)
def box(x,y,r,b,z,top,tex,block=False):
 corners=[(x,y),(r,y),(r,b),(x,b)]
 for i,p in enumerate(corners):
  wall(p,corners[(i+1)%4],tex,z,top,block,light=0.68 if i%2 else 0.88)
 slab(x,y,r,b,top,tex)
 if z>0:
  slab(x,y,r,b,z,tex,0.65)
def prop(name,materials,x,y,z,size=1,cell=0,yaw=0,stretch=1,vertical=1):
 c,s=cos(yaw),sin(yaw)
 if isinstance(materials,str):
  materials=[materials]
 for tex,tri in triangles(name,materials,cell):
  if name=="Table01" and all(v[2]>119.99 for v in tri):
   continue
  a,b,d=tri
  ax,ay,az=[b[i]-a[i] for i in range(3)]
  bx,by,bz=[d[i]-a[i] for i in range(3)]
  nx,ny,nz=ay*bz-az*by,az*bx-ax*bz,ax*by-ay*bx
  length=sqrt(nx*nx+ny*ny+nz*nz)
  if length<1e-6:
   continue
  light=0.64+0.36*abs(nz)/length
  if tex=="entry":
   light=0.42+0.55*max(0,(-0.34*nx-0.78*ny-0.5*nz)/length)
   u0,v0,u1,v1=keyway_crop
   if all(u0<=p[3]<=u1 and v0<=p[4]<=v1 for p in tri):
    tex="keyways"
    light=1
  elif tex=="pink":
   depths=[abs(p[1]) for p in tri]
   if max(depths)<3:
    light=0.54
   elif min(depths)<3 and max(depths)<5:
    edge=nz if abs(nz)>abs(nx) else nx
    light=0.19 if edge*ny<=0 else 0.86
  elif tex=="stand" and abs(nz)<0.3*length:
   light=0.4
  elif tex=="lantern" or name.startswith("CenterBottle"):
   light=1
  elif tex=="shelf":
   light=0.52+0.46*abs(ny)/length
  elif tex.startswith("picture"):
   if abs(ny)>500:
    light=1
   else:
    light=0.12+0.24*abs(ny)/length+0.58*max(0,(-nz+0.3*nx)/length)
  elif tex=="gilt":
   light=0.68+0.32*max(0,(-ny-0.48*nz)/length)
  elif name.startswith("GothicKnight"):
   light=0.36+0.42*max(0,(-0.7*ny-0.7*nz)/length)
   if tex=="Sword":
    light=0.62+0.38*abs(ny)/length
  elif name=="Ceilingarch01":
   light=(
    0.34+0.37*abs(nz)/length if tex=="beam" else 0.20+0.27*abs(nz)/length
   )
  elif tex=="chest":
   light=0.42+0.5*abs(nz)/length+0.08*abs(nx)/length
  elif name.startswith("Pillar"):
   dx,dy=-x,-145-y
   toward=((c*nx-s*ny)*dx+(s*nx+c*ny)*dy)/dist((dx,dy),(0,0))
   light=0.30+0.62*max(0,(-0.85*toward-0.48*nz)/length)
  for px,py,pz,u,v in tri:
   if tex=="keyways":
    u,v=(u-u0)/(u1-u0),(v-v0)/(v1-v0)
   elif tex=="Pants":
    u%=1
   elif name=="Ceilingarch01" and tex=="ceiling":
    u,v=(u+2)/4.2,(v+2)/4.2
   py*=stretch
   pos=(
    x+size*(c*px-s*py),
    y+size*(s*px+c*py),
    z+size*pz*vertical,
   )
   vertex(tex,pos,u,v,light)
rail=160-wall_drop
def normal(a,b):
 length=dist(a,b)
 return (a[1]-b[1])/length,(b[0]-a[0])/length
def brickwork(a,b,low=rail,relief=True):
 nx,ny=normal(a,b)
 length=dist(a,b)
 tile=100
 def point(u,z,depth):
  return (a[0]+ny*u+nx*depth,a[1]-nx*u+ny*depth,z)
 for x in range(0,int(length)+1,tile):
  end=min(length,x+tile)
  if end<=x:
   break
  for top in range(385,low,-tile):
   bottom=max(low,top-tile)
   for u,z in [(x,bottom),(end,bottom),(end,top),(x,bottom),(end,top),(x,top)]:
    vertex("brick",point(u,z,0),(u-x)/tile,(top-z)/tile,0.82)
 if not relief:
  return
 def brick(corners,start,src_u,row):
  def emit(index,depth,light):
   u,z=corners[index]
   vertex(
    "brick",
    point(u,z,depth),
    src_u+(u-start)/tile,
    (385-z)/tile-row//6,
    light,
   )
  for i in (0,1,2,0,2,3):
   emit(i,0.65,1)
  for i,light in enumerate((0.35,0.58,1,0.65)):
   j=(i+1)%4
   for k,depth in ((i,0),(j,0),(j,0.65),(i,0),(j,0.65),(i,0.65)):
    emit(k,depth,light)
 for row in range(6*((385-low+tile-1)//tile)):
  top=385-row*tile/6-0.72
  bottom=max(low,top-tile/6+1.44)
  if top<=bottom:
   break
  for column in range(int(length*3/tile)+2):
   start=(column-0.5*(row%2))*tile/3
   left,right=max(0,start+0.8),min(length,start+tile/3-0.8)
   if left>=right:
    continue
   corners=[(left,bottom),(right,bottom),(right,top),(left,top)]
   src_u=(column%2+0.5)/3 if row%2 else (column%3)/3
   brick(corners,start,src_u,row)
def panel_run(points):
 profile=[
  (9.22,0),
  (9.22,30.23),
  (4.24,39.65),
  (4.24,48.37),
  (2.93,49.68),
  (0.49,49.68),
  (0.49,rail-19.50),
  (1.98,rail-19.50),
  (3.29,rail-18.19),
  (3.29,rail-14.43),
  (1.98,rail-13.12),
  (0.67,rail-13.12),
  (0.67,rail-7.25),
  (1.98,rail-7.25),
  (3.29,rail-5.94),
  (3.29,rail-1.31),
  (1.98,rail),
  (0,rail),
 ]
 normals=[normal(a,b) for a,b in itertools.pairwise(points)]
 sections=[]
 for i,(x,y) in enumerate(points):
  a,b=normals[max(i-1,0)],normals[min(i,len(normals)-1)]
  factor=1+a[0]*b[0]+a[1]*b[1]
  dx,dy=(a[0]+b[0])/factor,(a[1]+b[1])/factor
  sections.append([(x+dx*d,y+dy*d,z) for d,z in profile])
 for i,(a,b) in enumerate(itertools.pairwise(sections)):
  for k,light in enumerate(
   [
    0.65,
    0.96,
    0.72,
    1,
    0.95,
    0.75,
    0.29,
    0.45,
    0.95,
    1,
    0.95,
    0.58,
    0.29,
    0.46,
    1,
    1,
    0.95,
   ]
  ):
   quad("panel",a[k],b[k],b[k+1],a[k+1],light)
 for (x,y),section in [(points[0],sections[0]),(points[-1],sections[-1])]:
  for p,q in itertools.pairwise(section):
   if p[2]!=q[2]:
    quad("panel",(x,y,p[2]),p,q,(x,y,q[2]),0.48)
def doorway(a,b,x,y,metal=False):
 yaw=-pi/3
 c,s=cos(yaw),sin(yaw)
 def point(u,v):
  return (x+c*u-s*v,y+s*u+c*v)
 left,right=point(-59,-12),point(59,-12)
 wall(a,left,"partition")
 barriers.append((*left,*right))
 wall(left,right,"partition",0,215, False,light=0.32)
 brickwork(left,right,215, False)
 wall(right,b,"partition")
 for u in [-55,55]:
  wall(point(u-6,9),point(u+6,9),"wood",0,216, False)
  for side in [u-6,u+6]:
   wall(point(side,-12),point(side,9),"wood",0,216, False,light=0.62)
 wall(point(-61,9),point(61,9),"wood",215,226, False)
 wall(point(-61,-12),point(-61,9),"wood",215,226, False)
 wall(point(61,-12),point(61,9),"wood",215,226, False)
 corners=[point(-61,-12),point(61,-12),point(61,9),point(-61,9)]
 quad("wood",*((*p,226) for p in corners))
 barriers.append((*point(-61,11),*point(61,11)))
 if metal:
  start=len(vertices)
  prop("Door01","iron",x,y,0,cell=1.5,yaw=yaw)
  spot("backroom",start,x,y,120)
 else:
  start=len(vertices)
  prop("Door02","pink",x,y,0,yaw=yaw)
  spot("door",start,x,y,120)
brickwork((-500,122),(-472,73))
doorway((-472,73),(-417,-23),-446.176,23.391)
brickwork((-417,-23),(-277,-262))
doorway((-277,-262),(-220,-364),-251.038,-314.598,metal=True)
brickwork((-220,-364),(-197,-405))
wall((-197,-405),(-88,-470),"wall")
wall((-88,-470),(175,-470),"wall",repeats=2)
wall((175,-470),(187,-407),"wall")
wall((187,-407),(447,-557),"stripes")
def wing(u,v):
 return 486.704+u*cos(pi/6)+v*0.5,-185.851-u*0.5+v*cos(pi/6)
wall((447,-557),wing(150,120),"stripes",repeats=2)
wall(wing(150,210),(765,-8),"stripes")
wall(wing(150,120),wing(150,210),"stripes",218.948,385)
wall(wing(160,120),wing(160,210),"stripes",0,219, False,light=0.12)
def passage_post(a,b):
 nx,ny=normal(a,b)
 corners=[(x+nx*d,y+ny*d) for (x,y),d in [(a,-7),(b,-7),(b,7),(a,7)]]
 for i,(p,q) in enumerate(zip(corners,corners[1:]+corners[:1])):
  wall(p,q,"divider",0,300,light=0.86 if i%2==0 else 0.58)
 quad("wood",*((*p,300) for p in corners))
passage_post((184,-411),(211,-365))
passage_post((288,-236),(300,-216))
brickwork((765,-8),(531,122))
brickwork((300,-216),(397,-49))
gallery_start=len(vertices)
prop("Door03","entry",702.77923,-120.499079,0,yaw=pi/3)
spot("entrance",gallery_start,702.77923,-120.499079,120)
for tex,tri in triangles("Wall02",[None,"entry_roof", None],0):
 for x,y,z,u,v in tri:
  vertex(
   tex,(*wing(x,y),z),(u+0.36)/1.66,(v+0.28)/1.68,0.54 if z<370 else 0.32
  )
wall((531,122),(-500,122),"gallery",rail,385, False)
for run in [
 [(765,-8),(531,122),(-500,122),(-472,73)],
 [(-417,-23),(-277,-262)],
 [(-220,-364),(-197,-405)],
 [(300,-216),(397,-49)],
]:
 panel_run(run)
 barriers.extend((*a,*b) for a,b in itertools.pairwise(run))
wall((402,-52),(305,-219),"panel",rail,385, False,light=0.85)
wall((397,-49),(402,-52),"panel",0,385, False)
wall((305,-219),(300,-216),"panel",0,385, False)
panel_run([(402,-52),(305,-219)])
picture_materials={
 1:(1,0.86),
 2:(2,1.76),
 3:(2,2.60),
 4:(2,1.22),
 5:(3,1.39),
 8:(5,4.20),
}
for number,x,z in [
 (5,-384,227.82),
 (8,-351.99,329.68),
 (8,-262.44,222.69),
 (1,-236.57,327.44),
 (4,-167.48,190.22),
 (2,-166.58,260.1),
 (3,-131.17,338.79),
 (2,107.04,191.95),
 (8,125.56,332.48),
 (1,169.68,260.99),
 (3,198.17,196.8),
 (1,247.25,340.12),
 (5,281.25,261.45),
 (1,348.21,189.02),
 (8,393.71,267.66),
 (4,415.82,344.54),
]:
 sheet,depth=picture_materials[number]
 start=len(vertices)
 prop(f"Picture{number:02}", f"picture{sheet}",x,121.95-depth,z-wall_drop,yaw=pi)
 if x in (-262.44,348.21):
  spot("right" if x<0 else "left",start,x,118,z-wall_drop)
start=len(vertices)
prop(
 "OvalMirrorFrame01",
 ["gilt","glass"],
 -8.43,
 121.8,
 259.19-wall_drop,
 2.026,
 cell=1.5,
 yaw=pi,
 stretch=1/2.026,
)
spot("mirror",start,-8,118,230)
wall((-1700,-630),(-1260,-630),"gallery",-620,-240, False)
start=len(vertices)
prop("Mirror01","glass",-1493,-619,-425,2)
spot("ice",start,-1493,-619,-425)
prop("Picture05","picture3",339.7,-488.2,218,1.15,yaw=-pi/6)
wall((304,-466.7),(376,-508.27),"glass",193.5,242.5, False,light=0.12)
gallery_end=len(vertices)
def counter_prop(name,transform,materials,cell):
 x,y,z,pitch,yaw,roll,sx,sy,sz=transform
 z+={"SM_Knife1":0.8,"Syringe_low":1.6,"SM_forceps_02":0.62}.get(name,0)
 p,a,r=(angle*pi/180 for angle in (pitch,yaw,roll))
 def world(v):
  u,b,h=v[0]*sx,v[1]*sy,v[2]*sz
  b,h=b*cos(r)+h*sin(r),h*cos(r)-b*sin(r)
  u,h=u*cos(p)-h*sin(p),h*cos(p)+u*sin(p)
  return x+u*cos(a)-b*sin(a),y+u*sin(a)+b*cos(a),z+h
 path=max(MESHES.parents[4].rglob(name+".uexp"),key=lambda f:f.stat().st_size)
 for tex,tri in triangles(path,materials,cell):
  points=[world(v) for v in tri]
  u,v,w=points
  ax,ay,az=[v[i]-u[i] for i in range(3)]
  bx,by,bz=[w[i]-u[i] for i in range(3)]
  nx,ny,nz=ay*bz-az*by,az*bx-ax*bz,ax*by-ay*bx
  length=sqrt(nx*nx+ny*ny+nz*nz)
  if length<1.0e-6:
   continue
  light=0.47+0.53*max(0,(0.58*nx-0.36*ny-0.73*nz)/length)
  if tex.startswith(("Book_","sand_")) or tex=="phonograph":
   light=0.71+0.29*max(0,(0.6*nx-0.35*ny-0.7*nz)/length)
  if tex=="bowl_Bowl01":
   light=0.16+0.84*abs(nz)/length
  if tex=="SM_Knife1":
   light*=0.25
  if name.startswith("SM_forceps"):
   light=1
  for pos,src in zip(points,tri):
   vertex(tex,pos,src[3],src[4],light)
maps=MESHES.parents[3]/"Maps/Sandbox/MainGame"
layout=json.loads(Path(__file__).with_name("recipes.json").read_text())
props=(maps/"LV_Sandbox_MainGame_Prop.uexp").read_bytes()
def placement(index,offset):
 start,size,asset=layout["Prop"][str(index)]
 data=props[start:start+size]
 if offset==12:
  values=unpack_from("<6d",data,offset)
  return asset,(*values[:3],0,0,0,*values[3:])
 return asset,unpack_from("<9d",data,offset)
start=len(vertices)
for index in (129,175,178,179,198,199,200,201,202,203,206,215,217,220):
 name,transform=placement(index,10)
 counter_prop(name,transform,[name],1.45)
counter_prop(
 "StaticMesh",
 (310,-150,140,0,0,0,1,1,1),
 ["Book_"+code+"_Mid" for code in ("wldodgk","wleheey","wldodgk","wleidix","wleidix")],
 3,
)
spot("books",start,277,-143,157)
for index,offset,cell in [
 (207,10,0.65),
 (156,21,0.58),
 (160,21,0.36),
 (154,11,0.16),
 (226,11,0.16),
 (159,10,2.4),
 (143,12,6),
 (161,10,1.25),
 (219,10,4),
 (163,10,1.5),
 (164,10,1.6),
]:
 name,transform=placement(index,offset)
 materials=[name]
 if index==207:
  materials=["bowl_"+part for part in fruit]
 if index in (154,226):
  materials=["bowl_Bowl01"]
 counter_prop(name,transform,materials,cell)
counter_right_end=len(vertices)
for index,offset,cell in [
 (125,21,1.8),
 (126,21,1.8),
 (221,21,1.8),
 (176,21,1.8),
 (188,10,1.8),
 (197,10,1.8),
 (204,10,1.8),
 (210,10,1.8),
 (124,10,2),
 (151,10,2),
 (152,10,2),
 (127,12,6),
 (205,12,1),
 (140,10,2),
 (182,10,2),
 (209,10,0.95),
 (225,12,0.85),
 (166,10,4),
]:
 name,transform=placement(index,offset)
 counter_prop(
  name,transform,["sand_"+part for part in hourglass] if index==209 else [name],cell
 )
interact=(maps/"LV_Sandbox_MainGame_InteractObject.uexp").read_bytes()
gram=unpack_from("<9d",interact,layout["InteractObject"]["240"][0]+10)
start=len(vertices)
counter_prop("SM_Gramophone01",gram,["phonograph"],3.5)
spot("gram",start,*gram[:2],gram[2]+37)
counter_left_end=len(vertices)
for index in (142,155):
 name,transform=placement(index,21)
 counter_prop(name,transform,[name],0.64)
for index in (135,145,146,147):
 name,transform=placement(index,25)
 counter_prop(name,transform,["blue"] if index==135 else ["ivory","pip"],0)
for _,tri in triangles("Table01",["table"],0):
 if all(v[2]>119.99 for v in tri):
  u0,v0,u1,v1=top_crop
  for x,y,z,u,v in tri:
   vertex(
    "bar_top",(x,1.5*y-158.215,z),(v-v0)/(v1-v0),(u-u0)/(u1-u0),1
   )
counter_end=len(vertices)
from battle_assets import image as fire_frame
fire=Image.new("RGBA",(256,256))
for i in range(12):
 frame=fire_frame(f"T_FIRE_A_TYPEA_LOOP_{2 * i + 1:04}")
 frame=frame.crop((110,280,590,760)).resize((64,64),Image.Resampling.LANCZOS)
 frame=frame.point([min(255,round(v*1.65)) for v in range(256)]*3+list(range(256)))
 bloom=frame.convert("RGBa").filter(ImageFilter.GaussianBlur(6)).convert("RGBA")
 fire.paste(Image.alpha_composite(bloom,frame),(64*(i%4),64*(i//4)))
fire.save(assets/"flames.png")
def footprint(x,y,w,d,yaw):
 c,s=cos(yaw),sin(yaw)
 points=[
  (x+c*u-s*v,y+s*u+c*v) for u,v in [(-w,-d),(w,-d),(w,d),(-w,d)]
 ]
 barriers.extend((*a,*b) for a,b in zip(points,points[1:]+points[:1]))
start=len(vertices)
prop("GothicKnight01",knight[:4]+[None],251.042,-415.846,0,1.2,3.5,-25*pi/180)
prop("GothicKnight_Sword01","Sword",229.1,-374.3,138.8,cell=1.25,yaw=-pi/12)
spot("armor",start,251,-410,155)
footprint(251,-416,39,24,-25*pi/180)
barriers.append((229,-374,251,-416))
for x,y,z,angle in [(439.3,-498.6,-1,50),(485.4,-415.1,-1,10),(469.3,-448.9,51.3,70)]:
 yaw=angle*pi/180
 prop("TreasureBox01","chest",x,y,z,10,0.23,yaw)
 footprint(x,y,43,28,yaw)
for x,y,angle in [(348,-418,20),(517.1,-241.5,100)]:
 prop("Counterchair01","chair",x,y,0,yaw=angle*pi/180)
prop("Partition01","divider",570.813,-197.5,0,yaw=-pi/6)
footprint(570.813,-197.5,74,15,-pi/6)
for index in (148,149,153):
 _,(x,y,z,_,angle,_,size,_,_)=placement(index,10)
 prop("WallCandle02","sconce",x,y,z,size,0.95,angle*pi/180)
for corners in floor_grid():
 for i,u,v in [(0,0,1),(1,1,1),(2,1,0),(0,0,1),(2,1,0),(3,0,0)]:
  p=corners[i]
  vertex("floor",p,u,v,max(0.55,1-dist(p[:2],(0,-130))/1700))
prop("Ceilingarch01",["beam","ceiling"],0,0,0)
slab(-720,-600,840,-109,391,"ceiling",0.47)
slab(-720,-109,-543,240,390,"ceiling",0.42)
slab(543,-109,840,240,390,"ceiling",0.42)
slab(-543,-109,543,240,856,"ceiling",0.16)
for a,b in [
 ((-543,-109),(-543,122)),
 ((-543,122),(543,122)),
 ((543,122),(543,-109)),
 ((543,-109),(-543,-109)),
]:
 wall(a,b,"ceiling",385,856, False,light=0.22)
for x,y,yaw in [
 (-283.27,-213.06,pi/6),
 (-384.27,-53.13,pi/6),
 (293.70,-226.01,-pi/6),
 (388.70,-61.46,-pi/6),
]:
 prop("Pillar01","pillar",x,y,0,cell=3.5,yaw=yaw)
 c,s=cos(yaw),sin(yaw)
 base=[
  (x+c*u-s*v,y+s*u+c*v)
  for u,v in [(-29,-29),(29,-29),(29,29),(-29,29)]
 ]
 barriers.extend((*a,*b) for a,b in zip(base,base[1:]+base[:1]))
for x,y,yaw in [
 (-337.67,-134.23,-pi/3),
 (330.70,-138.30,pi/3),
 (346.29,-147.30,pi/3),
]:
 prop("Pillararch01","wood",x,y,300,yaw=yaw)
for x,y,yaw in [
 (-450.99,22.04,120),
 (-145.67,-466.79,120),
 (250.50,-313.56,240),
 (442,18.13,60),
 (154.50,-479.83,60),
 (138.91,-470.83,60),
]:
 prop("Pillararch02","wood",x,y,5,yaw=yaw*pi/180)
for x,y,yaw in [
 (-433.67,32.04,2*pi/3),
 (-241.67,-300.51,-pi/3),
 (234.91,-304.56,-2*pi/3),
 (426.41,27.13,pi/3),
]:
 prop("Pillararch02","wood",x,y,5,yaw=yaw)
 c,s=cos(yaw),sin(yaw)
 foot=[
  (x+c*u-s*v,y+s*u+c*v)
  for u,v in [(79,-10),(96,-10),(96,10),(79,10)]
 ]
 barriers.extend((*a,*b) for a,b in zip(foot,foot[1:]+foot[:1]))
prop("Shelf01",["shelf","grille"],0,-367,43,1.13,2)
barriers.extend(
 [
  (-175,-414,-175,-358),
  (-175,-358,-88,-358),
  (-88,-358,-88,-397),
  (-88,-397,88,-397),
  (88,-397,88,-358),
  (88,-358,175,-358),
  (175,-358,175,-414),
  (175,-414,90,-466),
  (90,-466,-90,-466),
  (-90,-466,-175,-414),
 ]
)
wall((-75,-449),(75,-449),"backlight",7,330, False)
for sign in [-1,1]:
 x=sign*131.5
 wall((x-28,-411),(x+28,-411),"backlight",7,307, False)
 prop("Lamp01","lantern",sign*132-1.2,-364.8,329.4)
 wall((sign*86,-357),(sign*101,-357),"ReliefSide02L",316,366, False)
 wall((sign*44,-403),(sign*75,-403),"ReliefSide01",315,363, False)
 wall((x-13,-356),(x+13,-356),"ReliefLeaf01",352,378, False)
wall((-44,-400),(44,-400),"ReliefFront01",327,385, False)
for layer in ["Front","Rear"]:
 front=layer=="Front"
 for i,z in enumerate([239.2,191.6,149.4,101.9,59.7,6.9]):
  for offset,x in [(0,-131.5),(6,131.5)]:
   y=-378.3 if front else -397.9
   wall(
    (x-28,y),
    (x+28,y),
    f"SideBottle_{layer}{offset + i + 1:02}",
    z,
    z+37.4,
    False,
   )
 for i,z in enumerate([237.6,199.9,155.8]):
  y=-419.8 if front else -436
  wall((-32,y),(32,y), f"CenterTopBottle_{layer}{i + 1:02}",z,z+30, False)
 prop("CenterBottle02", f"CenterLowGlass_{layer}",0,-416.2 if front else -429.2,111.8,1.13)
 for i,z in enumerate([74.1,6.9]):
  prop(
   "CenterBottle03",
   f"CenterLowBottle_{layer}{i + 1:02}",
   -1.3,
   -419.6 if front else -439.4,
   z,
   1.13,
  )
prop("Table01","table",0,-158.215,0,stretch=1.5)
barriers.extend(
 [
  (-360,-113,360,-113),
  (360,-113,325,-173),
  (325,-173,-325,-173),
  (-325,-173,-360,-113),
 ]
)
slab(-58,-162,58,-120,120.7,"mat")
start=len(vertices)
prop("Chest1_A","chest",-283,-96,0,0.62,2)
spot("box",start,-283,-96,24)
barriers.append((-324,-71,-242,-71))
stack_top=120
for left,back,cover in [(-100,-168,"book0"),(-98,-167,"book1")]:
 box(left,back,left+37,back+25,stack_top,stack_top+1,cover)
 box(left+1,back+1,left+36,back+23,stack_top+1,stack_top+5.5,"pages")
 box(left,back+23,left+37,back+25,stack_top+1,stack_top+5.5,cover)
 box(left,back,left+37,back+25,stack_top+5.5,stack_top+6.5,cover)
 stack_top+=6.5
for x,y,z,size in [
 (-96.683,-128.591,120,0.10),
 (-80.023,-155,stack_top,0.11),
 (91.483,-136.427,120,0.106),
]:
 prop("cakestand_object_1","stand",x,y,z,size,9)
prop("Counterchair01","chair",0,-80,0,yaw=-pi)
for x in [-42,42]:
 wall((x-2,-231),(x+2,-231),"chain",322,390, False,light=0.63)
 wall((x,-233),(x,-229),"chain",322,390, False,light=0.63)
box(-48,-235,48,-227,317,323,"lamp")
slab(-48,-235,48,-227,316,"light")
wall((-49/scale,fam_y),(49/scale,fam_y),"fam",0,182, False)
barriers.append((-10,fam_y,10,fam_y))
(assets/"tavern.bin").write_bytes(b"".join(vertices))
with (ROOT/"source/tavern.h").open("w") as f:
 print(f"#define VERTEX_COUNT {len(vertices)}",file=f)
 print(f"#define GALLERY_START {gallery_start}",file=f)
 print(f"#define GALLERY_END {gallery_end}",file=f)
 print(f"#define COUNTER_RIGHT_END {counter_right_end}",file=f)
 print(f"#define COUNTER_LEFT_END {counter_left_end}",file=f)
 print(f"#define COUNTER_END {counter_end}",file=f)
 print(f"#define ROOM_SCALE {scale}f",file=f)
 print(f"#define FAM_Y {fam_y * scale:.2f}f",file=f)
 print("static const struct { float x,y,z,size,phase; } flames[]={",file=f)
 for index in (13,14,15,16,17,18,20,21):
  start,size,_=layout["Prop"][str(index)]
  data=props[start:start+size]
  x,y,z,_,_,_,size,_,_=unpack_from("<9d",data,20)
  phase=unpack_from("<f",data,12)[0]
  print(
   f"    {{{x * scale:.3f}f,{y * scale:.3f}f,{z * scale:.3f}f,{size * scale:.6f}f,{phase:.4f}f}},",
   file=f,
  )
 print("};",file=f)
 print("static const struct { int first,count; float x,y,z; } spots[]={",file=f)
 for key in (
  "gram",
  "box",
  "books",
  "right",
  "left",
  "armor",
  "mirror",
  "door",
  "ice",
  "entrance",
  "backroom",
 ):
  start,n,x,y,z=spots[key]
  print(f"    {{{start},{n},{x:.2f}f,{y:.2f}f,{z:.2f}f}},",file=f)
 print("};",file=f)
 print("static const float barriers[][4] = {",file=f)
 for segment in barriers:
  print("    {"+", ".join(f"{n * scale:.2f}f" for n in segment)+"},",file=f)
 print("};",file=f)
