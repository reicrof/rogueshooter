"""Bake seeded Roguelike floors into standalone Fieldwork maps.

Atlas X/Y map to Blender X/Y. Tile indices increase towards the far side
of the room. Only the final glTF export changes Blender +Y to game -Z.
"""
from collections import defaultdict
import json
from math import atan2, cos, hypot, pi, radians, sin, tau
from pathlib import Path
from random import Random
import subprocess
import sys

import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from create_shift import (Mesh, amber, block, brick, cement, coal, cream, finish, handrail,
                          iron, ivory, lamp, line, marker, night, paint, payphone, ramp, red,
                          roles, solid, stop, stores, teal, write_map, zinc)
from meshkit import colors

# Fixed campaign cuts. The graph, cover stamps and spawn rolls come from
# the floor planner. Heights and landmarks are the art pass for each seed.
CUTS = {
    "saltworks": (4, ("Saltworks", "Spillway", "Citadel", "Brine Filters", "Low Tide"), (0, 0, 0, 0, 0)),
    "kiln-row": (79, ("Kiln Row", "Hot Blast", "Annealing", "Crucible", "Slag Tip"), (0, 2.4, 2.4, -.4, -.4)),
    "night-mail": (11, ("Night Mail", "Sorting Office", "Dead Letters", "Clock Bridge", "Last Collection"), (0, 0, 3.2, 3.2, 0)),
}
N, E, S, W = (0, 1), (1, 0), (0, -1), (-1, 0)
CELL = 2.25
ink = paint("Deep indigo", "222138", .26, .62)
mint = paint("Exit glass", "abffeb", 0, .086)
gold = paint("Safety yellow", "e7a043", .23, .55)
oxide = paint("Fire clay", "a33727", .38, .55)
blue = paint("Postal blue", "356883", .33, .47)


def point(name, pos, **properties):
    obj = bpy.data.objects.new(name, None)
    bpy.context.collection.objects.link(obj)
    obj.location = pos
    roles[obj.name] = properties


def sign(text, pos, d, width, height, material=ivory):
    # A face mounted on the inside of a wall. Text is baked to the map mesh.
    font = bpy.data.curves.new("Lettering", 'FONT')
    font.body, font.align_x, font.align_y = text, 'CENTER', 'CENTER'
    font.materials.append(colors[material])
    obj = bpy.data.objects.new(text, font)
    bpy.context.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (pi/2, 0, atan2(-d[0], d[1]))
    bpy.context.view_layer.update()
    size = min(width/obj.dimensions.x, height/obj.dimensions.y)
    obj.scale = (size, size, size)


def spool(m, x, y, z):
    solid("Cable", (x, y, z+.61), (1.45, 1.4, 1.22))
    for h in (0, 1.12):
        m.tube(gold, (x,y,z+h), (x,y,z+h+.1), .8, n=20)
    for k in range(11):
        h = z+.09+k*.095
        m.tube(ink, (x,y,h), (x,y,h+.086), .61, n=18)
    m.tube(iron, (x,y,z+1.2), (x,y,z+1.28), .19, n=12)


def cargo(m, kind, x, y, z):
    if kind == 'Cable spool':
        spool(m, x,y,z)
    elif kind == 'Barrels':
        solid("Oil drums", (x,y,z+.5), (1.54,1.34,1))
        for dx,dy in ((-.4,-.36),(.4,-.36),(0,.37)):
            a,b = x+dx,y+dy
            m.tube(accent, (a,b,z), (a,b,z+1), .38, n=14)
            for h in (0,.32,.67,.96):
                m.tube(cream if h==.67 else iron,(a,b,z+h),(a,b,z+h+.045),.4,n=14)
            m.tube(ink,(a+.18,b,z+1),(a+.18,b,z+1.035),.05)
    elif kind == 'Motor':
        block(m, iron, (x,y,z+.2),(1.77,1.24,.4))
        solid("Dynamo",(x,y,z+.68),(1.7,1.17,1.24))
        m.tube(teal,(x-.67,y,z+.81),(x+.63,y,z+.81),.59,n=20)
        for i in range(8):
            a = x-.55+.14*i
            m.tube(iron,(a,y,z+.81),(a+.048,y,z+.81),.64,n=16)
        m.tube(red,(x+.63,y,z+.81),(x+.85,y,z+.81),.32,n=16)
        m.box(cream,(x,y,z+1.46),(.63,.45,.23))
    elif kind == 'Locker':
        block(m,accent,(x,y,z+1),(1.74,.95,2))
        for u in (-.54,0,.54):
            m.box(iron,(x+u,y-.491,z+1),(.51,.045,1.84))
            m.box(cream,(x+u,y-.52,z+1.23),(.23,.03,.084))
            for k in range(4):
                m.box(ink,(x+u,y-.521,z+.33+.094*k),(.32,.026,.052))
    else:
        assert kind == 'Shipping'
        block(m,cream,(x,y,z+.66),(1.88,1.8,1.32))
        for u in (-.78,.78):
            m.box(iron,(x+u,y,z+.67),(.108,1.84,1.35))
        for u in (-.58,.58):
            m.box(accent,(x,y,z+.66+u),(1.91,1.83,.139))
        for d in (N,E,S,W):
            for k in range(4):
                w=.3+.05*(k%2)
                pos=x-d[0]*.97 + d[1]*(.37-.068*k),y-d[1]*.926 - d[0]*(.37-.068*k),z+.92-.15*k
                m.box(red if not k else coal,pos,(w,.058,.078) if d[1] else (.05,w,.083))
        m.box(iron,(x,y,z+1.353),(.128,1.74,.041))


