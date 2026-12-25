"""Opt-in art generation and offscreen capture steps for the Zig game targets."""
import os
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
game, kit = root / "second-shift", root / "weapon-kit"
task, prefix = sys.argv[1], Path(sys.argv[2]).resolve()
out, ink = prefix / "second-shift", prefix / "outpost"
examples = game / "examples"


def run(*args, cwd=game, **env):
    subprocess.run(args, cwd=cwd, check=True, env=dict(os.environ, **env))


def blender(script, *args, cwd=game, scene=None):
    run("blender", "-b", "--factory-startup", "-noaudio", *([scene] if scene else []),
        "-t", "4", "--python-exit-code", "1", "-P", cwd / script, "--", *args, cwd=cwd)


def play(program, *args, cwd=out, **env):
    run(cwd / (program + (".exe" if os.name == "nt" else "")), *args, cwd=cwd, **env)


def movie(folder, target, fps=30, crf=16, extra=()):
    run("ffmpeg", "-loglevel", "error", "-y", "-framerate", str(fps), "-i", folder / "%04d.png",
        *extra, "-c:v", "libx264", "-crf", str(crf), "-pix_fmt", "yuv420p", "-movflags", "+faststart", target)


def art(name):
    if name == "art":
        for part in ("shed", "gloves", "ragwing", "sounds", "freight", "courier", "frontier", "equipment"):
            if part in ("courier", "frontier") and not (game / "art" / (part + ".py")).exists():
                continue
            art(part)
        blender("art/create_shift.py", game / "assets")
    elif name in ("station", "shed"):
        blender("art/create_shift.py", game / "assets", "--" + name)
    elif name == "districts":
        planner = Path(os.getenv("ROGUELIKE", root.parent / "Roguelike"))
        for district in districts:
            blender("art/districts.py", district, os.getenv("PLANNER", planner / "build/debug/roguelike"), planner)
    elif name == "sounds":
        run(sys.executable, "art/sound.py", "--demo")
    elif name.endswith("-study") or name == "frontier-studio":
        source = name.split("-")[0]
        scene = out / (source + ".blend")
        blender("art/" + source + ".py", "--study", scene)
        if name == "frontier-studio":
            blender("art/frontier_studio.py", examples / "frontier-studio.png", scene=scene)
    elif name == "export":
        asset = sys.argv[3] if len(sys.argv) > 3 else "shotgun"
        if not asset.replace("_", "").isalnum():
            raise ValueError("Pass the name of a weapon")
        blender("art/export.py", "assets/" + asset + ".glb", cwd=kit, scene="art/" + asset + ".blend")
    elif name == "comic-art":
        for item in ("outpost", "crossing"):
            blender("art/create_" + item + ".py", kit / "comic" / (item + ".glb"), cwd=kit)
    else:
        blender("art/" + name + ".py")
        if name == "ragwing":
            run(sys.executable, "art/ragwing_sound.py")


def study(name):
    folder = game / name
    loc = prefix / "underfoot" if name == "underfoot" else out
    mode = task[len(name) + 1:]
    if mode == "art":
        blender("build.py" if name == "burrlings" else "models.py", cwd=folder)
    elif mode in ("export", "tissue"):
        args = [folder / "assets", "--gibs-only"] if mode == "tissue" else []
        blender("export.py", *args, cwd=folder, scene="burrlings.blend")
    else:
        effects = mode == "effects"
        frames = {"burrlings": "eye-reel", "yard-guard": "guard-reel", "underfoot": "litter-reel"}
        (loc / ("ends" if effects else frames[name])).mkdir(exist_ok=True)
        if not effects:
            play(name, "--poses", cwd=loc)
        play(name, "--finishes" if effects else "--film", cwd=loc)
        run(sys.executable, "effects.py" if effects else "reel.py", cwd=folder, STUDY_OUTPUT=str(loc))


def weapon_reel():
    if task == "reel":
        play("gpu_test", "--record", cwd=prefix / "weapon-kit")
        run(sys.executable, "art/encode.py", prefix / "weapon-kit", cwd=kit)
    elif task in ("storybook-reel", "astral-reel"):
        style = task.split("-")[0]
        folder = "story" if style == "storybook" else style
        for program, sub in (("forge-capture", "forge"), ("capture", "")):
            (ink / sub / folder).mkdir(parents=True, exist_ok=True)
            play(program, "--" + style, cwd=ink)
        movie(ink / "forge" / folder, ink / (style + ".mp4"), extra=(
            "-framerate", "30", "-i", ink / folder / "%04d.png", "-filter_complex", "[0:v][1:v]concat=n=2:v=1:a=0", "-an"))
    else:
        folder, program, mode, name = {
            "comic-reel": ("frames", "capture", "--record", "crossing"),
            "lever-reel": ("lever", "capture", "--lever", "meridian"),
            "forge-reel": ("forge/frames", "forge-capture", "--record", "forge"),
        }[task]
        (ink / folder).mkdir(parents=True, exist_ok=True)
        play(program, mode, cwd=ink)
        movie(ink / folder, ink / (name + ".mp4"), crf=18 if name == "meridian" else 16)


