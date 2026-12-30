import subprocess
import wave
from pathlib import Path
from PIL import Image,ImageOps
logo=Image.open("assets/logo.png").convert("RGBA")
banner=ImageOps.fit(Image.open("assets/top.png"),(256,128))
logo.thumbnail((210,118),Image.Resampling.LANCZOS)
banner.paste(logo,((256-logo.width)//2,(128-logo.height)//2),logo)
banner.save("build/banner.png")
with wave.open("build/banner.wav","wb") as sound:
 sound.setparams((1,2,32000,0,"NONE",""))
 sound.writeframes(Path("assets/story_OpenMenu.pcm").read_bytes())
subprocess.run(
 [
  "bannertool",
  "makebanner",
  "-i",
  "build/banner.png",
  "-a",
  "build/banner.wav",
  "-o",
  "build/banner.bnr",
 ],
 check=True,
)
subprocess.run(
 [
  "makerom",
  "-f",
  "cia",
  "-o",
  "build/dsflux.cia",
  "-rsf",
  "tools/dsflux.rsf",
  "-target",
  "t",
  "-exefslogo",
  "-elf",
  "dsflux.elf",
  "-icon",
  "dsflux.smdh",
  "-banner",
  "build/banner.bnr",
 ],
 check=True,
)
