"""Label the Fieldwork captures with dimensions reported by qu3e."""
from pathlib import Path
from subprocess import run
import sys

capture = Path(sys.argv[1]) / 'colliders'
output = Path('examples')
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
    ops = ['pad=1440:1216:0:136:0x0c202b',
           label(f'SECOND SHIFT   /   BURRLINGS      {i+1:02d}   —   04', 47, 44, 19, silver, 'UbuntuMono-B'),
           label(f'{name}   /   Gib colliders', 44, 104, 46),
           label('8 BOXES', 1000, 59, 23, mint, 'UbuntuMono-B'),
           label('1 SPHERE', 1142, 59, 23, gold, 'UbuntuMono-B'),
           label('Local X × Y × Z   /   centimetres', 1000, 98, 21, silver, 'Ubuntu-R')]
    for x in [480, 960]:
        ops.append(f'drawbox=x={x}:y=157:w=1:h=1038:c=0x84b3c5@0.38:t=fill')
    for y in [496, 856]:
        ops.append(f'drawbox=x=26:y={y}:w=1388:h=1:c=0x84b3c5@0.38:t=fill')
    rows = (capture / f'sheet{i}.txt').read_text().splitlines()
    for j, row in enumerate(rows):
        part, shape, x, y, z = row.split()
        ball = shape == 'sphere'
        dims = f'Ø {x}' if ball else f'{x} × {y} × {z}'
        cx = f'{240+480*(j%3)}-tw/2'
        baseline = 136+360*(j//3)+296
        ops.append(label(names[part], cx, baseline, 26))
        ops.append(label(dims, cx, baseline+34, 23, gold if ball else mint, 'UbuntuMono-R'))
    run(['ffmpeg', '-v', 'error', '-y', '-i', capture / f'sheet{i}.png',
         '-vf', ','.join(ops), '-frames:v', '1', output / f'colliders-{name.lower()}.png'], check=True)


def video():
    ops = ['drawbox=x=23:y=22:w=366:h=51:c=0x0c202b@0.90:t=fill',
           label('BOX', 43, 55, 20, mint, 'UbuntuMono-B'),
           label('SPHERE', 100, 55, 20, gold, 'UbuntuMono-B')]
    for i, text in enumerate(['First person'] + breeds):
        start = 0 if i == 0 else 72 + 105*(i-1)
        end = 71 if i == 0 else start + 104
        title = text if i == 0 else f'{text}   /   0.5×'
        ops.append(label(title, 194, 55, 20) + f":enable='between(n,{start},{end})'")
    ops.extend(["setpts='if(lt(N,72),N,72+2*(N-72))'", 'fps=60'])
    assert (capture / '0491.png').exists()
    run(['ffmpeg', '-v', 'error', '-y', '-framerate', '60', '-i', capture / '%04d.png',
         '-vf', ','.join(ops), '-an', '-c:v', 'libx264', '-crf', '16',
         '-pix_fmt', 'yuv420p', '-movflags', '+faststart', output / 'gib-colliders.mp4'], check=True)


for index, breed in enumerate(breeds):
    sheet(index, breed)
video()
