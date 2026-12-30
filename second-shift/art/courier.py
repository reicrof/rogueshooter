"""Four individual props for Second Shift. Build with zig build courier.
Each part uses one common origin, +Y down the bore, +Z up. Dimensions
are in the glove rig's art units. No skinning or interpolated variants.
"""
from math import cos, sin, pi, tau, copysign
from pathlib import Path
import sys
import bpy
import bmesh
from mathutils import Vector

game = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(game.parent/'weapon-kit/art'))
from meshkit import Mesh, paint
from export import export

bpy.ops.wm.read_factory_settings(use_empty=True)
# The .715 finish routes these materials through the station's tool-steel shader.
swatches = {
    'black': ('0a0c0d', .18), 'rubber': ('17181a', .0), 'grip': ('30312f', .04),
    'poly': ('242526', .02),
    'iron': ('22272b', .72), 'blue': ('31383c', .81), 'steel': ('686966', .88),
    'nickel': ('848582', .91), 'umber': ('432521', .14),
    'wood': ('5c3020', .12), 'olive': ('44463d', .05), 'moss': ('32362e', .07),
    'oxide': ('bc4c31', .48), 'ivory': ('f0daad', .24), 'lens': ('277477', .97),
    'dot': ('ff973f', .99)}
for key,(rgb,metal) in swatches.items():
    paint(key,rgb,metal,.715)


class Piece(Mesh):
    """Side elevations with small rolled edges, plus turned and stamped parts."""
    def __init__(self, name):
        super().__init__(name)
        self.sockets = {}
        self.rolled = set()

    def socket(self, name, y, z, x=0):
        self.sockets[name] = (x,y,z)

    def finish(self):
        # Bevel only the hard edges. Preserve actual planes around the flats.
        obj = super().finish()
        data = obj.data
        bm = bmesh.new()
        bm.from_mesh(data)
        bm.normal_update()
        # Do not bevel the lettering or double-bevel a rolled casting. A
        # short edge there would clamp the bevel on the entire part to zero.
        hard = [e for e in bm.edges if e.verts[0].index not in self.rolled
                and e.is_manifold and e.calc_length() > 1.3 and e.calc_face_angle() > .64]
        if hard:
            bmesh.ops.bevel(bm,geom=hard,offset=.38,segments=1,affect='EDGES',
                            clamp_overlap=True,profile=.5)
        # Adjacent chamfers can meet at a shared point. Dissolve their
        # zero-width faces before allocating UV space or baking shadows.
        bmesh.ops.dissolve_degenerate(bm, edges=list(bm.edges), dist=.001)
        bm.normal_update()
        # Split the shading at deep pocket rims. A smooth fore-end should
        # not pinch inward at the edges of the cutouts.
        rims = [e for e in bm.edges if e.is_manifold
                and e.link_faces[0].smooth != e.link_faces[1].smooth
                and e.calc_face_angle() > .66]
        bmesh.ops.split_edges(bm, edges=rims)
        for v in bm.verts:
            v.co *= .001
        bm.to_mesh(data)
        bm.free()
        data.update()
        uv = data.uv_layers.new(name='Grain').data
        for f in data.polygons:
            x,y,z = map(abs,f.normal)
            for loop in f.loop_indices:
                p = data.vertices[data.loops[loop].vertex_index].co
                uv[loop].uv = (p.x if y>max(x,z) else p.y, p.x if z>max(x,y) else p.z)
        for name,where in self.sockets.items():
            empty=bpy.data.objects.new(self.name+name,None)
            bpy.context.collection.objects.link(empty)
            empty.parent=obj
            empty.location=Vector(where)*.001
            empty.empty_display_size=.005
        return obj

    @staticmethod
    def soften(path):
        # Insert tangent segments while retaining the long straight portions.
        return [((1-t)*y+t*u,(1-t)*z+t*v)
                for (y,z),(u,v) in zip(path,path[1:]+path[:1]) for t in (.18,.82)]

    def side(self,c,w,path,x=0):
        # Counterclockwise as seen looking at the right cheek of the prop.
        if sum(y*b-z*a for (y,z),(a,b) in zip(path,path[1:]+path[:1]))<0:
            path=path[::-1]
        self.loft(c,[[(u,y,z) for y,z in path] for u in (x-w/2,x+w/2)],False)

    def slab(self,c,y,z,l,h,w,x=0):
        self.box(c,(x,y,z),(w,l,h))

    def rail(self,c,sections):
        # Extrude a clipped rectangular section along the length of the prop.
        rings=[]
        for y,w,b,t,r in sections:
            a=w*.5
            rings.append([(x,y,z) for x,z in [
                (-a+r,t),(a-r,t),(a,t-r),(a,b+r),(a-r,b),(-a+r,b),(-a,b+r),(-a,t-r)]])
        self.loft(c,rings,False)

    def pipe(self,c,y0,y1,z,r,inner=0,x=0,n=28):
        if not inner:
            self.tube(c,(x,y0,z),(x,y1,z),r,n=n)
            return
        rings=[]
        for y,rad in ((y0,inner),(y0,r),(y1,r),(y1,inner)):
            rings.append([Vector((x+rad*cos(tau*i/n),y,z-rad*sin(tau*i/n))) for i in range(n)])
        start=len(self.v)
        for row in rings:
            self.v.extend(row)
        for i in range(4):
            a=start+i*n
            b=start+(i+1)%4*n
            for j in range(n):
                k=(j+1)%n
                self.face([a+j,a+k,b+k,b+j],'black' if i==3 else c,i in (1,3))

    def carve(self, cut, start=(0,0)):
        """Cut one shell before appending trim. Preserve the inner-wall finish."""
        vi,fi = start
        shell = Mesh('Shell')
        shell.v = self.v[vi:]
        shell.f = [[i-vi for i in f] for f in self.f[fi:]]
        shell.faces = self.faces[fi:]
        obj, tool = shell.finish(), Mesh.finish(cut)
        mod = obj.modifiers.new('Relief','BOOLEAN')
        mod.operation, mod.object, mod.solver = 'DIFFERENCE', tool, 'EXACT'
        mod.material_mode = 'TRANSFER'
        result = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        data = result.to_mesh()
        assert len(data.polygons) > len(shell.f), self.name
        self.v[vi:] = [v.co.copy() for v in data.vertices]
        del self.f[fi:], self.faces[fi:]
        for face in data.polygons:
            self.face([vi+i for i in face.vertices], data.materials[face.material_index].name,
                      face.use_smooth)
        if vi in self.rolled:
            self.rolled.update(range(vi,len(self.v)))
        result.to_mesh_clear()
        for part in (obj,tool):
            mesh = part.data
            bpy.data.objects.remove(part,do_unlink=True)
            bpy.data.meshes.remove(mesh)

    def vents(self, start, stations, z, r, length):
        # Blind cutouts with rounded ends follow the taper of the moulding.
        cut = Piece('Louvres')
        for y,x in stations:
            path = [(y+s*length/2+r*cos(a*pi/6), z+r*sin(a*pi/6))
                    for s in (1,-1) for a in range(-3*s,7-3*s)]
            for side in (-1,1):
                cut.side('rubber',16,path,(x+2.6)*side)
        self.carve(cut,start)

    def flutes(self, x, y, bottom, top, count, pitch, slant):
        # A shallow ramp on the leading edge of each cut catches the key.
        for side in (-1,1):
            for i in range(count):
                p = y+i*pitch
                shape = [(x+2,p),(x-1.35,p),(x-1.35,p+.32*pitch),
                         (x+.13,p+.67*pitch),(x+2,p+.67*pitch)]
                if side < 0:
                    shape.reverse()
                self.loft('iron', [[(u*side,v+shift,z) for u,v in reversed(shape)]
                          for shift,z in ((0,bottom),(slant,top))], False)

    def pin(self,x,y,z,r,trim='steel',screw=True):
        # Stepped pin head and its recessed driver slot.
        for sign in [-1,1]:
            for d,rad,mat in ((0,r,'black'),(.55,.75*r,trim)):
                self.tube(mat,((x-.8)*sign,y,z),((x+.6+d)*sign,y,z),rad,n=16)
            if screw:
                self.box('black',(sign*(x+1.18),y,z),(.23,r, .26*r),rot=(28,0,0))

    def ribs(self,c,x,y,z,count,step,l,h,slope=0):
        for s in (-1,1):
            for i in range(count):
                self.box(c,(x*s,y+i*step,z),(1.25,l,h),rot=(slope,0,0))

    def slot(self,c,x,y,z,l,h,slope=0):
        # Recessed pill-shaped pockets, stamped on both sides.
        r=h*.5
        path=[]
        for i in range(14):
            a=pi*(i/6-.5) if i<7 else pi*((i-7)/6+.5)
            p=(1 if i<7 else -1)*(l*.5-r)+r*cos(a)
            path.append((y+p,z+r*sin(a)+p*slope))
        for s in (-1,1):
            self.side(c,1,path,x*s)

    def cast(self, c, width, path, edge, x=0):
        """Roll the edges of a single casting before joining the small trim."""
        i, j = len(self.v), len(self.f)
        self.side(c, width, path, x)
        bm = bmesh.new()
        vertices = [bm.verts.new(v) for v in self.v[i:]]
        for face in self.f[j:]:
            bm.faces.new([vertices[v-i] for v in face])
        del self.v[i:], self.f[j:], self.faces[j:]
        bm.normal_update()
        hard = [e for e in bm.edges if e.calc_face_angle() > .58]
        bmesh.ops.bevel(bm, geom=hard, offset=edge, segments=4, affect='EDGES',
                        clamp_overlap=True, profile=.5)
        bm.verts.index_update()
        self.v.extend(v.co.copy() for v in bm.verts)
        self.rolled.update(range(i,len(self.v)))
        for face in bm.faces:
            self.face([i+v.index for v in face.verts], c)
        bm.free()

    def form(self, c, profiles, power=.5, axis='Z', n=32):
        """A stack of varying, rounded cross sections. The grip follows a curved spine."""
        def soft(t):
            return copysign(abs(t)**power, t)
        rings = []
        for level, back, front, width in profiles:
            row = []
            for j in range(n):
                a = tau*j/n
                x = .5*width*soft(cos(a))
                depth = .5*(front-back)*soft(sin(a))
                mid = .5*(front+back)
                row.append((x, mid+depth, level) if axis == 'Z' else (x, level, mid-depth))
            rings.append(row)
        self.rolled.update(range(len(self.v),len(self.v)+len(profiles)*n))
        self.loft(c, rings)

    def mark(self, text, x, y, z, size, pigment='steel'):
        """A small factory roll mark. Keep it off the polished edges."""
        font = bpy.data.curves.new('Stamp', 'FONT')
        font.body, font.size, font.resolution_u = text, size, 3
        font.align_x, font.align_y = 'CENTER', 'CENTER'
        font.space_character = 1.09
        stamp = bpy.data.objects.new('Lettering', font)
        bpy.context.collection.objects.link(stamp)
        deps = bpy.context.evaluated_depsgraph_get()
        glyph = stamp.evaluated_get(deps).to_mesh()
        off = len(self.v)
        s = 1 if x > 0 else -1
        self.v.extend(Vector((x, y+s*p.co.x, z+p.co.y)) for p in glyph.vertices)
        self.rolled.update(range(off,len(self.v)))
        for face in glyph.polygons:
            # Font tessellation can leave collinear border triangles.
            if face.area > 1e-7:
                self.face([off+j for j in face.vertices], pigment)
        stamp.evaluated_get(deps).to_mesh_clear()
        bpy.data.objects.remove(stamp, do_unlink=True)
        bpy.data.curves.remove(font)

    def grooves(self, x, start, bottom, height, count, spacing, length, slant):
        # Narrow ridges with a valley, a facet that catches the light and a return.
        for s in (-1, 1):
            for j in range(count):
                a = start + j*spacing
                pts = [(a,bottom), (a+length,bottom), (a+length+slant,bottom+height),
                       (a+slant,bottom+height)]
                self.side('black', .52, pts, s*x)
                self.side('blue', .61, [(u+.67*length if i in (0,3) else u,v) for i,(u,v) in enumerate(pts)], s*(x+.07))


