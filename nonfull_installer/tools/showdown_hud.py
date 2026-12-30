import io
import numpy as np
from battle_assets import ROOT,dds_image,english,game,image,sources,unpack_from
from PIL import Image,ImageDraw,ImageEnhance,ImageFont,ImageOps
from showdown_motion import pak
from tavern_mesh import mesh
def texture(name):
 p=next(game.rglob("T_"+name+".ubulk"))
 sources.add(p)
 b=p.with_suffix(".uexp").read_bytes()
 w,h=unpack_from("<II",b,b.index(b"PF_")-16)
 fmt=(16,77) if b"PF_DXT5" in b else (8,71)
 return dds_image(p.read_bytes(),w,h,*fmt).convert("RGB")
def prop(name,tex,w,h):
 v,sections=mesh(name)
 sources.add(next(game.rglob("SM_"+name+".uexp")))
 v=np.array(v)
 v[:,2]*=-1
 for i,n in ((0,w),(2,h)):
  v[:,i]-=v[:,i].min()
  v[:,i]*=(n-1)/v[:,i].max()
 pixels=np.zeros((h,w,4),np.uint8)
 depth=np.full((h,w),np.inf)
 for tri in v[np.array(sections[0][1]).reshape(-1,3)]:
  coords=tri[:,[0,2]]
  try:
   inv=np.linalg.inv(np.column_stack((coords,np.ones(3))))
  except np.linalg.LinAlgError:
   continue
  x,y=np.floor(coords.min(axis=0)).astype(int)
  r,b=np.ceil(coords.max(axis=0)).astype(int)
  yy,xx=np.mgrid[y:b,x:r]
  weights=np.stack([xx+0.5,yy+0.5,np.ones_like(xx)],axis=-1)@inv
  z=weights@tri[:,1]
  ok=(weights.min(axis=2)>=0)&(z<depth[yy,xx])
  j,i=yy[ok],xx[ok]
  depth[j,i]=z[ok]
  u,t=(weights[ok]@tri[:,3:]).T
  pixels[j,i,:3]=tex[
   (t*len(tex)).astype(int)%len(tex),(u*len(tex)).astype(int)%len(tex)
  ]
  pixels[j,i,3]=255
 return Image.fromarray(pixels)
atlas=Image.new("RGBA",(1024,512))
areas={}
def add(name,im,x,y,w,h):
 assert x+w<=1024 and y+h<=512
 assert all(
  x+w<=a or a+c<=x or y+h<=b or b+d<=y for a,b,c,d in areas.values()
 ),name
 atlas.paste(im.resize((w,h),Image.Resampling.LANCZOS),(x,y))
 areas[name]=(x,y,w,h)
def font(name,size):
 path=next(pak.rglob(name+".ufont"))
 sources.add(path)
 return ImageFont.truetype(io.BytesIO(path.read_bytes()[4:]),size)
board=np.asarray(texture("Board01_C"))
add(
 "BOARD",ImageEnhance.Brightness(prop("Board01",board,384,496)).enhance(0.35),0,0,144,186
)
add("TUBE",prop("BoardTube01",board,32,512),146,0,10,160)
chain=prop("ChainShelf01",np.asarray(texture("ChainShelf01_C")),512,1348)
add(
 "RACK",ImageEnhance.Brightness(chain.crop((0,790,512,1348))).enhance(0.33),158,0,216,236
)
noise=texture("BoardLiquid_FlowNoise").convert("L")
for i,colors in enumerate([("#d22e86","#ffaadb"),("#19ab89","#acffe5")]):
 add("LIQUID"+str(i),ImageOps.colorize(noise,*colors),376+12*i,0,10,128)
