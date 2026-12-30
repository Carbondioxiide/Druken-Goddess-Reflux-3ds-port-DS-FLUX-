import json
import subprocess
import tempfile
from pathlib import Path
from battle_assets import ROOT,english,game
def decode(key,name,tmp):
 audio=Path(tmp)/"voice.ueba"
 wav=audio.with_suffix(".wav")
 src=game/"Audio/Voice"/key
 export=src.with_suffix(".uexp").read_bytes()
 start=export.index(b"ABEU")
 audio.write_bytes(export[start:start+28]+src.with_suffix(".ubulk").read_bytes())
 subprocess.run(["vgmstream-cli","-i","-o",wav,audio],check=True,stdout=subprocess.DEVNULL)
 subprocess.run(
  [
   "ffmpeg",
   "-v",
   "error",
   "-y",
   "-i",
   wav,
   "-ac",
   "1",
   "-ar",
   "32000",
   "-f",
   "s16le",
   ROOT/"assets"/name,
  ],
  check=True,
 )
lines=english("Bar_Femme")
events=english("Event")
rows,loss=[],[]
with tempfile.TemporaryDirectory() as tmp:
 for i in range(10):
  key= f"BAR_F_NEXTBATTLE_PHASE000_{i:02}0"
  name= f"approach{i}.pcm"
  decode(key,name,tmp)
  text=lines[key].replace("\n"," ")
  rows.append(f'    {{"romfs:/{name}", {json.dumps(text)}}},')
 for i in range(8):
  key= f"EVE_010_{i:02}0"
  name= f"loss{i}.pcm"
  decode(key,name,tmp)
  loss.append(f'    {{"romfs:/{name}", {json.dumps(events[key])}}},')
 story=[]
 for group in ("000","021","022","023","030","040","END01"):
  for key,text in events.items():
   if not key.startswith("EVE_"+group+"_"):
    continue
   name="story_"+key+".pcm"
   path="NULL"
   duration=0
   if (game/"Audio/Voice"/(key+".uexp")).exists():
    decode(key,name,tmp)
    path= f'"romfs:/{name}"'
    duration=(ROOT/"assets"/name).stat().st_size/64000
   story.append((key,path,text,duration))
 for mood,n in [("LOW",4),("HIGH",5)]:
  for i in range(n):
   key= f"BATTLE_D-{mood}_PHASE000_{i:02}0"
   decode(key, f"story_{mood}{i}.pcm",tmp)
(ROOT/"source/story.h").write_text(
 ""
 "enum StoryLine {\n"+"".join(f"    {key},\n" for key,*_ in story)+"};\n"
 "static const struct { const char *path,*text; float duration; } script[]={\n"
 +"".join(
  f"    [{key}]={{{path},{json.dumps(text)},{duration:.3f}f}},\n"
  for key,path,text,duration in story
 )
 +"};\n"
)
(ROOT/"source/approach.h").write_text(
 ""
 "static const struct { const char *path, *text; } greetings[] = {\n"
 +"\n".join(rows)
 +"\n};\n"
 "static const struct { const char *path, *text; } loss_lines[] = {\n"
 +"\n".join(loss)
 +"\n};\n"
)