def sights(m, rear, front, z):
    m.slab('black',rear,z+1.2,12,3,24)
    for s in (-1,1):
        m.side('iron',8,[(rear-6,z+1),(rear+6,z+1),(rear+2,z+7),(rear-6,z+7)],s*7.4)
        m.pipe('ivory',rear-6.3,rear-5.9,z+4.4,1.28,x=6.4*s,n=12)
    m.slab('black',front,z+3.5,10,7,4)
    m.pipe('dot',front-5.5,front-4.9,z+4.9,1.28,n=12)


def guard(m, style):
    if style == 'Wren':
        path = [(18,-52),(30,-53),(46,-53),(55,-52),(62,-49.5),(66.5,-46),
                (70,-40),(71,-33),(71,-27),(66,-22),(79,-21),(77,-36),
                (74,-44),(70,-49),(64,-53),(56,-56),(42,-57),(30,-57),(19,-59)]
        m.cast('blue', 13, m.soften(path), 1.4)
    elif style == 'Kestrel':
        m.cast('poly', 15, [(17,-52),(26,-53),(32,-55),(59,-54),(67,-52),
             (70,-48),(70,-37),(65,-29),(81,-27),(79,-37),(81,-54),
             (78,-58),(71,-60),(34,-60),(25,-58),(20,-60),(18,-63)], 1.6)
        for i in range(6):
            m.slab('grip',79.4+i*.19,-38-i*2.7,1.8,.88,12)
    elif style == 'Shrike':
        m.cast('poly', 16, [(17,-55),(53,-58),(67,-57),(73,-54),(77,-47),(77,-37),
            (71,-31),(85,-29),(84,-49),(80,-57),(73,-62),(60,-64),(27,-62),(18,-65)], 1.9)
    elif style == 'Osprey':
        m.cast('moss',16,[(19,-57),(34,-61),(64,-62),(78,-58),(83,-49),
                (84,-39),(80,-32),(91,-32),(96,-46),(88,-62),(67,-69),
                (41,-68),(22,-68)],2.1)
        m.cast('black',10,[(38,-31),(54,-29),(48,-41),(49,-48),(57,-54),
                (52,-56),(43,-51),(40,-43)],1.1)
    if style in ('Shrike','Osprey'):
        return
    # Curved finger blade with a separate narrow safety tongue on the service model.
    m.cast('black', 8, [(39,-20),(53,-22),(47,-30),(44,-36),(44,-40),
                         (47,-44),(54,-48),(50,-49),(44,-46),(39,-41),(37,-34)], .85)
    if style == 'Kestrel':
        m.side('iron', 2.8, [(44,-30),(51,-33),(49,-38),(50,-46),(44,-43),(42,-37)])


