"""The nine articulated parts are also the nine fracture meshes.
Blender metres, negative Y faces the player. Runtime scale matches Burrlings.
"""
from collections import defaultdict
from math import sin, cos, pi, tau
from pathlib import Path
import sys
import bpy
from mathutils import Vector, Euler

game = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(game.parent/'weapon-kit/art'), str(game/'burrlings')]
from meshkit import Mesh
from export import export
from fracture import capsule, liquid, palette

bpy.ops.wm.read_factory_settings(use_empty=True)
# Palette indices 12..15 emit light in the station pigment shader.
paint = palette('Ragwing', (
    '160d20 2d172b 502138 841c32 b62a39 e25339 352439 725160 '
    'c48874 e9c696 090712 623049 f33510 ff8523 ffe19c fffdf4').split(), .713)
blood = palette('Ragwing sap', '5b0d27 8e1023 ad0d21 f62517 ff993b'.split(), .714)


def part(m, colliders=(), flex=None, material=paint):
    data = bpy.data.meshes.new(m.name)
    data.from_pydata([Vector(v)-m.pivot for v in m.v], [], m.f)
    data.materials.append(material)
    uv = data.uv_layers.new(name='Pigment').data
    for f, (slot, smooth) in zip(data.polygons, m.faces):
        f.use_smooth = smooth
        for i in f.loop_indices:
            uv[i].uv = ((slot+.5)/16, .5)
    data.update()
    obj = bpy.data.objects.new(m.name, data)
    bpy.context.collection.objects.link(obj)
    obj.location = m.pivot
    if flex:
        obj.shape_key_add(name='Basis')
        key = obj.shape_key_add(name='Flex', from_mix=False)
        for i,p in enumerate(key.data):
            p.co = flex(m.pivot+p.co)-m.pivot if callable(flex) else p.co+flex[i]
    for i, (a, b, r) in enumerate(colliders):
        capsule(obj, str(i), Vector(a), Vector(b), r)
    return obj


def oval(m, slot, c, radii, tilt=0, n=16):
    mat = Euler((0, tilt, 0)).to_matrix()
    rx, ry, rz = radii
    m.loft(slot, [[Vector(c)+mat@Vector((rx*cos(tau*j/n)*cos(a), ry*sin(tau*j/n)*cos(a), rz*sin(a)))
                   for j in range(n)] for a in (-1.54,-1.25,-.88,-.46,0,.46,.88,1.25,1.54)])


def spur(m, slot, *points, guide=(0,1,0), tip=None):
    """A tapered curved rib, hook or spine with a transported normal."""
    path = [Vector(p[:3]) for p in points]
    rings = []
    u = Vector(guide)
    for i, (c, p) in enumerate(zip(path, points)):
        axis = (path[min(i+1,len(path)-1)]-path[max(0,i-1)]).normalized()
        u -= axis*u.dot(axis)
        if u.length < .001:
            u = axis.orthogonal()
        u.normalize()
        v = axis.cross(u)
        rings.append([c+p[3]*u*cos(tau*j/10)+p[-1]*v*sin(tau*j/10) for j in range(10)])
    first = len(m.faces)
    m.loft(slot, rings)
    if tip is not None:
        # Share the enamel boundary with the socket instead of nesting
        # two coincident surfaces. The first face is the cap.
        for j in range(first+1+2*len(rings[0]),len(m.faces)):
            m.faces[j] = (tip,m.faces[j][1])


