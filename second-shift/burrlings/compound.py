"""Optional editable example. Write a companion scene, never change the original."""
from pathlib import Path
import bpy
from mathutils import Vector
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
sys.path.append(str(here.parents[1] / 'weapon-kit/build/blender-py'))
from fracture import fracture

folder = Path(sys.argv[sys.argv.index('--') + 1]).resolve()
folder.mkdir(exist_ok=True, parents=True)
# Local Blender axes, metres. The origin is the centre of the posed foreleg.
collection = bpy.data.collections.new('Colliders.Briar.ForeL')
bpy.context.scene.collection.children.link(collection)
for name, root, end in [('Upper', (-.031, .043, .012), (.026, -.008, .061)),
                        ('Lower', (.024, -.011, .057), (.032, -.046, -.076))]:
    joint = Vector(root)
    direction = Vector(end) - joint
    bpy.ops.mesh.primitive_cube_add(size=1)
    obj = bpy.context.object
    obj.name = 'COL_BOX_' + name
    obj.location = joint + direction / 2
    obj.rotation_euler = direction.to_track_quat('Z', 'Y').to_euler()
    obj.scale = (.028, .029, direction.length)
    obj.display_type = 'WIRE'
    for owner in list(obj.users_collection):
        owner.objects.unlink(obj)
    collection.objects.link(obj)

bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(folder / 'compound.blend'), copy=True)
fracture(folder / 'assets', bpy.data.objects['Briar'])
assert len(collection.objects) == 2