def hydro_kit(project, seed):
    """Match the same rotated, millimetre-quantized sockets as the original kit."""
    sys.path.insert(0, str(project / "tools"))
    from build_rooms import layout, read_piece, validate
    slots = list(layout())
    pieces = {label:read_piece(label) for label,_ in slots}
    validate(slots, pieces)
    pools = defaultdict(list)
    for label,_ in slots:
        pools[pieces[label][2]].append(label)
    dice = Random(seed)
    for pool in pools.values():
        dice.shuffle(pool)
    slots = [(pools[pieces[label][2]].pop(), pos) for label,pos in slots]
    validate(slots, pieces)
    with bpy.data.libraries.load(str(project / 'assets/roguelike/Karst.blend')) as (src, dst):
        dst.scenes = [name for name in src.scenes if name != 'Scene']
    library = {s.get('module'):s for s in dst.scenes}
    return slots, library


def hydro(room, i):
    # Batch visible faces by module, preserving the original rotated stair
    # proxies, including the lower surface under each crossing.
    slots, library = kit
    palette = dict(Paving=cement, Cast=iron, Wet=night, Bitumen=coal, Steel=ink,
                   Zinc=zinc, Patina=teal, Brine=blue, Caution=gold, Current=mint,
                   Sand=cream, Joint=coal, Basalt=ink, Slate=iron, Chalk=ivory)
    for label,(x,_,z) in slots[6*i:6*i+6]:
        name,_,turn = label.partition('@')
        m = Mesh(label)
        pos = Vector((room.x+x, room.y-z+16-32*i, room.h-3.2))
        pose = Matrix.Translation(pos) @ Matrix.Rotation(radians(int(turn or 0)),4,'Z')
        for ob in library[name].objects:
            if ob.type != 'MESH':
                continue
            world = pose @ ob.matrix_world
            if ob.get('collision'):
                center = sum((Vector(c) for c in ob.bound_box),Vector())/8
                solid("Karst "+name, world @ center, ob.dimensions, world.to_euler())
            if not ob.get('render',True):
                continue
            offset = len(m.v)
            m.v.extend(world @ v.co for v in ob.data.vertices)
            colors = [palette.get(mat.name.split('.')[0],cement) for mat in ob.data.materials]
            for f in ob.data.polygons:
                m.face([offset+j for j in f.vertices], colors[f.material_index], f.use_smooth)
        finish(m)
    # Perimeter beams cap the open ends of channels below the crest.
    for d in (N,E,S,W):
        room.band(d,0,0,-3.72,2*room.width(d),.25,7.36,iron,True)


class Room:
    def __init__(self, data, name, height, dam):
        self.data, self.name, self.h, self.dam = data, name, height, dam
        self.w,self.l = (24,16) if dam else (CELL*4.5, CELL*4.5)
        self.links = {}
        self.mesh = Mesh(name)
        self.tiles = data['interior']['tiles']
        self.index = data['id']
        self.inside = self.index in roofs
        self.taken = set()

    def width(self,d):
        return self.w if d[1] else self.l

    def at(self,d,x=0,y=0,h=0):
        u,v = d
        depth = (self.l if v else self.w) + y
        return self.x+u*depth+v*x, self.y+v*depth-u*x, self.h+h

    def band(self,d,x,y,h,w,t,b,mat,collide=False):
        size = (w,t,b) if d[1] else (t,w,b)
        (block if collide else Mesh.box)(self.mesh,mat,self.at(d,x,y,h),size)

    def cell(self,x,y):
        return self.x+CELL*(x-5),self.y+CELL*(y-5),self.h

    def nearest(self, x, y, guard=False):
        # Leave a metre on both sides of Inspector spawns for Relay's jitter.
        cells = [(i,j) for j in range(1,10) for i in range(1,10)
                 if self.tiles[j][i]=='.' and (i,j) not in self.taken
                 and (not guard or (1<i<9 and self.tiles[j][i-1:i+2]=='...'))]
        i,j = min(cells,key=lambda c:(c[0]-x)**2+(c[1]-y)**2)
        self.taken.add((i,j))
        return self.cell(i,j)


