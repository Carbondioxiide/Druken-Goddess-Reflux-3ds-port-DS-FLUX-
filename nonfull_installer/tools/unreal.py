import io
import struct
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
MESHES=ROOT/(
 "game_asset_library/raw/iostore/PUKEY_GODDESS_SHOT_TRICK/Content/Bacchus/Art/Enviroment/Prop/Mesh"
)
def dds_image(data,width,height,block_size,dxgi):
 length=((width+3)//4)*((height+3)//4)*block_size
 if len(data)<length:
  return None
 header=(
  b"DDS "
  +struct.pack("<7I",124,0x81007,height,width,length,0,1)
  +bytes(44)
  +struct.pack("<II4s5I",32,4,b"DX10",0,0,0,0,0)
  +struct.pack("<5I",0x1000,0,0,0,0)
  +struct.pack("<5I",dxgi,3,0,1,0)
 )
 return Image.open(io.BytesIO(header+data[:length])).convert("RGBA")
