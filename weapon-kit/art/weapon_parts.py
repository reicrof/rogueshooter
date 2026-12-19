"""Blender helpers for rigid weapon parts with shape keys and packed materials."""
import bpy
from math import sin, cos, tau, pi, copysign
from mathutils import Vector
import random


def finish(name, rgb, metal, rough):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*rgb,1)
    m.use_nodes = True
    shader = m.node_tree.nodes.get("Principled BSDF")
    shader.inputs['Base Color'].default_value = (*rgb,1)
    shader.inputs['Metallic'].default_value = metal
    shader.inputs['Roughness'].default_value = rough
    return m


# A small tile of directional walnut grain, packed in the source file and GLB.
def walnut(wood):
    rng = random.Random(731)
    image = bpy.data.images.new('Walnut - long grain', width=512,height=256,alpha=False)
    image.file_format = 'PNG'
    rgba = []
    for j in range(256):
        v = j/256*tau
        for i in range(512):
            u = i/512*tau
            p = v + .068*sin(u+.9*sin(4*v))+.021*sin(2*u+3*v)+.013*sin(13*v-u)
            g = .72+.105*sin(7*p)+.051*sin(30*p+cos(3*u))+.04*sin(77*p+2*sin(3*u))
            g -= .18*max(0,cos(19*p+sin(3*v)))**14
            g += rng.uniform(-.028,.028)
            rgba.extend([g*.46,g*.156,g*.060,1.])
    image.pixels.foreach_set(rgba)
    image.pack()
    tree = wood.node_tree
    node = tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    node.location = (-360,320)
    tree.links.new(node.outputs['Color'],tree.nodes['Principled BSDF'].inputs['Base Color'])


def signed_power(x,p):
    return copysign(abs(x)**p,x)

class Part:
    # The local origin is the assembly pivot. +Y points along the part, Z is up.
    def __init__(self,name):
        self.name = name
        self.points, self.faces, self.slots, self.coords = [],[],[],[]

    def face(self,indices,material,coords=None,smooth=True):
        self.faces.append(indices)
        self.slots.append((material,smooth))
        self.coords.append(coords or [(0,0)]*len(indices))

    def shell(self,sections,material,exponent=.48,n=32,x=0,caps=True,axis='Y'):
        # Sections are (forward, full width, full height, elevation).
        rings=[]
        for y,w,h,z in sections:
            ring=[]
            for i in range(n):
                a=tau*i/n
                xx=.5*w*signed_power(cos(a),exponent)
                zz=z+.5*h*signed_power(sin(a),exponent)
                ring.append(len(self.points))
                self.points.append((x+xx,y,zz) if axis=='Y' else (x+y,-xx,zz))
            rings.append(ring)
        for j,(ra,rb) in enumerate(zip(rings,rings[1:])):
            for i in range(n):
                k=(i+1)%n
                u0,u1=[(s[0]-sections[0][0])/(sections[-1][0]-sections[0][0] or 1) for s in sections[j:j+2]]
                self.face([ra[i],rb[i],rb[k],ra[k]],material,[(u0,i/n),(u1,i/n),(u1,(i+1)/n),(u0,(i+1)/n)])
        if caps:
            self.face(rings[0],material,smooth=False)
            self.face(rings[-1][::-1],material,smooth=False)

    def box(self,y0,y1,w,h,z,mat,x=0,r=.002,p=.26):
        r=min(r,w*.22,h*.22,(y1-y0)*.25)
        self.shell([(y0,w-2*r,h-2*r,z),(y0+r,w,h,z),
                    (y1-r,w,h,z),(y1,w-2*r,h-2*r,z)],mat,p,24,x)

    def tube(self,a,b,rad,mat,inside=0,z=0,x=0):
        r=min(.0014,(b-a)/4,rad*.25)
        profile=[(a,rad-r),(a+r,rad),(b-r,rad),(b,rad-r)]
        if inside:
            profile += [(b,inside+.0006),(b-r,inside),(a,inside),(a,rad-r)]
        self.shell([(y,d*2,d*2,z) for y,d in profile],mat,1,48,x,not inside)

    def pin(self,y,z,x,r,mat):
        # Small round inlays on the left and right side plates.
        for side in (-1,1):
            first=len(self.points)
            self.shell([(-.002,r*1.85,r*1.85,z),(-.001,r*2,r*2,z),(.001,r*2,r*2,z),
                        (.002,r*1.78,r*1.78,z)],mat,1,24,side*x,axis='X')
            for i in range(first,len(self.points)):
                a,b,c=self.points[i]
                self.points[i]=(a,b+y,c)

    def curve(self,path,r,mat,x=0,width=1):
        # Oval cross-section following a side profile.
        rings=[]
        for i,(y,z) in enumerate(path):
            d=Vector(path[min(i+1,len(path)-1)])-Vector(path[max(0,i-1)])
            d.normalize()
            ring=[]
            for k in range(12):
                a=k*tau/12
                ring.append(len(self.points))
                self.points.append((x+r*width*cos(a), y-r*d.y*sin(a),z+r*d.x*sin(a)))
            rings.append(ring)
        for a,b in zip(rings,rings[1:]):
            for i in range(12):
                j=(i+1)%12
                self.face([a[i],b[i],b[j],a[j]],mat)

    def finish(self,pos,angle=0,keys=None):
        mesh=bpy.data.meshes.new(self.name+" geometry")
        mesh.from_pydata(self.points,[],self.faces)
        materials=list(dict.fromkeys(m for m,_ in self.slots))
        for m in materials:
            mesh.materials.append(m)
        uv=mesh.uv_layers.new(name='UVMap')
        for face,(m,smooth),coords in zip(mesh.polygons,self.slots,self.coords):
            face.material_index=materials.index(m)
            face.use_smooth=smooth
            for i,coord in zip(face.loop_indices,coords):
                uv.data[i].uv=coord
        mesh.update()
        obj=bpy.data.objects.new(self.name,mesh)
        bpy.context.scene.collection.objects.link(obj)
        obj.location=pos
        obj.rotation_euler.x=angle*pi/180
        if keys:
            obj.shape_key_add(name='Basis')
            for name,fn in keys.items():
                key=obj.shape_key_add(name=name)
                for v in key.data:
                    v.co=fn(*v.co)
        return obj