def portal(r,d,kind):
    m = r.mesh
    back = kind == 'back'
    trim = mint if kind == 'branch' else iron if back else amber
    for side in (-1,1):
        r.band(d,side*2.22,-.11,2,.38,.75,4.04,ink,True)
        for k in range(9):
            r.band(d,side*2.22,-.5,.21+.39*k,.32,.045,.37,cream if k%2 else accent)
        r.band(d,side*2.01,-.29,1.62,.056,.156,3.2,trim)
    r.band(d,0,-.06,3.96,5,.87,1.26,ink,True)
    r.band(d,0,-.523,3.43,4.32,.07,.102,trim)
    if not back:
        name = 'SERVICE    +' if kind == 'branch' else '%02d   /   %s' % (r.index+2, names[r.index+1].upper())
        sign(name,r.at(d,0,-.517,3.98),d,4.15,.43,trim)
        for k in range(3):
            for s in (-1,1):
                m.tube(trim, r.at(d,0,-1.24-k*.48,.015), r.at(d,.56*s,-1.6-k*.48,.015),.054,n=5)
    else:
        r.band(d,0,-.53,3.96,1.6,.07,.15,iron)


def wall(r,d):
    m = r.mesh
    w = r.width(d)
    door = d in r.links
    # Alternate glazed factories, parapets and open views over the cloud bank.
    full = r.inside or (not door and d in (N,W) and not r.dam)
    high = 8.35 if r.inside else 5.4 if full else 1.12
    gap = 2.12 if door else 0
    for side in (-1,1):
        width = w-gap
        center = side*(gap+width/2)
        r.band(d,center,0,high/2,width,.38,high,brick if full else iron,True)
        r.band(d,center,-.03,high,width,.51,.135,coal)
        r.band(d,center,-.212,.74,width,.07,.145,accent)
        if not full:
            # The outer lip is impassable even from a crate.
            solid("Deck edge", r.at(d,center,0,1.62),
                  (width,.21,3.24) if d[1] else (.21,width,3.24))
            handrail(m,r.at(d,side*gap,0,high),r.at(d,side*w,0,high),int(width/2),.62)
        bays = max(1,round(width/4.4))
        for i in range(bays):
            a = side*(gap+width*(i+.5)/bays)
            if full:
                bw = width/bays
                for h in ([3.21,6.37] if r.inside else [3.38]):
                    r.band(d,a,-.24,h,bw-.38,.18,2.35,ink)
                    for j in range(5):
                        mat = dice.choice([amber,amber,night,ivory,night] if slug!='kiln-row' else [amber,stop,night])
                        r.band(d,a+(j-2)*(bw-.49)/5,-.345,h,(bw-.49)/5-.048,.044,2.04,mat)
                    r.band(d,a,-.38,h+.48,bw-.36,.059,.083,iron)
                r.band(d,side*(gap+width*(i+1)/bays),-.194,high/2,.287,.448,high,ink)
            elif i%2==0:
                p = r.at(d,a,.07,0)
                lamp(m,*p,-side)
    if door:
        portal(r,d,r.links[d])


def roof(r):
    # A clerestory between the raised roof planes with a riveted truss below it.
    m,x,y,z = r.mesh,r.x,r.y,r.h
    for side in (-1,1):
        m.box(iron,(x+side*6.32,y,z+8.38),(7.9,20.66,.32))
    for j in range(5):
        v=y+(j-2)*4.85
        m.box(ink,(x,v,z+6.95),(20.33,.21,.26))
        m.box(ink,(x,v,z+8.17),(20.33,.21,.24))
        for k in range(12):
            m.tube(iron,(x-10+20*k/12,v,z+7.04+1.1*(k%2)),
                   (x-10+20*(k+1)/12,v,z+8.14-1.1*(k%2)),.115,n=5)
        for dx in (-5,5):
            m.box(ink,(x+dx,v,z+6.69),(2.96,.57,.28))
            m.box(ivory,(x+dx,v,z+6.53),(2.78,.51,.082))
    for side in (-1,1):
        m.tube(accent,(x+side*8.3,y-10,z+6.11),(x+side*8.3,y+10,z+6.11),.39,n=14)
        for k in range(-3,4):
            m.tube(zinc,(x+side*8.3,y+k*3,z+6.11),(x+side*8.3,y+k*3+.14,z+6.11),.45,n=14)


