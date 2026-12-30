"""Gloves posed around the Courier frames. Coordinates are local to a hand socket."""
from math import sin, cos, tau, copysign
import bpy
from mathutils import Vector
from meshkit import Mesh, paint

# A separate finish keeps the station's red oxide pass off the leather.
palette = {
    'hide': ('403731', .19), 'patch': ('2b2622', .21), 'suede2': ('55473c', .13),
    'welt': ('201d1c', .22), 'linen': ('ac8a63', .18),
    'jacket': ('283a41', .28), 'twill': ('38494a', .28), 'binding': ('1c2528', .17),
    'buckle': ('756555', .64)
}


def curve(v, power=.78):
    return copysign(abs(v)**power, v)


def dart(m, color, a, b, radius):
    m.tube(color, a, b, radius, n=6)


class Glove(Mesh):
    """One connected control cage. Adjacent digits share their web edges."""

    def __init__(self, name):
        super().__init__(name)
        self.lines = []

    def loop(self, points):
        first = len(self.v)
        self.v.extend(map(Vector, points))
        return list(range(first, len(self.v)))

    def bridge(self, a, b, inset=(), outer='hide'):
        assert len(a) == len(b)
        for i in range(len(a)):
            j = (i+1) % len(a)
            self.face([a[i], a[j], b[j], b[i]], 'patch' if i in inset else outer, True)

    def seam(self, line, kind='welt'):
        self.lines.append((list(line), kind))

    def relax(self, region):
        # Fair the fabric where the support thumb branches off at a right
        # angle. The surrounding palm, wrist and distal joints stay pinned.
        neighbors = {i:[] for i in region}
        for face in self.f:
            for i,j in zip(face,face[1:]+face[:1]):
                if i in neighbors:
                    neighbors[i].append(j)
        for _ in range(6):
            pos = {i:sum((self.v[j] for j in links),Vector())/len(links)
                   for i,links in neighbors.items()}
            for i,v in pos.items():
                self.v[i] = self.v[i].lerp(v,.63)

    def subdivide(self):
        # Catmull-Clark on the closed cage. Carry the seam paths through
        # both subdivisions so the stitches stay sewn to the moving skin.
        for _ in range(2):
            around = [[] for _ in self.v]
            incident = [[] for _ in self.v]
            points, edges, faces, finish = [], {}, [], []
            for f in self.f:
                center = sum((self.v[i] for i in f),Vector())/len(f)
                points.append(center)
                for a,b in zip(f,f[1:]+f[:1]):
                    edge = min(a,b),max(a,b)
                    edges.setdefault(edge,[]).append(center)
                    around[a].append(self.v[b])
                    incident[a].append(center)
            verts = []
            for i,point in enumerate(self.v):
                n = len(around[i])
                verts.append(((n-2)*point + sum(around[i]+incident[i],Vector())/n)/n)
            mid = {}
            for (a,b),(f,g) in edges.items():
                mid[a,b] = mid[b,a] = len(verts)
                verts.append((self.v[a]+self.v[b]+f+g)*.25)
            for (f,material),p in zip(zip(self.f,self.faces),points):
                j = len(verts)
                verts.append(p)
                for a,b,c in zip(f[-1:]+f[:-1],f,f[1:]+f[:1]):
                    faces.append([b,mid[b,c],j,mid[a,b]])
                    finish.append(material)
            self.v, self.f, self.faces = verts, faces, finish
            self.lines = [([p for a,b in zip(line,line[1:]) for p in (a,mid[a,b])]+line[-1:],kind)
                          for line,kind in self.lines]
        self.stitch()
        return self

    def stitch(self):
        normals = [Vector() for _ in self.v]
        for a,b,c,d in self.f:
            n = (self.v[c]-self.v[a]).cross(self.v[d]-self.v[b]).normalized()
            for i in (a,b,c,d):
                normals[i] += n
        for n in normals:
            n.normalize()
        for line,kind in self.lines:
            if kind == 'fold':
                for j,i in enumerate(line):
                    self.v[i] -= normals[i]*(.8*sin(j*tau*.5/(len(line)-1)))
                continue
            # A low continuous leather welt and short recessed thread.
            rings = []
            for j,i in enumerate(line):
                tangent = self.v[line[min(j+1,len(line)-1)]]-self.v[line[max(j-1,0)]]
                side = tangent.cross(normals[i]).normalized()
                rings.append([self.v[i]+normals[i]*(.35*cos(tau*k/5))+side*(.58*sin(tau*k/5))
                              for k in range(5)])
            self.loft('welt',rings)
            if kind == 'sewn':
                for j in range(0,len(line)-2,2):
                    a,b = line[j],line[j+2]
                    p,q = self.v[a]+normals[a]*.34,self.v[b]+normals[b]*.34
                    dart(self,'linen',p.lerp(q,.18),p.lerp(q,.79),.265)


