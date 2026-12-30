import csv
import io
import json
import subprocess
import sys
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
root=Path(__file__).resolve().parents[1]
ds=Path(sys.argv[1])
ui=ds/"assets/textures/Bacchus/Art/UI/Common/Texture"
atlas=Image.new("RGBA",(512,512))
draw=ImageDraw.Draw(atlas)
def font(name,size):
 path=next((root/"game_asset_library/raw/pak").rglob(name+".ufont"))
 return ImageFont.truetype(io.BytesIO(path.read_bytes()[4:]),size)
def art(name,size):
 image=Image.open(ui/(name+".png")).convert("RGBA")
 return image.crop(image.getbbox()).resize(size,Image.Resampling.LANCZOS)
atlas.paste(art("FRAME_HEADING_NORMAL",(224,30)),(0,0))
draw.text((112,9),"MENU",font=font("NotoSerif-Black",15),anchor="mm",fill="#20ce92")
for column,state in enumerate(("Normal","Hovered")):
 image=art("Base_Button_"+state+"_",(240,40))
 for row,label in enumerate(
  ("Drunken Deception","Settings","Title Screen","Quit Game","Back")
 ):
  x,y=column*256,36+row*44
  atlas.paste(image,(x,y))
  draw.text(
   (x+120,y+17),
   label,
   font=font("Oswald-Medium",20),
   anchor="mm",
   fill="white" if column else "#363843",
  )
atlas.paste(art("../../GameOver/daialgue_0316",(400,158)),(0,256))
for i,label in enumerate(
 (
  "Max Intoxication",
  "Lives (number of candles)",
  "Starting Hand Size",
  "Max Hand Size",
  "Souls",
 )
):
 draw.text((1,424+i*19),label,font=font("Oswald-Medium",14),anchor="lm",fill="white")
for i,c in enumerate("0123456789/"):
 draw.text((232+i*13,431),c,font=font("Oswald-Medium",14),anchor="mm",fill="black")
 draw.text((232+i*13,453),c,font=font("Oswald-Medium",16),anchor="mm",fill="white")
draw.text((260,484),"LEVEL",font=font("Oswald-Medium",18),anchor="mm",fill="white")
draw.text((328,484),"/20",font=font("NotoSerif-Black",16),anchor="mm",fill="white")
def audio(folder,name):
 source=ds/"assets/audio/Bacchus/Audio"/folder/(name+".ogg")
 dest=root/"assets"/("story_"+name+".pcm")
 subprocess.run(
  [
   "ffmpeg",
   "-v",
   "error",
   "-y",
   "-i",
   source,
   "-ac",
   "1",
   "-ar",
   "32000",
   "-f",
   "s16le",
   dest,
  ],
  check=True,
 )
 return dest.stat().st_size/64000
audio("SE","OpenMenu")
audio("ME","me007")
with (ds/"catalog/localization/text_en.tsv").open(encoding="utf-8-sig") as f:
 strings={
  row[1]:row[2]
  for row in csv.reader(f,delimiter="\t")
  if len(row)>=3 and row[0]=="System"
 }
with (root/"source/pause_lines.h").open("w") as out:
 print("typedef struct { const char *path,*text; float duration; } MenuLine;",file=out)
 for group,count in [("POSE",5),("SETTINGS",4),("EXIT",3)]:
  print("static const MenuLine "+group.lower()+"_lines[]={",file=out)
  for i in range(count):
   key= f"SYS_{group}_{i:02}0"
   duration=audio("Voice",key)
   print(
    f'    {{"romfs:/story_{key}.pcm",{json.dumps(strings[key])},{duration:.3f}f}},',
    file=out,
   )
   if group=="POSE":
    face=font("RobotoBoldItalic",13)
    caption=Image.new("RGBA",(160,20))
    ImageDraw.Draw(caption).text(
     (80,10),strings[key],font=face,anchor="mm",fill="white"
    )
    atlas.paste(
     caption.resize((110,20),Image.Resampling.LANCZOS),(401,256+i*22)
    )
  print("};",file=out)
atlas.save(root/"assets/pause.png")