def dial(r,d,a,z,size,clock=False):
    # Large recessed intake or station clock, with a cast rim and individual markers.
    m = r.mesh
    def pt(x,y,h):
        return r.at(d,a+x*size,-.38+y*size,z+h*size)
    for depth,radius,mat in ((.12,1.14,ink),(.18,1.04,zinc),(.24,.993,coal),(.27,.91,ivory if clock else teal)):
        m.tube(mat,pt(0,-depth+.115,0),pt(0,-depth,0),size*radius,n=40)
    for j in range(12):
        u,v = cos(tau*j/12),sin(tau*j/12)
        color = coal if clock else amber
        m.tube(color,pt(u*.74,-.281,v*.74),pt(u*.88,-.281,v*.88),.032*size,n=6)
        if not clock:
            m.tube(ink,pt(u*.71,-.29,v*.71),pt(v*.18,-.29,-u*.18),.076*size,n=6)
    if clock:
        for u,v in ((-.61,.4),(.36,.37)):
            m.tube(ink,pt(0,-.32,0),pt(u,-.32,v),size*.052,n=6)
    m.tube(red,pt(0,-.33,0),pt(0,-.38,0),size*(.09 if clock else .24),n=16)


def foundry(r):
    m,x,y,z = r.mesh,r.x,r.y,r.h
    # The flying ladle hangs clear of the walkable surface.
    m.box(gold,(x,y,z+6.49),(21,.81,.67))
    if r.index==2:
        return
    for s in (-1,1):
        m.tube(ink,(x+s*1.25,y,z+6.34),(x+s*1.25,y,z+4.45),.093)
        m.tube(zinc,(x+s*1.25,y,z+4.45),(x+s*.78,y,z+4.45),.19)
    m.tube(iron,(x,y,z+3.51),(x,y,z+4.95),.82,1.19,n=18)
    for h,radius,mat in ((3.46,.85,ink),(4.26,1.06,oxide),(4.8,1.23,ink),(4.97,1.12,amber)):
        m.tube(mat,(x,y,z+h),(x,y,z+h+.145),radius,n=18)
    for s in (-1,1):
        m.box(ink,(x+s*6.37,y,z+.018),(.925,19.93,.035))
        m.box(amber,(x+s*6.37,y,z+.038),(.78,19.89,.015))
        for k in range(-24,25):
            m.box(iron,(x+s*6.37,y+k*.4,z+.057),(.92,.18,.039))
    for d in (N,W,E,S):
        if d in r.links:
            continue
        for a in (-5.8,0,5.8):
            # Furnace hood set into the brick wall, with black iron doors and slits.
            r.band(d,a,-.42,2.03,4.03,.43,4.05,ink)
            r.band(d,a,-.652,1.42,3.52,.06,2.16,stop)
            for i in range(-3,4):
                r.band(d,a+.432*i,-.7,1.4,.28,.14,2.31,iron)
            for side in (-1,1):
                r.band(d,a+1.85*side,-.77,1.9,.19,.26,3.69,gold)
            r.band(d,a,-.72,2.81,3.45,.28,.143,amber)
            sign("F   %02d" % (3*r.index+int(a/5.8)+2),r.at(d,a,-.72,3.44),d,1.95,.41,cream)
            solid("Firebox",r.at(d,a,-.52,1.98),(4,.72,4) if d[1] else (.72,4,4))
        break


def mail(r):
    m,x,y,z = r.mesh,r.x,r.y,r.h
    # A glazed iron arch spanning the tracks.
    for k in range(-2,3):
        v=y+k*4.67
        for j in range(20):
            def bow(t):
                return (x+10*cos(t*pi/20),v,z+4.86+3.59*sin(t*pi/20))
            m.tube(iron,bow(j),bow(j+1),.177,n=6)
            if k<2 and j%2==0:
                a,b,c=bow(j)
                m.box(teal,(a,v+2.31,c),(.13,4.72,.19))
        for u in (-9.92,9.92):
            m.box(ink,(x+u,v,z+2.54),(.245,.25,5.07))
        if k%2==0:
            for s in (-1,1):
                m.box(iron,(x+s*2.81,v,z+5.39),(4 if k==0 else 3.4,.32,.33))
                m.tube(iron,(x+s*1.18,v,z+5.39),(x+s*1.18,v,z+8.42),.056,n=6)
            for u in (-4.56,4.56):
                m.tube(iron,(x+u,v,z+5.39),(x+u,v,z+8.11),.068,n=7)
                m.box(ivory,(x+u,v,z+5.17),(1.9,.31,.149))
    for u in (-3.21,3.21):
        for j in range(-12,13):
            m.box(iron,(x+u,y+j*.79,z+.017),(2.28,.21,.034))
        for s in (-1,1):
            m.box(zinc,(x+u+.83*s,y,z+.053),(.094,20,.071))
    if N not in r.links:
        dial(r,N,0,3.12,1.61,True)
    else:
        # Two faces, hands set ten minutes to two.
        for d in (N,S):
            dial(r,d,0,5.96,.96,True)
            r.band(d,0,-.79,7.54,.138,.12,1.87,ink)