def maw(s,side):
    # A pair of cheek-to-chin surfaces. Each section is drawn through the
    # throat, gum, cheekbone and back of the jaw, in millimetres. The corners
    # sweep back under the eyes. Only the lower folds unfurl on a strike.
    m = Mesh('Maw'+side, (s*.031,-.111,.082))
    lip = [(0,141,103),(12,140,106),(27,137,106),(42,128,110),
           (55,112,114),(52,115,101),(46,122,88),(34,131,71),
           (21,137,62),(9,139,59),(0,140,57)]
    skin = [(0,126,133),(19,120,132),(39,113,138),(60,94,146),
            (75,72,135),(73,68,112),(64,71,83),(56,83,57),
            (36,94,40),(17,105,34),(0,106,31)]

    def path(rows,t):
        k = min(len(rows)-2,int(t))
        u = t-k
        a,b,c,d = [Vector(rows[max(0,min(len(rows)-1,k+i))]) for i in (-1,0,1,2)]
        p = .5*(2*b+(c-a)*u+(2*a-5*b+4*c-d)*u*u+(3*b-a-3*c+d)*u**3)
        p.z += sin(pi*t/10)*(1.55*sin(2.3*t+s)+s*1.3)
        return Vector((s*p.x,-p.y,p.z))*.001

    def stretch(t):
        # Vary the gape along the jaw, keeping the two centre seams welded.
        low = max(0,min(1,(t-3.1)/5.7))
        low = low*low*(3-2*low)
        arc = sin(pi*t/10)
        return Vector((s*arc*(.004+.009*low),.013*low-.003,-.039*low+.003*arc))

    delta = []
    center = Vector((0,-.123,.084))
    rows = []
    for j in range(81):
        t = j/8
        rim = path(lip,t)
        cheek = path(skin,t)
        fold = sin(t*4.5+s*.8)*sin(pi*t/10)
        roll = Vector((0,-.0023-.0011*fold,0))
        inside = center.lerp(rim,.83)
        inside.y += .006
        edge = rim.lerp(cheek,.18)+roll
        edge.y -= .003
        temple = cheek.copy()
        temple.y += .031
        temple.x *= .65
        back = Vector((0,-.073,.088))
        row = []
        for pos,factor,col in [(center,0,10),(center.lerp(inside,.69),.31,10),
                          (inside,.79,1),(rim.lerp(inside,.38),.94,2),
                          (rim,1,1),(edge,1,0),
                          (rim.lerp(cheek,.55)+roll,.89,6 if t<4 else 1),
                          (cheek,.55,0),(temple,.19,0),(back,0,0)]:
            row.append((len(m.v),col))
            m.v.append(pos)
            delta.append(stretch(t)*factor)
        rows.append(row)
    for x,y in zip(rows,rows[1:]):
        for i in range(len(x)-1):
            quad = [x[i][0],y[i][0],y[i+1][0],x[i+1][0]]
            if i==0:
                del quad[1]
            if i==len(x)-2:
                del quad[2]
            m.face(quad if s>0 else quad[::-1],x[i][1],True)

    # Uneven sockets and chipped edges. Each root moves with its own patch
    # of gum so the enamel never elongates when the jaw distends.
    sockets = [
        (.37, -1,-13,4.8), (1.07,2,-17,5.2), (1.73,1,-10,4.1),
        (2.34,-2,-19,5.6), (3.05,-4,-13,4.2), (3.67,-4,-9,3.2),
        (4.92,-8,-6,3.0), (5.91,-10,3,3.7), (6.69,-13,9,4.2),
        (7.49,-9,14,4.3), (8.31,-2,11,3.6), (8.99,-3,17,4.3), (9.67,1,9,3.7)]
    for i,(t,dx,dz,width) in enumerate(sockets):
        t += .07*sin(i*4.32+s)
        root = path(lip,t)
        root.y += .001
        w = width*.001
        axis = Vector((s*dx,0,dz))*.001*(1+.17*sin(i*3.9+s))
        bend = Vector((s*.0015*cos(i*2.6),-.003,0))
        def tooth(u):
            return root+axis*u+bend*(4*u*(1-u))
        spur(m, 7, (*tooth(-.24),w*.85,w*1.18), (*tooth(.04),w*.79,w*1.13),
             (*tooth(.17),w*.74,w), (*tooth(.39),w*.59,w*.77),
             (*tooth(.71),w*.35,w*.44), (*tooth(1),.00024),
             tip=8 if i in (2,5,6,7,10) else 9)
        delta.extend([stretch(t)]*(len(m.v)-len(delta)))
    # Ridged cuticle grows from the corners into the swept-back temples.
    for t in (4.18,5.17,6.48):
        a = path(lip,t)
        b = path(skin,t)
        spur(m, 2, (*a.lerp(b,.27),.002), (*a.lerp(b,.7),.006),
             (*b,.007), (*(b+Vector((s*.02,.049,.022))),.0004))
        delta.extend([stretch(t)*.57]*(len(m.v)-len(delta)))
    part(m,[(path(lip,.6),path(lip,3.9),.012),
            (path(lip,4.9),path(lip,7.6),.013),
            (path(lip,7.6),path(lip,9.6),.012)],delta)


