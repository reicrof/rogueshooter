"""Original mesh kit for the Fieldwork comic scene. Blender X right, Y away, Z up."""
import sys
from math import sin, cos, tau, radians
from pathlib import Path
from random import Random
import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export import export
from meshkit import Mesh, colors, paint

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Use a fresh background Blender session")
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(728)
black = paint('Ink', '14132a')
iron = paint('Blue enamel', '30456a', .45, .35)
tin = paint('Brushed steel', '91b1cd', .67, .42)
red = paint('Signal red', 'f43726', .12, .31)
rust = paint('Oxide', 'a33237')
cream = paint('Bone', 'fff0c2')
gold = paint('Chrome yellow', 'ffb51b', .25, .29)
light = paint('Running lights', 'ffed67', 0, .12)
jade = paint('Viridian', '029b89')
aqua = paint('Painted teal', '2ed8d3', .2, .34)
sand = paint('Sand', 'ffbd72')
rock = paint('Sandstone', 'ee7950')
road = paint('Asphalt', '685d78')
dust = paint('Dust', 'e9945c')
blue = paint('Blue glass', '366392', .2, .35)
sage = paint('Sage', '9abb4e')


# Courier bruiser. The head and both spring-loaded gloves have separate pivots.
body = Mesh('Courier')
for s in (-1,1):
    x = s*.405
    body.tube(iron,(s*.204,0,.88),(x,-.04,.48),.134)
    for i in range(3):
        k = .14*i
        body.tube(tin,(s*(.236+k*.21),0,.794-k*.40),(s*(.252+k*.21),0,.76-k*.40),.149)
    body.solid(black,(x,-.11,.097),(.51,.73,.194),.43,.42,(0,0,s*14))
    body.solid(iron,(x,-.11,.207),(.475,.674,.226),.65,.54,(0,0,s*14))
    body.solid(red,(x,-.005,.376),(.416,.447,.37),.35,.7,(0,s*7,0))
    body.solid(cream,(x,-.018,.343),(.422,.454,.069),.22,.7,(0,s*7,0))
    body.tube(black,(x,-.143,.519),(x,-.24,.519),.159)
    body.tube(tin,(x,-.235,.519),(x,-.263,.519),.113)
    body.tube(iron,(x,-.258,.519),(x,-.278,.519),.076,n=6,smooth=False)
    body.box(cream,(x,-.285,.52),(.1,.009,.027),(0,40,0))
    body.tube(iron,(0,0,1.286),(s*.72,.017,1.26),.19)
    body.tube(black,(s*.64,.025,1.26),(s*.814,.026,.95),.13)
    body.solid(red,(s*.602,.01,1.336),(.417,.54,.455),.66,.68,(0,-s*21,0))
    body.tube(cream,(s*.728,.003,1.27),(s*.748,.007,1.225),.245)
    body.tube(iron,(s*.746,.007,1.235),(s*.776,.007,1.155),.232)
body.solid(black,(0,0,.848),(.643,.48,.425),.54,.56)
for i in range(4):
    body.tube(iron,(0,0,.799+.085*i),(0,0,.842+.085*i),.326)
body.solid(gold,(0,-.325,.846),(.294,.112,.161),.46)
body.box(black,(0,-.384,.846),(.164,.016,.067))
body.solid(red,(0,0,1.261),(.99,.688,.518),.61,.48)
body.solid(rust,(0,0,1.105),(.832,.635,.235),.57,.54)
body.plate(cream,-.343,.02,[(-.39,1.374),(0,1.278),(.39,1.374),(.365,1.293),(0,1.18),(-.365,1.293)])
for r,y,k in [(.176,-.35,black),(.139,-.388,gold),(.109,-.404,iron)]:
    body.tube(k,(0,y+.071,1.266),(0,y,1.266),r,n=24)
body.plate(light,-.415,.01,[(-.018,1.348),(.061,1.348),(.016,1.282),(.068,1.282),
                           (-.05,1.174),(-.015,1.249),(-.064,1.249)])
