import argparse
import io
import os
import struct
import subprocess
import tempfile
from pathlib import Path
from PIL import Image,ImageChops,ImageDraw
DEFAULT_GAME=Path.home()/".local/share/Steam/steamapps/common/PUKEY_GODDESS_SHOT_TRICK"
PAK_NAME="PUKEY_GODDESS_SHOT_TRICK/Content/Paks/PUKEY_GODDESS_SHOT_TRICK-Windows.pak"
PAKS_DIR="PUKEY_GODDESS_SHOT_TRICK/Content/Paks"
MOVIE_ROOT="PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/Movie"
RESAMPLE=Image.Resampling.LANCZOS
def game_frame(repak,pak,movie,seconds):
 with tempfile.TemporaryDirectory() as temp:
  path=Path(temp)/"source.mp4"
  with path.open("wb") as out:
   subprocess.run(
    [repak,"get",str(pak), f"{MOVIE_ROOT}/{movie}"],stdout=out,check=True
   )
  frame=subprocess.run(
   [
    "ffmpeg",
    "-v",
    "error",
    "-ss",
    str(seconds),
    "-i",
    str(path),
    "-frames:v",
    "1",
    "-f",
    "image2pipe",
    "-vcodec",
    "png",
    "-",
   ],
   stdout=subprocess.PIPE,
   check=True,
  ).stdout
 return Image.open(io.BytesIO(frame)).convert("RGB")
def fill(image,size):
 w,h=size
 scale=max(w/image.width,h/image.height)
 image=image.resize((round(image.width*scale),round(image.height*scale)),RESAMPLE)
 x=(image.width-w)//2
 y=(image.height-h)//2
 return image.crop((x,y,x+w,y+h))
def game_button(retoc,paks):
 with tempfile.TemporaryDirectory() as temp:
  subprocess.run(
   [retoc,"to-legacy",str(paks),temp,"-f","title03_Button_Normal_","--no-shaders"],
   check=True,
  )
  matches=list(Path(temp).rglob("title03_Button_Normal_.uexp"))
  if len(matches)!=1:
   raise RuntimeError("Could not find the game's title03 button texture")
  data=matches[0].read_bytes()
  width,height=struct.unpack_from("<II",data,4)
  if not (0<width<=2048 and 0<height<=2048):
   raise ValueError("Unexpected button texture dimensions")
  length=((width+3)//4)*((height+3)//4)*16
  if len(data)!=length+140 or b"PF_BC7" not in data[:108]:
   raise ValueError("Unsupported button pixel format/layout")
  dds=(
   b"DDS "
   +struct.pack("<7I",124,0x81007,height,width,length,0,1)
   +bytes(44)
   +struct.pack("<II4s5I",32,4,b"DX10",0,0,0,0,0)
   +struct.pack("<5I",0x1000,0,0,0,0)
   +struct.pack("<5I",98,3,0,1,0)
  )
  decoded=Image.open(io.BytesIO(dds+data[108:-32])).convert("RGBA")
 result=Image.new("RGBA",decoded.size,(0,0,0,0))
 footprint=Image.new("L",decoded.size,0)
 ImageDraw.Draw(footprint).rounded_rectangle(
  (2,2,decoded.width-3,decoded.height-3),radius=40,fill=255
 )
 result.putalpha(ImageChops.multiply(decoded.getchannel("A"),footprint))
 return result
def main():
 parser=argparse.ArgumentParser(description="Convert menu art from the Steam installation")
 parser.add_argument("--game",type=Path,default=DEFAULT_GAME)
 parser.add_argument("--repak",default=os.environ.get("REPAK","repak"))
 parser.add_argument("--retoc",default=os.environ.get("RETOC","retoc"))
 args=parser.parse_args()
 pak=args.game/PAK_NAME
 if not pak.is_file():
  parser.error(f"Game archive not found: {pak}")
 output=Path(__file__).resolve().parents[1]/"assets"
 output.mkdir(exist_ok=True)
 door=game_frame(args.repak,pak,"Event/T_PRERENDER_TITLE.mp4",1.2)
 fill(door,(400,240)).save(output/"top.png",optimize=True)
 fill(door,(320,240)).save(output/"bottom.png",optimize=True)
 framed_picture=game_frame(args.repak,pak,"Logo/T_PRERENDER_OP_EN.mp4",27.15)
 frame=fill(framed_picture,(400,240)).convert("RGBA")
 for y in range(29,212):
  for x in range(19,382):
   frame.putpixel((x,y),(0,0,0,0))
 frame.save(output/"frame.png",optimize=True)
 button=game_button(args.retoc,args.game/PAKS_DIR)
 button.save(output/"button.png",optimize=True)
 selected=Image.new("RGBA",button.size,(255,0,98,0))
 selected.putalpha(button.getchannel("A"))
 selected.save(output/"button_selected.png",optimize=True)
 opening=game_frame(args.repak,pak,"Logo/T_PRERENDER_OP_EN.mp4",38)
 logo=opening.crop((260,100,1660,900)).resize((370,211),RESAMPLE).convert("RGBA")
 pixels=logo.load()
 for y in range(logo.height):
  for x in range(logo.width):
   r,g,b,_=pixels[x,y]
   brightness=max(r,g,b)
   alpha=max(0,min(255,(brightness-28)*255//35))
   pixels[x,y]=(r,g,b,alpha)
 logo.save(output/"logo.png",optimize=True)
 icon=fill(door,(48,48)).convert("RGBA")
 icon.alpha_composite(logo.resize((46,26),RESAMPLE),(1,11))
 icon.convert("RGB").save(output/"icon.png",optimize=True)
 print(
  f"Created game-derived menu assets (including button_selected.png and icon.png) in {output}"
 )
if __name__=="__main__":
 main()
