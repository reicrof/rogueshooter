"""Export the active Blender file as a Fieldwork library. Run in background mode."""
import bpy
from pathlib import Path
import sys

# Some Linux Blender packages omit NumPy. An optional kit-local copy
# lets the bundled glTF exporter run without changing the system Python.
if (Path(__file__).resolve().parent.parent / 'build' / 'blender-py').is_dir():
    sys.path.append(str(Path(__file__).resolve().parent.parent / 'build' / 'blender-py'))

def export(path):
    path = Path(path).resolve()
    path.parent.mkdir(parents=True, exist_ok=True)
    result = bpy.ops.export_scene.gltf(
        filepath=str(path), export_format='GLB', export_yup=True,
        export_animations=False, export_apply=False, export_cameras=False,
        export_lights=False, export_skins=False, export_materials='EXPORT',
        export_morph=True, export_morph_normal=True, export_normals=True,
        export_texcoords=True, export_try_sparse_sk=False, export_try_omit_sparse_sk=False,
        export_image_format='AUTO', use_selection=False, use_visible=False)
    if 'FINISHED' not in result:
        raise RuntimeError('GLB export failed')

if __name__ == '__main__':
    export(sys.argv[sys.argv.index('--')+1])