def grip(m, style):
    m.socket('Grip', -3, -63 if style == 'Wren' else -66)
    if style == 'Wren':
        # Steel backstrap peeking through two swept walnut scales.
        m.form('iron', [(-108,-39,10,25),(-106,-41,12,27),(-97,-40,13,27),
            (-80,-34,17,27),(-62,-29,22,27),(-48,-26,25,27),(-41,-27,28,27),
            (-35,-31,30,26),(-26,-36,33,25),(-21,-38,37,24)], .43)
        scale = [(-25,-35),(-19,-32),(12,-32),(20,-37),(21,-44),(14,-72),
                 (8,-102),(5,-106),(-34,-106),(-39,-102),(-37,-92),
                 (-30,-70),(-26,-51)]
        panel = [(-19,-39),(-13,-36),(11,-36),(16,-39),(16,-46),(10,-70),
                 (4,-99),(0,-102),(-31,-102),(-34,-99),(-31,-90),(-25,-68),(-21,-50)]
        for sign in (-1,1):
            m.cast('umber', 6.2, scale, 2.2, sign*14.4)
            m.cast('wood', 4.4, panel, 1.8, sign*15.8)
            # Inlaid maker's seal and an uncheckered walnut border.
            m.tube('umber',(17*sign,-3,-46),(18.35*sign,-3,-46),7.9,n=36)
            m.tube('blue',(18*sign,-3,-46),(18.6*sign,-3,-46),6.45,n=32)
            m.mark('N',sign*18.72,-3,-46,9.8,'nickel')
        for i in range(12):
            m.box('blue',(0,-32.8-i*.86,-74-i*2.78),(13,1.2,1.1),rot=(-17,0,0))
        m.pin(17.7,-9,-73,4.6,'blue')
        return
    if style == 'Kestrel':
        m.form('poly', [(-117,-46,9,32),(-115,-47,10,33),(-110,-46,10,32),
            (-102,-44,12,31),(-89,-41,16,32),(-78,-38,18,32),(-67,-33,21,32),
            (-55,-28,24,31),(-48,-26,24,31),(-43,-26,26,31),(-37,-30,31,31),
            (-32,-33,34,31),(-26,-40,38,31),(-20,-41,38,31)], .54)
        inset = [(-16,-55),(-9,-52),(2,-52),(11,-55),(12,-60),(-1,-106),
                 (-6,-110),(-28,-110),(-34,-106),(-32,-95),(-22,-64)]
        for sign in (-1,1):
            m.cast('grip', 3.2, m.soften(inset), .98, sign*14.95)
            m.cast('rubber',2.6,[(-29,-31),(-17,-35),(10,-34),(5,-42),(-7,-47),
                  (-19,-45),(-26,-39)],1.15,15.1*sign)
            m.cast('poly',2.1,[(-25,-33),(-17,-36),(7,-36),(2,-42),(-9,-45),
                  (-18,-43)],.96,15.48*sign)
            m.cast('poly', 1.7, [(-20,-72),(4,-72),(3,-80),(-22,-80)],.5,sign*15.96)
            m.mark('KESTREL', sign*16.91, -9,-76,3.8, 'iron')
        m.form('rubber', [(-118,-47,11,33),(-116,-48,11,33.5),(-113,-46,10,33)], .39)
        for i in range(12):
            z = -64-i*4
            y = (-32,-34,-36,-38,-39,-40,-41,-42,-43,-44,-44.9,-45.8)[i]
            m.solid('poly', (0,y+.73,z), (14.5,2.4,1.45), .52, .44, (15,0,0), 12)
    elif style == 'Shrike':
        m.form('poly', [(-132,-50,4,31),(-130,-55,6,36),(-124,-55,7,35),
            (-115,-52,8,32),(-105,-49,11,32),(-91,-45,16,33),(-77,-39,20,34),
            (-66,-32,25,33),(-57,-30,25,31),(-48,-31,27,31),(-38,-39,33,32),
            (-34,-46,38,33),(-25,-50,42,33)], .64)
        for s in (-1,1):
            m.cast('grip',4.6,[(-18,-56),(-7,-49),(10,-54),(12,-65),(1,-97),
                (-9,-119),(-31,-119),(-38,-111),(-34,-94)],1.9,15.35*s)
        m.form('rubber', [(-134,-51,4,31),(-132,-55,6,34),(-128,-54,6,36)], .5)
    else:
        m.form('moss', [(-126,-45,12,35),(-120,-44,13,36),(-108,-42,15,36),
            (-94,-37,18,34),(-79,-33,22,33),(-62,-31,23,31),(-52,-31,25,32),
            (-39,-41,36,33),(-20,-56,42,36)], .61)
        for s in (-1,1):
            m.cast('grip',5,[(-26,-46),(-13,-40),(13,-46),(14,-57),
                 (2,-105),(-6,-115),(-29,-115),(-34,-108),(-25,-66)],2,14.8*s)
            for i in range(4):
                m.side('rubber',1,[(-23-i*2,-73-i*8),(6-i*2,-65-i*8),
                    (6-i*2,-69-i*8),(-24-i*2,-77-i*8)],17.3*s)


