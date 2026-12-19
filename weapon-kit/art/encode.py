"""Encode engine frames and label the shots in the demonstration."""
from pathlib import Path
import subprocess
import sys

out = Path(sys.argv[1])
filters = ["pad=1200:560:0:0:color=0x161D25", "drawbox=x=42:y=481:w=4:h=45:color=0xECBA70:t=fill"]
for start, end, name, capacity, speed, shells in [
    (0,41,"Sawed-off",0,0,2),
    (42,109,"Over-under",0,2,2),
    (110,189,"Pump action",3,3,5),
    (190,269,"Semi-auto",5,5,8),
    (270,335,"Patrol    /    Semi-auto",5,5,7)
]:
    enabled = f"enable='between(n,{start},{end})'"
    info = f"CAPACITY   {capacity}/5       FIRE RATE   {speed}/5       SHELLS   {shells}"
    filters.append(f"drawtext=font='DejaVu Sans':fontsize=31:fontcolor=0xF9F4E9:x=67:y=490:text='{name}':{enabled}")
    filters.append(f"drawtext=font='DejaVu Sans Mono':fontsize=18:fontcolor=0xB6D8D7:x=w-tw-42:y=497:text='{info}':{enabled}")
subprocess.run(["ffmpeg","-loglevel","error","-y","-framerate","30","-i",str(out/"roll/shot-%03d.png"),
    "-vf",",".join(filters),"-frames:v","336","-c:v","libx264","-crf","15","-pix_fmt","yuv420p",
    "-movflags","+faststart",str(out/"shotgun.mp4")],check=True)
