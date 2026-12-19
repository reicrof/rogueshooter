"""Run with make art in this directory (Blender 4.0)."""
import bpy,sys
from pathlib import Path
assert bpy.app.background
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here))
sys.path.insert(1,str(here.parents[1]/'weapon-kit/art'))
sys.path.append(str(here.parents[1]/'weapon-kit/build/blender-py'))
import anatomy,movement
from export import save_skin

bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.fps=movement.FPS
scene.frame_start=0
scene.frame_end=59
folder=here/'assets'
folder.mkdir(exist_ok=True)
rig=movement.armature()
movement.animate(rig)
animals=[]
for k,name in enumerate(anatomy.BREEDS):
    mesh=anatomy.animal(k,rig)
    animals.append(mesh)
# Pin the landing across the family, including the longer Ripsaw jaw.
# Work in the rig's metre space so the motion stays in the animation file.
death=bpy.data.actions['Death']
rig.animation_data.action=death
track=death.fcurves.find(rig.pose.bones['Root'].path_from_id('location'),index=2)
graph=bpy.context.evaluated_depsgraph_get()
for f,key in enumerate(track.keyframe_points):
    scene.frame_set(f)
    floor=min(v.co.z for m in animals for v in m.evaluated_get(graph).data.vertices)
    t=f/45
    u=min(1,max(0,(t-.029)/.279))
    wanted=.04692*4*u*(1-u)+.007*movement.beat(.317,.366,.374,.444,t)
    key.co.y+=wanted-floor
track.update()
rig.animation_data.action=bpy.data.actions['Watch']
for mesh in animals:
    save_skin(folder,mesh)
bpy.ops.object.select_all(action='DESELECT')
for k,mesh in enumerate(animals):
    target=rig if k==0 else rig.copy()
    if target!=rig:
        bpy.context.collection.objects.link(target)
        mesh.parent=target
        mesh.modifiers[0].object=target
    target.name=mesh.name+' rig'
    target.location.x=(k-1.5)*.53
    target.show_in_front=False
rig.select_set(True)
bpy.context.view_layer.objects.active=rig
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.overlay.show_overlays=False
        space.shading.type='SOLID'
        space.shading.color_type='TEXTURE'
        space.region_3d.view_distance=2.04
        space.region_3d.view_location=(0,0,.145)
        space.region_3d.view_rotation=movement.Euler((1.26,0,.448)).to_quaternion()
scene.frame_set(7)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(here/'burrlings.blend'),compress=True)
