"""Pack one target's installed game files, including third-party notices."""
from pathlib import Path
import sys
import tarfile
import zipfile

out, vendor, sdl, exe = map(Path, sys.argv[1:5])
files = {name: out / name for name in sys.argv[5:]}
files.update({exe.name: out / exe, "README.md": Path("second-shift/README.md"), "licenses/SDL.txt": sdl})
for name in ("pcg/LICENSE.txt", "qu3e/LICENSE.txt", "recastnavigation/License.txt", "stb/LICENSE.txt", "ltc/LICENSE.txt"):
    files["licenses/" + name] = vendor / name
notice = (vendor / "cgltf/cgltf.h").read_text()
text = out / "cgltf.txt"
text.write_text(notice[notice.index("cgltf is distributed under MIT license"):])
files["licenses/cgltf.txt"] = text
windows = exe.suffix == ".exe"
archive = out.parent.parent / ("Rogue-Shooter.zip" if windows else "Rogue-Shooter.tar.gz")
tmp = archive.with_name(archive.name + ".tmp")
if windows:
    with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_DEFLATED) as package:
        for name, file in sorted(files.items()):
            package.write(file, name)
else:
    with tarfile.open(tmp, "w:gz") as package:
        for name, file in sorted(files.items()):
            package.add(file, arcname=name, recursive=False)
tmp.replace(archive)
print("Packaged", archive)