def magazine(name, extended, curved=False):
    m = Piece(name+('LongMag' if extended else 'Mag'))
    if curved:
        # Continuous sweep, raised folds and a turned-over dark floor plate.
        path = [(108,-37),(108,-73),(109,-94),(112,-115),(116,-136),(121,-154),
                (126,-168),(132,-182),(139,-196),(147,-209)][:10 if extended else 7]
        def edge(offset):
            return [(y+offset,z+(i/max(1,len(path)-1))**1.6*offset*(.54 if extended else .32))
                    for i,(y,z) in enumerate(path)]
        m.cast('iron', 25, edge(-18)+edge(18)[::-1], 2.1)
        for s in (-1,1):
            for a in (-11,0,11):
                m.cast('blue', 3, edge(a-2.9)+edge(a+2.9)[::-1], 1.25, s*12.6)
            m.side('black',1,edge(-15)+edge(-13.8)[::-1],s*12.55)
        y,z = path[-1]
        tilt = 28 if extended else 18
        m.box('rubber',(0,y,z),(29,46,8),rot=(tilt,0,0))
        m.box('iron',(0,y,z-2),(30,46,3),rot=(tilt,0,0))
        m.socket('Hold',y-12,z+25)
    else:
        classic = name == 'Wren'
        heel = {'Wren':-107, 'Kestrel':-117, 'Osprey':-126}[name]
        z = heel - ({'Wren':18,'Kestrel':23,'Osprey':34}[name] if extended else 3)
        advance = (-16 if classic else -18) + (z-heel)*.22
        m.form('iron', [(z-1,advance-17,advance+17,24),(-32,-13,22,24)], .27)
        if extended:
            # A tapered boot continues the backstrap. Keep the break between
            # the removable part and the heel legible in both silhouettes.
            back, front = (-39,10) if classic else (-46,9)
            width = 29 if classic else 32
            m.form('rubber',[(heel-4,back,front,width),(heel,back+1,front-1,width-1)],.43)
            m.form('poly', [(z-2,advance-23,advance+24,width-2),
                (z+2,advance-24,advance+24,width),(heel-6,back-1,front-1,width),
                (heel-3,back,front,width-1)], .41)
            for sign in (-1,1):
                # Scalloped finger rest on the front flank.
                m.cast('grip',2,[(front-9,heel-5),(front-6,heel-6),
                    (advance+21,z+2),(advance-12,z+2),(advance-12,z+5)],
                    .74,(width/2-1)*sign)
            for j in range(2 if not classic else 1):
                m.pin(width*.5,-33-j*1.8,heel-9-j*6,1.35,'black',False)
        if classic:
            m.form('rubber',[(z-8,advance-5,advance+31,21),(z-6,advance-14,advance+33,25),
                             (z-4,advance-23,advance+29,29),(z,advance-24,advance+27,29),
                             (z+2,advance-21,advance+23,28)], .39)
        else:
            m.form('rubber',[(z-6,advance-24,advance+25,31),(z-4,advance-27,advance+28,33),
                          (z+1,advance-27,advance+28,33),(z+2,advance-24,advance+24,32)],.33)
        m.socket('Hold',advance,z+14)
    m.finish()


def barrels(name,start,short,long,z,r):
    for fitted,end in ((False,short),(True,long)):
        m=Piece(name+('LongTube' if fitted else 'Tube'))
        m.pipe('blue' if name=='Wren' else 'iron',start,end-5,z,r)
        if name == 'Osprey':
            m.form('poly',[(start-5,z-18,z+18,37),(start+13,z-18,z+18,37),
                        (short-31,z-16,z+16,33),(short-26,z-14,z+14,29)], .72,'Y')
            for j in range(6):
                m.pipe('iron',start+1+j*4,start+3+j*4,z,r+8.3)
        if fitted:
            finish = 'blue' if name == 'Wren' else 'iron'
            outer = r + (2.45 if name in ('Wren','Kestrel') else 3.45)
            m.pipe(finish,short-5,end-6,z,outer)
            m.pipe('black',short-5,short,z,outer+.45)
            if name == 'Osprey':
                m.pipe('iron',short-29,short+1,z,outer-.35)
            m.pipe('blue',end-8,end-5.5,z,outer+.24)
            if name in ('Shrike','Osprey'):
                for j in range(4):
                    m.pipe('iron',short+4+j*3,short+5.5+j*3,z,outer+1.2)
            else:
                for j in range(2):
                    m.pipe('iron',end-14+3*j,end-12.5+3*j,z,outer+.42)
        m.pipe('iron',end-6,end,z,r+1,r*.6)
        m.pipe('steel',end-.6,end+.1,z,r*.85,r*.62)
        m.pipe('black',end-5.1,end-4.9,z,r*.65)
        m.socket('Tip',end,z)
        m.finish()


def brake(name,length,r):
    # Mounted at the selected tube's socket.
    m=Piece(name+'Kit')
    if name == 'Wren':
        m.rail('blue',[(-3,22,-11,11,4),(0,25,-12,12,4.5),
                       (length-4,25,-12,12,4.5),(length,22,-10,10,3.5)])
    else:
        m.pipe('iron',-4,length,0,r,r*.6)
    cut=Piece('Brake relief')
    n=2 if name=='Wren' else 3
    for i in range(n):
        y=3+i*(length-5)/n
        cut.side('black',r*3,[(y,-6),(y+4,-6),(y+7,7),(y+3,7)])
        cut.slab('black',y+5,13,3.6,11,12)
    m.carve(cut)
    m.pipe('black',-3,length+.1,0,r*.56,r*.49)
    m.pipe('iron',length-.9,length+.25,0,r*.77,r*.53)
    m.pipe('steel',length,length+.34,0,r*.63,r*.55)
    m.socket('Exit',length,0)
    m.finish()