body.solid(gold,(0,0,1.5),(1.04,.81,.188),.67,.52,(0,-5,0))
body.plate(gold,.28,.107,[(-.34,1.52),(-.98,1.70),(-1.51,1.51),(-1.296,1.467),
                            (-1.444,1.29),(-.9,1.48),(-.34,1.36)])
body.finish()

for s,name in ((-1,'Left'),(1,'Right')):
    hand = Mesh(name)
    hand.tube(black,(0,0,0),(0,-.13,-.10),.16)
    hand.solid(red,(0,-.18,-.153),(.522,.64,.54),.68,.59,(21,0,s*7))
    hand.solid(iron,(0,-.34,-.25),(.478,.465,.487),.41,.42,(24,0,s*7))
    hand.solid(red,(0,-.454,-.143),(.465,.318,.265),.55,.47,(18,0,s*7))
    for i in range(3):
        hand.solid(black,(.137*(i-1),-.532,-.302),(.126,.178,.198),.32,.42,(27,0,s*7),12)
    hand.solid(rust,(-s*.208,-.411,-.269),(.221,.196,.232),.6,.58,(8,s*16,0),16)
    hand.tube(gold,(.224*s,-.23,-.158),(.275*s,-.23,-.158),.104)
    hand.tube(black,(.274*s,-.23,-.158),(.284*s,-.23,-.158),.055,n=6,smooth=False)
    hand.finish()

head = Mesh('Helmet', (0,0,1.54))
for s in (-1,1):
    # Bent receiver fins and ear cups.
    a=24*s
    head.solid(iron,(s*.39,.116,2.385),(.235,.19,.61),.45,.56,(8,a,0))
    head.solid(red,(s*.466,.091,2.589),(.22,.22,.321),.42,.49,(8,a,0))
    head.box(cream,(s*.456,-.020,2.567),(.208,.024,.056),(8,a,0))
    head.tube(black,(s*.458,0,1.84),(s*.605,0,1.84),.222,n=24)
    head.tube(gold,(s*.597,0,1.84),(s*.643,0,1.84),.177,n=24)
    head.tube(iron,(s*.64,0,1.84),(s*.661,0,1.84),.099,n=8)
head.solid(red,(0,.016,1.933),(1.132,.94,.837),.696,.63,n=40)
head.solid(rust,(0,-.19,1.849),(1.072,.655,.54),.72,.56,n=36)
head.solid(black,(0,-.239,1.88),(1.044,.661,.508),.78,.58,n=36)
head.solid(iron,(0,-.53,1.876),(.92,.104,.353),.97,.52,n=32)
head.solid(black,(0,-.549,1.861),(.886,.093,.291),.96,.49,n=32)
for s in (-1,1):
    head.plate(light,-.6,.027,[(s*.344,1.964),(s*.079,1.866),(s*.127,1.793),(s*.267,1.792),(s*.331,1.858)])
    head.box(cream,(s*.296,-.617,1.897),(.036,.011,.067),(0,28*s,0))
    for i in range(2):
        head.box(rust,(s*(.322+.048*i),-.537,1.71),(.026,.041,.066),(0,25,0))
head.solid(red,(0,-.373,2.116),(1.067,.478,.119),.70,.56,(3,0,0))
head.box(cream,(0,-.158,2.332),(.119,.456,.048),(7,0,0))
head.box(cream,(0,-.593,2.116),(.119,.05,.108))
head.finish()

# A service stop on a ridge. All lettering and stripes are geometry.
land = Mesh('Ridge')
land.box(sand,(0,8,-.216),(145,130,.4))
land.box(road,(.1,6,-.09),(5.07,86,.18))
for s in (-1,1):
    land.box(cream,(.1+s*2.27,6,.003),(.071,86,.005))
    for i in range(-6,32):
        land.box(cream if i%2 else rust,(.1+s*2.59,i*1.28,.076),(.33,1.279,.16))
for j in range(-5,14):
    land.box(gold,(.27,j*3.5,.003),(.117,1.82,.005))
