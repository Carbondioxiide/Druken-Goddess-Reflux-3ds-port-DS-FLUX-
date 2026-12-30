import subprocess
import sys
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[1]
assets=root/"assets"
movies=next((root/"game_asset_library/raw/pak").glob("*/Content/Bacchus/Movie/Event"))
audio=Path(sys.argv[1])/"assets/audio/Bacchus/Audio"
raw=subprocess.check_output(
 [
  "ffmpeg",
  "-v",
  "error",
  "-i",
  movies/"T_PRERENDER_DOOR_OPEN.mp4",
  "-an",
  "-vf",
  "scale=256:144:flags=lanczos",
  "-pix_fmt",
  "rgb565le",
  "-f",
  "rawvideo",
  "-",
 ]
)
frames=np.frombuffer(raw,"<u2").reshape(90,18,2,2,2,32,2,2,2)
(assets/"entry.bin").write_bytes(frames.transpose(0,1,5,2,6,3,7,4,8).tobytes())
for name in [
 "Voice/SYS_NEWGAME_000",
 "Voice/SYS_CONTINUE_000",
 "Voice/SYS_CONTINUE_010",
 "Voice/SYS_CONTINUE_020",
 "ME/me001",
 "SE/OpenBarDoor_Entrance",
]:
 subprocess.run(
  [
   "ffmpeg",
   "-v",
   "error",
   "-y",
   "-i",
   audio/(name+".ogg"),
   "-ac",
   "1",
   "-ar",
   "32000",
   "-f",
   "s16le",
   assets/ f"story_{Path(name).name}.pcm",
  ],
  check=True,
 )
