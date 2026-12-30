"""Bake contact shading for the rigid Courier castings in one shared atlas."""
from array import array

import bpy
from mathutils import Vector


def finish_frames(frames=('Wren', 'Kestrel', 'Shrike', 'Osprey'), parts_per_frame=('Body','Action')):
    scene = bpy.context.scene
    # Keep accessories and removable magazines out of the bake. Each model
    # casts onto its own frame, with no shadows from unavailable upgrades.
    parts = [scene.objects[name + kind] for name in frames for kind in parts_per_frame]
    vertices, polygons = [], []
    for i, part in enumerate(parts):
        offset = len(vertices)
        delta = Vector((.23*(i//len(parts_per_frame)), 0, 0))
        vertices.extend(v.co + delta for v in part.data.vertices)
        polygons.extend(tuple(offset + j for j in face.vertices) for face in part.data.polygons)
    mesh = bpy.data.meshes.new('Bake')
    mesh.from_pydata(vertices, [], polygons)
    proxy = bpy.data.objects.new('Bake', mesh)
    scene.collection.objects.link(proxy)
    mat = bpy.data.materials.new('Cavity')
    mat.use_nodes = True
    mesh.materials.append(mat)
    image = bpy.data.images.new('Frame patina', 2048, 2048, alpha=False)
    image.generated_color = (1,1,1,1)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    ao = nodes.new('ShaderNodeAmbientOcclusion')
    ao.only_local = True
    ao.inputs['Distance'].default_value = .021
    ao.samples = 12
    light = nodes.new('ShaderNodeEmission')
    links.new(ao.outputs['AO'], light.inputs['Color'])
    links.new(light.outputs[0], nodes.get('Material Output').inputs[0])
    target = nodes.new('ShaderNodeTexImage')
    target.image = image
    nodes.active = target
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active = proxy
    proxy.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=1.18, island_margin=.0016, margin_method='ADD')
    bpy.ops.object.mode_set(mode='OBJECT')
    print('Baking receiver contact shadows',flush=True)
    engine = scene.render.engine
    scene.render.engine = 'CYCLES'
    scene.cycles.use_denoising = False
    scene.cycles.samples = 3
    if 'FINISHED' not in bpy.ops.object.bake(type='EMIT', margin=4, margin_type='EXTEND'):
        raise RuntimeError('Contact shadow bake failed')
    # A disabled Cycles device can report success with an empty bake.
    pixels = array('f', [0]) * len(image.pixels)
    image.pixels.foreach_get(pixels)
    lit = pixels[::8196]
    del pixels
    if max(lit) < .9 or min(lit) > .75:
        raise RuntimeError('Empty frame shading atlas')
    image.pack()
    # Keep the original grain mapping for the walnut and small fittings.
    atlas = mesh.uv_layers.active.data
    start = 0
    shared = {}
    for part in parts:
        data = part.data
        for i, source in enumerate(data.materials):
            if source.name not in ('poly', 'blue', 'iron', 'moss', 'olive', 'steel', 'rubber'):
                continue
            if source.name not in shared:
                coated = source.copy()
                shared[source.name] = coated
                coated.name = source.name + ' | contact'
                nodes, links = coated.node_tree.nodes, coated.node_tree.links
                paint = nodes['Principled BSDF'].inputs['Base Color']
                texture = nodes.new('ShaderNodeTexImage')
                texture.image = image
                texture.location = (-740, 340)
                mix = nodes.new('ShaderNodeMix')
                mix.data_type = 'RGBA'
                mix.blend_type = 'MULTIPLY'
                mix.location = (-390, 340)
                mix.inputs[0].default_value = 1
                mix.inputs[7].default_value = paint.default_value
                links.new(texture.outputs[0], mix.inputs[6])
                links.new(mix.outputs[2], paint)
            data.materials[i] = shared[source.name]
        uv = data.uv_layers.active.data
        for f in data.polygons:
            if data.materials[f.material_index].name.endswith(' | contact'):
                for j in f.loop_indices:
                    uv[j].uv = atlas[start+j].uv
        start += len(data.loops)
    assert start == len(atlas)
    bpy.data.objects.remove(proxy, do_unlink=True)
    bpy.data.meshes.remove(mesh)
    bpy.data.materials.remove(mat)
    scene.render.engine = engine