def cross_section(x,y,z,rx,rz,n,phase):
    return [(x+rx*curve(sin(tau*(k-phase)/n),.87),y,
             z+rz*curve(cos(tau*(k-phase)/n),.87)) for k in range(n)]


def palm(m):
    # From the wrist up to the fork. The inside of the fork runs down
    # the backstrap, sloping away from the web toward the heel.
    prev = None
    wrist = []
    for x,y,z,rx,rz in [(25,-110,-49,31,32),(25,-95,-42,35,36),
                       (21,-81,-31,36,37),(12,-68,-19,39,41),
                       (9,-57,-12,43,45),(9,-50,-8,45,46)]:
        row = m.loop(cross_section(x,y,z,rx,rz,24,1))
        if prev:
            m.bridge(prev,row,range(24) if len(wrist)<3 else range(2,11))
        else:
            m.face(row[::-1],'hide')
        prev = row
        wrist.append(row)
    fork = m.loop([(8,-35,36),(24,-39,38),(38,-42,32),
                   (47,-43,27),(52,-43,15),(54,-43,2),(55,-44,-9),
                   (54,-45,-22),(51,-46,-33),(46,-46,-43),
                   (37,-46,-51),(25,-46,-55),(12,-46,-51),
                   (2,-39,-42),(0,-34,-31),(-2,-29,-20),
                   (-3,-26,-9),(-3,-23,3),(-2,-23,14),(0,-24,28)])
    thenar = m.loop([(-9,-39,-46),(-20,-41,-38),(-29,-41,-28),
                   (-35,-41,-14),(-38,-42,0),(-37,-39,14),
                   (-31,-37,30),(-20,-34,38),(-10,-31,37)])
    m.bridge(prev,fork[:14]+thenar+fork[19:],range(2,11))
    m.seam([wrist[3][20],wrist[4][20],wrist[5][20],thenar[6],thenar[5]],'sewn')
    m.seam([wrist[4][18],wrist[5][18],thenar[4]],'fold')
    m.seam(wrist[2][10:]+wrist[2][:2])
    m.seam([r[1] for r in wrist[1:]]+[fork[1]],"sewn")
    m.seam([r[10] for r in wrist[1:]]+[fork[10]])
    m.seam(wrist[3][10:21],'sewn')
    thumb = thenar[-2:]+fork[13:20][::-1]+thenar[:-2]
    # The knuckle arc is oblique. The little finger starts farther back.
    for x,y,z,rx,rz in [(29,-27,-8,25,48),(34,-16,-8,19,49),(35,-10,-8,17,49)]:
        section = cross_section(x,y,z,rx,rz,20,1)
        # Redistribute the long sides to keep a full width at both ends.
        for i in range(9):
            w = 1.-.29*((i-4)/4)**2
            for side,k in [(1,2+i),(-1,(-i)%20)]:
                section[k]=(x+side*rx*w,y-1.3*i,z+rz*(.881-.214*i))
        row = m.loop(section)
        m.bridge(fork,row,range(2,10))
        m.seam([fork[1],row[1]],"sewn")
        fork = row
    profile = [(35,4,36,9),(35,7,8,15),(34,4,-15,15),
               (33,-3,-36,13),(31,-10,-53,8)]
    return thumb, finger_roots(m,fork,profile)


