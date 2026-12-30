import csv
import io
import json
import subprocess
import sys
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
assets=Path(sys.argv[1])/"assets"
dest=Path(__file__).resolve().parents[1]/"assets"
ui=assets/"textures/Bacchus/Art/UI/GameOver"
atlas=Image.new("RGBA",(512,256))
for name,x,y,w,h in [
 ("line_0316",0,0,480,3),
 ("EXPbar_Negative",0,124,384,18),
 ("EXPbar_Positive",0,144,384,18),
 ("../Common/Texture/Base_Button_Normal_",0,164,232,46),
 ("../Common/Texture/Base_Button_Hovered_",266,76,232,46),
 ("../Common/Texture/HELP_ICON",240,164,48,48),
 ("../Daialogue/DialogueBox_Obi_White",0,214,356,40),
]:
 image=Image.open(ui/(name+".png")).convert("RGBA")
 image=image.crop(image.getbbox())
 atlas.paste(image.resize((w,h),Image.Resampling.LANCZOS),(x,y))
def font(name,size):
 path=next((dest.parent/"game_asset_library/raw/pak").rglob(name+".ufont"))
 return ImageFont.truetype(io.BytesIO(path.read_bytes()[4:]),size)
draw=ImageDraw.Draw(atlas)
draw.text(
 (184,233),"Autosave Complete",font=font("NotoSerif-Black",27),anchor="mm",fill="black"
)
draw.text((116,184),"OK",font=font("Oswald-Medium",27),anchor="mm",fill="#363843")
draw.text((382,96),"OK",font=font("Oswald-Medium",27),anchor="mm",fill="white")
draw.text((410,183),"LEVEL",font=font("NotoSerif-Black",30),anchor="mm",fill="white")
for i,label in enumerate(
 ["Max Intoxication","Starting Hand Size","Max Hand Size","Lives (number of candles)"]
):
 draw.text((0,20+i*29),label,font=font("Oswald-Medium",23),anchor="lm",fill="white")
for i,c in enumerate("0123456789/"):
 draw.text((276+20*i,25),c,font=font("Oswald-Medium",23),anchor="mm",fill="black")
 draw.text((276+20*i,61),c,font=font("Oswald-Medium",23),anchor="mm",fill="#b5b2b7")
atlas.save(dest/"player_level.png")
subprocess.run(
 [
  "ffmpeg",
  "-v",
  "error",
  "-y",
  "-i",
  assets/"audio/Bacchus/Audio/SE/LevelUp.ogg",
  "-ac",
  "1",
  "-ar",
  "32000",
  "-f",
  "s16le",
  dest/"story_LevelUp.pcm",
 ],
 check=True,
)
with (assets.parent/"catalog/localization/text_en.tsv").open(encoding="utf-8-sig") as f:
 lines={r[1]:r[2] for r in csv.reader(f,delimiter="\t") if len(r)>=3}
with (dest.parent/"source/recovery.h").open("w") as out:
 print("static const struct { const char *path,*text; float duration; } recovery[]={",file=out)
 for i in range(11):
  key= f"BAR_F_START000_PHASE000_{i:02}0"
  pcm=dest/ f"story_{key}.pcm"
  subprocess.run(
   [
    "ffmpeg",
    "-v",
    "error",
    "-y",
    "-i",
    assets/ f"audio/Bacchus/Audio/Voice/{key}.ogg",
    "-ac",
    "1",
    "-ar",
    "32000",
    "-f",
    "s16le",
    pcm,
   ],
   check=True,
  )
  text=json.dumps(" ".join(lines[key].split()),ensure_ascii=False)
  print(f'    {{"romfs:/{pcm.name}",{text},{pcm.stat().st_size / 64000:.3f}f}},',file=out)
 print("};",file=out)