def face():
    m = Mesh('Mask', (0,-.067,.122))
    oval(m, 0, (0,-.066,.126), (.066,.051,.058), n=24)
    oval(m, 0, (0,-.078,.079), (.061,.027,.049))
    # The pointed brow sits above a pair of slanted, deeply recessed eyes.
    for s in (-1, 1):
        spur(m, 1, (s*.034,-.067,.144,.037), (s*.061,-.046,.176,.021),
             (s*.085,-.037,.217,.009), (s*.083,-.048,.253,.0004))
        spur(m, 4, (s*.051,-.078,.168,.006),(s*.074,-.055,.201,.003),
             (s*.083,-.048,.246,.0003))
        spur(m, 2, (s*.042,-.067,.122,.027), (s*.076,-.042,.107,.02),
             (s*.095,.004,.1,.0007))
        for col,y,rx,rz in [(10,-.109,.041,.019),(12,-.117,.034,.0115),(14,-.122,.027,.0076)]:
            oval(m,col,(s*.033,y,.143),(rx,.009,rz),-s*.48)
        oval(m,10,(s*.031,-.131,.142),(.0026,.002,.010),s*.05)
        oval(m,15,(s*.034,-.133,.146),(.002,.001,.002))
        spur(m, 6, (s*.001,-.121,.136,.011), (s*.026,-.118,.16,.012),
             (s*.068,-.088,.172,.012), (s*.1,-.053,.189,.0003))
        spur(m, 10, (s*.012,-.095,.162,.006), (s*.025,-.116,.192,.0045),
             (s*.059,-.14,.218,.003), (s*.114,-.127,.232,.0005))
        oval(m,13,(s*.11,-.128,.231),(.006,.004,.003),-s*.45)
        maw(s,'L' if s<0 else 'R')
    spur(m, 2, (0,-.103,.115,.01), (0,-.107,.154,.022), (0,-.065,.187,.019),
         (0,-.004,.217,.001))
    part(m, [((0,-.084,.12),(0,-.055,.135),.052)])


def thorax():
    m = Mesh('Heart', (0,-.031,.07))
    oval(m,12,m.pivot,(.045,.052,.045))
    oval(m,13,(0,-.057,.063),(.038,.033,.037))
    oval(m,14,(0,-.074,.058),(.023,.021,.024))
    for s in (-1,1):
        for i in range(3):
            y = -.066+.023*i
            spur(m,1,(s*.035,y,.10,.012),(s*.047,y,.068,.007),
                 (s*.032,y-.006,.041,.004),(s*.012,y-.012,.024,.0006))
    part(m)  # the shared heart slot uses a fitted sphere
    m = Mesh('Abdomen', (0,.054,.094))
    for i in range(5):
        y = .011+.029*i
        oval(m, 2 if i%2 else 1, (0,y,.107-i*i*.0036),(.055-i*.008,.048-i*.004,.05-i*.007))
        oval(m, 4, (0,y+.016,.104-i*i*.0036),(.052-i*.008,.032-i*.004,.046-i*.007))
    for s in (-1,1):
        spur(m, 3, (s*.024,.048,.108,.013),(s*.074,.128,.078,.007),
             (s*.06,.215,.025,.004),(s*.078,.258,-.024,.004))
        spur(m, 4, (s*.075,.245,-.011,.004),(s*.09,.274,-.03,.009,.021),
             (s*.097,.3,-.039,.005,.013),(s*.114,.355,-.08,.0004))
        spur(m, 13, (s*.078,.253,-.023,.002),(s*.084,.27,-.04,.003),
             (s*.109,.335,-.072,.0004))
        for i in range(2):
            a = .013+.035*i
            spur(m, 0, (s*.026,a,.091,.009),(s*.078,a+.029,.045,.006),
                 (s*.092,a+.007,.019,.004),(s*.087,a-.022,.006,.0003))
    def stream(p):
        q = min(1,max(0,(p.y-.1)/.25))**2
        return p+Vector((.052*q,0,.112*q))
    part(m, [((0,.006,.111),(0,.075,.088),.044),((0,.07,.087),(0,.149,.04),.02)], stream)
    for s,side in ((-1,'L'),(1,'R')):
        m = Mesh('Sickle'+side,(s*.085,-.05,.044))
        spur(m, 1, (s*.032,-.025,.112,.015),(s*.082,-.036,.079,.011),
             (s*.112,-.06,.023,.009),(s*.101,-.096,.001,.005),
             (s*.062,-.132,.018,.0003))
        spur(m, 7, (s*.073,-.035,.079,.008),(s*.11,-.067,.031,.008),
             (s*.122,-.115,-.021,.0003))
        spur(m, 4, (s*.11,-.074,.014,.008),(s*.101,-.105,.001,.006),
             (s*.061,-.149,.029,.0002))
        part(m, [((s*.039,-.026,.106),(s*.11,-.06,.022),.011),
                 ((s*.11,-.06,.022),(s*.073,-.131,.014),.007)])