def cover(r):
    # Each generated stamp occupies the same cells on the playable deck.
    placed = set()
    for p in r.data['interior']['placements']:
        for j in range(2 if p['piece']=='Shipping' else 1):
            x,y = p['x']+j*(1-p['turns']%2), p['y']+j*(p['turns']%2)
            placed.add((x,y))
            cargo(r.mesh,p['piece'],*r.cell(x,y))
    for j,row in enumerate(r.tiles[1:-1],1):
        for i,t in enumerate(row[1:-1],1):
            assert (t=='X') == ((i,j) in placed)
            if t=='#':
                x,y,z=r.cell(i,j)
                along = r.tiles[j-1][i] in '#:' and r.tiles[j+1][i] in '#:'
                w,l = (.31,CELL) if along else (CELL,.31)
                block(r.mesh,iron,(x,y,z+2.11),(w,l,4.22))
                for h,mat in ((.64,accent),(3.9,cream)):
                    r.mesh.box(mat,(x,y,z+h),(w+.05,l+.05,.215))


def service(r):
    # Pick the nearest pair of free cells to the planner's reward roll.
    x,y = r.data['reward_cell']
    i,j = min(((i,j) for j in range(2,10) for i in range(1,9)
               if r.tiles[j][i:i+2]==r.tiles[j-1][i:i+2]=='..'),
              key=lambda p:hypot(p[0]-x,p[1]-y))
    a,b,c = r.cell(i,j)
    payphone(r.mesh,a,b,c)
    stores(r.mesh,a+CELL,b,c)
    point("Night Call",(a,b-.28,c))
    point("Repair",(a+CELL,b-.48,c))
    r.mesh.box(ink,(a+1.1,b,c+2.73),(4.17,.76,.75))
    sign("NIGHT CALL    +    REPAIR",(a+1.1,b-.396,c+2.73),N,3.85,.28,mint)


def actors(r, count):
    i = r.index
    # The Karst route sockets have a different footprint from the atlas.
    # Place the guards on the two continuous upper perimeter lanes.
    if r.dam:
        guards = [(-15,13.24),(15,13.24)]
        perches = [(-9,-13.35),(8,-13.35)] if i==1 else [(2,-3),(-20.98,-7)]
    else:
        if not i:
            marker(r.name,'player',(*r.nearest(5,1)[:2],r.h+.93))
            target = r.nearest(5,8)
            marker(r.name,'core',(*target[:2],r.h+.966),(1.71,1.71,1.93))
        if i==4:
            target = r.nearest(5,8)
            marker(r.name,'exit',(*target[:2],r.h+.58),(2.4,2.4,1.3))
        if i in (0,4):
            x,y,z=target
            for j in range(16):
                a,b=tau*j/16,tau*(j+1)/16
                r.mesh.tube(amber if not i else mint,(x+1.08*cos(a),y+1.08*sin(a),z+.026),
                            (x+1.08*cos(b),y+1.08*sin(b),z+.026),.05,n=6)
        for e in r.data['enemies']:
            r.taken.add((e['x'],e['y']))
        guards = []
        for x,y in ([(6,7)] if i<3 else [(3,7),(7,6)]):
            a,b,_ = r.nearest(x,y,True)
            guards.append((a-r.x,b-r.y))
    for u,v in guards:
        marker(r.name,'warden',(r.x+u,r.y+v,r.h+.935))
    for j,e in enumerate(r.data['enemies']):
        if r.dam:
            u,v = perches[j]
            x,y = r.x+u,r.y+v
        else:
            x,y,_ = r.cell(e['x'],e['y'])
        h = 2.08 if e['type']=='Ragwing' else .015
        point(f"Roost {count}",(x,y,r.h+h),breed=e['type'],room=r.name)
        count+=1
    return count


def connect(a,b,d):
    # Attach each edge with a walkable bridge. A closed exit spans the
    # entire throat. The next encounter starts beyond the far end.
    m = a.mesh
    rev = (-d[0],-d[1])
    p,q = a.at(d), b.at(rev)
    u,v = d
    length = hypot(q[0]-p[0],q[1]-p[1])
    assert length >= 6 and abs(q[2]-p[2])/length < .55
    center,size,rot = ramp("Crossing",p,q,4.45)
    m.box(iron,center,size,rot)
    for s in (-1,1):
        start,end = a.at(d,2.16*s),b.at(rev,-2.16*s)
        handrail(m,start,end,6,1.25)
        m.tube(accent,start,end,.134,n=6)
        solid("Bridge rail",((start[0]+end[0])/2,(start[1]+end[1])/2,(p[2]+q[2])/2+1.3),
              (.14,length,abs(p[2]-q[2])+2.6) if v else (length,.14,abs(p[2]-q[2])+2.6))
        for k in range(15):
            t=(k+.5)/15
            h = p[2]+(q[2]-p[2])*t
            m.box(cream,(start[0]+u*t*length-v*s*.46,start[1]+v*t*length+u*s*.46,h+.018),
                  (.12,.21,.035) if v else (.21,.12,.035))
    if b.data['role']!='bonus':
        marker(a.name,'gate',a.at(d,0,-.34,1.67),(4.1,.35,3.34) if v else (.35,4.1,3.34))
        marker(b.name,'entry',b.at(rev,0,-.38,1.12),(4.65,1.34,2.8) if v else (1.34,4.65,2.8))