def pistol(name):
    small = name=='Wren'
    m = Piece(name+'Body')
    grip(m,name)
    guard(m,name)
    m.socket('Support',16,-103,-28)
    if small:
        # Undercut behind the web of the hand, tapered nose and rounded tang.
        m.cast('iron',26,[(-57,-16),(-51,-18),(-44,-17),(-38,-10),(104,-10),
              (105,-16),(101,-21),(93,-23),(78,-24),(69,-27),(41,-27),
              (32,-31),(25,-40),(17,-45),(-22,-40),(-30,-33),(-36,-29),
              (-44,-26),(-54,-24),(-58,-22)],1.9)
        m.form('blue',[(-52,-23,-19,15),(-43,-29,-13,25),(-32,-32,-12,28),
              (17,-35,-12,28),(39,-26,-12,28),(70,-26,-12,26),
              (95,-22,-11,24),(102,-19,-11,22)],.49,'Y')
        m.cast('black',12,[(-44,-19),(-56,-11),(-57,-2),(-62,3),(-62,6),
                       (-55,8),(-47,4),(-41,-4),(-38,-18)], 1.1)
        for i in range(5):
            m.slab('blue',-61+i*1.8,6.6+i*.17,1.1,1.2,11)
        m.pin(13.9,-24,-26,2.3,'iron',False)
        m.pin(14.1,29,-21,2.2,'iron',False)
        m.pin(15,21,-33,4.5,'black',False)
        m.grooves(16,18.7,-35,4,4,1.1,.6,.7)
        m.slot('black',13.6,50,-15.3,55,1.35)
        m.mark('NW  04  716', 14.27,2,-23,3.2,'iron')
    else:
        m.cast('poly',32.35,[(-58,-11),(-46,-10),(136,-10),(136,-25),
            (130,-30),(77,-30),(68,-31),(39,-29),(32,-34),(26,-43),
            (20,-49),(-23,-47),(-27,-38),(-34,-32),(-42,-29),(-55,-26),
            (-60,-22),(-61,-16)],2.4)
        m.form('poly',[(-60,-23,-15,16),(-52,-27,-12,29),(-36,-35,-11,30.6),
               (-13,-43,-11,30.4),(17,-43,-11,30.4),(35,-27,-11,30)],.52,'Y')
        for s in (-1,1):
            m.cast('poly', 3.85,[(77,-24),(136,-24),(132,-30),(124,-32),
                (113,-32),(112,-29),(106,-29),(106,-32),(80,-32)], .77, 14.5*s)
            m.side('rubber',1.2,[(80,-23),(134,-20),(134,-22),(80,-25)],15.85*s)
        m.pin(16.05,26,-22,3.15,'rubber',False)
        m.pin(15.8,-27,-19,2.1,'rubber',False)
        m.cast('rubber',34,[(43,-15),(53,-15),(51,-23),(42,-23)],.85)
        m.grooves(17,43.5,-21,4.8,4,1.65,.95,.55)
        m.cast('iron',3,[(-9,-13),(17,-12),(9,-18),(-9,-20)],.84,-16.2)
        m.grooves(17.7,-6,-18,4,6,1.6,.86,.6)
        m.cast('black',34,[(11,-36),(23,-36),(20,-43),(9,-43)],.8)
        m.grooves(17.2,11,-42,5,5,1.8,.85,1.1)
        m.mark('K  417  C', 16.27, 97, -17, 3.8, 'iron')
    m.finish()
    a = Piece(name+'Action')
    if small:
        # Arched slide with broad polished flats, narrow matte rib and eased ends.
        arch = [(14,4),(13.88,5.6),(13.6,7),(13.15,8.3),(12.49,9.57),
                (11.61,10.81),(10.5,11.9),(9.1,13),(7.45,13.9),(5.8,14.55),(4.3,15)]
        crown = [(-11,-11),(11,-11),(14,-8)]+arch+[(-x,z) for x,z in reversed(arch)]+[(-14,-8)]
        a.loft('blue', [[(x*k,y,z*h) for x,z in reversed(crown)]
              for y,k,h in [(-47,.78,.59),(-45,.92,.82),(-39,1,1),(52,1,1),
                          (98,1,1),(105,.96,.96),(109,.84,.88)]], False)
        cut = Piece('Slide relief')
        cut.flutes(14,-36,-7.8,6.8,13,2.19,2.55)
        cut.side('black',17,[(15,1),(20,-4.7),(47,-4.7),
                          (54,1),(54,19),(15,19)],13.5)
        a.carve(cut)
        a.pipe('steel',17,55,1,10.7)
        a.pipe('iron',16,20,1,11.1)
        a.pipe('blue',47,52,1,10.9)
        a.pipe('iron',-48,-45,0,7.7)
        a.pipe('black',-48.4,-48,0,3.2)
        a.slab('iron',31,15.1,138,1.6,7.8)
        for i in range(43):
            a.slab('black',-19+i*2.5,15.93,.74,.18,6)
        a.cast('iron',2.2,[(-3,4),(13,3),(22,5),(19,7),(8,6),(-2,7)],.7,13.56)
        a.pin(13.96,5,5,1.28,'black',False)
        a.pin(14.55,-25,4,4.9,'iron',False)
        a.cast('iron',3,[(-30,6),(-25,9),(-5,4),(-3,0),(-6,-2),(-28,1)],1.1,-16)
        a.grooves(17.65,-19,1.2,4,6,2,1.2,-1)
        a.pin(14.1,-14,6.8,1.55,'oxide',False)
        a.mark('W R E N', -14.15,25,1.1,6.1)
        a.mark('NORTH  WORKS     /    04', -14.15,67,.9,3.7)
        a.mark('W  31764', 14.15, 74,-2,3.35)
        a.slab('black',28,-11.4,144,1.3,28.7)
        sights(a,-31,96,15)
    else:
        a.rail('iron',[(-54,26,-9,12,3),(-53,29,-11,15.8,3.2),
                       (-50,30,-11,16.6,3.3),(123,30,-11,16.6,3.3),
                       (134,29,-11,15.8,3.8),(138,25,-10,13,3.5)])
        cut = Piece('Slide relief')
        cut.flutes(15,-45,-9.3,13.7,8,3.4,3.2)
        cut.flutes(15,101,-9.3,13.7,5,3.6,3.2)
        cut.side('black',31,[(17,5),(19,3),(60,3),(65,7),(65,22),(17,22)],5)
        a.carve(cut)
        a.rail('blue',[(19,22,2,15.3,1.9),(59,22,2,15.3,1.9),(62,20,2,13,1.4)])
        a.rail('iron',[(60,22,4,14,2),(65,19,4,12,1.5)])
        a.solid('rubber',(0,-54,2),(21,3,20),.74,.36)
        a.solid('black',(0,-55.7,2),(14,1.4,13),.55,.38)
        for j in range(6):
            a.slab('iron',-56.4,-3+j*1.87,.5,.6,12)
        a.slab('black',-10,16.63,31,.32,17)
        a.slab('iron',-10,16.69,29,.48,16)
        for side in (-1,1):
            a.pipe('rubber',-17,-5,16.75,.59,x=6*side,n=8)
            a.slab('iron',-53,8,2,3,3,side*12)
        a.cast('iron', 1.2, [(1,1),(20,1),(20,9),(14,8),(8,5),(1,5)],.42,15.42)
        a.slab('black',38,-11.3,184,1.4,30.5)
        a.mark('NW   /   02',15.1,-3,1,3.1)
        a.mark('KESTREL',-15.15,6,2,6.35)
        a.mark('SERIES  2    /   NORTH  WORKS',-15.15,62,1.5,3.55)
        a.mark('K  417  C',11.09,40,9.35,3.6)
        sights(a,-40,122,16)

    a.finish()
    magazine(name,False)
    magazine(name,True)
    if small:
        barrels(name,97,113,133,1.5,7.9)
        brake(name,23,11.6)
    else:
        barrels(name,125,143,166,1,8.6)
        # Tapered, open-window reflex sight with a recessed emitter.
        m=Piece(name+'Kit')
        m.slab('black',-12,20,40,6,33)
        m.rail('blue',[(-31,33,21,26,1),(-12,34,21,28,2),(8,34,21,28,2)])
        for s in (-1,1):
            m.side('iron',4,[(-23,26),(-10,46),(-3,49),(4,47),(7,26)],s*15)
            m.side('steel',.7,[(-19,26),(-10,42),(-8,42),(-15,26)],s*17.1)
        m.rail('iron',[(-10,31,46,49,1),(-6,35,46,51,1.8),(2,34,46,50,1.8)])
        m.slab('lens',-6,46,3,1.2,28)
        m.slab('rubber',-5,45,7,1,29)
        m.slot('black',17,-5,38,9,6)
        m.pin(17,-8,28,4.5)
        m.pipe('dot',-28,-23,26,1.7)
        for v in m.v:
            v.x *= .92
            v.z = 17+.83*(v.z-17)
        m.finish()