for j in range(135):
    x,y = rng.uniform(-14,14),rng.uniform(-3,21)
    if abs(x)<2.8:
        continue
    h = rng.uniform(.045,.29)
    land.tube(dust if j%4 else rock,(x,y,-.05),(x+.023,y,h*.62),h,h*.65,n=5,smooth=False)
for j in range(35):
    x,y=rng.uniform(-2.11,2.17),rng.uniform(-4,16)
    land.box(black,(x,y,.001),(.012,rng.uniform(.11,.31),.002),(0,0,rng.uniform(-21,23)))
# Banded mesas and eroded spires, with silhouettes at multiple distances.
for j in range(36):
    a=tau*j/36
    r=rng.uniform(28,52)
    x,y=sin(a)*r,cos(a)*r
    h=rng.uniform(4,13)
    w=rng.uniform(2.7,8)
    for k in range(3):
        t=h*rng.uniform(.51,1.18)
        xx=x+(.7*k-1)*w
        rad=w*(1 if k==0 else .41)
        for p,q,b,e,m in [(0,.28,1.54,.81,dust),(.28,.77,.81,.69,rock),
                          (.77,.824,.69,.68,sand),(.824,.968,.68,.668,rock),(.968,1,.668,.58,dust)]:
            land.tube(m,(xx,y,p*t),(xx,y,q*t),rad*b,rad*e,n=8,smooth=False)
for x,y,h in [(-4,1.5,2.69),(-6,5,1.72),(4.5,13,3.5),(-4,16,3.3),(8,2,2.73),
              (13,8,3.4),(-8,-2,1.84),(6,-5,2.5),(-6,-8,3.2),(-8,9,4.2),(-4.8,10,2.5)]:
    r=h*.055
    land.solid(jade,(x,y,h*.5),(2*r,2*r,h),.89,1,n=10)
    for s in (-1,1):
        cz=h*(.39 if s==1 else .56)
        land.tube(jade,(x,y,cz),(x+s*3.13*r,y,cz),r*.72,n=10)
        land.solid(jade,(x+s*2.85*r,y,cz+1.31*r),(1.53*r,1.53*r,4.07*r),.99,1,n=10)
    for i in range(7):
        angle=tau*i/7
        land.tube(sage,(x,y,0),(x+.5*cos(angle),y+.5*sin(angle),rng.uniform(.25,.65)),.086,.004,n=4,smooth=False)
land.finish()

station=Mesh('Garage')
station.box(cream,(8,7,1.72),(8.4,5,3.55))
station.box(jade,(8,7,.565),(8.45,5.07,1.16))
station.box(red,(8,7,1.249),(8.5,5.1,.111))
station.box(iron,(8,6,3.444),(9.1,7.56,.32))
station.box(red,(8,6,3.646),(9.22,7.69,.367))
station.box(cream,(8,6,3.648),(9.26,7.71,.1))
for x in [4.27,8.53,11.62]:
    station.tube(red,(x,2.722,0),(x,2.722,3.34),.097)
    station.tube(cream,(x,2.722,.09),(x,2.722,.97),.133)
for x in [5.25,7.0,8.75,10.5]:
    station.box(iron,(x,4.416,1.891),(1.708,.13,1.7))
    station.box(blue,(x,4.333,1.891),(1.54,.05,1.55))
    station.box(tin,(x,4.298,2.17),(1.55,.044,.076))
    station.box(iron,(x,4.26,1.884),(.07,.06,1.65))
for x in [4.78,6.22]:
    station.solid(red,(x,2.11,.834),(.82,.622,1.66),.47)
    station.solid(cream,(x,2.11,1.43),(.85,.661,.763),.45)
    station.box(iron,(x,1.772,1.434),(.576,.061,.325))
    station.box(light,(x,1.734,1.443),(.43,.034,.123))
    station.tube(black,(x+.483,2.14,1.34),(x+.645,2.12,.622),.041)
    station.tube(black,(x+.645,2.12,.622),(x+.366,2,.45),.041)
