"""Separate the posed creature at the handoff into rigid, centered GLB parts."""
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.geometry import delaunay_2d_cdt
from math import sin,cos,tau
import bpy
import bmesh


def group(bone):
    if bone in ('Eye','Slit'):return 'Eye'
    if bone in ('Brow','Lid') or bone.startswith(('Petal','Mid','Hind')):return 'Husk'
    if bone.startswith('Bud'):return 'Crown'+bone[-1]
    for suffix in ('Hip','Knee','Toe'):
        if bone.endswith(suffix):return bone[:-len(suffix)]
    return bone


def split(poly,axis,offset):
    """Clip the two halves of a polygon against a fracture plane."""
    sides=[[],[]]
    for a,b in zip(poly[-1:]+poly[:-1],poly):
        da=a[axis]-offset
        db=b[axis]-offset
        if (da<0)!=(db<0):
            cross=a.lerp(b,da/(da-db))
            cross[axis]=offset
            for side in sides:side.append(cross)
        sides[int(db>=0)].append(b)
    return sides


def seal_husk(pieces,center):
    """Triangulate the shared cut in YZ once, including overlapping layers."""
    points=[]
    indices={}
    edges=set()
    def index(p):
        key=round(p.y,6),round(p.z,6)
        if key not in indices:
            indices[key]=len(points)
            points.append(Vector((p.y,p.z)))
        return indices[key]

    for poly,_,_ in pieces['Husk0']:
        for a,b in zip(poly[-1:]+poly[:-1],poly):
            if a.x==b.x==center.x:
                u,v=index(a),index(b)
                if u!=v:edges.add(tuple(sorted((u,v))))

    # The shell and petals form loops. Only the two open eyelid strips
    # need closing back to the heart. Intersections become shared edges,
    # so even where several loops cover a region it gets just one face.
    degree=Counter(i for edge in edges for i in edge)
    heart=index(center)
    edges.update((i,heart) for i,n in degree.items() if n==1 and i!=heart)
    # Interior samples only. The two meshes keep exactly the same rim, and
    # no second, coplanar skin is needed to shade the open side.
    from tissue import CUT,relief
    seam=len(points)
    for i in range(-12,13):
        for j in range(-10,11):
            y,z=i*.0071+.0019*sin(i+j*4), .1+j*.007+.0018*cos(i*5-j)
            if abs(relief(y,z))>.00001:
                points.append(Vector((y,z)))
    verts,_,triangles,origins,*_=delaunay_2d_cdt(points,sorted(edges),[],1,1e-7)
    assert triangles, 'Missing husk cross-section'
    # Intersections of the original layer contours have no source vertex.
    # Keep them and every original vertex anchored to the fracture plane.
    depths=[relief(*p) if ids and min(ids)>=seam else 0. for p,ids in zip(verts,origins)]
    for half in range(2):
        # The same winding projected onto YZ proves the cut cannot fold
        # back over itself. Pull its interior into each shell independently.
        cap=[Vector((center.x+(1 if half else -1)*depth,*p)) for p,depth in zip(verts,depths)]
        for tri in triangles:
            face=[cap[i] for i in tri]
            pieces['Husk'+str(half)].append((face[::-1] if half else face,CUT,True))


# Shadow, stain, body, lit edge, highlight. Keep the same hue in the
# airborne spray and floor marks, but darken what has already landed.
COLORS={
    'Briar':'843213 bb4b10 ed7912 ffb716 ffea88',
    'Ripsaw':'650a21 a4111c de1d16 ff4320 ff9f61',
    'Hoarfrost':'0c465b 0c789a 0daecc 32eaff b8ffff',
    'Nightbloom':'660e39 9e0b4d dc1263 ff418c ffabc7'}
EFFECTS=['Blood','Spark','Spurt','Stain']


def paint(name):
    return palette(name+' blood', COLORS[name].split(), .714)


def palette(name, colors, roughness):
    img=bpy.data.images.new(name,width=256,height=8,alpha=False)
    pixels=[]
    for slot in range(16):
        c=colors[min(len(colors)-1,slot)]
        pixels+=([int(c[i:i+2],16)/255 for i in (0,2,4)]+[1.])*16
    img.pixels[:]=pixels*8
    img.pack()
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    bs=mat.node_tree.nodes['Principled BSDF']
    tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
    tex.image=img
    tex.interpolation='Closest'
    mat.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
    bs.inputs['Roughness'].default_value=roughness
    return mat


