import subprocess
import numpy as np
from battle_assets import ROOT,dds_image,game,image,unpack_from
from PIL import Image,ImageChops
pak=next((ROOT/"game_asset_library/raw/pak").glob("*/Content/Bacchus"))
clips={
 "IDLE":"STANDBY_A_TYPEA_01",
 "BLINK":"STANDBY_A_TYPEA_MABATAKI",
 "TIPSY":"STANDBY_A_TYPEB",
 "SUGGEST":"SUGGEST_A_TYPEA",
 "SHUFFLE":"SHUFFLE_A_TYPEB",
 "CHEERS":"CHEERS_A_TYPEA",
 "SIP":"DRINK_A_TYPEA_01",
 "GULP":"DRINK_B_TYPEA_01",
 "REACT":"RESULT_A_TYPEA_02",
 "NOD":"YES_A_TYPEA",
 "DEFEAT":"WIN_A_TYPEB",
}
hands={
 "WAIT":"Choise_Wait",
 "YES":"Choise_Yes",
 "NO":"Choise_No",
 "HOLD":"Player_WaitCheer",
 "RAISE":"Player_Cheer",
 "DRINK":"Player_Drink",
}
skills=[
 "LIGHTER_A",
 "TWOHAND_A",
 "ICEPICK_A",
 "PRAY_A",
 "BELL_A",
 "HAMMER_A",
 "DOPING_A",
 "COINTOSS_A_01",
 "PUKEYKISS_A",
 "RESETSHOT_A",
]
def key(im):
 r,g,b=im.split()[:3]
 high=ImageChops.lighter(r,b)
 alpha=ImageChops.subtract(g,high).point(lambda v:max(0,min(255,280-v*2)))
 return Image.merge("RGBA",(r,ImageChops.darker(g,high),b,alpha))
def tiled(im):
 pix=np.asarray(im,dtype=np.uint16)>>4
 data=(pix[:,:,0]<<12)|(pix[:,:,1]<<8)|(pix[:,:,2]<<4)|pix[:,:,3]
 return (
  data.reshape(32,2,2,2,32,2,2,2)
  .transpose(0,4,1,5,2,6,3,7)
  .astype("<u2")
  .tobytes()
 )
def frames(path,wide=False,close=False):
 crop="crop=1080:1080:550:0," if close else "crop=ih:ih,"
 data=subprocess.check_output(
  [
   "ffmpeg",
   "-loglevel",
   "error",
   "-i",
   path,
   "-an",
   "-vf",
   "fps=12,scale=512:512" if wide else "fps=12,"+crop+"scale=512:512",
   "-pix_fmt",
   "rgb24",
   "-f",
   "rawvideo",
   "-",
  ]
 )
 for frame in np.frombuffer(data,np.uint8).reshape(-1,512,512,3):
  yield key(Image.fromarray(frame)).resize((256,256),Image.Resampling.LANCZOS)
def layers(path,crop):
 b=path.read_bytes()
 off=b.index(b"PF_")
 w,h,n=unpack_from("<III",b,off-16)
 start=b.index(b"\0",off)+13
 fmt={b"PF_BC7":98,b"PF_DXT5":77,b"PF_DXT1":71}[b[off:start-13]]
 block=8 if fmt==71 else 16
 size=w*h*block//16
 for i in range(n):
  pos=start+i*size
  im=key(dds_image(b[pos:pos+size],w,h,block,fmt))
  if crop:
   im=im.crop((400,0,1480,1080))
  yield im.resize((256,256),Image.Resampling.LANCZOS)
def bust():
 for stage,last in [("01",30),("02",37)]:
  prefix="T_FAM_PUKE_A_"+stage
  layers=[]
  for side in ["BACK","FRONT"]:
   layers.append(
    {int(p.stem[-4:]):p.stem for p in game.rglob(prefix+"_"+side+"_????.uexp")}
   )
  cache={}
  for n in range(1,last,2):
   im=Image.new("RGBA",(256,256))
   for layer in layers:
    name=layer[max(k for k in layer if k<=n)]
    if name not in cache:
     cache[name]=(
      image(name)
      .crop((420,0,1500,1080))
      .resize((256,256),Image.Resampling.LANCZOS)
     )
    im.alpha_composite(cache[name])
   yield im
def append_idle_clips():
 with (
  (ROOT/"assets/motion.bin").open("ab") as out,
  (ROOT/"source/motion.h").open("a") as header,
 ):
  for name,suffix in [("PUMP","B_02"),("LEAN","C_03"),("PEEK","C_01")]:
   path=next(pak.rglob(f"T_FAM_STANDBY_A_TYPE{suffix}.mp4"))
   start=out.tell()//131072
   for im in frames(path):
    out.write(tiled(im))
   print(
    f"static const Clip clip_{name}={{{start},{out.tell() // 131072 - start}}};",
    file=header,
   )
if __name__=="__main__":
 preview=Image.new("RGB",(640,512),"#3a1c30")
 with (
  (ROOT/"assets/motion.bin").open("wb") as out,
  (ROOT/"source/motion.h").open("w") as header,
 ):
  print("typedef struct { int start,count; } Clip;",file=header)
  for i,(name,source) in enumerate({**clips,**hands,"BUST":"T_FAM_PUKE_A"}.items()):
   if name=="BUST":
    images=list(bust())
    path=next(game.rglob(source+"_01_BACK_0001.uexp"))
   elif name in clips:
    path=next((pak/"Movie/Fam").rglob("T_FAM_"+source+".mp4"))
    images=list(frames(path))
   else:
    path=next(game.rglob("T2DArray_"+source+".uexp"))
    images=list(layers(path,source.startswith("Choise")))
   print(
    f"static const Clip clip_{name}={{{out.tell() // 131072},{len(images)}}};",
    file=header,
   )
   for im in images:
    out.write(tiled(im))
   im=images[len(images)//2].resize((128,128))
   preview.paste(im,(i%5*128,i//5*128),im)
 preview.save(ROOT/"build/motion.png")
 with (
  (ROOT/"assets/motion.bin").open("ab") as out,
  (ROOT/"source/motion.h").open("a") as header,
 ):
  print("static const Clip skills[]={",file=header)
  for source in skills+["RULE_CUTIN"]:
   path=next((pak/"Movie").rglob("*_"+source+".mp4"))
   start=out.tell()//131072
   for im in frames(path, True):
    out.write(tiled(im))
   print(f"    {{{start},{out.tell() // 131072 - start}}},",file=header)
  print("};",file=header)
  for name,n in [("SMILE",3),("LOOK",2),("CLOSED",5),("RECOVER",12)]:
   path=next(pak.rglob(f"T_FAM_STANDBY_A_TYPEA_{n:02}.mp4"))
   start=out.tell()//131072
   for im in frames(path,close=name!="RECOVER"):
    out.write(tiled(im))
   print(
    f"static const Clip clip_{name}={{{start},{out.tell() // 131072 - start}}};",
    file=header,
   )
 append_idle_clips()