def finger_roots(m, fork, profile):
    # Palm/finger junction, built as a single perimeter with three bridges.
    ends = [m.loop([(x-r,y,z),(x,y-3,z),(x+r,y,z)]) for x,y,z,r in profile]
    right, left = [], []
    for a,b in zip(profile,profile[1:]):
        x,y,z = ((u+v)*.5 for u,v in zip(a[:3],b))
        right.append(m.loop([(x+16,y+1,z)])[0])
        left.append(m.loop([(x-16,y+2,z)])[0])
    fingers = [ends[i]+[right[i]]+ends[i+1][::-1]+[left[i]] for i in range(4)]
    row = ends[0]+[k for f in fingers for k in f[3:5]]+[ends[4][1],ends[4][0]]
    row += [k for f in reversed(fingers) for k in (f[7],f[0])]
    m.bridge(fork,row[:-1],range(2,10))
    return fingers


def thumb_pad(m, root, lift, deep, cock=False):
    # Broad triangular thenar pad narrows into a distinct proximal joint.
    # The last two rows turn the compressed tip in toward the grip.
    rings = [root]
    for i,(x,y,z,w,h) in enumerate([
            (-21,-29,4,20,31),(-25,-21,13,17,23),
            (-27,-16,19,14.3,17),(-28,-12,21,13.6,15.3),
            (-28,-8,21,12.5,12.5),(-28,-6,20,12.7,13.2),
            (-28,2,18,11.8,11.8),(-28,8,15.9,11.8,12.3),
            (-27.5,11,15.1,11.1,10.8),(-27.5,13,14.7,11.7,11.6),
            (-27,21,14,11.5,11.7),(-26.5,26,14,10.4,10.5),
            (-25,30,14.5,9.4,9),(-24,33,15.5,6.4,6.2),(-23.8,34,16,3,3)]):
        t = i/14
        row = cross_section(x-lift*2*t-1.2*deep, y+(lift*5+3)*t-deep*3,
                            z+3.4+lift*7*t-deep*4, w, h, 16, 0)
        ring = m.loop([(u-max(0,5-i)*.033*(v-z),a+(v-z)*(.17-.18*lift),v)
                       for u,a,v in row])
        if cock:
            # Curl back to the hammer spur while keeping the thumb web
            # sewn to the palm. The tip comes over the centre of the frame.
            a = 1.46*t**.55
            cy = -29+24*t**1.45
            cz = 5+83*(1-(1-t)**1.36)
            for j,idx in enumerate(ring):
                dx = w*curve(sin(tau*j/16))
                dz = h*curve(cos(tau*j/16))
                m.v[idx] = Vector((-23+17*t*t+dx, cy-dz*sin(a), cz+dz*cos(a)))
        m.bridge(root,ring,range(3,11), 'suede2' if i>=9 else 'hide')
        rings.append(ring)
        root = ring
    m.seam([r[10] for r in rings[:-1]],'sewn')
    m.seam(rings[10][11:15],'fold')
    m.seam([r[15] for r in rings[10:-1]])
    m.seam(rings[5][10:16],'fold')
    m.seam(rings[9][10:16],'fold')
    m.seam(rings[2][8:13])
    m.face(root,'hide',True)


def digit(m, root, rows):
    # The x/y tangent turns from the back of the knuckle around the
    # front of the handle and back along the palm side. The pad flattens
    # on the inside of the bend. The dorsal side retains its fuller profile.
    points = [Vector(p[:3]) for p in rows]
    rings = []
    for j,(point,row) in enumerate(zip(points,rows)):
        t = points[min(j+1,len(points)-1)] - points[max(j-1,0)]
        side = Vector((t.y,-t.x,0)).normalized()
        up = side.cross(t).normalized()
        cross = [(-.77,.77),(0,1.06),(.79,.85),(1.12,0),
                 (.8,-.8),(0,-1.06),(-.77,-.77),(-.95,0)]
        ring = m.loop([point+side*(u*row[3])+up*(v*row[4]) for u,v in cross])
        m.bridge(root,ring,(0,5,6,7), 'suede2' if j>=13 else 'hide')
        rings.append(ring)
        root = ring
    m.seam([r[1] for r in rings[1:-1]],'sewn')
    m.seam([r[5] for r in rings[1:-1]])
    if len(rings)>10:
        m.seam(rings[4][1:6],'fold')
        m.seam(rings[-6][1:6],'fold')
        m.seam(rings[-5][2:5],'fold')
    m.face(root,'hide',True)


