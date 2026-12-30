import sys
from pathlib import Path
from PIL import Image
from unreal import dds_image
root=Path(__file__).resolve().parents[1]
ds=Path(sys.argv[1])
other=Path("Bacchus/Gameplay/MainGame/Other")
src=next(
 (root/"game_asset_library/raw/iostore").glob(
  "*/Content/_Fab/ExampleContent/Effects/Textures/T_WaterNormal.ubulk"
 )
)
normal=dds_image(src.read_bytes(),128,128,16,83).resize((64,64),Image.Resampling.LANCZOS)
mask=(
 Image.open(ds/"assets/textures"/other/"T_DrunkPostProcessMask.png")
 .convert("L")
 .resize((41,25))
)
border=Image.open(ds/"assets/textures/Bacchus/Art/bb3894f3e9c831c2.png")
border.resize((512,256),Image.Resampling.LANCZOS).save(root/"assets/drunk_border.png")
with (root/"source/waves.h").open("w") as out:
 print("static const struct { float speed,amount; } ripple_levels[]={",file=out)
 for speed,amount in [(-0.1,0.03),(-0.13,0.08),(-0.16,0.12)]:
  print(f"    {{{speed:.3f}f,{amount:.3f}f}},",file=out)
 print("};",file=out)
 for name,image,channels in [("ripple_mask",mask,1),("water_xy",normal,2)]:
  print(f"static const unsigned char {name}[]={{",file=out)
  for y in range(image.height):
   row=image.crop((0,y,image.width,y+1)).tobytes()
   stride=len(image.getbands())
   print(
    ",".join(str(v) for i,v in enumerate(row) if i%stride<channels)+",",file=out
   )
  print("};",file=out)
