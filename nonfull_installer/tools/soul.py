import json
import re
import unicodedata
from struct import unpack_from
from battle_assets import ROOT,english,game,image
from PIL import Image
from showdown_motion import frames,pak,tiled
talk,skills=english("Bar_Souls"),english("SoulsSkill")
base=game/"Gameplay/MainGame"
paths=sorted((base/"Soul").glob("DA_Soul_*.uexp"))
keys=["SOULS_"+p.stem[8:].upper() for p in paths]
assert len(keys)==54
families=["PRIDE","SLOTH","LUST","WRATH","GREED","ENVY","GLUTTONY"]
groups=sorted((game/"Art/Character/Ghost/Texture").iterdir())
atlas=Image.new("RGBA",(512,512))
animation=[]
for i,group in enumerate(groups):
 sprites=sorted(group.glob("*_????.uexp"))
 assert len(sprites)==8
 for j,path in enumerate(sprites):
  frame=image(path.stem).resize((256,256),Image.Resampling.LANCZOS)
  animation.append(tiled(frame))
  tile=frame.resize((48,46),Image.Resampling.LANCZOS)
  n=i*8+j
  atlas.paste(tile,(n%10*50,n//10*46))
atlas.save(ROOT/"assets/soul.png")
def quote(s):
 return json.dumps(unicodedata.normalize("NFKC",s))
header=[
 "#pragma once",
 "enum SoulID { NO_SOUL, "+",".join(k[6:] for k in keys)+", SOUL_COUNT };",
 "static const struct { const char *name,*offer,*accept,*effect;",
 "    int art,price,weight,level,needs,drink,rank; } soul_data[SOUL_COUNT]={",
 "    {0},",
]
for p,key in zip(paths,keys):
 raw=p.read_bytes()
 names=p.with_suffix(".uasset").read_bytes()
 kind,family=key[6:].split("_")
 rank=int(family[-2:])
 family=family[:-2]
 drink=families.index(family) if family in families else -1
 prev=[k for k in keys if k!=key and k.encode()+b"\0" in names]
 assert len(prev)<=1
 req=keys.index(prev[0])+1 if prev else 0
 tail=raw.split(b"_020\0")[-1][40:]
 level=1
 weight=1
 cost=unpack_from("<I",tail)[0]
 if kind=="SPECIAL":
  assert b"::WallMirror" in names
  level=1 if family=="SILVER" else 2
  cost=0
 elif family=="ICE":
  assert b"::ToiletMirror" in names
 elif kind=="UNIQUE":
  weight=unpack_from("<I",tail,4)[0]
  if raw[4:6]==b"\x01\x02" and tail[16:18] in (b"\0\x03",b"\x03\x03") and rank==1:
   level=unpack_from("<I",tail,18)[0]
  if family=="ENVY":
   level=1
 assert cost in (0,10,50) and 1<=level<=5
 flipbook=re.search(rb"/Animation/PF_(\w+)\0",names)[1].decode()
 if flipbook=="GHOST_A_01_SpecialTrick":
  flipbook+= f"_{50 + 10 * drink:03}"
 art=next(i for i,g in enumerate(groups) if g.name=="T_"+flipbook)
 name=skills[key+"_NAME"]
 offer,accept=talk[key+"_010"],talk[key+"_020"]
 effect=skills[key+"_TEXT"]
 assert offer and accept
 fields=[quote(x) for x in (name,offer,accept,effect)]
 header.append(
  "    {"
  +", ".join(fields+[str(n) for n in (art,cost,weight,level,req,drink,rank)])
  +"},"
 )
header+=["};"]
(ROOT/"source/soul_data.h").write_text("\n".join(header)+"\n")
with (ROOT/"assets/pray.bin").open("wb") as out:
 for frame in frames(next(pak.rglob("T_PLAYER_PRAY_SOUL_A.mp4")), True):
  out.write(tiled(frame))
 assert out.tell()==50*131072
 out.writelines(animation)