def skyline(rooms):
    # Coal stacks, suspended blocks and lit service windows beyond the playable edges.
    m=Mesh("The other bank")
    x0,x1=min(r.x-r.w for r in rooms), max(r.x+r.w for r in rooms)
    y0,y1=min(r.y-r.l for r in rooms), max(r.y+r.l for r in rooms)
    for d in (N,E,S,W):
        u,v=d
        for k in range(8):
            x=(x0+x1)/2+v*(k-3.5)*14+u*((x1-x0)/2+dice.uniform(13,35))
            y=(y0+y1)/2+u*(k-3.5)*14+v*((y1-y0)/2+dice.uniform(13,35))
            floor = dice.uniform(-9,2)
            top = floor+dice.randrange(5,17)
            m.loft(iron,[[(x+i*w,y+j*w,h) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]
                         for w,h in ((.57,floor-13),(5.61,floor-2.1),(5.47,floor))],False)
            m.box(brick if k%2 else iron,(x,y,(top+floor)/2),(8,7,top-floor))
            m.box(ink,(x,y,top),(8.44,7.47,.49))
            for j in range(3):
                for f in range(6):
                    if dice.random()>.25:
                        m.box(dice.choice([amber,night,ivory]),(x+v*(f-2.5)*1.12-u*4,y+u*(f-2.5)*.97-v*3.51,
                              top-1.47-j*1.88),(.09,.58,.87) if u else (.77,.09,.87))
            if k%3:
                h=top+dice.uniform(3,14)
                m.tube(iron,(x,y,top),(x,y,h),1.24,.64,n=10)
                m.tube(red,(x,y,h-1),(x,y,h),.72,n=10)
                m.tube(stop,(x,y,h),(x,y,h+.16),.24,n=8)
            for i in range(6):
                m.box(ink,(x+dice.uniform(-5,5),y+dice.uniform(-4,4),floor-dice.uniform(3,14)),(.6,.8,.66),(34,51,23))
    finish(m)



def gantry(r):
    # A traveling gate hoist, with the trolley parked over one channel.
    m = Mesh("Lift machinery")
    x,y,z = r.x,r.y-2.4,r.h
    for s in (-1,1):
        u=x+s*24.6
        for v in (-1,1):
            m.box(iron,(u,y+v*3,z-3.72),(1.4,1.46,24.4))
            m.tube(teal,(u,y+v*3,z+2.71),(u-s*5,y+v*1.4,z+8.42),.27,n=8)
        m.box(iron,(u,y,z+8.05),(2.51,8.75,.62))
        m.box(ink,(x,y+s*1.38,z+7.97),(53,.29,.38))
        m.box(gold,(x,y+s*1.38,z+9.45),(53,.38,.31))
        for i in range(28):
            a=x-26.25+i*1.875
            m.tube(gold,(a,y+s*1.38,z+8.16+1.21*(i%2)),
                   (a+1.875,y+s*1.38,z+9.37-1.21*(i%2)),.115,n=5)
    for i in range(-6,7):
        m.box(iron,(x+i*4,y,z+8),( .22,3.26,.19))
        m.box(ivory,(x+i*4,y,z+7.84),(1.24,.33,.097))
    cx = x+(8 if r.index==1 else -7.4)
    m.box(iron,(cx,y,z+9.66),(4.37,3.51,.45))
    m.box(teal,(cx,y,z+10.98),(3.76,3.17,2.19))
    for s in (-1,1):
        for i in range(-2,3):
            m.box(amber,(cx+.67*i,y+1.6*s,z+11.35),(.59,.08,.98))
        m.tube(ink,(cx+.4*s,y,z+9.5),(cx+.18*s,y,z+4.19),.049,n=6)
    m.box(ink,(cx,y,z+12.16),(4.19,3.76,.23))
    m.tube(stop,(cx,y,z+12.3),(cx,y,z+12.7),.15)
    m.tube(gold,(cx,y-.28,z+4.16),(cx,y+.28,z+4.16),.48,n=18)
    for j in range(10):
        def hook(k):
            return cx+.38*sin(k*.47),y,z+3.34+.39*cos(k*.47)
        m.tube(iron,hook(j),hook(j+1),.099,n=7)
    finish(m)


