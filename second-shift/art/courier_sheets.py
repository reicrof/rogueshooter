"""Lay out the untouched Fieldwork renders from the two progression galleries."""
from pathlib import Path
import subprocess
import sys

stages = [
    ("Wren", "Pocket pistol", "7 to 11", "Compensator"),
    ("Kestrel", "Service pistol", "15 to 20", "Reflex sight"),
    ("Shrike", "Submachine gun", "25 to 35", "Muzzle brake"),
    ("Osprey", "Carbine", "36 to 48", "Prism scope"),
]


frontier = [
    ("Pilgrim", "Single action", "3 to 5", "Grip scales"),
    ("Marshal", "Double action", "6 to 8", "Target sight"),
    ("Outrider", "Lever rifle", "9 to 12", "Optic"),
]


def sheet(build, columns, start, width, titles, output, lineup=stages, family="courier"):
    height = width * 4 // 7
    margin, bar, gap = 288, 86, 2
    args = ["ffmpeg", "-y", "-loglevel", "error"]
    filters, layout, inputs = [], [], []
    for row in range(len(lineup)):
        for col, state in enumerate(columns):
            index = len(layout)
            path = build / f"{family}-{start + row * 4 + state:02}.png"
            args.extend(["-i", str(path)])
            filters.append(f"[{index}:v]scale={width}:{height}:flags=lanczos,format=rgb24[s{index}]")
            layout.append(f"{col * (width + gap)}_{row * (height + gap)}")
            inputs.append(f"[s{index}]")
    stack = "".join(inputs) + f"xstack=inputs={len(inputs)}:layout={'|'.join(layout)}:fill=0x2e4953"
    ops = [stack, f"pad=iw+{margin}:ih+{bar}:{margin}:{bar}:0x101f2b"]

    def label(x, y, size, value, color="f1e8d7"):
        ops.append(f"drawtext=font=Ubuntu:text='{value}':x={x}:y={y}:fontsize={size}:fontcolor=0x{color}")

    label(34, 30, 27, family.upper(), "ffbd73")
    for i, title in enumerate(titles):
        label(f"{margin + i * (width + gap) + width // 2}-tw/2", 32, 24, title, "89d5c9")
    for i, (name, kind, rounds, kit) in enumerate(lineup):
        center = bar + i * (height + gap) + height // 2
        label(34, center - 95, 22, f"0{i+1}    /    {kind}", "9fbac0")
        label(32, center - 54, 52, name)
        label(34, center + 27, 24, rounds + "   rounds", "89d5c9")
        label(34, center + 68, 23, kit, "ffbd73")
    filters.append(",".join(ops))
    subprocess.run(args + ["-filter_complex", ";".join(filters), "-frames:v", "1", str(output)], check=True)


def cylinder_sheet(build, output):
    """Pair orthographic end views with oblique views at a common scale."""
    args = ["ffmpeg", "-y", "-loglevel", "error"]
    width, height, bar, gap = 376, 270, 56, 2
    filters, layout, inputs, labels = [], [], [], []
    for i in range(10):
        name = frontier[min(i // 3, 2)][0]
        x = i % 5 * (width + gap)
        y = i // 5 * (2 * (height + gap) + bar)
        for view in range(2):
            index = len(inputs)
            path = build / f"frontier-{24+i+view*10:02}.png"
            args.extend(["-i", str(path)])
            filters.append(f"[{index}:v]scale=546:312:flags=lanczos,crop={width}:{height},format=rgb24[s{index}]")
            layout.append(f"{x}_{y+view*(height+gap)}")
            inputs.append(f"[s{index}]")
        labels.append(f"drawtext=font=Ubuntu:text='{i+3} SHOT':fontsize=22:x={x+22}:y={y+19}:fontcolor=0xffbd73")
        labels.append(f"drawtext=font=Ubuntu:text='{name}':fontsize=24:x={x+width-22}-tw:y={y+16}:fontcolor=0xf1e8d7")
    stack = "".join(inputs) + f"xstack=inputs={len(inputs)}:layout={'|'.join(layout)}:fill=0x101f2b"
    filters.append(",".join([stack, f"pad=iw:ih+{bar}:0:{bar}:0x101f2b", *labels]))
    subprocess.run(args + ["-filter_complex", ";".join(filters), "-frames:v", "1", str(output)], check=True)


def video(build, target, wheel):
    """Index each model and its installs using the fixed ticks in check.c."""
    folder = build / ("frontier" if wheel else "evolution")
    lineup = frontier if wheel else stages
    stride, offset, gap = (360, 54, 20) if wheel else (276, 57, 28)
    filters = ["drawbox=x=24:y=22:w=220:h=79:c=0x101b29@0.86:t=fill"]
    starts = [0, 346, 694, 1080] if wheel else [0, 248, 525, 810, 1104]
    for i, (name, kind, rounds, kit) in enumerate(lineup):
        first, end = starts[i:i+2]
        if wheel:
            base, full = map(int, rounds.split(" to "))
            labels = [f"{n}-shot cylinder" for n in range(base, full + 1)]
        else:
            labels = ["Stock", "Long magazine"]
        labels.extend(["Long barrel", kit])
        pitch = 196 // (len(labels) - 1)
        filters.append(f"drawtext=font=Ubuntu:text='0{i+1}    {name}':x=40:y=35:fontsize=22:"
                       f"fontcolor=0xffefd9:enable='between(n,{first},{end-1})'")
        for step, label in enumerate(labels):
            at = first if not step else i * stride + offset + gap * (step - 1)
            until = end if step == len(labels)-1 else i * stride + offset + gap * step
            filters.append(f"drawtext=font=Ubuntu:text='{label}':x=40:y=66:fontsize=17:"
                           f"fontcolor=0xffbf76:enable='between(n,{at},{until-1})'")
            if step:
                filters.append(f"drawbox=x={40+pitch*(step-1)}:y=91:w={pitch-7}:h=2:c=0x80e4ca:t=fill:"
                               f"enable='between(n,{at},{end-1})'")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "60", "-i", str(folder / "%04d.png"),
                    "-i", str(folder / "mix.wav"), "-vf", ",".join(filters), "-frames:v", str(starts[-1]),
                    "-c:v", "libx264", "-crf", "16", "-pix_fmt", "yuv420p", "-c:a", "aac",
                    "-b:a", "160k", "-movflags", "+faststart", str(target / ("frontier.mp4" if wheel else "courier.mp4"))], check=True)


if __name__ == "__main__":
    source = Path(sys.argv[1])
    target = Path("examples")
    target.mkdir(exist_ok=True)
    if "--video" in sys.argv:
        video(source, target, "--frontier" in sys.argv)
        sys.exit(0)
    if "--frontier" in sys.argv:
        cylinder_sheet(source, target / "frontier-cylinders.png")
        sheet(source, [0, 3], 12, 750, ["STOCK", "FULLY FITTED"],
              target / "frontier-evolution.png", frontier, "frontier")
        sheet(source, range(4), 0, 560, ["STOCK", "+  MAX CYLINDER", "+  BARREL", "+  ACCESSORY"],
              target / "frontier-fittings.png", frontier, "frontier")
        sys.exit(0)
    sheet(source, [0, 3], 16, 630, ["STOCK", "FULLY FITTED"], target / "courier-evolution.png")
    sheet(source, range(4), 0, 560, ["STOCK", "+  MAGAZINE", "+  BARREL", "+  ACCESSORY"],
          target / "courier-fittings.png")
