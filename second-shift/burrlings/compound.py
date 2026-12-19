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
def helpers(side):
    collection = bpy.data.collections.new('Colliders.Briar.' + side)
    bpy.context.scene.collection.children.link(collection)
    return collection


def place(collection, name, joint, direction):
    obj = bpy.context.object
    obj.name = name
    obj.location = joint + direction / 2
    obj.rotation_euler = direction.to_track_quat('Z', 'Y').to_euler()
    obj.display_type = 'WIRE'
    for owner in list(obj.users_collection):
        owner.objects.unlink(obj)
    collection.objects.link(obj)


left, right = helpers('ForeL'), helpers('ForeR')
for name, root, end in [('Upper', (-.031, .043, .012), (.026, -.008, .061)),
                        ('Lower', (.024, -.011, .057), (.032, -.046, -.076))]:
    joint = Vector(root)
    direction = Vector(end) - joint
    if name == 'Upper':
        # Keep a ring on either side of the equator when extending the caps.
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=9, radius=.014)
        for vertex in bpy.context.object.data.vertices:
            vertex.co.z += (1 if vertex.co.z > 0 else -1) * (direction.length / 2 - .014)
        prefix = 'COL_CAPSULE_'
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=.013, radius2=.016, depth=direction.length)
        prefix = 'COL_CONVEX_'
    place(left, prefix + name, joint, direction)

    # Compare against a pair of boxes on the opposite, mirrored limb.
    joint.x *= -1
    direction.x *= -1
    bpy.ops.mesh.primitive_cube_add(size=1)
    bpy.context.object.scale = (.028, .029, direction.length)
    place(right, 'COL_BOX_' + name, joint, direction)

bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(folder / 'compound.blend'), copy=True)
fracture(folder / 'assets', bpy.data.objects['Briar'])
assert len(left.objects) == len(right.objects) == 2
