"""First-person rig. Run in a fresh background Blender session.
Measurements below are millimetres. X points right, Y down the bore, Z up.
All hand poses use the same cross sections so the joints stay sewn together.
"""
from pathlib import Path
from math import sin, cos, tau
import sys
import bpy
from mathutils import Vector

game = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(game.parent/'weapon-kit'/'art'))
from meshkit import Mesh, paint
from export import export

bpy.ops.wm.read_factory_settings(use_empty=True)
for key, rgb in [('wax','583333'),('suede','89503a'),('fold','352833'),('edge','a06846'),
                 ('thread','dfb780'),('canvas','3e545c'),('weft','4e6669'),('shade','283745'),
                 ('rubber','212330'),('reed','354650'),('shell','a63323')]:
    paint(key, rgb)
paint('brass','bc8751',.62,.52)
paint('steel','88939b',.68,.42)
paint('signal','ffce77',0,.082)

def finish(m):
    m.v = [v*.001 for v in m.v]
    return m.finish()

def shaped(fn, keys):
    m = fn('Rest')
    obj = finish(m)
    obj.shape_key_add(name='Basis')
    for name in keys:
        pose = fn(name)
        assert len(pose.v) == len(m.v)
        key = obj.shape_key_add(name=name)
        for pt, v in zip(key.data, pose.v):
            pt.co = v*.001
    return obj

# A tapered line of sections following a curved centreline. Using one sweep
# per digit avoids the intersecting balls at the knuckles in the old glove.
def sweep(m,material,points,radii,guide,n=14,flatten=1):
    rings=[]
    path=list(map(Vector,points))
    for i,(pt,r) in enumerate(zip(path,radii)):
        axis=(path[min(len(path)-1,i+1)]-path[max(0,i-1)]).normalized()
        lateral=axis.cross(Vector(guide)).normalized()
        normal=lateral.cross(axis)
        rings.append([pt+r*(flatten*normal*cos(tau*j/n)+lateral*sin(tau*j/n)) for j in range(n)])
    m.loft(material,rings)

def digit(m,pts,r,guide):
    a,b,c,d=map(Vector,pts)
    # Gradual taper at the two creases, rounded pads and a flattened fingertip.
    sections=[a,a.lerp(b,.48),a.lerp(b,.85),b,b.lerp(c,.22),b.lerp(c,.72),c,
              c.lerp(d,.25),c.lerp(d,.81),d,d+(d-c).normalized()*r*.43]
    radii=[1.08,1.07,.98,1.025,.96,.9,.916,.85,.81,.62,.23]
    sweep(m,'suede',sections,[r*x for x in radii],guide,14,.93)
    for left,right,s in [(a,b,1.05),(b,c,.95)]:
        sweep(m,'wax',[left.lerp(right,t) for t in [.56,.61,.68,.73]],
              [r*s*.96,r*s*1.018,r*s*1.02,r*s*.95],guide,14,.94)

def palm(m,rows,material):
    # cross sections in local XZ, sewn from the wrist out to the knuckles
    rings=[]
    for y,x,z,w,h,tilt in rows:
        rings.append([(x+w*cos(tau*j/24),y,z-h*sin(tau*j/24)+tilt*cos(tau*j/24)) for j in range(24)])
    m.loft(material,rings)

def right(key):
    m=Mesh('Grip')
    palm(m,[(-112,37,-46,34,33,0),(-82,35,-26,39,36,-6),(-65,33,-17,43,42,-9),
            (-49,33,-11,44,48,-11),(-29,44,-8,26,55,-6),(-5,49,-5,20,56,0),
            (15,46,1,17,51,2),(30,39,2,11,40,3)],'wax')
    # Heel, thumb web, then the thumb wrapping round the stock.
    m.solid('suede',(8,-49,12),(70,52,67),.79,.82,rot=(0,32,13),n=14)
    thumb=[(14,-59,18),(-24,-50,33),(-42,-25,39),(-45,12,38)]
    if key=='Open': thumb=[(14,-59,18),(-24,-60,34),(-52,-55,53),(-74,-30,63)]
    digit(m,thumb,18,(0,0,1))
    for j in range(4):
        z=36-j*26
        end=36-j*3
        pts=[(49,7,z),(39,39,z),(7,52,z-1),(-25,end,z-4)]
        if j==0 and key!='Fist':
            pts=[(49,10,36),(45,48,39),(31,78,40),(4,78,35)]
            if key=='Pull': pts=[(49,10,36),(41,46,38),(24,67,37),(2,59,30)]
        if key=='Open':
            pts=[(49,7,z),(50,48-j*3,z+3-j),(40,78-j*4,z+9-j*4),(28,100-j*5,z+13-j*6)]
        digit(m,pts,14.6-j*.68,(0,0,1))
    for i in range(3):
        m.solid('fold',(63,-7,19-i*24),(10,50,20),.7,.62,(0,0,-6),n=12)
    for i in range(8):
        m.tube('thread',(i*6-10,-72,19-i*2),(i*6-6,-72,18-i*2),.74,n=6)
    return m