def sail(s,side):
    # Broken crescent with three torn lobes. Each vein and the eye marking
    # follow the same curved membrane, including its trailing-edge flex.
    def point(x,y):
        return Vector((s*x,y,.113+.225*(x-.042)-.62*(y+.03)+.023*sin((x-.04)*11)))

    m = Mesh('Sail'+side, point(.161,-.023))
    edge = [(.046,-.048),(.136,-.083),(.245,-.099),(.337,-.136),
            (.304,-.082),(.282,-.037),(.278,-.004),(.305,.022),
            (.249,.013),(.223,.027),(.207,.068),(.221,.105),(.171,.086),
            (.139,.097),(.103,.183),(.094,.119),(.069,.088),(.043,.048)]
    def section(i,r):
        x,y = edge[i]
        return point(.041+(x-.041)*r,-.022+(y+.022)*r)
    for j in range(len(edge)-1):
        for k in range(9):
            u,v = k/9,(k+1)/9
            poly = [section(j,u),section(j,v),section(j+1,v)]
            if k:
                poly.append(section(j+1,u))
            # Closed membranes are visible from above and below in flight.
            mat = 0 if k==8 or k==7 and j in (5,7,10,13,14) else (
                1 if k==0 else 2 if j>11 or k<3 else 4 if j<6 else 3)
            for sign in (-1,1):
                i = len(m.v)
                m.v += [p+Vector((0,0,.00045*sign)) for p in poly]
                ids = list(range(i,len(m.v)))
                m.face(ids if sign*s>0 else ids[::-1],mat)
        spur(m, 5 if j<3 else 0, (*section(j,1),.0032),(*section(j+1,1),.0023))
    for j in (0,2,3,7,9,11,12,14,17):
        spur(m,1, *[(*section(j,i/8),.0075-.006*i/8) for i in range(9)])
    spur(m, 0, (*point(.038,-.028),.014),(*point(.132,-.081),.013),
         (*point(.24,-.099),.009),(*point(.337,-.136),.002))
    for j in (1,2,4,5,6,8,9,11,13):
        oval(m,8,section(j,.78),(.004,.005,.006),n=8)
    for j in (1,2):
        a = section(j,1)
        spur(m, 6, (*a,.009),(*(a+Vector((s*.009,-.018,.018))),.006),
             (*(a+Vector((s*.023,-.028,.041))),.0003))
    # Rings on the top and reverse of the wing. The ocellus is a slit, not
    # a circular lamp. Build the rings along the fabric's curved surface.
    def spot(i,r):
        a = tau*i/32
        return point(.183+.051*r*cos(a),-.022+.046*r*sin(a)-.015*r*cos(a))
    for d in (-1,1):
        for inner,outer,col in [(0,.23,10),(.23,.31,13),(.31,.48,0),(.48,.58,5),
                                (.58,.72,2),(.72,.85,4),(.85,1,1)]:
            for j in range(32):
                ring = [spot(j,inner),spot(j,outer),spot(j+1,outer)]
                if inner:
                    ring.append(spot(j+1,inner))
                idx = len(m.v)
                m.v += [p+Vector((0,0,d*.0037)) for p in ring]
                ids = list(range(idx,len(m.v)))
                m.face(ids if d*s>0 else ids[::-1],col)
    def flex(p):
        q = max(0,(abs(p.x)-.04)/.3)
        lag = max(0,(p.y+.09)/.27)
        return p+Vector((-.031*s*q*q,.035*q*q,-.047*q*q-.065*lag*lag))
    part(m, [(point(.055,-.041),point(.306,-.113),.014),
             (point(.097,.003),point(.267,-.022),.019),
             (point(.118,.117),point(.181,-.012),.012)], flex)


def spray(m):
    # Pinch a curved stream into a string of beads. Keep the bright glint
    # on one shoulder of the leading drop, even at full stretch.
    jet = m.name == 'Spurt'
    profile = ([(-1,.02),(-.84,.22),(-.69,.12),(-.44,.32),(-.27,.13),
                (.23,.45),(.54,.81),(.72,.92),(.87,.76),(.97,.41),(1,.03)]
               if jet else [(-1,.02),(-.28,.41),(.23,.87),(.56,1),(.84,.78),(.97,.39),(1,.03)])
    rings = []
    for z,r in profile:
        bend = .58*sin(4.8*z)+.28*z if jet else .12*sin(3*z)
        rings.append([(bend+r*cos(tau*j/8),r*sin(tau*j/8),z) for j in range(8)])
    m.loft(2, rings)
    for i in range(1,len(m.faces)-1):
        ring, j = divmod(i-1, 8)
        slot = 3 if j in (0,1,4,5,6) else 2
        if ring == len(profile)-3 and j in (1,5):
            slot = 4
        m.faces[i] = (slot, True)


face()
thorax()
sail(-1,'L')
sail(1,'R')
pieces = defaultdict(list)
liquid(pieces)
for name,polys in pieces.items():
    m = Mesh(name)
    if name in ('Blood','Spurt'):
        spray(m)
    else:
        for points,slot,smooth in polys:
            i = len(m.v)
            m.v.extend(points)
            m.face(list(range(i,len(m.v))),slot,smooth)
    obj = part(m, material=blood)
    obj.scale = (.000001,)*3

export(game/'assets/ragwing.glb')
