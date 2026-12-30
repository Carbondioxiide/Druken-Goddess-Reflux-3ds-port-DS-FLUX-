import json
import re
from struct import unpack_from
from PIL import Image
from unreal import MESHES,ROOT,dds_image
game=MESHES.parents[3]
sources=set()
def english(table):
 path=game/"Text"/ f"DA_LocalizeTextData_{table}.uexp"
 sources.add(path)
 data=path.read_bytes()
 pos=2
 def integer():
  nonlocal pos
  n=unpack_from("<i",data,pos)[0]
  pos+=4
  return n
 def string():
  nonlocal pos
  n=integer()
  end=pos+(n if n>=0 else -2*n)
  value=data[pos:end].decode("ascii" if n>=0 else "utf-16le")
  pos=end
  return value.rstrip("\0")
 languages=[string() for _ in range(integer())]
 result={}
 for _ in range(integer()):
  pos+=2
  key=string()
  values=[string() for _ in range(integer())]
  result[key]=values[languages.index("en")]
 return result
def image(pattern):
 p=next(game.rglob(pattern+".uexp"))
 sources.add(p)
 data=p.read_bytes()
 off=data.index(b"PF_")
 w,h,layers=unpack_from("<III",data,off-16)
 fmt=data[off:].split(b"\0",1)[0]
 block,dxgi={b"PF_DXT1":(8,71),b"PF_DXT5":(16,77),b"PF_BC7":(16,98)}[fmt]
 size=((w+3)//4)*((h+3)//4)*block
 start=off+len(fmt)+1+12
 assert unpack_from("<III",data,start+size*layers)==(w,h,layers),pattern
 return dds_image(data[start:start+size],w,h,block,dxgi).convert("RGBA")
def original_mat():
 path=MESHES.parent/"Texture/T_MAT_BASE.uexp"
 sources.add(path)
 return dds_image(path.read_bytes()[113:-28],2160,792,8,71)
def build():
 atlas=Image.new("RGBA",(1024,1024))
 rects={}
 def put(name,im,x,y,w,h):
  assert x+w<=1024 and y+h<=1024
  assert all(
   x+w<=a or a+c<=x or y+h<=b or b+d<=y for a,b,c,d in rects.values()
  ),name
  rects[name]=x,y,w,h
  atlas.paste(im.resize((w,h),Image.Resampling.LANCZOS),(x,y))
 cards=[
  "Check",
  "Twohand",
  "Cooldown",
  "Demonblessing",
  "Madnessbell",
  "Breakthrough",
  "Doping",
  "Heavenhell",
  "Pukeykiss",
  "Resetshot",
 ]
 for i,name in enumerate(cards):
  put(f"CARD{i}",image(f"T_CARD_I_*_{name}_*_LEVEL1"),i*100,512,96,170)
 abv=[]
 weights,specials=[],[]
 bottle_width=[]
 for i in range(12):
  number=(i+1)*10
  bottle=image(f"T_BOTTLE_I_*_{number:03}")
  bottle=bottle.crop(bottle.getbbox())
  bottle_width.append(min(55,round(81*bottle.width/bottle.height)))
  put(f"BOTTLE{i}",bottle,i*64,686,60,108)
  p=game/"Gameplay/MainGame/Drink"/ f"DA_Drink_{number:04}.uexp"
  sources.add(p)
  raw=p.read_bytes().split(b"_00\0")[1]
  entries=re.findall(rb"\x00\x05([\xfc-\xfe])\xff\xff\xff(....)",raw,re.DOTALL)
  assert [ref[0] for ref,_ in entries]==[254,253,252]
  weights.extend(unpack_from("<I",w)[0] for _,w in entries)
  imports=p.with_suffix(".uasset")
  sources.add(imports)
  ids=[int(n) for n in re.findall(rb"\0DA_SkillItemV2_(\d{4})\0",imports.read_bytes())]
  assert ids[:3]==[1,2,3] and len(ids) in (3,4)
  specials.append(ids[3]-1 if len(ids)==4 else 10)
  abv.append(unpack_from("<i",raw,0 if i<2 else 1+(i==11))[0])
 for i,name in enumerate(["TYPEA_LOOP_0001","TYPEB_0001"]):
  glass=image("T_GLASS_A_"+name)
  put(f"GLASS{i}",glass.crop(glass.getbbox()),768+i*96,686,88,124)
 put("COIN",image("*money_coin"),960,686,64,64)
 put("BANNER",image("DialogueBox_Obi_White"),324,820,400,52)
 table_path=ROOT/"assets/tavern.png"
 table=Image.open(table_path).crop((512,256,768,512))
 put("TABLE",table,0,800,320,224)
 put("MAT",original_mat(),324,880,320,120)
 atlas.crop((0,512,1024,1024)).save(ROOT/"assets/battle.png")
 rects={name:(x,y-512,w,h) for name,(x,y,w,h) in rects.items()}
 targets=[]
 for level in range(1,6):
  path=next(game.rglob(f"DA_GameLevel_{level:02}.uexp"))
  sources.add(path)
  data=path.read_bytes()
  if level<5:
   pos=data.index(b"\x80\x09\x0b")
   for i in range(3):
    targets.append(unpack_from("<i",data,pos+3+i*7)[0])
  else:
   pos=16
   for i in range(99):
    masked=data[pos]==128
    assert data[pos+1]==9 and (not masked or data[pos+2]==8)
    targets.append(unpack_from("<i",data,pos+10+masked)[0])
    pos+=15 if masked else 18
 status=next(game.rglob("DT_PlayerLevelStatus.uexp"))
 sources.add(status)
 rows=re.split(rb"\0\0\0\0(?=[\x80\x00]\x11)",status.read_bytes())[1:]
 assert len(rows)==20
 def field(row,index):
  mask=row[2] if row[0] else 0
  if mask&(1<<index):
   return 0
  offset=(3 if row[0] else 2)+4*(index-(mask&((1<<index)-1)).bit_count())
  return unpack_from("<i",row,offset)[0]
 initial=[field(row,3) for row in rows]
 limits=[field(row,4) for row in rows]
 levels=[unpack_from("<i",row,3 if row[0] else 2)[0] for row in rows[1:]]
 capacity=[
  unpack_from("<i",row,(3 if row[0] else 2)+(8 if i else 0))[0]
  for i,row in enumerate(rows)
 ]
 drinks,tricks,rules,lines,chats=map(
  english,["Drink","Trick","FamRule","Battle","BarTalk"]
 )
 names=[drinks[f"SYS_02BOT_{n * 10}_00"] for n in range(1,13)]
 card_names=[tricks[f"SYS_00TRK_{n:02}_00"] for n in range(1,11)]
 rule_names=[""]+[rules.get(f"SYS_01RUL_{n:02}_00","") for n in range(1,20)]
 def quotes(prefix):
  return [v for k,v in lines.items() if k.startswith("BATTLE_"+prefix+"_PHASE000")][
   :6 if prefix=="B-CHOICE" else 5
  ]
 with (ROOT/"source/battle_data.h").open("w") as out:
  print("enum BattleArt {",",".join(rects),"};",file=out)
  print("static const int art[][4] = {",file=out)
  for r in rects.values():
   print("    {"+",".join(map(str,r))+"},",file=out)
  print("};",file=out)
  print("static const int strength[] = {"+",".join(map(str,abv))+"};",file=out)
  for key,nums in [
   ("targets",targets),
   ("level_cost",levels),
   ("capacity",capacity),
   ("bottle_width",bottle_width),
   ("initial_hand",initial),
   ("hand_limit",limits),
   ("draw_weight",weights),
   ("special_card",specials),
  ]:
   print("static const int "+key+"[] = {"+",".join(map(str,nums))+"};",file=out)
  for name,values in [
   ("drink_name",names),
   ("card_name",card_names),
   ("rule_name",rule_names),
   ("offer_line",quotes("BOTTLE")),
   ("pick_line",quotes("B-CHOICE")),
   ("win_line",quotes("WIN")),
   ("low_line",quotes("D-LOW")),
   ("high_line",quotes("D-HIGH")),
   ("rule_line",[lines["BATTLE_F-TRICK_FIRST_000"]]),
   ("toast_line",quotes("CHEERS")),
   ("chat_line",list(chats.values())[:12]),
  ]:
   print(f"static const char *const {name}[] = {{",file=out)
   for value in values:
    print("    "+json.dumps(value.replace("\n"," "))+",",file=out)
   print("};",file=out)
 (ROOT/"docs/battle-assets.txt").write_text(
  "Table: assets/tavern.png\n"
  +"".join(str(p.relative_to(game))+"\n" for p in sorted(sources))
 )
if __name__=="__main__":
 build()