def grip(key, name='CourierGrip'):
    m = Glove(name)
    thumb, fingers = palm(m)
    deep = key == 'Deep'
    thumb_pad(m,thumb,{'Clear':0,'Lift':.5}.get(key,1),deep,key=='Cock')
    index = {
        'Rest':[(35,20,24),(33,39,27),(27,52,27),(15,59,27),(3,60,27),(-5,58,27),(-9,56,27)],
        'Pull':[(35,19,23),(33,37,26),(25,48,26),(12,54,26),(2,54,26),(-6,52,26),(-10,50,26)],
        'Lift':[(41,20,26),(46,40,28),(45,54,30),(39,65,30),(33,73,30),(27,77,31),(23,79,31)],
        'Clear':[(34,20,30),(31,39,38),(29,54,41),(27,70,42),(25,85,41),(24,94,40),(23,98,40)],
    }
    lever = name == 'OutriderGrip'
    wheel = name == 'PilgrimGrip'
    if lever:
        # The index enters the forward bow from above the narrow finger loop.
        index['Rest'] = [(32,21,12),(29,40,8),(24,55,-1),(16,65,-9),
                         (5,67,-13),(-5,66,-14),(-11,61,-15)]
        index['Pull'] = [(32,21,10),(29,39,6),(24,51,-2),(16,58,-9),
                         (5,61,-14),(-5,60,-15),(-11,55,-15)]
        for state in ('Lift','Clear'):
            index[state] = [(x,y,z-31) for x,y,z in index[state]]
    elif wheel:
        for state in ('Rest','Pull'):
            index[state] = [(x,y+8,z-2) for x,y,z in index[state]]
    digit(m,fingers[0],[(*p,r,r) for p,r in zip(index.get(key,index['Rest']),(12.9,12,11.5,10.7,10,8.8,4.5))])
    # Each finger has its own reach, curl and pitch. Put the middle
    # knuckle up against the guard and curl the little finger in sooner.
    for j,(y,z,r,reach,slant) in enumerate([(36,-7,10.9,-15,5.1),
                                        (30,-28,10.45,-14,6.1),(23,-46.5,9.45,-8,6.3)]):
        y += deep*(3.5-j)
        reach += deep*(4-j)
        z -= deep*(5+j)
        knots = [(34,y-16,z-1,1.13),(29,y-6,z-1,1.09),(23,y-2,z,1.04),
                 (17,y,z,.98),(11,y+.3,z,.96),(4,y+.7,z,1.03),
                 (-5,y+.55,z+.5,1.02),(-14,y-1,z+1,.98),
                 (-21,y-4,z+.3,1.06),(-26,y-10,z+.8,1.02),
                 (-29,y-14,z+1,.98),(-29.5,y-17,z+1.7,.90),
                 (-29.5,y-19,z+2.5,.96),(-29,(reach+y-16)*.5,z+.65*slant,.99),
                 (-27.5,reach+7,z+slant,.9),(-26.3,reach+3,z+slant+.4,.76),
                 (-25.7,reach+1,z+slant+.6,.54),(-25.4,reach,z+slant+.7,.24)]
        if wheel:
            # Follow the swept front strap. Keep the proximal knuckles
            # farther back on the short grip, especially the little finger.
            knots = [(x*.93, v-(15-j)*min(1,(v+25)/39), h+4, k) for x,v,h,k in knots]
        if lever:
            # Rotate only the grasping fingers. The wrist stays lined up
            # with the forearm and the index stays free to reach the trigger.
            knots = [(x,.56*v+.83*h,-.83*v+.56*h+1,k) for x,v,h,k in knots]
        digit(m,fingers[j+1],[(x-j*.25,v,h,r*k,r*k) for x,v,h,k in knots])
    if lever:
        for v in m.v:
            # The stock rests on the web between the thumb and forefinger.
            web = max(0,min(1,(-v.y-20)/28))*max(0,min(1,(v.y+82)/36))
            if v.x < 0 and v.z > 4:
                v.z += 12*min(1,v.z/15)
            v.x += web*max(0,min(1,(v.x+4)/12))*13
    return m.subdivide()


