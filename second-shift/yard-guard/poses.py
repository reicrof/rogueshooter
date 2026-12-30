"""An editable blocking pass using the same rigid meshes and pivot locations."""
from mathutils import Vector, Quaternion
import bpy


def key(ob, prop, axis, beats):
    for frame,value in beats:
        getattr(ob,prop)[axis]=value
        ob.keyframe_insert(prop,index=axis,frame=frame)


def group(title, origin, members):
    coll = bpy.data.collections.new(title)
    scene.collection.children.link(coll)
    root=bpy.data.objects.new(title,None)
    root.empty_display_type='CIRCLE'
    root.empty_display_size=.54
    root.location=origin
    coll.objects.link(root)
    for name in members:
        ob=bpy.data.objects[name]
        coll.objects.link(ob)
        scene.collection.objects.unlink(ob)
        ob.parent=root
        ob.location-=Vector(origin)
    return root


def save_blocking(filename):
    ob=bpy.data.objects
    scene.frame_start,scene.frame_end=1,96
    scene.render.fps=24
    wheels=['Wheel','Wheel.001','Wheel.002','Wheel.003']
    tug=group("01  Baggage Hound",(-5.65,0,0),wheels+['Hound','HoundLamp','Jaw'])
    travel=[(1,0),(28,.6),(46,.41),(48,.41),(77,5.87),(97,5.87)]
    key(tug,'location',1,[(f,-y) for f,y in travel])
    for wheel in wheels:
        key(ob[wheel],'rotation_euler',0,[(f,y/.328) for f,y in travel])
    key(ob['Jaw'],'rotation_euler',0,[(1,0),(18,0),(40,.281),(60,.281),(64,0),(97,0)])

    group("02  Droplight",(-2.72,0,0),['Hoist','Lamps','Line','Grapple'])
    key(ob['Lamps'],'rotation_euler',0,[(1,.123),(11,.123),(39,1.004),(65,1.004),(94,.123)])
    extension=[(1,.45),(12,.56),(39,.45),(43,.45),(51,1.668),(63,1.668),(90,.45),(97,.45)]
    key(ob['Line'],'scale',2,extension)
    key(ob['Grapple'],'location',2,[(f,2.18-z) for f,z in extension])

    group("03  Turnstile",(1.39,0,0),['Turnstile','SignalLens','Sweeper'])
    key(ob['Sweeper'],'rotation_euler',2,[(1,.214),(17,.214),(41,-.139),(42,-.139),(78,4.403),(97,4.403)])

    bell=group("04  Bellman",(5.677,0,0),['Bellman','Clapper'])
    key(bell,'location',2,[(1,.063),(18,.104),(44,.353),(51,.41),(72,.184),(97,.063)])
    key(bell,'rotation_euler',2,[(1,-.27),(25,-.104),(73,-.44),(97,-.27)])
    swing=[(1,0),(11,0),(39,.616),(40,.616),(49,-.716),(60,.196),(71,-.058),(82,.013),(97,0)]
    key(ob['Clapper'],'rotation_euler',1,swing)
    key(bell,'rotation_euler',1,[(f,-.107*a) for f,a in swing])
    for m in bpy.data.materials:
        if m.use_nodes:
            m.diffuse_color=m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value
    for action in bpy.data.actions:
        for curve in action.fcurves:
            for point in curve.keyframe_points:
                point.handle_left_type=point.handle_right_type='AUTO_CLAMPED'
    for f,label in [(1,'Idle'),(18,'Warning'),(42,'Commit'),(49,'Bell'),(51,'Hook'),(64,'Bite'),(78,'Recovery')]:
        scene.timeline_markers.new(label,frame=f)
    scene.frame_set(38)
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type!='VIEW_3D': continue
            space=area.spaces.active
            space.overlay.show_overlays=False
            space.shading.color_type='MATERIAL'
            space.shading.show_cavity=True
            space.shading.cavity_type='BOTH'
            rv=space.region_3d
            rv.view_distance=12.5
            rv.view_perspective='ORTHO'
            rv.view_location=(-.19,0,1.69)
            rv.view_rotation=Quaternion((1,0,0),1.37)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(filename),copy=True,compress=True)


scene=bpy.context.scene