# Roadside marquee with a bent arrow and dimensional letters.
station.tube(iron,(2.71,4.72,0),(2.71,4.72,4.81),.096)
sign_start=len(station.v)
for mat,y,w,h in ((iron,3.86,3.327,1.57),(cream,3.75,3.20,1.448),(red,3.64,3.048,1.324)):
    station.solid(mat,(3.8,y,4.615),(w,h,.18),.68,.48,(90,0,0))
station.plate(gold,3.46,.131,[(5.03,4.049),(3.39,4.009),(3.39,4.209),(2.38,3.842),
                                  (3.39,3.47),(3.39,3.67),(4.784,3.74)])
for i in range(7):
    station.tube(cream,(3.15+i*.251,3.43,3.837),(3.15+i*.251,3.361,3.837),.069,n=10)
# Narrow sign lettering, converted to opaque mesh on export.
anchor = Vector((3.8,3.6,4.61))
for i in range(sign_start,len(station.v)):
    station.v[i] = (station.v[i]-anchor)*.773 + Vector((2.71,4.45,4.655))
font = bpy.data.curves.new('GAS', 'FONT')
font.body, font.size, font.extrude = 'GAS', .842, .022
font.align_x, font.align_y = 'CENTER','CENTER'
font.shear, font.offset, font.resolution_u = .162,.018,6
font.materials.append(colors[light])
ob = bpy.data.objects.new('GAS',font)
bpy.context.collection.objects.link(ob)
bpy.context.view_layer.objects.active=ob
ob.select_set(True)
ob.location=(2.663,4.369,4.684)
ob.rotation_euler.x=radians(90)
bpy.ops.object.convert(target='MESH')
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
garage=station.finish()
garage.select_set(True)
bpy.context.view_layer.objects.active=garage
bpy.ops.object.join()
garage.name='Garage'

yard=Mesh('Yard')
for x,y,l in [(-3.56,-.19,0),(-3.9,1.03,0),(-3.6,-.1,.944),
              (3.85,-.566,0),(3.95,-2,0),(-5.52,8,0),(-3.85,-6,0)]:
    yard.box(dust,(x,y,l+.46),(1.13,1.021,.92))
    for k in (-1,1):
        yard.box(rust,(x+k*.411,y,l+.456),(.12,1.08,.957))
        yard.box(sand,(x,y,l+.43+k*.359),(1.183,1.094,.111))
    yard.box(rock,(x,y-.565,l+.449),(.97,.067,.126),(0,-34,0))
    yard.box(rock,(x+.596,y,l+.449),(.059,1,.125),(35,0,0))
    for s in (-1,1):
        yard.box(iron,(x+s*.579,y-.232,l+.651),(.048,.38,.173))
        yard.box(cream,(x+s*.612,y-.232,l+.651),(.022,.31,.116))
        for i in range(4):
            yard.box(black,(x+s*.627,y-.35+i*.036,l+.651),(.014,.018,.091))
for x,y in [(-2.86,1.655),(-3.16,2.435),(3.49,1.45),(-2.65,2.7),(-4.5,-6)]:
    yard.tube(red,(x,y,0),(x,y,1.06),.351,n=24)
    for z in (.046,.295,.728,1.028):
        yard.tube(iron,(x,y,z-.026),(x,y,z+.026),.364,n=24)
    yard.tube(cream,(x,y,.364),(x,y,.66),.355,n=24)
for j in range(-2,6):
    x,y=-5.16,j*9+3.7
    yard.tube(rust,(x,y,-.04),(x,y,5.924),.113,n=8,smooth=False)
    yard.box(iron,(x,y,5.35),(2.96,.207,.186))
    for dx in (-1.26,-.6,1.26):
        yard.tube(iron,(x+dx,y,5.35),(x+dx,y,5.71),.087,n=8)
        if j==5:
            continue
        a=(x+dx,y,5.7)
        for k in range(1,10):
            b=(x+dx,y+k,5.7-.037*k*(9-k))
            yard.tube(black,a,b,.019,n=5)
            a=b
yard.finish()
export(sys.argv[sys.argv.index('--')+1])