def support(key):
    # Author the second glove in palm space. +X is the back of the hand,
    # +Y travels toward the knuckles and +Z points to the index edge.
    m = Glove('CourierSupport')
    pistol, opened, pinch = (key == pose for pose in ('Brace','Open','Pinch'))
    wrist = [(50,-83,-43,30,31,0),(50,-72,-37,31,33,0),
             (49,-55,-28,32,36,0),(48,-35,-21,31,41,0),
             (48,-22,-18,29,42,0)] if pistol else [
             (69,-43,-103,29,31,1.53),(62,-42,-90,32,32,1.51),
             (51,-41,-69,31,36,1.41),(45,-37,-48,29,40,1.12),
             (39,-32,-30,24,44,.79)]
    # Rotate each cross section gradually from the cuff into the heel.
    loops = []
    for x,y,z,w,h,a in wrist:
        row = m.loop([(u,y-v*sin(a),z+v*cos(a)) for u,_,v in cross_section(x,0,0,w,h,24,1)])
        if loops:
            m.bridge(loops[-1],row,range(2,13))
        else:
            m.face(row[::-1],'patch')
        loops.append(row)
    for k in (2,13):
        m.seam([ring[k] for ring in loops],'sewn')
    m.seam(loops[2][2:14])
    if pistol:
        x,y,z,w,h = 52,-7,-17,20,42
    else:
        x,y,z,w,h = 40,-20,-9,18,45
    outline = cross_section(x,y,z,w,h,20,1)
    fork = m.loop([(u,v-(b-z)*(.03 if pistol else .30),b) for u,v,b in outline])
    base = [(35,-9,-44),(30,-9,-33),(29,-10,-21),(30,-11,-9),(32,-10,3),
            (35,-9,14),(39,-8,20),(42,-8,23),(45,-8,24)] if pistol else [
            (13,-19,-40),(2,-23,-38),(-5,-29,-32),(-9,-34,-25),(-9,-45,-19),
            (-7,-54,-15),(-1,-58,-13),(10,-59,-9),(19,-54,-3)]
    thenar = m.loop(base)
    m.bridge(loops[-1],fork[:14]+thenar+fork[19:],range(2,13))
    if not pistol:
        for idx,point in zip(fork[13:20],[(20,-18,-30),(24,-16,-21),(27,-14,-11),
                           (29,-16,-3),(31,-21,2),(31,-31,5),(29,-40,4)]):
            m.v[idx] = Vector(point)
    root = thenar[-2:]+fork[13:20][::-1]+thenar[:-2]
    # Taper the thumb into the shelf under the other thumb, or extend it
    # along the fore-end. Leave the pad broad where it meets the object.
    if pistol:
        rows = [(45,3,-2,15,22,0),(46,14,5,15,17,0),(46,23,9,14,14,0),
                (44,28,11,13,13,0),(40,37,14,13,13,0),(36,44,16,11,12,0),
                (33,48,17,11,11,0),(30,54,18,12,11,0),(28,62,19,11,11,0),
                (27,66,19,7,8,0),(27,68,19,3,3,0)]
    else:
        rows = [(9,-38,-2,22,20,1.35),(3,-40,7,18,17,1.45),
                (-1,-42,15,15,14,1.48),(-3,-42,19,12,12,1.52),
                (-5,-41,21,13,13,1.56),(-8,-40,29,12,12,1.63),
                (-9,-40,33,11,11,1.63),(-10,-39,38,12,12,1.64),
                (-10,-37,44,11,10,1.73),(-9,-35,49,8,7,1.80),
                (-9,-34,51,3,3,1.80)]
    thumb = []
    for i,(u,v,b,r,h,a) in enumerate(rows):
        t = (i+1)/len(rows)
        if pinch:
            v += 13*t
            b -= 16*t
            u += 6*t
        if opened:
            v -= 34*t
            u += 16*t
        ring = m.loop([(xx,v-d*sin(a),b+d*cos(a)) for xx,_,d in cross_section(u,0,0,r,h,16,0)])
        m.bridge(root,ring,range(7,14),'suede2' if i>=7 else 'hide')
        thumb.append(ring)
        root = ring
    m.face(root,'hide',True)
    m.seam([r[14] for r in thumb[:-1]],'sewn')
    m.seam(thumb[6][11:16],'fold')

    # The index and middle knuckles lead the curve across the stock.
    if pistol:
        ends = [(47,18,9,8),(49,19,-13,14),(49,14,-33,14),
                (47,10,-51,12),(43,5,-67,7)]
    else:
        ends = [(37,9,43,8),(39,13,21,14),(40,12,0,14),
                (40,7,-20,13),(40,1,-38,8)]
    fingers = finger_roots(m,fork,ends)
    for j,base in enumerate(fingers):
        z = -2-19*j if pistol else 32-20.5*j
        if pistol:
            path = [(44,27),(38,39),(29,48),(18,52),(6,54),(-4,53),
                    (-16,50),(-23,46),(-29,40),(-33,34),(-34,30),(-34,28)]
        elif opened:
            path = [(39,20),(38,32),(35,44),(31,52),(28,59),(23,65),
                    (19,71),(16,75),(13,80),(10,84),(9,87),(8,89)]
        elif pinch:
            path = [(37,16),(32,21),(26,24),(19,25),(13,26),(7,26),
                    (1,26),(-4,25),(-8,23),(-11,20),(-13,18),(-14,17)]
        else:
            path = [(35,21),(30,30),(23,36),(15,39),(8,40),(2,40),
                    (-6,39),(-11,38),(-15,36),(-19,33),(-21,31),(-22,30)]
        rows = []
        for i,((u,v),r) in enumerate(zip(path,(12,11.5,11,10,11,10.6,10,9.6,10,9,6,3))):
            r *= 1-.047*j
            v -= 4.6*j if pistol else .9*j+(6 if j==3 and i<3 else 0)
            rows.append((u+j*i*.22,v,z+.13*i*(1-j),r,r))
        digit(m,base,rows)
    m.relax(fork[12:]+thenar+thumb[0]+thumb[1]+loops[-1][12:])
    # Mirror, then roll the wrist over for the underside holds.
    m.v = [Vector((-x,y,z) if pistol else (y,z,-x)) for x,y,z in m.v]
    m.f = [face[::-1] for face in m.f]
    return m.subdivide()