def sorting(r):
    # Pigeonholes follow the back wall of the sorting office. The pale
    # envelopes catch the same station light as the clock and labels.
    m = Mesh("Dispatch slots")
    d = N if r.index==1 else S
    for s in (-1,1):
        a=5.71*s
        r.band(d,a,-.4,1.49,5.76,.42,2.98,ink,True)
        for i in range(9):
            u=a+(i-4)*.61
            for j in range(5):
                h=.33+.49*j
                m.box(blue,r.at(d,u,-.64,h),(.557,.086,.414))
                if dice.random()<.57:
                    m.box(cream,r.at(d,u,-.705,h),(.42,.035,.197),(8,dice.uniform(-9,9),0))
                m.box(iron,r.at(d,u,-.76,h-.12),(.59,.145,.164))
                m.box(gold,r.at(d,u,-.841,h-.12),(.174,.022,.076))
        sign('INLAND' if s<0 else 'OVERSEAS',r.at(d,a,-.622,2.67),d,3.61,.27)
    for i in range(6):
        a=r.x-7.2+i*2.86
        b=r.y+3.68
        c=r.h+4.76+.14*(i%2)
        m.tube(ink,(a,b,c+.63),(a,b,r.h+6.04),.062,n=7)
        m.tube(cream,(a,b,c-.54),(a,b,c+.49),.51,.38,n=9)
        m.tube(iron,(a,b,c+.49),(a,b,c+.75),.38,.12,n=9)
        m.tube(red,(a,b,c-.39),(a,b,c-.17),.514,.48,n=9)
        m.box(ink,(a,b-.462,c+.17),(.23,.064,.26))
    m.box(iron,(r.x,r.y+3.68,r.h+6.04),(20.2,.38,.36))
    finish(m)


def stencil(r):
    # Use a high number on the solid wall to identify the bay from across
    # the room, even when the doorway is around a blind corner.
    d=next((v for v in (N,W,S,E) if v not in r.links),None)
    if not d or r.dam or not r.inside or r.index==5:
        return
    r.band(d,0,-.45,4.97,7.96,.16,1.48,ink)
    for s in (-1,1):
        r.band(d,s*3.88,-.55,4.97,.145,.056,1.43,accent)
    sign('%02d    %s' % (r.index+1,r.name.upper()),r.at(d,0,-.553,4.93),d,7.02,.68,cream)


def regenerator(r):
    # Return pipes descend from the roof and bend over the partition.
    m=Mesh("Heat exchanger")
    for s in (-1,1):
        u=r.x+3.24*s
        for k in range(3):
            h=r.h+4.89+.58*k
            m.tube(oxide,(u,r.y-10,h),(u,r.y+10,h),.24,n=12)
            for j in (-8,-4,0,4,8):
                m.tube(zinc,(u,r.y+j,h),(u,r.y+j+.12,h),.278,n=14)
        for j in range(-4,5):
            m.box(iron,(u,r.y+j*2,r.h+6.47),(.18,.18,1.01))
    finish(m)


def landmark(r):
    m,x,y,z=r.mesh,r.x,r.y,r.h
    if r.inside:
        roof(r)
        stencil(r)
    if r.index==5:
        service(r)
        return
    if slug=='night-mail':
        if not r.inside:
            mail(r)
        else:
            sorting(r)
        if r.index==3:
            # Contacts of the moving Electric run on this overhead bridge.
            point("High line",(x,y,z+9.22))
            m.box(iron,(x,y,z+8.84),(162,3.76,.45))
            for s in (-1,1):
                m.box(zinc,(x,y+s*.78,z+9.14),(162,.13,.16))
                for k in range(-4,5):
                    m.box(ink,(x+k*18,y+s*1.82,z+11.56),(.16,.17,5.56))
            m.box(ink,(x,y,z+14.28),(162,.07,.07))
            for k in range(-4,5):
                m.box(iron,(x+k*18,y,z+14.36),(.14,4,.14))
                if abs(k)>=3:
                    m.box(iron,(x+k*18,y,-5),(1.17,2.31,32))
    elif slug=='kiln-row':
        if r.inside:
            foundry(r)
            if r.index==2:
                regenerator(r)
        for side in (-1,1):
            a,b=x+side*8,y+12.4
            if r.index in (0,4) or (r.index==3 and side==1):
                m.tube(brick,(a,b,z-13),(a,b,z+16),2.03,1.26,n=18)
                for k in range(5):
                    m.tube(ink,(a,b,z+5+k*2),(a,b,z+5.27+k*2),1.84,n=16)
                m.tube(amber,(a,b,z+15.92),(a,b,z+16.21),1.25,n=18)
    else:
        if r.dam:
            gantry(r)
            # Overhead flood controls and suspended cables along the dam.
            for s in (-1,1):
                u=x+s*14
                for v in (-1,1):
                    m.box(teal,(u,y+v*16.32,z+1.6),(1.27,.58,9.11))
                line(m,(u,y-16,z+6),(u,y+16,z+6),1.61,.061)
            for a in (-8,8):
                r.band(N,a,.12,2.73,7,.38,6.28,iron)
                dial(r,N,a,2.77,2.46)
        else:
            for s in (-1,1):
                a=x+s*6.79
                m.tube(teal,(a,y-10,z+5.44),(a,y+10,z+5.44),.74,n=24)
                for k in range(-3,4):
                    m.tube(zinc,(a,y+k*3,z+5.44),(a,y+k*3+.16,z+5.44),.81,n=20)
                r.band(N,6.79*s,0,2.72,2.88,.53,5.46,iron)
                dial(r,N,6.79*s,3.69,1.28)
    if not r.inside and not r.dam:
        for s in (-1,1):
            for d in (S,N):
                a,b=r.at(d,s*7.6*d[1],0,0),r.at(d,s*7.6*d[1],0,6.59)
                m.tube(iron,a,b,.092,n=7)
                m.tube(cream,(b[0],b[1],b[2]-.48),b,.115,n=7)
            line(m,r.at(S,-s*7.6,0,6.23),r.at(N,s*7.6,0,6.23),1.36,.031)


