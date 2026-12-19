"""Shared Blender mesh primitives. Blender X points right, Y away and Z up."""
from math import sin, cos, copysign, tau, radians
import bpy
from mathutils import Vector, Euler

colors = {}


def paint(key, code, metal=0, rough=.78):
    mat = bpy.data.materials.new(key)
    mat.use_nodes = True
    shader = mat.node_tree.nodes['Principled BSDF']
    rgb = [(n / 255) ** 2.2 for n in bytes.fromhex(code)]
    shader.inputs['Base Color'].default_value = (*rgb, 1)
    shader.inputs['Metallic'].default_value = metal
    shader.inputs['Roughness'].default_value = rough
    mat.diffuse_color = (*rgb, 1)
    colors[key] = mat
    return key


class Mesh:
    def __init__(self, name, pivot=(0, 0, 0)):
        self.name, self.pivot = name, Vector(pivot)
        self.v, self.f, self.faces = [], [], []

    def face(self, verts, col, smooth=False):
        self.f.append(verts)
        self.faces.append((col, smooth))

    def finish(self):
        m = bpy.data.meshes.new(self.name)
        m.from_pydata([p - self.pivot for p in self.v], [], self.f)
        mats = list(dict.fromkeys(k for k, _ in self.faces))
        assert len(mats) <= 16
        for k in mats:
            m.materials.append(colors[k])
        for p, (key, smooth) in zip(m.polygons, self.faces):
            p.material_index = mats.index(key)
            p.use_smooth = smooth
        m.update()
        ob = bpy.data.objects.new(self.name, m)
        bpy.context.collection.objects.link(ob)
        ob.location = self.pivot
        return ob

    def loft(self, col, rings, smooth=True):
        n = len(rings[0])
        for i, pts in enumerate(rings):
            base = len(self.v)
            self.v.extend(map(Vector, pts))
            if not i:
                self.face(list(reversed(range(base, base+n))), col)
            else:
                for a in range(n):
                    b = (a+1) % n
                    self.face([base+a-n, base+b-n, base+b, base+a], col, smooth)
        self.face(list(range(base, base+n)), col)

    def solid(self, col, center, size, bevel=.15, power=.32, rot=(0, 0, 0), n=24):
        # Rounded rectangular armour, with separate rings at the shoulders.
        x, y, z = (d*.5 for d in size)
        edge = min(x,y,z)*bevel
        axes = Euler(tuple(map(radians, rot))).to_matrix()
        def curve(v):
            return copysign(abs(v)**power, v)
        ring = [(curve(cos(tau*j/n)), curve(sin(tau*j/n))) for j in range(n)]
        pts = [(-z,edge), (-z+.32*edge,.32*edge), (-z+edge,0),
               (z-edge,0), (z-.32*edge,.32*edge), (z,edge)]
        self.loft(col, [[Vector(center)+axes@Vector((u*(x-e),v*(y-e),h))
                         for u,v in ring] for h,e in pts])

    def box(self, col, center, size, rot=(0, 0, 0)):
        axes = Euler(tuple(map(radians, rot))).to_matrix()
        x, y, z = (d*.5 for d in size)
        self.loft(col, [[Vector(center)+axes@Vector((u,v,w))
                         for u,v in ((-x,-y),(x,-y),(x,y),(-x,y))]
                        for w in (-z,z)], False)

    def tube(self, col, a, b, radius, end=None, n=14, smooth=True):
        d = (Vector(b) - Vector(a)).normalized()
        u = d.orthogonal().normalized()
        v = d.cross(u)
        circle = [u*cos(tau*j/n)+v*sin(tau*j/n) for j in range(n)]
        self.loft(col, [[Vector(o)+k*r for k in circle] for o,r in
                        ((a,radius),(b,radius if end is None else end))],smooth)

    def plate(self,col,y,width,outline):
        self.loft(col,[[(x,d,z) for x,z in outline] for d in (y+width/2,y-width/2)],False)