def surface(data):
    uv = data.uv_layers.new(name='Nap').data
    for face in data.polygons:
        x,y,z = map(abs, face.normal)
        for j in face.loop_indices:
            p = data.vertices[data.loops[j].vertex_index].co
            uv[j].uv = (p.x if y>max(x,z) else p.y, p.x if z>max(x,y) else p.z)


def add_gloves(shaped):
    materials = {name:bpy.data.materials[paint(name, rgb, metal, .719)]
                 for name,(rgb,metal) in palette.items()}
    for fn,keys in ((grip, ['Pull','Clear','Lift','Deep']), (support, ['Brace','Open','Pinch'])):
        surface(shaped(fn,keys).data)
    surface(shaped(lambda key: grip(key,'PilgrimGrip'), ['Pull','Clear','Lift','Cock']).data)
    surface(shaped(lambda key: grip(key,'OutriderGrip'), ['Pull','Clear','Lift']).data)
    cuff = bpy.data.objects['Sleeve'].copy()
    cuff.name = 'CourierSleeve'
    cuff.data = cuff.data.copy()
    bpy.context.collection.objects.link(cuff)
    remap = dict(canvas='jacket',weft='twill',fold='welt',shade='binding',wax='patch',
                 edge='hide',thread='linen',brass='buckle')
    for i, source in enumerate(cuff.data.materials):
        cuff.data.materials[i] = materials[remap[source.name]]
    surface(cuff.data)