def compound():
    work = out / "compound"
    (work / "colliders").mkdir(parents=True, exist_ok=True)
    for folder in ("assets", "shaders"):
        shutil.copytree(out / folder, work / folder, dirs_exist_ok=True)
    blender("burrlings/compound.py", work, scene="burrlings/burrlings.blend")
    shutil.copy2(work / "assets/gibs/Briar.glb", work / "assets/burrlings/gibs")
    for name, mode in (("physics-check", "--compound"), ("check", "--collider-sheet")):
        shutil.copy2(out / (name + (".exe" if os.name == "nt" else "")), work)
        play(name, mode, cwd=work)
    rows = (work / "colliders/sheet0.txt").read_text().splitlines()
    for label, count in (("ForeL capsule ", 1), ("ForeL hull ", 1), ("ForeR box ", 2)):
        if sum(row.startswith(label) for row in rows) != count:
            raise ValueError("Unexpected collider count for " + label)
    run(sys.executable, "art/collider_reel.py", work, work, "--sheets-only")


districts = ("saltworks", "kiln-row", "night-mail")
out.mkdir(parents=True, exist_ok=True)
examples.mkdir(exist_ok=True)
if task.startswith(("burrlings-", "underfoot-", "yard-guard-")):
    study(task.rsplit("-", 1)[0])
elif task.endswith("reel"):
    weapon_reel()
elif task == "compound":
    compound()
elif task in ("postcards", "district-tour"):
    (out / task).mkdir(exist_ok=True)
    for district in districts:
        play("check", "--" + task, district)
    if task == "district-tour":
        titles = ",".join(
            f"drawtext=fontsize=24:fontcolor=0xffefdb:x=51:y=511:text='{name}':enable='between(n,{192*i},{192*i+191})'"
            for i, name in enumerate(("SALTWORKS", "KILN ROW", "NIGHT MAIL")))
        movie(out / task, examples / "districts.mp4", extra=("-frames:v", "576", "-vf",
              "drawbox=30:494:193:53:0x181423@0.88:t=fill,drawbox=30:494:4:53:0xffb764:t=fill," + titles))
        run("ffmpeg", "-loglevel", "error", "-y", "-i", examples / "districts.mp4", "-vf",
            "select='eq(n,19)+eq(n,291)+eq(n,425)',scale=512:288,tile=3x1:padding=4:color=0x1e192b",
            "-frames:v", "1", "-q:v", "2", examples / "districts.jpg")
elif task in ("capture", "showcase", "impacts", "flight"):
    folder, mode, title, fps, crf = {
        "capture": ("reel", "tour", "second-shift", 30, 17),
        "showcase": ("show", "showcase", "second-shift-gameplay", 60, 16),
        "impacts": ("impacts", "impacts", "burrling-physics", 60, 17),
        "flight": ("flight", "flight", "ragwing", 60, 16),
    }[task]
    (out / folder).mkdir(exist_ok=True)
    play("check", "--" + mode)
    extra = ()
    if task == "impacts":
        extra = ("-vf", "setpts='if(lt(N,72),N,72+2*(N-72))',fps=60")
    elif task == "flight":
        audio = out / "assets/audio"
        extra = ("-i", audio / "ragwing-burst.wav", "-i", audio / "yard/rifle0.wav", "-i", audio / "yard/flesh0.wav",
                 "-filter_complex", "[1:a][2:a][3:a]amix=inputs=3:weights='0.52 0.52 0.25':normalize=0,asplit[a][b];"
                 "[a]adelay=76000S[first];[b]adelay=271200S[second];[first][second]amix=inputs=2:normalize=0,"
                 "apad=whole_len=494400,asetpts=N/SR/TB[mix]", "-map", "0:v", "-map", "[mix]", "-t", "10.3",
                 "-c:a", "aac", "-b:a", "160k")
    movie(out / folder, examples / (title + ".mp4"), fps, crf, extra)
elif task == "colliders":
    (out / task).mkdir(exist_ok=True)
    play("check", "--collider-sheet")
    play("check", "--colliders")
    run(sys.executable, "art/collider_reel.py", out)
elif task == "freight-preview":
    (out / "stock").mkdir(exist_ok=True)
    play("check", "--freight", SHIFT_STOCK_PREVIEW="1")
    run(sys.executable, "art/mix.py", out)
    movie(out / "stock", examples / "freight.mp4", 60, extra=(
        "-i", out / "stock/mix.wav", "-t", "9", "-c:a", "aac", "-b:a", "160k"))
elif task in ("courier-preview", "frontier-preview"):
    frontier = task == "frontier-preview"
    folder, ticks, mode = ("frontier", "1080", "frontier-run") if frontier else ("evolution", "1104", "evolution")
    (out / folder).mkdir(exist_ok=True)
    play("check", "--" + task.split("-")[0])
    sheets = [sys.executable, "art/courier_sheets.py", out] + (["--frontier"] if frontier else [])
    run(*sheets)
    play("check", "--" + mode, **{"SHIFT_" + task.split("-")[0].upper() + "_PREVIEW": "1"})
    run(sys.executable, "art/mix.py", out, folder, ticks)
    run(*sheets, "--video")
else:
    art(task)