def liquid(pieces):
    # Local +Z becomes +Y in Fieldwork. A swollen head tapers into a
    # broken filament. All instances are oriented along the velocity.
    for name,rings in [('Blood',[(-1,.025),(.21,1),(.79,.66),(1,.01)]),
                       ('Spurt',[(-1,.024),(-.68,.29),(-.35,.16),(.22,.69),(.59,1),(.9,.62),(1,.02)]),
                       ('Spark',[(-1,.001),(.67,.84),(1,.001)])]:
        steps=7
        for i,(z,r) in enumerate(rings):
            offset=.33*sin(z*6) if name=='Spurt' else 0
            row=[Vector((r*cos(tau*j/steps)+offset,r*sin(tau*j/steps),z)) for j in range(steps)]
            if i:
                for j in range(steps):
                    col=4 if name=='Spark' else (4 if i==len(rings)-1 else 3 if j%3 else 2)
                    pieces[name].append(([prev[j-1],prev[j],row[j],row[j-1]],col,True))
            prev=row
    # Thin pools have a ragged meniscus and a few satellite specks.
    def stain(x,y,r,count):
        for j in range(count):
            def edge(q,f,h):
                a=tau*q/count
                radius=r*f*(.82+.1*sin(5*a)+.34*max(0,cos(7*a))**8)
                return Vector((x+cos(a)*radius,y+sin(a)*radius,h))
            u=edge(j,.87,.18);v=edge(j+1,.87,.18)
            pieces['Stain'].append(([Vector((x,y,.22)),u,v],1 if count<10 else 2,False))
            pieces['Stain'].append(([u,edge(j,1,0),edge(j+1,1,0),v],0,False))
    stain(0,0,.86,32)
    for pt in [(.93,.24,.105),(-.62,-.785,.134),(.46,.87,.069),(.17,-.933,.06)]:
        stain(*pt,7)


def capsule(part, label, start, end, radius):
    """The endpoints are cap centers in the posed rig's metre space."""
    axis = end - start
    mesh = bpy.data.meshes.new(label)
    bm = bmesh.new()
    # Odd ring count leaves a pair of rings either side of the equator.
    bmesh.ops.create_uvsphere(bm, u_segments=8, v_segments=7, radius=radius)
    for v in bm.verts:
        v.co.z += (.5 if v.co.z > 0 else -.5) * axis.length
    bm.to_mesh(mesh)
    bm.free()
    child = bpy.data.objects.new(f'COL_CAPSULE_{part.name}_{label}', mesh)
    bpy.context.collection.objects.link(child)
    child.parent = part
    child.location = (start + end) * .5 - part.location
    child.rotation_euler = axis.to_track_quat('Z', 'Y').to_euler()
    child.select_set(True)
    return child


def limb_capsules(rig, part, coords):
    """Follow the frame-4 joints and the actual tips of each breed's mesh."""
    bones = rig.pose.bones
    name = part.name
    if name.startswith('Fore'):
        hip = bones[name+'Hip'].head
        knee = bones[name+'Knee'].head
        toe = bones[name+'Toe'].head
        tip = max(coords, key=lambda p: (p-knee).dot(toe-knee))
        yield capsule(part, 'Upper', hip, knee, .011)
        yield capsule(part, 'Lower', knee, tip.lerp(knee, .06), .009)
    elif name.startswith('Crown'):
        root = bones[name].head
        fork = bones['Bud'+name[-1]].head
        tip = max(coords, key=lambda p: (p-root).length_squared)
        # The second prong is the tip furthest off the main spine.
        branch = max(coords, key=lambda p: (p-root).cross(tip-root).length_squared)
        yield capsule(part, 'Stem', root, tip.lerp(root, .10), .017)
        yield capsule(part, 'Fork', fork, branch.lerp(fork, .13), .011)


def collision_children(source, part, coords):
    """Author helpers relative to the recentered part, in Blender axes."""
    collection=bpy.data.collections.get(f'Colliders.{source.name}.{part.name}')
    if not collection:
        yield from limb_capsules(source.parent, part, coords)
        return
    if part.name in EFFECTS:
        raise ValueError(f'{collection.name}: effects have no rigid bodies')
    for original in sorted(collection.objects, key=lambda obj:obj.name):
        if (original.type!='MESH' or original.parent or original.modifiers
                or original.constraints or original.data.shape_keys
                or not original.name.startswith(('COL_BOX_', 'COL_SPHERE_', 'COL_CAPSULE_', 'COL_CONVEX_'))):
            raise ValueError(f'{collection.name}/{original.name}: expected an unparented static COL_BOX_, COL_SPHERE_, COL_CAPSULE_ or COL_CONVEX_ mesh')
        child=bpy.data.objects.new(original.name, original.data.copy())
        bpy.context.collection.objects.link(child)
        child.parent=part
        child.matrix_local=original.matrix_basis.copy()
        child.select_set(True)
        yield child