def stock(m):
    # Blackened struts nested in the stamped receiver and a crescent pad.
    for s in (-1,1):
        m.cast('iron',7,[(-269,-10),(18,-9),(16,-24),(-161,-26),(-269,-31)],1.15,s*21)
        m.slot('black',24.12,-169,-18,170,6,.016)
        m.slot('blue',24.37,-169,-19.3,166,2.4,.016)
    m.form('poly',[(-265,-19,1,43),(-241,-17,5,46),(-211,-15,6,46),
               (-160,-15,5,46),(-134,-15,2,45),(-121,-17,-7,44)],.43,'Y')
    m.form('rubber',[(-256,-5,3,37),(-234,-4,7,43),(-169,-4,7,43),(-135,-5,3,39)],.57,'Y')
    m.form('rubber',[(-103,-32,23,37),(-100,-37,25,47),(-91,-38,26,50),
                     (-79,-36,23,50),(-77,-31,20,44)], .56, 'Y')
    m.cast('poly',53,[(-97,-10),(-80,-10),(-74,-16),(-78,-32),(-99,-32)],2.6)
    m.pin(26.8,-88,-23,5.3,'iron',False)
    m.cast('poly',43,[(-283,8),(-257,7),(-250,3),(-241,-15),(-241,-27),
             (-246,-41),(-257,-55),(-265,-74),(-270,-99),(-277,-114),(-293,-111),
             (-288,-70),(-287,-34)],4.5)
    m.cast('rubber',48,[(-293,10),(-282,9),(-281,-10),(-283,-51),(-287,-96),
             (-289,-117),(-302,-113),(-304,-105),(-298,-56),(-297,-26)],3)
    for j in range(15):
        m.box('poly',(0,-295-j*.58,-2-7.3*j),(42,5,2.65),rot=(-5,0,0))
    m.slot('rubber',21.6,-263,-20,30,12)
    m.pin(22.3,-256,-20,4.4,'iron')
    m.cast('rubber',19,[(-280,-60),(-267,-39),(-247,-29),(-270,-70)],1.8)


def shrike():
    name='Shrike'
    m=Piece(name+'Body')
    stock(m)
    grip(m,name)
    guard(m,name)
    m.socket('Support',212,-24)
    # Rolled upper receiver, with a raised spine and a narrowed folded waist.
    m.form('iron',[(-92,-21,23,40),(-84,-22,26,44),(-70,-22,26,44),
               (108,-21,26,44),(144,-20,23,42),(153,-18,18,38)],.62,'Y')
    m.pipe('blue',-83,145,9,18.9)
    m.pipe('iron',126,272,12,11.4)
    m.pipe('black',-105,-101,6,18)
    m.pipe('blue',-107,-104,6,14.3)
    m.pipe('rubber',-108,-106,6,13.3)
    m.cast('poly',38,[(-76,-15),(89,-15),(88,-36),(69,-40),(35,-40),
        (21,-50),(-30,-51),(-49,-39),(-70,-37),(-76,-33)],3.4)
    for s in (-1,1):
        m.cast('blue',3,[(-78,-1),(114,-1),(135,-5),(142,-9),(-76,-9)],1,21.5*s)
        m.slot('black',22.76,25,-6,179,2)
        m.cast('iron',3,[(-76,-11),(132,-11),(125,-17),(-79,-17)],1.25,21*s)
        m.slab('iron',37,21,112,5,6,12*s)
        m.slab('blue',66,21.9,6,6.8,9.5,14*s)
        m.cast('rubber', 2.6,[(-33,-20),(52,-21),(65,-30),(56,-35),
                     (-20,-40),(-31,-35)],1.1,18.45*s)
    m.cast('black',2.7,[(28,2),(28,9),(35,15),(91,15),(97,10),(97,3),
                     (91,0),(32,0)],1.1,21)
    m.cast('blue',3.9,[(93,13),(101,12),(110,0),(101,1)],1,21)
    m.slot('black',11.2,191,12,96,4)
    m.mark('SHRIKE    /    C-3',-22.28,17,6,5.4)
    m.mark('S   01826',22.12,-15,7,4.1)
    m.pin(20.9,57,-29,4.4,'iron',False)
    m.pin(22.8,138,-13,5.9,'iron',False)
    m.pin(20.6,-49,-28,6.6,'iron',False)
    # Short selector with a raised, knurled tip. The three small enamel
    # strokes are kept below the line of the steel struts.
    for sign in (-1,1):
        m.cast('black',3.8,[(-22,-25),(-12,-22),(8,-33),(9,-37),
                             (4,-40),(-21,-34)],1.75,21.3*sign)
        m.mark('S',20.1*sign,-4,-25,5,'ivory')
        for i in range(3):
            m.slab('oxide',15+i*3,-30,1.65,4,.9,20.02*sign)
    m.pin(22.9,-18,-29,6.45,'blue',False)
    m.grooves(23,0,-37,4,4,1.8,.9,-1)
    m.cast('black',9,[(39,-35),(49,-35),(47,-43),(50,-50),(57,-55),(52,-56),(46,-52),(42,-47)],.87)
    m.cast('iron',36,[(81,-15),(134,-13),(137,-67),(132,-72),(92,-78),(85,-74)],2.5)
    m.cast('blue',38,[(87,-19),(129,-18),(131,-65),(124,-70),
           (97,-72),(92,-69)],1.8)
    m.mark('NORTH  WORKS',19.14,110,-46,3.35,'iron')
    m.pin(19.1,103,-26,3.4,'iron',False)
    m.slot('iron',19.14,111,-60,27,7,.06)
    m.cast('rubber',39,[(87,-72),(136,-67),(137,-73),(89,-78)],1.2)
    m.cast('poly',11,[(79,-49),(88,-45),(92,-72),(80,-71)],1.8)
    # Wide taper, rolled lip and shallow scallops under the supporting hand.
    shell = len(m.v),len(m.f)
    m.form('poly',[(139,-31,4,39),(143,-38,7,47),(150,-44,8,53),(158,-46,8,54),
             (199,-42,8,49),(237,-35,7,41),(248,-32,6,39),(255,-27,3,34)],.61,'Y')
    m.vents(shell,[(162+j*9.5,27-j*.78) for j in range(9)],-14.5,2.85,1.95)
    m.form('rubber',[(142,-39,7,46),(146,-42,8,52),(149,-43,8,53)],.56,'Y')
    for j in range(9):
        y=162+j*9.5
        w=(26.82,26.3,25.75,25.15,24.55,23.53,22.6,21.6,20.44)[j]
        m.ribs('rubber',w-1,y+.7,-25,1,1,4.9,9,-16)
        m.slab('grip',y,-44.45+1.34*j,5,2,22-j*.69)
    m.pin(26.8,152,-17,4.5,'iron',False)
    m.pipe('blue',249,269,-9,19)
    m.pipe('iron',260,272,10,12)
    m.cast('iron',13,[(253,-8),(265,-8),(274,32),(264,37),(252,10)],1.9)
    m.pipe('iron',261,275,39,16,12)
    m.pipe('steel',260,262,39,15,13)
    m.slab('black',268,32,9,14,3)
    m.pipe('ivory',262,265,38,1.25)
    m.cast('iron',33,[(-74,24),(-16,25),(-21,31),(-32,35),(-66,34)],1.3)
    m.tube('blue',(0,-50,29),(0,-54,43),14,n=24)
    m.tube('black',(0,-53,39),(0,-54,44),15,n=24)
    m.tube('blue',(0,-54,43),(0,-55,45),11,n=24)
    m.tube('rubber',(0,-55,44),(0,-55,46),4,n=16)
    m.pipe('iron',-109,-107,6,8)
    m.pipe('black',-110,-109,6,5.4)
    m.pipe('blue',-110.5,-110,6,3.1)
    m.pipe('black',-69,-65,36,4)
    m.pipe('steel',-70,-68,36,4.2,2.65)
    m.finish()
    a=Piece(name+'Action')
    a.cast('blue',1.8,[(34,2),(34,9),(38,13),(87,13),(93,8),(91,2)],.83,22.28)
    a.side('iron',.7,[(73,3),(75,12),(79,12),(77,3)],23)
    a.tube('black',(-10,213,11),(-38,210,23),5)
    a.tube('poly',(-25,211,17),(-46,209,27),8)
    a.finish()
    for fit in (False,True):
        magazine(name,fit,True)
    barrels(name,258,298,341,-9,10)
    brake(name,41,15.8)



