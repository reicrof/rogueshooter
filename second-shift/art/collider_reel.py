"""Label the Fieldwork captures with dimensions reported by the solver."""
from pathlib import Path
from subprocess import run
import sys

capture = Path(sys.argv[1]) / 'colliders'
output = Path(sys.argv[2]) if len(sys.argv)>2 else Path('examples')
output.mkdir(exist_ok=True)
breeds = ['Briar', 'Ripsaw', 'Hoarfrost', 'Nightbloom']
names = dict(Husk0='Shell A', Husk1='Shell B', Eye='Eye',
             CrownL='Left crown', CrownR='Right crown',
             FangL='Left fang', FangR='Right fang',
             ForeL='Left foreleg', ForeR='Right foreleg')
white, mint, gold, silver = 'f3f8f5', '53ffde', 'ffd254', 'bed5df'


def label(text, x, y, size, color=white, face='Ubuntu-M'):
    font = f'/usr/share/fonts/truetype/ubuntu/{face}.ttf'
    return (f"drawtext=fontfile={font}:text='{text}':fontsize={size}:fontcolor=0x{color}"
            f":x={x}:y={y}:y_align=baseline")


def sheet(i, name):
    # 1440 x 1080 orthographic capture, identical scale across all nine parts.
    rows = [row.split() for row in (capture / f'sheet{i}.txt').read_text().splitlines()]
    parts = list(dict.fromkeys(r[0] for r in rows))
    boxes = sum(r[1]=='box' for r in rows)
    spheres = sum(r[1]=='sphere' for r in rows)
    extra = len(rows) - boxes - spheres
    ops = ['pad=1440:1216:0:136:0x0c202b',
           label(f'SECOND SHIFT   /   BURRLINGS      {i+1:02d}   —   04', 47, 44, 19, silver, 'UbuntuMono-B'),
           label(f'{name}   /   Gib colliders', 44, 104, 46),
           label(f'{len(rows)} SHAPES' if extra else f'{boxes} BOXES', 982, 59, 23, mint, 'UbuntuMono-B'),
           label(f'{len(parts)} BODIES' if extra else f'{spheres} SPHERE' + ('S' if spheres!=1 else ''),
                 1142, 59, 23, gold, 'UbuntuMono-B'),
           label('Local X × Y × Z   /   centimetres', 1000, 98, 21, silver, 'Ubuntu-R')]
    for x in [480, 960]:
        ops.append(f'drawbox=x={x}:y=157:w=1:h=1038:c=0x84b3c5@0.38:t=fill')
    for y in [496, 856]:
        ops.append(f'drawbox=x=26:y={y}:w=1388:h=1:c=0x84b3c5@0.38:t=fill')
    for j, part in enumerate(parts):
        children = [r[1:] for r in rows if r[0]==part]
        cx = f'{240+480*(j%3)}-tw/2'
        baseline = 136+360*(j//3)+296
        ops.append(label(names[part], cx, baseline, 26))
        for k, (shape,x,y,z) in enumerate(children):
            ball = shape == 'sphere'
            dims = f'Ø {x}' if ball else f'{x} × {y} × {z}'
            if shape in ('hull', 'capsule'):
                dims = f'{shape.upper()}  {dims}'
            if len(children) <= 2:
                ops.append(label(dims, cx, baseline+31+23*k, 21, gold if ball else mint, 'UbuntuMono-R'))
            else:
                col, row = k%2, k//2
                left = 480*(j%3) + 12 + col*234
                ops.append(label(dims,left,baseline-170+20*row,14,gold if ball else mint,'UbuntuMono-R'))
    run(['ffmpeg', '-v', 'error', '-y', '-i', capture / f'sheet{i}.png',
         '-vf', ','.join(ops), '-frames:v', '1', output / f'colliders-{name.lower()}.png'], check=True)


def video():
    ops = ['drawbox=x=23:y=22:w=490:h=51:c=0x0c202b@0.90:t=fill',
           label('CAPSULE + BOX', 43, 55, 20, mint, 'UbuntuMono-B'),
           label('SPHERE', 214, 55, 20, gold, 'UbuntuMono-B')]
    for i, text in enumerate(['First person'] + breeds):
        start = 0 if i == 0 else 72 + 105*(i-1)
        end = 71 if i == 0 else start + 104
        title = text if i == 0 else f'{text}   /   0.5×'
        ops.append(label(title, 307, 55, 20) + f":enable='between(n,{start},{end})'")
    ops.extend(["setpts='if(lt(N,72),N,72+2*(N-72))'", 'fps=60'])
    assert (capture / '0491.png').exists()
    run(['ffmpeg', '-v', 'error', '-y', '-framerate', '60', '-i', capture / '%04d.png',
         '-vf', ','.join(ops), '-an', '-c:v', 'libx264', '-crf', '16',
         '-pix_fmt', 'yuv420p', '-movflags', '+faststart', output / 'gib-colliders.mp4'], check=True)


for index, breed in enumerate(breeds):
    sheet(index, breed)
if '--sheets-only' not in sys.argv:
    video()