def build():
    graph = json.loads(subprocess.check_output([str(executable),'--seed',str(seed),'--json',
                                                '--profile',str(HERE/'districts.json')]))
    assert graph['version']==2 and graph['critical_path']==list(range(5)) and len(graph['rooms'])==6
    rooms = [Room(data,names[i],heights[i],slug=='saltworks' and i in (1,2))
             for i,data in enumerate(graph['rooms'])]
    # Each row and column accommodates its widest room. Portals are
    # aligned even where an atlas cell expands to a 48 x 32 metre dam.
    for axis,extent in (('x','w'),('y','l')):
        sizes = defaultdict(float)
        for r in rooms:
            k = r.data[axis]
            sizes[k]=max(sizes[k],getattr(r,extent))
        coords = {min(sizes):0}
        for k in range(min(sizes)+1,max(sizes)+1):
            coords[k]=coords[k-1]+8+sizes[k-1]+sizes[k]
        for r in rooms:
            setattr(r,axis,coords[r.data[axis]]-coords[0])
    for link in graph['links']:
        a,b=rooms[link['a']],rooms[link['b']]
        d=tuple(b.data[k]-a.data[k] for k in ('x','y'))
        rev=(-d[0],-d[1])
        a.links[d]=link['kind']
        b.links[rev]='back'
        if link['kind']=='branch':
            b.h=a.h
        connect(a,b,d)
    point("District",(0,0,0),district=slug,seed=str(seed))
    count=0
    for r in rooms:
        if r.dam:
            assert set(r.links)=={N,S}, "Karst requires two opposite crest doors"
            hydro(r,r.index-1)
        else:
            block(r.mesh,cement,(r.x,r.y,r.h-.44),(2*r.w,2*r.l,.88))
            for u in (-1,1):
                for v in (-1,1):
                    r.mesh.box(iron,(r.x+u*8.8,r.y+v*8.8,r.h-12),(1.76,2.76,23))
            for j in range(-4,5):
                r.mesh.box(iron,(r.x+j*CELL,r.y,r.h+.002),(.038,20,.004))
            cover(r)
        for d in (N,E,S,W):
            wall(r,d)
        landmark(r)
        if r.index!=5:
            count=actors(r,count)
        finish(r.mesh)
        print(r.name,r.x,r.y,r.h,r.links)
    assert count==9
    skyline(rooms)
    if kit:
        for s in list(bpy.data.scenes):
            if s!=bpy.context.scene:
                bpy.data.scenes.remove(s)
    bpy.ops.object.select_all(action='DESELECT')
    letters = [ob for ob in bpy.context.scene.objects if ob.type=='FONT']
    for ob in letters:
        ob.select_set(True)
    bpy.context.view_layer.objects.active=letters[0]
    bpy.ops.object.convert(target='MESH')
    write_map(HERE.parent/'assets/maps'/f'{slug}.glb')


if __name__ == '__main__':
    slug, planner, source = sys.argv[sys.argv.index('--')+1:]
    executable = Path(planner).resolve()
    seed, route, heights = CUTS[slug]
    names = (*route,'Night Call')
    heights = (*heights,0)
    dice = Random(seed)
    accent, roofs = {'saltworks':(teal,{3,5}), 'kiln-row':(oxide,{0,1,2,3,5}),
                     'night-mail':(blue,{1,2,5})}[slug]
    kit = hydro_kit(Path(source).resolve(),seed) if slug=='saltworks' else None
    build()