def osprey():
    name = 'Osprey'
    m = Piece(name+'Body')
    m.socket('Support',229,-30)
    # A thick, gently bowed shell around the thumb opening. The cheek
    # comb flows into the action and the bottom rib sweeps up into the grip.
    m.form('olive',[(-322,-111,18,46),(-313,-113,22,54),(-290,-108,24,55),
         (-269,-97,24,55),(-245,-84,25,53),(-225,-72,26,53),(-192,-57,26,52),
         (-149,-46,27,51),(-107,-40,29,49),(-75,-38,29,48),(-54,-40,28,47),
         (-35,-47,27,46),(-22,-43,23,44)], .43, 'Y')
    m.form('rubber',[(-316,3,23,44),(-300,3,31,54),(-283,6,35,55),
             (-177,12,35,52),(-138,15,33,51),(-107,17,28,48)],.43,'Y')
    m.form('moss',[(-298,-103,-66,45),(-260,-110,-76,44),(-224,-111,-86,39),
         (-161,-115,-96,34),(-94,-119,-101,32),(-60,-124,-96,34),
         (-46,-126,-87,34),(-37,-124,-84,32),(-28,-123,-92,30)],.27,'Y')
    for sign in (-1,1):
        m.cast('poly',3.8,[(-241,-100),(-229,-97),(-201,-98),(-78,-109),
                      (-72,-114),(-110,-112)],1.1,16.6*sign)
    m.cast('rubber',57,[(-344,9),(-337,20),(-316,20),(-314,-112),
             (-323,-118),(-342,-117),(-346,-108),(-340,-51)],4.8)
    m.cast('poly',56,[(-323,21),(-312,21),(-309,-113),(-322,-118)],2.1)
    for i in range(14):
        m.slab('poly',-341-.0016*(i*8-52)**2,7-8.7*i,5,4,47)
    # Moulded flats between the pad and the comb with an inset sling recess.
    for s in (-1,1):
        m.cast('moss',6.6,[(-304,-13),(-284,-9),(-173,-5),(-95,1),
             (-86,-4),(-112,-13),(-190,-32),(-235,-50),(-296,-82),
             (-305,-78)],2.4,25.5*s)
        m.cast('olive',5.8,[(-299,-17),(-268,-13),(-169,-11),(-138,-10),
             (-170,-18),(-225,-37),(-286,-69),(-299,-71)],2.7,26.35*s)
    m.slot('rubber',29.27,-248,-26,83,10,.18)
    m.slot('moss',29.59,-248,-27,75,3,.18)
    m.pin(29.5,-285,-55,6.4,'iron')
    m.pin(28.7,-126,-9,3.55,'iron')
    m.pin(26,-63,-19,3.7,'iron')
    grip(m,name)
    m.form('olive',[(-48,-42,5,42),(-20,-54,4,44),(2,-48,3,44),
             (42,-30,0,44),(84,-32,1,46),(137,-47,4,52),(194,-44,5,52)],.45,'Y')
    m.cast('olive',27,[(4,-117),(28,-92),(63,-64),(88,-49),(95,-40),
             (86,-30),(119,-24),(174,-26),(152,-51),(109,-59),(84,-72),
             (54,-89),(26,-113),(14,-124)],3.6)
    guard(m,name)
    # A recessed action sitting under a low arched carrying bridge.
    m.form('iron',[(-90,-16,27,43),(-75,-24,30,52),(-61,-25,32,54),
         (103,-24,33,54),(144,-22,27,51),(265,-17,18,44),(302,-13,15,38)],.39,'Y')
    for s in (-1,1):
        m.cast('moss',6,[(-83,-14),(122,-13),(122,-26),(81,-36),(37,-31),
              (2,-38),(-32,-42),(-59,-26),(-79,-25)],2.1,21*s)
        m.cast('black',3,[(-56,13),(79,13),(84,7),(84,-4),
                       (75,-9),(-51,-9),(-58,-4)],1.3,26.5*s)
    m.pin(24.7,-55,-20,4.5,'iron')
    m.pin(24.8,82,-21,4.7,'iron')
    m.pin(24.8,19,-29,5.4,'rubber',False)
    m.mark('OSPREY    C4',-27.19,97,4,3.9)
    m.mark('O  562   A',27.21,99,5,4.1)
    m.slot('black',24.5,47,-20,35,6)
    m.slot('blue',25,38,-20,13,4)
    shell = len(m.v),len(m.f)
    m.form('olive',[(97,-29,0,46),(115,-42,4,54),(143,-52,8,59),
           (175,-53,9,60),(224,-50,8,57),(264,-45,6,52),
           (292,-39,3,48),(308,-30,1,43)],.51,'Y')
    m.vents(shell,[(142+i*25,x) for i,x in enumerate((29,30,29.4,28.3,27.2,25.6))],
            -10.7,4.2,11)
    m.form('poly',[(141,-52,-31,42),(154,-55,-28,53),
                (212,-53,-30,52),(265,-48,-26,47),(285,-42,-23,40)],.53,'Y')
    for i in range(10):
        m.ribs('grip',25.1-i*.21,157+12*i,-38+i*.63,1,1,5.3,15,-24)
    m.pin(28.4,140,-25,4.25,'iron')
    m.pin(24.2,279,-25,4.25,'iron')
    m.pipe('iron',283,311,-4,20)
    m.pipe('blue',303,306,-4,21)
    m.pipe('black',311,326,-4,15)
    m.form('poly',[(-86,20,33,28),(-76,19,38,41),(-38,25,39,40),
              (105,25,39,38),(155,20,36,37),(183,14,29,28)],.35,'Y')
    m.cast('moss',34,[(-84,29),(-75,43),(-64,49),(-36,48),(-15,37),(-14,31)],2.6)
    m.cast('moss',34,[(75,32),(116,45),(138,49),(153,46),(161,39),(184,24)],2.6)
    bridge = len(m.v)
    m.rail('iron',[(-79,32,57,68,3),(151,32,57,68,3),(170,28,48,60,3)])
    for i in range(22):
        m.slab('black',-73+i*10.4,69,6.8,5,32)
    m.slab('rubber',-63,74,26,9,35)
    m.pipe('iron',-74,-55,85,10,6)
    m.slab('black',146,76,16,18,5)
    for s in (-1,1):
        m.cast('iron',4,[(138,67),(155,67),(151,90),(143,91),(138,82)],1.7,12*s)
    m.pipe('dot',137,140,84,1.7)
    for v in m.v[bridge:]:
        v.z -= 17
    m.finish()
    a=Piece(name+'Action')
    a.cast('blue',1.8,[(-32,-6),(74,-6),(78,0),(76,11),(-33,11),(-38,5)],.74,28.5)
    a.mark('OSPREY   /   NORTH  WORKS',-29.18,33,4,4.9,'steel')
    a.cast('iron',1.4,[(-24,-5),(-16,10),(-9,10),(-15,-5)],.45,29.45)
    a.slot('iron',28.5,33,4,77,8)
    a.slot('blue',28.77,33,4,67,4)
    a.tube('iron',(-18,56,6),(-42,56,7),5)
    a.tube('poly',(-35,56,7),(-50,56,8),8)
    a.finish()
    for fit in (False,True):
        magazine(name,fit)
    barrels(name,321,413,485,-4,11.5)
    optic(name)