def left(key):
    m=Mesh('Cradle')
    palm(m,[(-110,-42,-65,32,31,0),(-89,-36,-61,37,33,-2),(-70,-25,-56,46,32,-6),
            (-52,-16,-52,50,29,-9),(-28,-8,-51,54,26,-5),(4,-5,-50,55,22,1),
            (30,-6,-48,53,18,4),(55,-7,-43,44,15,0),(64,-8,-41,28,11,0)],'wax')
    m.solid('suede',(-45,-19,-39),(43,110,55),.86,.89,rot=(16,11,6),n=16)
    for j in range(4):
        y=47-j*26
        pts=[(16,y,-48),(43,y,-30),(53,y,1),(43,y+2,24-j*4)]
        if key=='Open':
            pts=[(16,y,-48),(52,y+4,-42),(78,y+8-j*5,-31),(95-j*4,y+14-j*8,-20)]
        if key=='Pinch':
            pts=[(16,y,-48),(33,y,-30),(31,y+1,-8),(15,y+3,6-j*5)]
        digit(m,pts,14.8-.72*j,(0,1,0))
    thumb=[(-44,-46,-41),(-58,-14,-12),(-58,16,9),(-54,48,16)]
    if key=='Open': thumb=[(-44,-46,-41),(-71,-20,-17),(-83,12,-11),(-91,42,-10)]
    if key=='Pinch': thumb=[(-44,-46,-41),(-39,-14,-9),(-24,10,10),(-15,36,13)]
    digit(m,thumb,17,(1,0,-.32))
    for i in range(8):
        m.tube('thread',(-63,-47+i*8,-43+i*1.3),(-63,-43+i*8,-42+i*1.3),.79,n=6)
    return m

shaped(right,['Open','Pull','Fist'])
shaped(left,['Open','Pinch'])

# Folds travel around the arm at different slopes. The shorter stitched cuff
# and strap are rigid, even when the elbow bends.
m=Mesh('Sleeve')
rows=[(11,48),(34,55),(49,59),(57,57),(68,52),(92,67),(106,68),(119,63),(141,73),
      (153,73),(170,68),(198,76),(228,78),(254,75),(262,71),(286,81),(302,82),(319,78),(347,65)]
rings=[]
for i,(y,r) in enumerate(rows):
    ring=[]
    for j in range(32):
        a=tau*j/32
        radius=r*(1+.03*sin(3*a+y*.025)+.031*cos(5*a-y*.01))
        offset=(11*sin(a+i*.23)+6*cos(2*a-i*.12))*min(1,y/83)
        ring.append((radius*cos(a),y+offset,-radius*sin(a)*.88))
    rings.append(ring)
m.loft('canvas',rings)
for j in (2,18):
    for i in range(2,len(rows)-1):
        m.tube('weft',rings[i][j],rings[i+1][j],1.8,n=7)
def band(a,b,r,end,col):
    m.tube(col,(0,a,0),(0,b,0),r,end,n=30)
band(-12,20,39,49,'fold')
band(-6,-1,42,46,'wax')
band(0,34,48,56,'wax')
band(3,5,49.6,50.2,'edge')
band(29,31,55.7,56,'edge')
band(34,40,55,58,'shade')
m.solid('fold',(0,17,52),(61,26,8),.57,.41,n=12)
m.solid('brass',(7,17,57),(28,25,4),.36,.33,n=12)
m.box('wax',(7,17,59.1),(22,19,1))
m.tube('brass',(7,17,60),(21,17,60),1.4,n=7)
for j in range(20):
    a=tau*j/20
    for y,r in [(7,50.4),(26,54.7)]:
        m.tube('thread',(r*cos(a),y,r*sin(a)),(r*cos(a+.126),y,r*sin(a+.126)),.64,n=6)
finish(m)
m=Mesh('Upper')
m.tube('canvas',(0,-12,0),(0,340,0),76,102,n=20)
finish(m)
m=Mesh('Load')
m.tube('shell',(0,0,0),(0,76,0),15,n=20)
m.tube('brass',(0,-5,0),(0,18,0),15.8,n=20)
m.tube('steel',(0,-6,0),(0,-5,0),6,n=12)
finish(m)
# Carrier for the loose brass on the outside of the station revolver.
# Its radial scale follows the cylinder as the weapon grows.
m=Mesh('Carrier')
m.tube('steel',(0,-12,0),(0,-2,0),68,n=32)
m.tube('fold',(0,-16,0),(0,-11,0),62,n=32)
m.tube('brass',(0,-20,0),(0,-15,0),33,n=24)
m.tube('rubber',(0,-58,0),(0,-18,0),24,n=24)
m.tube('steel',(0,-61,0),(0,-55,0),26,n=24)
finish(m)
m=Mesh('Flash')
m.tube('signal',(0,0,0),(0,135,0),26,2,n=7)
for i in range(6):
    a=i*tau/6
    m.tube('signal',(0,17,0),(53*cos(a),40+24*(i%2),53*sin(a)),12,.4,n=4)
finish(m)
# Slot 5 uses a closer fit without affecting any of the original hand poses.
sys.path.insert(0, str(game/'art'))
from courier_gloves import add_gloves
add_gloves(shaped)
export(game/'assets/gloves.glb')
