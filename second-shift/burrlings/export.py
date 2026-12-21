"""Export a single rig and its skinned mesh, or the edited four-rig file."""
import bpy
import sys
from pathlib import Path


def save_skin(folder,mesh):
    folder.mkdir(exist_ok=True,parents=True)
    rig=mesh.parent
    assert rig and rig.type=='ARMATURE'
    rig.location=(0,0,0)
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=rig
    mesh.select_set(True)
    rig.select_set(True)
    bpy.context.scene.frame_set(0)
    status=bpy.ops.export_scene.gltf(filepath=str(folder/(mesh.name+'.glb')),export_format='GLB',
        use_selection=True,export_yup=True,export_skins=True,export_animation_mode='ACTIONS',
        export_animations=True,export_anim_single_armature=True,export_force_sampling=True,
        export_morph=False,export_frame_range=False,export_rest_position_armature=True,
        export_optimize_animation_size=False,export_image_format='AUTO',
        export_try_sparse_sk=False,export_try_omit_sparse_sk=False)
    assert status=={'FINISHED'}
    from fracture import fracture
    fracture(folder,mesh)


if __name__=='__main__':
    assert bpy.app.background
    here=Path(__file__).resolve().parent
    sys.path.insert(0,str(here))
    sys.path.append(str(here.parents[1]/'weapon-kit/build/blender-py'))
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    dest=Path(next((arg for arg in args if arg!='--gibs-only'),here/'assets'))
    for name in ['Briar','Ripsaw','Hoarfrost','Nightbloom']:
        mesh=bpy.data.objects[name]
        if '--gibs-only' in args:
            from fracture import fracture
            mesh.parent.location=(0,0,0)
            fracture(dest,mesh)
        else:
            save_skin(dest,mesh)
