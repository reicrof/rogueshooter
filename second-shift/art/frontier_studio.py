"""Optional Cycles proof of the three stock assemblies from frontier-study.

The light cards and finish materials are local to this proof. The game uses
the same linked meshes, with shaders/frontier.glsl for real-time rendering.
"""
import sys
from pathlib import Path

import bpy
from mathutils import Vector

scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 12 if '--draft' in sys.argv else 96
scene.cycles.use_denoising = False
scene.cycles.max_bounces = 5
scene.render.resolution_x = 1728
scene.render.resolution_y = 1024
scene.render.resolution_percentage = 50 if '--draft' in sys.argv else 100
scene.render.image_settings.file_format = 'PNG'
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.world = bpy.data.worlds.new('Soft grey')
scene.world.color = (.25,.26,.30)
scene.render.filepath = str(Path(sys.argv[sys.argv.index('--')+1]).resolve())


def texture(nodes, links, stretch, size, depth):
    tex = nodes.new('ShaderNodeTexCoord')
    scale = nodes.new('ShaderNodeVectorMath')
    scale.operation = 'MULTIPLY'
    links.new(tex.outputs['Object'],scale.inputs[0])
    scale.inputs[1].default_value = stretch
    grain = nodes.new('ShaderNodeTexNoise')
    grain.inputs['Scale'].default_value = size
    grain.inputs['Detail'].default_value = depth
    grain.inputs['Roughness'].default_value = .61
    grain.inputs['Distortion'].default_value = .39
    links.new(scale.outputs[0],grain.inputs['Vector'])
    return grain.outputs[0]


def finish(mat):
    material = mat.name.split(' |')[0]
    if not mat.use_nodes:
        return
    nodes,links = mat.node_tree.nodes,mat.node_tree.links
    b = nodes.get('Principled BSDF')
    if not b:
        return
    color = b.inputs['Base Color']
    for link in list(color.links):
        links.remove(link)
    timber = material in ('stock','walnut','diamond')
    b.inputs['Roughness'].default_value = .38 if timber else .26
    if timber:
        b.inputs['Coat Weight'].default_value = .13
        b.inputs['Coat Roughness'].default_value = .29
        pattern = texture(nodes,links,(3.,.61,7.) if material=='stock' else (3.,6.,.88),38.,5.)
        ramp = nodes.new('ShaderNodeValToRGB')
        for node,pos,rgb in zip(ramp.color_ramp.elements,(.235,.775),((.012,.003,.001),(.176,.063,.021))):
            node.position = pos
            node.color = (*(i*(.38 if material=='diamond' else 1.) for i in rgb),1.)
        links.new(pattern,ramp.inputs[0])
        links.new(ramp.outputs[0],color)
        if material == 'diamond':
            waves = []
            for direction in (-1,1):
                tc = nodes.new('ShaderNodeTexCoord')
                proj = nodes.new('ShaderNodeVectorMath')
                proj.operation = 'DOT_PRODUCT'
                proj.inputs[1].default_value = (0.,4360.,direction*2620.)
                links.new(tc.outputs['Object'],proj.inputs[0])
                sine=nodes.new('ShaderNodeMath')
                sine.operation='SINE'
                links.new(proj.outputs['Value'],sine.inputs[0])
                waves.append(sine.outputs[0])
            cut = nodes.new('ShaderNodeMath')
            cut.operation='MINIMUM'
            for i,wave in enumerate(waves):
                links.new(wave,cut.inputs[i])
            pattern = cut.outputs[0]
            b.inputs['Roughness'].default_value = .56
    else:
        if material in ('blue','iron'):
            b.inputs['Metallic'].default_value = .92
            color.default_value = (.061,.078,.103,1.) if material=='blue' else (.038,.046,.054,1.)
        pattern=texture(nodes,links,(1.,.18,3.),670.,2.)
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value = .48 if timber else .14
    bump.inputs['Distance'].default_value = .00019 if timber else .000021
    links.new(pattern,bump.inputs['Height'])
    links.new(bump.outputs[0],b.inputs['Normal'])


for m in bpy.data.materials:
    finish(m)
for obj in scene.objects:
    if obj.parent and obj.parent.name.endswith(' fitted'):
        obj.hide_render=True

# Both handguns are at the same scale. The long gun occupies a separate row.
for name,pose,size in [('Pilgrim',(-.021,.127,.107),1.), ('Marshal',(-.022,-.160,.117),1.),
                       ('Outrider',(-.014,-.044,-.075),.544)]:
    obj = bpy.data.objects[name+' stock']
    obj.location = pose
    obj.scale = (size,)*3

bpy.ops.mesh.primitive_plane_add(size=5, rotation=(0,-1.570796,0))
cloth = bpy.data.materials.new('Slate')
cloth.use_nodes=True
bsdf=cloth.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Base Color'].default_value = (.119,.129,.138,1.)
bsdf.inputs['Roughness'].default_value = .87
bpy.context.object.data.materials.append(cloth)


def aim(obj, location):
    obj.location = location
    obj.rotation_euler = (-Vector(location)).to_track_quat('-Z','Y').to_euler()


def softbox(at, width, height, watts, color):
    bpy.ops.object.light_add(type='AREA')
    lamp=bpy.context.object
    aim(lamp,at)
    lamp.data.shape = 'RECTANGLE'
    lamp.data.size = width
    lamp.data.size_y = height
    lamp.data.color = color
    lamp.data.energy = watts


softbox((-.23,.065,.41),.68,.15,6.5,(1.,.93,.84))
softbox((-.54,-.19,-.30),.49,.145,1.75,(.78,.88,1.))
softbox((-.42,.32,.035),.14,.58,1.5,(.89,.94,1.))
softbox((-.065,-.58,.11),.27,.12,2.1,(1.,.84,.63))
bpy.ops.object.camera_add()
scene.camera = bpy.context.object
aim(scene.camera,(-1.64,.135,.19))
scene.camera.data.lens=99.
scene.camera.data.clip_start=.02
bpy.ops.render.render(write_still=True)