def fracture(folder,source):
    import tissue
    rig=source.parent
    action=rig.animation_data.action
    rig.animation_data.action=bpy.data.actions['Burst']
    bpy.context.scene.frame_set(4)
    posed=source.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    pieces=defaultdict(list)
    # Split all shell layers on the same plane before sealing the cut.
    center=Vector((0,0,.096))
    uv=posed.uv_layers.active.data
    groups=[group(source.vertex_groups[max(v.groups,key=lambda w:w.weight).group].name)
            for v in source.data.vertices]
    for face in posed.polygons:
        points=[posed.vertices[i].co.copy() for i in face.vertices]
        slot=int(uv[face.loop_start].uv.x*16)
        part=groups[face.vertices[0]]
        # Ring-coloured globe behind the iris. Leave the dark slit and
        # corneal limbus on their original palette swatches.
        if part=='Eye' and slot==9 and max(p.y for p in points)>-.077:
            slot=tissue.SCLERA
        if part!='Husk':
            pieces[part].append((points,slot,face.use_smooth))
            continue
        for p in points:
            if abs(p.x-center.x)<1e-7:p.x=center.x
        for i,half in enumerate(split(points,0,center.x)):
            if len(half)>=3 and any(p.x!=center.x for p in half):
                pieces['Husk'+str(i)].append((half,slot,face.use_smooth))

    seal_husk(pieces,center)
    assert len(pieces)==9, list(pieces)
    liquid(pieces)
    fluid=paint(source.name)
    mat=tissue.material(source)
    bpy.ops.object.select_all(action='DESELECT')
    objects=[]
    for name,polys in sorted(pieces.items()):
        coords=[];indices={};faces=[];colors=[]
        for points,slot,smooth in polys:
            row=[]
            for p in points:
                # Keep the interior normals separate from the hard shell lip.
                key=(slot==tissue.CUT,*(round(x,7) for x in p))
                if key not in indices:
                    indices[key]=len(coords)
                    coords.append(p)
                row.append(indices[key])
            row=list(dict.fromkeys(row))
            if len(row)>=3:
                faces.append(row)
                colors.append((slot,smooth))
        lo=Vector(min(p[i] for p in coords) for i in range(3))
        hi=Vector(max(p[i] for p in coords) for i in range(3))
        pivot=(lo+hi)*.5 if name not in EFFECTS else Vector((0,0,0))
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata([v-pivot for v in coords],[],faces)
        mesh.materials.append(fluid if name in EFFECTS else mat)
        tex=mesh.uv_layers.new(name='Palette').data
        for f,(slot,smooth) in zip(mesh.polygons,colors):
            f.use_smooth=smooth
            for idx in f.loop_indices:
                p=coords[mesh.loops[idx].vertex_index]
                tex[idx].uv=((slot+.5)/16,.5) if name in EFFECTS else tissue.uv(p,slot)
        mesh.update()
        obj=bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        obj.location=pivot
        # Hide the reusable unit-size effect shapes when opened as a kit.
        # The runtime sets scale per instance.
        if name in EFFECTS:obj.scale=(.000001,)*3
        objects.append(obj)
        obj.select_set(True)
        objects.extend(collision_children(source, obj, coords))
    bpy.context.view_layer.objects.active=objects[0]
    dest=folder/'gibs'
    dest.mkdir(exist_ok=True, parents=True)
    status=bpy.ops.export_scene.gltf(filepath=str(dest/(source.name+'.glb')),export_format='GLB',
        use_selection=True,export_yup=True,export_skins=False,export_animations=False,
        export_morph=False,export_image_format='AUTO')
    assert status=={'FINISHED'}
    for obj in objects:
        mesh=obj.data
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.meshes.remove(mesh)
    bpy.data.materials.remove(mat)
    bpy.data.materials.remove(fluid)
    rig.animation_data.action=action
    bpy.context.view_layer.objects.active=rig
    bpy.context.scene.frame_set(0)