def optic(name):
    m=Piece(name+'Kit')
    m.slab('black',37,73,151,8,38)
    for y in (-11,83):
        m.slab('blue',y,82,21,16,36)
        m.pin(18.5,y,80,5)
        m.pipe('iron',y-10,y+10,107,24,18)
        for sign in (-1,1):
            m.slab('iron',y,107,20,6,6,23*sign)
            for dy in (-5,5):
                m.tube('blue',(23*sign,y+dy,109),(23*sign,y+dy,111),2.5,n=12)
    m.pipe('poly',-43,108,107,19)
    m.pipe('black',-65,-31,107,24)
    m.pipe('iron',-70,-63,107,25,19)
    m.pipe('lens',-67,-65,107,19)
    m.pipe('black',-68,-67,107,13)
    m.pipe('lens',-68.3,-68,107,10)
    m.pipe('blue',-40,-38,107,24.6)
    m.tube('iron',(0,96,107),(0,143,107),18,29,n=36)
    m.pipe('black',138,165,107,30,25)
    m.pipe('lens',146,147,107,26)
    m.pipe('blue',156,159,107,30.6,26)
    m.tube('iron',(0,35,120),(0,35,137),13)
    m.tube('black',(0,35,132),(0,35,140),14)
    m.pin(24,36,108,12,'blue')
    for j in range(6):
        m.pipe('rubber',-60+j*3,-58.7+j*3,107,24.65)
    m.tube('blue',(0,35,139),(0,35,141),11.5,n=24)
    # The iron sights stay in the body mesh. Keep both ends of the
    # removable optic clear of them, even in a grazing side view.
    for v in m.v:
        v.y = 40+(v.y-48)*.74
        v.z -= 17
    m.finish()


def study(path, names=('Wren', 'Kestrel', 'Shrike', 'Osprey'), assembly=None):
    """Keep each mesh editable at its local origin, with linked stock and fitted views."""
    scene = bpy.context.scene
    source = bpy.data.collections.new('Parts and sockets')
    scene.collection.children.link(source)
    for obj in list(scene.objects):
        for collection in list(obj.users_collection):
            collection.objects.unlink(obj)
        source.objects.link(obj)
    source.hide_viewport = source.hide_render = True
    for row, name in enumerate(names):
        line = bpy.data.collections.new(f'{row+1:02}  {name}')
        scene.collection.children.link(line)
        for column in range(2):
            parent = bpy.data.objects.new(name + (' fitted' if column else ' stock'), None)
            line.objects.link(parent)
            parent.empty_display_size = .03
            spacing = 1.14 if name == 'Outrider' else .98
            parent.location = (0, spacing * column - .56, .51 - row * .31)
            parts = ['Body', 'Action', 'LongMag', 'LongTube', 'Kit'] if column else ['Body', 'Action', 'Mag', 'Tube']
            if assembly:
                parts = assembly(name,column)
            for suffix in parts:
                prop = source.objects[name + suffix].copy()
                line.objects.link(prop)
                prop.parent = parent
                if suffix == 'Kit' and name in ('Wren', 'Shrike'):
                    prop.location = source.objects[name + 'LongTubeTip'].location
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == 'VIEW_3D':
                view = area.spaces.active
                view.overlay.show_overlays = False
                view.shading.color_type = 'MATERIAL'
                view.shading.show_cavity = True
                rv = view.region_3d
                rv.view_perspective = 'ORTHO'
                rv.view_rotation = Vector((-1, 0, 0)).to_track_quat('-Z', 'Y')
                rv.view_distance = 1.48
                rv.view_location = (0, 0, 0)
    bpy.context.view_layer.objects.active = None
    path.parent.mkdir(exist_ok=True, parents=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True)


if __name__ == '__main__':
    pistol('Wren')
    pistol('Kestrel')
    shrike()
    osprey()
    if '--draft' not in sys.argv:
        sys.path.insert(0, str(game/'art'))
        from courier_finish import finish_frames
        finish_frames()
    if '--study' in sys.argv:
        study(Path(sys.argv[sys.argv.index('--study') + 1]).resolve())
    else:
        export(game/'assets/courier.glb')