for name,pat,x,y,w,h in [
 ("DIVIDER","*BOARDlayout*shikiri",402,0,5,112),
 ("SCORELINE","*BOARDlayout*line_Dup_0",410,0,58,8),
 ("STICKER","*BOARDlayout*rule01",410,10,42,42),
 ("SHADOW","*fam_serif_shadow",470,0,400,68),
 ("NEXT","fam_serif_Wait_icon",410,54,30,14),
 ("MONEY","*Money_obi",470,70,164,39),
 ("PANEL","Art/UI/GameOver/daialgue_0316",470,112,320,76),
 ("DARK","*normal_obi_1W_Dup_0",800,72,200,45),
 ("FOCUS","*focus_obi_1W_Dup_0",800,120,200,45),
 ("ALCLINE","line_alcohol",470,191,160,9),
 ("OBI","obi_0316",470,202,280,19),
]:
 im=image(pat)
 add(name,ImageOps.flip(im) if name=="NEXT" else im,x,y,w,h)
for i,n in enumerate([1,4,7,10]):
 im=image(f"T_GLASS_A_TYPEA_LOOP_{n:04}")
 add("CUP"+str(i),im.crop((390,455,810,1040)),i*38,190,37,52)
for i in range(1,10):
 im=image(f"T_GLASS_A_TYPEA_SELECT_{i:04}")
 add("SELECTED"+str(i),im.crop((300,200,900,1100)),i*54-54,245,52,78)
for i,n in enumerate([1,2,3,5,6,8,9,10]):
 add("RULEPIC"+str(n),image(f"RuleIcon_{n:02}"),490+i*66,245,64,40)
draw=ImageDraw.Draw(atlas)
for i,t in enumerate(["FEMME","YOU","TURN","Level","Round"]):
 f=font("NotoSerif-Black",16)
 draw.text((550+i*93,310),t,font=f,anchor="mm",fill="white")
 areas["TITLE"+str(i)]=(504+i*93,297,92,25)
for row,(name,size,letters) in enumerate(
 [("AM",34,"0123456789-?+"),("OS",20,"".join(map(chr,range(32,127))))]
):
 f=font("Amarante-Regular" if not row else "Oswald-Medium",size)
 x,y=0,326 if not row else 376
 for i,ch in enumerate(letters):
  w=int(f.getlength(ch)+4)
  if x+w>=1024:
   x,y=0,y+34
  draw.text(
   (x+2,y+(35 if not row else 23)),
   ch,
   anchor="ls",
   font=f,
   stroke_width=2,
   stroke_fill="#130912",
   fill="#fff9ee",
  )
  areas[name+str(i)]=(x,y,w,46 if not row else 32)
  x+=w+1
ui=english("UI")
for row,state in enumerate(["Normal","Hovered"]):
 base=image("*AcceptBUTTON_Base_Button_"+state)
 for i in range(3):
  tile=base.copy()
  label=ui[f"SYS_05BTN_CHO_{i:02}0"]
  ImageDraw.Draw(tile).text(
   (470,69),
   label,
   font=font("Oswald-Medium",62),
   fill="white" if row else "#39424c",
   anchor="mm",
  )
  add(f"CHOICE{row}_{i}",tile,i*191,446+row*33,188,33)
greeting=english("Bar_Femme")["BAR_F_NEXTBATTLE_PHASE000_060"]
caption=Image.new("RGBA",(800,60))
ImageDraw.Draw(caption).text(
 (400,27),
 greeting,
 font=font("Oswald-Medium",39),
 anchor="mm",
 fill="white",
 stroke_width=3,
 stroke_fill="#130912",
)
caption=caption.transform(
 caption.size,Image.Transform.AFFINE,(1,0.16,-5,0,1,0),Image.Resampling.BICUBIC
)
caption=caption.crop(caption.getbbox())
add("GREETING",caption,625,449,396,28)
atlas.save(ROOT/"assets/hud.png")
with (ROOT/"source/hud.h").open("w") as f:
 print("enum HudArt {",",".join(areas),"};",file=f)
 print("static const int hud_rect[][4]={",file=f)
 for r in areas.values():
  print("    {"+",".join(map(str,r))+"},",file=f)
 print("};",file=f)
(ROOT/"docs/hud-assets.txt").write_text(
 "\n".join(str(p.relative_to(ROOT)) for p in sorted(sources))+"\n"
)
