"""Build a standalone Relay map with metre-scaled scenery and separate physics proxies.

Blender metres: the player looks along +Y. Fieldwork imports it as -Z.
The railcar is local to its wheel contacts and travels along X at runtime.
"""
from math import cos, sin, tau, atan2, degrees, hypot
import json, struct
from pathlib import Path
from random import Random
import sys
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'weapon-kit/art'))
from meshkit import Mesh, paint
from export import export

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Use a fresh background Blender session")
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(1219)
coal = paint('Creosote', '272336')
iron = paint('Girder', '484657', .66, .53)
zinc = paint('Galvanized', '999ba1', .74, .38)
teal = paint('Rail enamel', '55807f', .25, .6)
red = paint('Vermilion', 'c44d3b', .18, .61)
cream = paint('Bone', 'e4ca9e')
cement = paint('Formwork', '968481')
brick = paint('Brick', '88514b')
night = paint('Unlit pane', '3a4058', .5, .36)
ivory = paint('Fluorescent', 'fff2ca', 0, .082)
amber = paint('Tungsten', 'ffcc79', 0, .083)
stop = paint('Signal', 'ff372c', 0, .07)

def finish(m):
    # Local metre coordinates keep enamel chips attached to the moving train.
    obj = m.finish()
    data = obj.data
    paper = data.uv_layers.new(name='Paper').data
    for face in data.polygons:
        axis = max(range(3), key=lambda i: abs(face.normal[i]))
        a, b = ((1,2),(0,2),(0,1))[axis]
        for j in face.loop_indices:
            p = data.vertices[data.loops[j].vertex_index].co
            paper[j].uv = p[a], p[b]

    return obj

def line(m, a, b, sag, radius=.022, mat=coal):
    x,y,z = a
    u,v,w = b
    last = a
    for k in range(1,15):
        t = k/14
        pt = (x+(u-x)*t,y+(v-y)*t,z+(w-z)*t-4*t*(1-t)*sag)
        m.tube(mat,last,pt,radius,n=5)
        last = pt

def handrail(m, a, b, n, height=1.04):
    x,y,z = a
    u,v,w = b
    for i in range(n+1):
        t = i/n
        m.box(iron,(x+(u-x)*t,y+(v-y)*t,z+(w-z)*t+height/2),(.053,.053,height))
    for h in [height*.52,height]:
        m.tube(iron,(x,y,z+h),(u,v,w+h),.028,n=6)

def lamp(m, x, y, z, side):
    m.tube(iron,(x,y,z),(x,y,z+3.87),.071,.038,n=9)
    m.tube(iron,(x,y,z+3.85),(x+.71*side,y,z+4.03),.042,n=8)
    m.tube(teal,(x,y,z),(x,y,z+.56),.132,.102,n=10)
    m.solid(coal,(x+.79*side,y,z+4.01),(.61,.29,.132),.64)
    m.box(ivory,(x+.79*side,y,z+3.926),(.49,.23,.071))

def signal(m, x,y,z):
    m.tube(iron,(x,y,z-.45),(x,y,z+2.94),.064,n=9)
    m.box(coal,(x,y,z+2.35),(.437,.23,1.16))
    for i in range(3):
        h=z+2+i*.35
        m.tube(iron,(x,y-.1,h),(x,y-.21,h),.155,n=16)
        m.tube(stop if i==2 else night,(x,y-.206,h),(x,y-.23,h),.123,n=20)
        m.box(coal,(x,y-.24,h+.138),(.322,.41,.034),(8,0,0))
    m.box(cream,(x,y,z+1.371),(.161,.162,.44))
    m.box(red,(x,y,z+1.371),(.169,.169,.18))

def platform():
    m = Mesh("Platform")
    # The approach opens onto the apron at y=1.
    m.box(iron,(0,-6.5,-.336),(4.49,15,.51))
    for i in range(-20,26):
        y=i*.669
        m.box(cement,(0,y,-.062),(1.674,.653,.119))
        for side in [-1,1]:
            m.box(iron,(side*1.587,y,-.065),(1.162,.65,.114))
            m.box(coal,(side*.738,y+.17,-.001),(.094,.105,.008))
            if i%3==0:
                m.box(cream,(side*1.544,y,0),(.067,.514,.013))
    solid("Approach",(0,-6.5,-.245),(4.49,15,.49))
    solid("End stop",(0,-13.84,.89),(4.45,.32,1.79))
    m.box(red,(0,-13.83,.61),(4.47,.32,1.26))
    for side in [-1,1]:
        m.box(zinc,(side*.92,1.69,-.018),(.139,31.34,.086))
        m.box(red,(side*2.18,-6.5,-.135),(.161,15,.24))
        rail(m,(side*1.968,-14,0),(side*1.968,1,0))
    for y in [-11,-4]:
        m.box(cement,(0,y,-14.41),(2.76,1.34,27.68))
        m.box(iron,(0,y,-.817),(4.52,1.59,.57))
    # Cable trunk on the inbound side. Leave a clear walking lane on the right.
    block(m,teal,(-1.185,-4.19,.175),(1.166,.55,.35))
    m.box(iron,(-1.185,-4.19,.34),(1.194,.57,.048))
    for x in [-1.57,-.80]:
        m.box(zinc,(x,-4.19,.183),(.084,.564,.367))
        m.box(coal,(x,-4.478,.232),(.118,.036,.101))
        m.box(cream,(x,-4.5,.232),(.047,.017,.086))
    for x in [-1.3,-1.2,-1.1]:
        m.box(amber,(x,-4.47,.214),(.047,.015,.082),(0,-24,0))
    signal(m,-2.17,-.32,0)
    for i in range(-2,2):
        x,y=-2.24,6.1+i*9
        solid("Line mast",(x,y,2.38),(.19,.19,5.16))
        m.box(iron,(x,y,2.12),(.15,.14,5.81))
        m.box(zinc,(x,y,4.61),(.17,1.29,.08))
        m.box(iron,(x,y,4.53),(.14,1.35,.11))
        for side in (-1,1):
            m.tube(cream,(x,y+side*.49,4.58),(x,y+side*.49,4.885),.07,n=6)
        if i<1:
            for k in range(2):
                line(m,(x,y,4.95-k*.24),(x,y+9,4.95-k*.24),.59+.28*k,.017)
        m.box(red,(x,y,1.07),(.169,.17,.34))
    for y in (-11,1.8,11.38):
        lamp(m,2.2,y,0,-1)
        solid("Lamp",(2.2,y,1.88),(.18,.18,3.77))
    # Enamel number board bolted to the platform post.
    m.box(iron,(2.276,.68,1.34),(.138,.136,3.36))
    m.box(ivory,(2.276,.68,2.54),(.986,.145,.927))
    m.box(teal,(2.276,.676,2.54),(.938,.167,.875))
    m.box(ivory,(2.049,.58,2.54),(.078,.024,.556))
    m.box(ivory,(2.004,.579,2.767),(.154,.024,.071),(0,-31,0))
    for i in (-1,0,1):
        m.box(ivory,(2.417,.579,2.54+.241*i),(.314,.024,.071))
        if i:
            m.box(ivory,(2.417+.12*i,.579,2.54+.12*i),(.075,.024,.243))
    for x in (1.879,2.67):
        for h in (2.177,2.905):
            m.tube(zinc,(x,.59,h),(x,.557,h),.017,n=8)
    # The gangway leads to the dispatch tower. A pair of utility boxes
    # and a handset hang under the battered blue hood of the payphone.

    payphone(m)
    solid("Number board",(2.276,.68,1.5),(.16,.16,3.))
    finish(m)

def payphone(m, x=3.21, y=3.7, z=0):
    solid("Night call",(x,y,z+1.18),(.96,.78,2.36))
    m.box(iron,(x,y+.04,z+.73),(.28,.27,1.5))
    m.solid(teal,(x,y+.18,z+1.714),(.97,.24,1.226),.19)
    m.box(teal,(x,y-.09,z+2.283),(.979,.68,.12),(8,0,0))
    m.box(ivory,(x,y-.151,z+2.194),(.8,.079,.059))
    for s in [-1,1]:
        m.box(teal,(x+s*.443,y-.11,z+1.695),(.079,.433,1.117))
    m.box(iron,(x+.01,y-.01,z+1.623),(.487,.314,.737))
    m.box(zinc,(x+.01,y-.182,z+1.707),(.381,.048,.48))
    m.box(coal,(x+.01,y-.218,z+1.809),(.197,.044,.039))
    m.tube(red,(x-.201,y-.27,z+1.43),(x-.201,y-.27,z+1.853),.047)
    for h in (1.43,1.845):
        m.tube(red,(x-.201,y-.301,z+h),(x-.201,y-.17,z+h),.088)
    line(m,(x-.201,y-.27,z+1.392),(x+.127,y-.22,z+1.3),.53,.018)

def tower():
    m = Mesh("Dispatch")
    x,y = 7.87,9.06
    # A cantilevered booth on four piers, warm strip glazing on all sides.
    for u in [-1,1]:
        for v in [-1,1]:
            m.box(cement,(x+u*2.23,y+v*1.51,-11),(.54,.62,27.8))
    m.box(cement,(x,y,2.81),(8.26,5.97,.44))
    # Cut a real doorway in the near side at the top of the stairs. The
    # west and rear bays are open so the crew can watch both rail lines.
    block(m,teal,(7.05,6.755,3.564),(4.84,.21,1.07))
    block(m,teal,(7.87,11.352,3.564),(6.48,.21,1.07))
    block(m,teal,(4.725,y,3.564),(.19,4.66,1.07))
    block(m,teal,(11.012,y,3.564),(.19,4.66,1.07))
    block(m,iron,(x,y,5.967),(7.,5.18,.25))
    m.box(cement,(x,y,6.187),(7.75,5.82,.284))
    m.box(iron,(x,y,6.343),(7.81,5.89,.077))
    for u in (-1,1):
        m.box(iron,(x+u*3.171,y,4.147),(.257,4.807,.111))
        m.box(iron,(x+u*3.171,y,5.468),(.138,4.781,.096))
        for i in range(5):
            m.box(iron,(x+u*3.171,y+(i-2)*1.152,5.01),(.124,.068,1.78))
        m.box(amber,(x+u*3.167,y,5.687),(.124,4.605,.291))
    block(m,amber,(7.068,6.757,5.011),(4.813,.102,1.837))
    block(m,iron,(9.439,6.742,4.437),(.149,.247,2.833))
    m.box(iron,(7.071,6.727,4.171),(4.938,.327,.131))
    m.box(iron,(7.071,6.727,5.49),(4.936,.225,.044))
    m.box(iron,(7.87,11.363,4.133),(6.497,.289,.067))
    for i in range(9):
        xx=4.716+i*.791
        for yy in (6.742,11.363):
            if yy<7 and i>6: continue
            m.box(iron,(xx,yy,5.013),(.06,.241,1.858))
            m.box(iron,(xx,yy,3.54),(.035,.239,1.127))
    for i in range(3):
        m.box(ivory,(6.117,7.69+i*1.337,5.794),(2.413,.129,.081))
    for side in (-1,1):
        rail(m,(x+side*4.031,6.15,3.03),(x+side*4.031,11.97,3.03))
    rail(m,(3.839,11.97,3.03),(11.901,11.97,3.03))
    handrail(m,(3.839,6.15,3.03),(9.303,6.15,3.03),5)
    handrail(m,(11.68,4.49,3.03),(11.68,6.15,3.03),2)
    handrail(m,(10.043,4.467,3.03),(11.68,4.467,3.03),2)
    # The Load Desk. A relay diagram and bank of gauges seen from the door.
    block(m,teal,(6.84,7.336,3.546),(3.184,.874,1.023))
    block(m,iron,(6.84,7.023,4.668),(3.221,.207,1.393))
    m.box(coal,(6.84,7.14,4.666),(3.126,.058,1.274))
    m.box(cream,(6.84,7.45,4.068),(3.349,.959,.077))
    for i in range(3):
        for j in range(2):
            a,h=5.713+i*.386,4.429+j*.451
            m.tube(zinc,(a,7.138,h),(a,7.208,h),.165,n=22)
            m.tube(cream,(a,7.2,h),(a,7.226,h),.132,n=22)
            m.box(coal,(a,7.238,h),(.02,.02,.183),(0,i*74+j*11,0))
    for i in range(4):
        h=4.239+i*.271
        m.box(cream,(7.499,7.177,h),(1.44,.033,.019))
        for j in range(6):
            a=6.856+j*.26
            m.tube(rng.choice([red,amber,ivory]),(a,7.166,h),(a,7.211,h),.039,n=12)
            m.box(red if j%3==0 else iron,(5.8+i*.693,7.276+j*.086,4.142),(.397,.048,.07))
    m.tube(iron,(6.39,8.661,3.037),(6.39,8.661,3.631),.063)
    m.solid(teal,(6.39,8.661,3.64),(.599,.6,.102),.62)
    m.solid(teal,(6.39,8.923,3.995),(.599,.08,.7),.62)
    solid("Chair",(6.39,8.661,3.568),(.6,.59,1.07))
    kettle(m,7.493,7.749,4.113)
    # Dispatcher and a low control desk silhouetted in the window.
    m.box(coal,(x+.62,y-2.32,4.367),(2.74,.078,.39))
    m.solid(coal,(x+.36,y-2.376,4.645),(.526,.08,.643),.84)
    m.tube(coal,(x+.32,y-2.403,5.046),(x+.32,y-2.346,5.046),.158)
    m.box(coal,(x+.287,y-2.392,5.116),(.452,.081,.049))
    m.box(coal,(x-.45,y-2.401,4.731),(.584,.058,.382),(0,16,0))
    m.box(red,(x+1.031,y-2.439,3.64),(.65,.05,.421))
    for i in range(4):
        m.box(coal,(x-2.114,y-2.42,3.47+.11*i),(1.491,.04,.062))
    m.tube(iron,(x-1.24,y,6.35),(x-1.24,y,8.85),.066,.022)
    for i in range(3):
        m.box(iron,(x-1.24,y,7.963+i*.21),(1.12-.23*i,.03,.032))
    m.tube(iron,(x+2.62,y,6.17),(x+2.62,y,6.96),.055)
    m.tube(stop,(x+2.62,y,6.96),(x+2.62,y,7.16),.086)
    line(m,(x+3.67,y+1.76,6.26),(22,11,9.5),2.55,.027)
    solid("Observation deck",(x,y,2.81),(8.26,5.97,.44))
    for u in (-1,1):
        for v in (-1,1):
            solid("Dispatch pier",(x+u*2.23,y+v*1.51,1.34),(.54,.62,2.68))
    ramp("Dispatch steps",(4.756,5.244,-.181),(10.064,5.244,3.079),1.45)
    solid("Upper landing",(10.77,5.396,2.948),(1.92,1.69,.163))
    for i in range(16):
        m.box(iron,(5.29+.312*i,5.244,.1885*(i+1)),(.339,1.41,.124))
    m.box(iron,(10.77,5.396,2.948),(1.92,1.69,.163))
    for s in [-1,1]:
        v = 5.244+s*.68
        handrail(m,(5.143,v,.24),(9.996,v,3.077),6)
        m.tube(iron,(5.11,v,-.02),(10.07,v,2.904),.113,n=6)
    finish(m)

def highline():
    m = Mesh("Viaduct")
    # Thin concrete blades disappear into the inversion. Contact wire at 10.35m.
    m.box(iron,(0,29,4.96),(176,3.91,.385))
    m.box(cement,(0,29,4.533),(176,3.54,.577))
    for s in [-1,1]:
        handrail(m,(-88,29+s*1.89,5.14),(88,29+s*1.89,5.14),92,.797)
        m.box(zinc,(0,29+s*.78,5.195),(176,.118,.118))
    for x in range(-84,85,14):
        if abs(x)>10:
            m.box(cement,(x,29,-18),(1.12,2.81,44.92))
        m.box(iron,(x,29,4.13),(2.61,3.35,.321))
        m.box(iron,(x,30.77,8.04),(.111,.136,6.13))
        m.box(iron,(x,29.641,10.39),(.082,2.594,.093))
        m.tube(iron,(x,29,10.394),(x,30.76,11.029),.047,n=6)
        if x<84:
            line(m,(x,29,11.039),(x+14,29,11.039),.49,.035)
    m.box(coal,(0,29,10.347),(168,.046,.052))
    viaduct=finish(m)
    viaduct.location.z=5.1
    viaduct.location.y=-2
    far=viaduct.copy()
    bpy.context.collection.objects.link(far)
    far.location=(0,53,-1.8)

def last_electric():
    m = Mesh("Electric")
    m.solid(red,(0,0,2.02),(12.68,2.76,2.918),.157,.128,n=44)
    m.solid(iron,(0,0,3.448),(12.71,2.81,.396),.79,.137,n=40)
    m.box(coal,(0,0,.58),(12.65,2.31,.38))
    for s in [-1,1]:
        for x in [-4.7,-3.13,3.13,4.7]:
            m.tube(coal,(x,s*.661,.448),(x,s*.925,.448),.448,n=20)
            m.tube(iron,(x,s*.922,.448),(x,s*.99,.448),.247,n=16)
        m.box(cream,(0,s*1.38,1.507),(12.49,.046,.166))
        m.box(iron,(0,s*1.382,3.102),(12.36,.058,.071))
        for i in range(-5,6):
            x=i*1.107
            if abs(i)==4:
                m.box(coal,(x,s*1.395,1.839),(1.084,.028,2.402))
                m.box(red,(x,s*1.413,1.852),(.975,.021,2.36))
            m.box(iron,(x,s*1.429,2.367),(.963,.053,1.183))
            m.box(ivory if i%4==1 else amber,(x,s*1.466,2.369),(.831,.034,1.045))
            m.box(iron,(x,s*1.493,2.647),(.866,.022,.037))
            if i in (-3,-1,0,3):
                m.box(coal,(x,s*1.501,1.986),(.333,.031,.302))
                m.tube(coal,(x,s*1.489,2.207),(x,s*1.522,2.207),.124,n=10)
        m.box(coal,(s*6.341,0,2.432),(.18,2.34,1.17))
        for u in [-1,1]:
            m.box(amber,(s*6.441,u*.544,2.42),(.044,.951,.956))
            m.tube(ivory,(s*6.32,u*.874,1.316),(s*6.458,u*.874,1.316),.14)
            m.tube(iron,(s*6.22,u*.778,.73),(s*6.648,u*.778,.73),.169,n=10)
        m.box(iron,(s*3.09,0,3.707),(1.82,1.91,.29))
        for u in [-1,1]:
            m.tube(coal,(0,s*.46,3.692),(u*1.062,s*.46,4.394),.056,n=7)
            m.tube(coal,(u*1.062,s*.46,4.394),(0,s*.46,5.063),.056,n=7)
    m.box(iron,(0,0,5.073),(.19,1.61,.061))
    finish(m)

def district():
    m = Mesh("District")
    # Polygonal shelves, torn undersides and small clusters of flats.
    for x,y,z,size in [(-31,34,3,11),(34,56,9,13),(-59,-5,5,17),(9,-49,2,16),
                       (47,-22,0,18),(-19,-18,-2,10),(-29,75,2,12),(27,11,-3,11),(32,84,4,14),(4,108,1,18),(-40,52,0,15)]:
        outline=[]
        for j in range(17):
            a=tau*j/17
            r=rng.uniform(.79,1.1)*size
            outline.append((r*cos(a),r*.67*sin(a)))
        m.loft(iron,[[(x+px*s,y+py*s,z-h+rng.uniform(-d,d)) for px,py in outline]
                     for s,h,d in [(.19,.7*size,1.2),(.74,3,1),(.99,.43,.35),(1.,0,0)]],False)
        for i in range(3):
            w=size*.402
            cx=x+(i-1)*w*1.122
            h=rng.randint(1,4)
            m.box(brick if i!=1 else cement,(cx,y,z+h),(w,4,2*h))
            m.box(iron,(cx,y,z+2*h),(w+.2,4.21,.23))
            side=-1 if y>0 else 1
            for j in range(h):
                for k in range(4):
                    m.box(rng.choice([amber,night,night,night]),(cx+(k-1.5)*w*.226,y+side*2.016,z+1+j*2),(.64,.073,.868))
            if i==1:
                m.tube(iron,(cx,y,z),(cx,y,z+2*h+3.43),.079,.039,n=6)
                m.box(iron,(cx,y,z+2*h+2.91),(2.,.093,.081))
            if i==0:
                m.tube(brick,(cx,y,z),(cx,y,z+2*h+5),.62,.41,n=10)
                m.tube(iron,(cx,y,z+2*h+4.82),(cx,y,z+2*h+5.21),.49,n=10)
        for i in range(7):
            m.box(iron,(x+rng.uniform(-.65,.65)*size,y,z-rng.uniform(.6,1.)*size),(.41,.38,.53),(24,34,61))
    finish(m)

# Hidden convex proxies supply both collision and navigation. Link one unit
# cube so it costs a single vertex buffer regardless of the number of objects.
roles = {}
proxy = Mesh("Collider")
proxy.box(iron,(0,0,0),(1,1,1))
unit = proxy.finish()
bpy.context.collection.objects.unlink(unit)

def solid(name,at,size,rot=(0,0,0)):
    ob = bpy.data.objects.new(name,unit.data)
    bpy.context.collection.objects.link(ob)
    ob.location, ob.scale, ob.rotation_euler = at, size, rot
    roles[ob.name]=dict(collision="box",nav_source=True,render=False)

def ramp(name,a,b,width):
    x,y,z=a
    dx,dy,rise=[j-i for i,j in zip(a,b)]
    run=hypot(dx,dy)
    angle=atan2(rise,run)
    yaw=atan2(dy,dx)
    thick=.2
    center=(x+dx/2+.1*sin(angle)*cos(yaw),y+dy/2+.1*sin(angle)*sin(yaw),
            z+rise/2-.1*cos(angle))
    size=(hypot(run,rise),width,thick)
    solid(name,center,size,(0,-angle,yaw))
    return center,size,(0,-degrees(angle),degrees(yaw))

def rail(m,a,b):
    x,y,z=a
    dx,dy,dz=[j-i for i,j in zip(a,b)]
    assert dz==0 and (not dx or not dy)
    handrail(m,a,b,max(1,round(hypot(dx,dy)/1.78)),1.19)
    solid("Guard",(x+dx/2,y+dy/2,z+.89),(abs(dx)+.11,abs(dy)+.11,1.78))
    m.box(iron,(x+dx/2,y+dy/2,z+.103),(abs(dx)+.11,abs(dy)+.11,.205))

def block(m,mat,at,size):
    m.box(mat,at,size)
    solid(mat,at,size)

def marker(room,kind,at,size=(1,1,1)):
    ob=bpy.data.objects.new(room+" "+kind,None)
    bpy.context.collection.objects.link(ob)
    ob.location,ob.scale=at,size
    roles[ob.name]=dict(relay_room=room,relay_kind=kind)

def write_map(path):
    export(path)
    data=path.read_bytes()
    start=20+struct.unpack_from('<I',data,12)[0]
    doc=json.loads(data[20:start])
    # cgltf expects booleans. Blender 4.0 stores ID property booleans as ints.
    for n in doc["nodes"]:
        if n["name"] in roles:
            n["extras"]=roles.pop(n["name"])
    assert not roles,roles
    text=json.dumps(doc,separators=(',',':')).encode()
    text+=b' '*(-len(text)%4)
    path.write_bytes(struct.pack('<4sIIII',b'glTF',2,20+len(text)+len(data)-start,len(text),0x4e4f534a)
                     +text+data[start:])

def panes(m,x,y,z,count,width,side=False):
    for i in range(count):
        a=(i-(count-1)*.5)*width
        for mat,depth,w,h in [(iron,.15,width,1.69),
                               (rng.choice([ivory,amber,night,amber]),.176,width-.092,1.535)]:
            m.box(mat,(x if side else x+a,y+a if side else y,z),
                  (depth,w,h) if side else (w,depth,h))
    m.box(iron,(x,y,z+.316),(.198,width*count,.041) if side else (width*count,.198,.041))

def kettle(m,x,y,z):
    m.tube(red,(x,y,z),(x,y,z+.282),.142,.116,n=24)
    m.tube(iron,(x,y,z+.276),(x,y,z+.319),.138,.087,n=20)
    m.tube(coal,(x,y,z+.317),(x,y,z+.357),.039)
    m.tube(red,(x+.082,y,z+.11),(x+.278,y,z+.257),.06,.03,n=12)
    pts=[(x+.125*cos(k*tau/20),y,z+.23+.235*sin(k*tau/20)) for k in range(11)]
    for a,b in zip(pts,pts[1:]):
        m.tube(coal,a,b,.012,n=6)
    for dx in (-.325,.433):
        m.tube(cream,(x+dx,y-.1,z),(x+dx,y-.1,z+.131),.056,.064,n=18)
        m.tube(coal,(x+dx,y-.1,z+.13),(x+dx,y-.1,z+.135),.064,n=18)

def stores(m,x,y,z):
    block(m,red,(x,y,z+1.105),(1.319,.823,2.21))
    m.box(iron,(x-.116,y-.417,z+1.365),(.891,.062,1.348))
    for i in range(4):
        m.box(amber,(x-.116,y-.458,z+.903+i*.304),(.802,.031,.258))
        for j in range(3):
            m.box(cream,(x-.385+.268*j,y-.488,z+.871+i*.304),(.21,.062,.137))
    m.box(coal,(x-.129,y-.418,z+.372),(.791,.033,.29))
    m.box(zinc,(x+.472,y-.421,z+1.463),(.185,.082,.404))
    m.box(iron,(x+.472,y-.469,z+1.53),(.106,.016,.033))
    m.box(ivory,(x+.472,y-.472,z+1.372),(.103,.024,.065))

def canteen():
    m=Mesh('After Hours')
    block(m,brick,(-7.02,6,1.842),(6.04,.25,3.71))
    block(m,brick,(-9.9,11.1,1.842),(.26,10.1,3.71))
    block(m,brick,(-7.02,16.14,1.842),(6.04,.24,3.71))
    for y in [7.42,14.67]:
        block(m,teal,(-4.11,y,1.83),(.232,2.942,3.69))
        panes(m,-3.992,y,1.98,3,.866,True)
    for y in (5.87,6.13,16.019):
        panes(m,-7,y,1.966,7,.769)
    for x in (-10.04,-9.75):
        panes(m,x,11,1.944,11,.805,True)
    block(m,iron,(-7.05,11,3.777),(6.49,10.94,.252))
    m.box(teal,(-6.69,11,3.88),(7.21,10.89,.145))
    for y in [7.99,13.98]:
        m.box(cement,(-7.17,y,.394),(2.947,.983,.806))
        solid('Counter',(-7.17,y,.42875),(3.012,1.013,.8575))
        m.box(cream,(-7.17,y,.818),(3.012,1.013,.079))
        kettle(m,-7.07,y,.858)
        for s in [-1,1]:
            for x in (-8.09,-6.31):
                m.box(teal,(x,y+s*.758,.467),(.522,.52,.09))
                m.solid(teal,(x,y+s*.982,.744),(.541,.081,.58),.61)
                m.tube(iron,(x,y+s*.758,0),(x,y+s*.758,.461),.052)
                solid("Stool",(x,y+s*.758,.456),(.53,.54,.91))
        m.tube(iron,(-7.17,y,2.87),(-7.17,y,3.72),.021)
        m.tube(teal,(-7.17,y,2.621),(-7.17,y,2.882),.36,.086,n=24)
        m.tube(ivory,(-7.17,y,2.587),(-7.17,y,2.633),.309,n=24)
    # The long wall below the canteen windows has a tiled dado and tea shelf.
    for j in range(3):
        for i in range(31):
            m.box(teal if j < 2 else cream,(-9.753,6.31+i*.315,.175+.309*j),(.045,.301,.295))
    m.box(iron,(-9.673,11,.981),(.323,9.72,.091))
    for i in range(11):
        y=9.57+i*.255
        mat=(red,cream,teal,cream)[i%4]
        m.tube(mat,(-9.61,y,1.027),(-9.61,y,1.228),.082,n=12)
        m.tube(zinc,(-9.61,y,1.225),(-9.61,y,1.253),.086,n=12)
        m.box(cream if mat!=cream else red,(-9.529,y,1.124),(.014,.089,.082))
    for y in (8.42,13.57):
        m.box(iron,(-9.63,y,2.139),(.095,1.244,1.702))
        m.box(coal,(-9.57,y,2.139),(.052,1.125,1.574))
        m.box(cream,(-9.534,y,2.67),(.016,.729,.133))
        for j in range(5):
            w=.38+.174*sin(j*2.31)
            m.box(cream,(-9.535,y-.423+w/2,2.379-j*.206),(.014,w,.034))
            m.box(amber,(-9.535,y+.356,2.379-j*.206),(.014,.117,.043))
    stores(m,-5.12,5.393,0)
    m.tube(iron,(-8.38,12.3,3.9),(-8.38,12.3,5.511),.183)
    m.tube(iron,(-8.38,12.3,5.485),(-8.38,12.3,5.656),.349)
    finish(m)

def lever(m,x,y,z):
    m.box(cement,(x,y,z+.13),(1.18,.7,.26))
    solid("Points lever",(x,y,z+.603),(1.18,.697,1.21))
    m.tube(iron,(x,y-.16,z+.479),(x,y+.16,z+.479),.319,n=24)
    m.tube(coal,(x,y,z+.47),(x-.55,y,z+1.51),.065)
    m.tube(red,(x-.51,y,z+1.419),(x-.731,y,z+1.869),.106)
    for i in range(14):
        a=.417+i*.106
        m.box(zinc,(x+.593*cos(a),y-.093,z+.479+.593*sin(a)),(.084,.086,.114),(0,90-degrees(a),0))
    m.box(iron,(x+.412,y,z+.476),(.39,.56,.361))
    m.box(amber,(x+.412,y-.293,z+.476),(.21,.05,.185))

def door(m,y,z,h):
    for side in [-1,1]:
        x=side*7.
        block(m,cement,(x,y,z+h*.5),(10,.38,h))
        for s in [-1,1]:
            m.box(red,(x,y+s*.203,z+1.222),(10,.04,.281))
            panes(m,x,y+s*.203,z+2.768,9,.94)
        m.box(iron,(side*2.071,y,z+1.723),(.197,.89,3.47))
        for i in range(7):
            m.box(cream if i%2 else red,(side*2.071,y-.461,z+.27*i+.212),(.192,.024,.263))
    block(m,iron,(0,y,z+(h+3.221)*.5),(4,.494,h-3.221))
    m.box(amber,(0,y-.272,z+3.454),(2.085,.08,.113))
    m.box(coal,(0,y-.413,z+3.623),(2.516,.45,.121))

def station():
    m=Mesh('Platform 12')
    m.box(cement,(0,9.5,-.309),(24,17,.574))
    # One continuous collider along each gallery. Cross-decks run under
    # the rails, with no vertical collision face on the walking line.
    for side in (-1,1):
        solid("Side deck",(9*side,34.5,-.5),(6,67,1))
    solid("Apron",(0,11.5,-.5),(12,21,1))
    solid("Freight apron",(0,55,-.5),(12,26,1))
    for x in [-12,12]:
        rail(m,(x,1,0),(x,18,0))
        rail(m,(x,1,0),(1.99*(1 if x>0 else -1),1,0))
        for y in [3,10,16]:
            m.box(cement,(x*.89,y,-13.2),(1.7,1.736,25.96))
    for x in [-11,-4.27,4.28,11.5]:
        lamp(m,x,2.479,0,1 if x<0 else -1)
        solid("Apron lights",(x,2.479,1.94),(.21,.23,3.92))
    # Point mechanism beside the upgrade pickup.
    lever(m,3.37,15.87,0)
    signal(m,-3.486,17.344,0)
    solid("Cab signal",(-3.486,17.344,1.54),(.383,.29,3.1))
    for side in [-1,1]:
        for i in range(12):
            m.box(cream,(side*2.7,2.121+i*1.27,-.017),(.086,.804,.01))
    for i in range(4):
        m.box(cream,(3.389,13.73+i*.26,-.017),(1.36,.101,.014))
    door(m,18,0,5.24)
    finish(m)
    room='Platform 12'
    marker(room,'player',(0,-9.35,.93))
    marker(room,'gate',(0,18,1.62),(4.04,.404,3.27))
    marker(room,'core',(3.38,14.22,.967),(1.65,1.71,1.94))
    for x,y in [(-2.72,8.1),(2.97,12.)]:
        marker(room,'warden',(x,y,.933))

def generator(m,x,y,z):
    solid("Standby",(x,y,z+.59),(1.761,1.01,1.18))
    m.solid(teal,(x,y,z+.684),(1.646,.893,.966),.283,.21,n=24)
    for s in [-1,1]:
        m.tube(coal,(x-.516,y+s*.388,z+.267),(x-.516,y+s*.558,z+.267),.276,n=20)
        m.tube(iron,(x-.516,y+s*.54,z+.267),(x-.516,y+s*.577,z+.267),.121)
        m.box(iron,(x+s*.845,y,z+.58),(.064,.93,1.19))
    for i in range(5):
        m.box(iron,(x-.261,y-.45,z+.591+.092*i),(.694,.043,.049))
    m.tube(cream,(x+.396,y-.452,z+.855),(x+.396,y-.5,z+.855),.113,n=18)
    m.tube(coal,(x+.396,y-.452,z+.478),(x+.396,y-.53,z+.478),.116,n=18)
    m.tube(red,(x+.396,y-.53,z+.478),(x+.494,y-1.126,z+.041),.043)
    line(m,(x+.494,y-1.126,z+.041),(x+2.4,y-.34,z+.04),.018,.041,red)

def turbine(m,x,y):
    z=-2
    solid("Rotor",(x,y,z+1.281),(3.19,3.19,2.56))
    for mat,h,b,r1,r2 in [(iron,0,.36,1.88,1.88),(teal,.36,1.62,1.68,1.48),
                            (iron,1.62,1.78,1.59,1.59),(teal,1.78,2.18,1.48,.979),
                            (zinc,2.18,2.339,.943,.94),(coal,2.34,2.483,.85,.85),
                            (red,2.48,2.59,.718,.718)]:
        m.tube(mat,(x,y,z+h),(x,y,z+b),r1,r2,n=32)
    for i in range(20):
        a=tau*i/20
        u,v=cos(a),sin(a)
        m.tube(zinc,(x+1.53*u,y+1.53*v,z+1.708),(x+1.53*u,y+1.53*v,z+1.861),.044,n=6)
        m.box(iron,(x+1.593*u,y+1.593*v,z+.874),(.147,.051,1.08),(0,6,degrees(a)))
    m.tube(iron,(x,y,z+2.496),(x,y,4.988),.16,n=12)
    m.tube(cream,(x,y,.994),(x,y,1.39),.172,n=12)

def engine_room():
    m=Mesh("Turbine hall")
    # Two level outer galleries and a sunken floor connected at both ends.
    for y in (20,44):
        m.box(cement,(0,y,-.26),(24,4,.52))
    for side in (-1,1):
        x=side*9
        m.box(iron,(x,32,-1.3),(6,20,2.6))
        solid("Pit wall",(x,32,-1.79),(6,20,1.61))
        rail(m,(side*6.056,22,0),(side*6.056,42,0))
        block(m,brick,(side*12,32,2.51),(.375,28.07,5.79))
        for y in range(20,46,4):
            m.box(iron,(side*11.75,y,2.53),(.27,.331,5.145))
            panes(m,side*11.786,y+1.932,2.718,5,.709,True)
            m.box(teal,(side*11.763,y+1.966,.838),(.223,3.723,1.675))
        generator(m,x,30 if side>0 else 35,0)
        for y in [21,26,32,38,43]:
            m.box(iron,(0,y,4.95),(24,.414,.42))
            m.tube(iron,(side*11.576,y,3.341),(side*9.371,y,4.936),.139,n=6)
            m.box(coal,(side*3.68,y,4.581),(4.218,.335,.311))
            m.box(ivory,(side*3.68,y,4.373),(4.123,.321,.13))
    for x in [-7.4,7.4]:
        m.tube(red,(x,18,4.033),(x,46,4.033),.213,n=16)
        for y in range(20,46,2):
            m.tube(iron,(x,y,4.033),(x,y+.11,4.033),.263,n=16)
    m.box(iron,(0,32,5.33),(24.4,28.5,.252))
    for y in [22,28,34,40]:
        m.box(teal,(0,y,6.737),(24.4,6.624,.145),(-22,0,0))
        panes(m,0,y-3.027,6.638,24,.971)
    m.box(iron,*ramp('Down',(0,21.88,.04),(0,28.48,-2.16),12))
    m.box(iron,*ramp('Up',(0,35.52,-2.16),(0,42.12,.04),12))
    block(m,cement,(0,32,-2.26),(12,8,.52))
    turbine(m,-3.22,30.83)
    turbine(m,3.22,33.15)
    for side in [-1,1]:
        for i in range(5):
            m.box(cream,(side*1.01,30+i,-1.991),(.079,.697,.017))
    door(m,46,0,5.24)
    finish(m)
    room='Turbine Hall'
    marker(room,'entry',(0,19.04,1.78),(5.6,1.563,3.97))
    marker(room,'gate',(0,46,1.631),(4.03,.416,3.268))
    for p in [(-8.54,26,.94),(0,31.49,-1.06),(8.43,37,.942)]:
        marker(room,'warden',p)

def container(m,x,y,z,mat):
    block(m,mat,(x,y,z+1.273),(2.41,5.967,2.548))
    for side in [-1,1]:
        for i in range(15):
            m.box(mat,(x+1.214*side,y-2.66+i*.38,z+1.27),(.084,.179,2.215))
        for i in (-1,1):
            m.box(iron,(x+1.177*side,y+i*2.968,z+1.27),(.128,.108,2.57))
            m.box(zinc,(x+.51*side,y+i*3.01,z+1.27),(.058,.083,2.418))
            m.box(iron,(x+side*1.201,y,z+1.269+i*1.194),(.099,6,.115))
    m.box(cream,(x+.833,y-3.019,z+1.986),(.428,.032,.387))

def quay():
    m=Mesh("Freight quay")
    m.box(cement,(0,57,-.375),(24,22,.75))
    rail(m,(-12,68,0),(12,68,0))
    for side in [-1,1]:
        rail(m,(side*12,46,0),(side*12,68,0))
        for y in [49,57,65]:
            lamp(m,side*11.71,y,0,-side)
            m.box(cement,(side*10,y,-14.15),(2.94,2.33,27.27))
        for x in [-.84,.84]:
            m.box(zinc,(side*2.74+x,57,.013),(.13,21.97,.024))
        for i in range(18):
            m.box(cream,(side*1.272,46.55+i*1.182,.011),(.074,.627,.018))
    for x,y,c in [(-6,52,teal),(-8.673,52,red),(5.526,56,red),(-2.23,61,iron),(9.973,63,teal)]:
        container(m,x,y,0,c)
    container(m,-8.673,52,2.548,teal)
    # An overhead gantry, its trolley and a suspended ladle magnet.
    for x in [-10.676,10.676]:
        for y in [57.35,60.62]:
            block(m,red,(x,y,4.731),(.484,.642,9.49))
            m.box(iron,(x,y,.555),(.741,.86,1.135))
            m.tube(red,(x,y,6.31),(x*.732,y,9.436),.167,n=6)
    for y in [57.35,60.62]:
        m.box(red,(0,y,9.507),(23.14,.67,.965))
        m.box(iron,(0,y,10.048),(23.31,.73,.126))
        handrail(m,(-11.53,y,10.119),(11.53,y,10.119),15,.893)
        m.box(cream,(-6.317,y-.338,9.47),(1.87,.076,.458))
    m.box(iron,(2.3,58.94,10.232),(4.19,4.312,.396))
    m.box(teal,(2.3,58.94,11.42),(3.14,2.83,2.128))
    panes(m,2.3,57.498,11.437,4,.721)
    m.box(iron,(2.3,58.94,12.541),(3.646,3.28,.204))
    for j in range(3):
        a=tau*j/3
        m.tube(coal,(2.31+.89*cos(a),58.94+.89*sin(a),10.126),
               (2.31+1.144*cos(a),58.94+1.144*sin(a),5.46),.053,n=8)
    for h,mat,r in [(5.12,iron,1.56),(5.29,red,1.48),(5.46,iron,1.331)]:
        m.tube(mat,(2.31,58.94,h),(2.31,58.94,h+.174),r,n=32)
    signal(m,-4.27,65.47,0)
    generator(m,6.14,65.719,0)
    for side in [-1,1]:
        m.box(teal,(3.06,64.49+side*1.571,.021),(3.31,.164,.042))
        m.box(teal,(3.06+side*1.571,64.49,.021),(.164,3.31,.042))
    finish(m)
    room='Freight Quay'
    marker(room,'entry',(0,47.08,1.8),(5.824,1.69,4.137))
    marker(room,'exit',(3.06,64.49,.35),(3.24,3.24,2.86))
    for x,y in [(-2.79,54.52),(1.73,60.35),(7.58,62.32)]:
        marker(room,'warden',(x,y,.94))

def inspector():
    # The four thin limbs swing from local pivots. The encounter's hit boxes
    # stay on the standard warden skeleton, facing -Y in the source file.
    m=Mesh('Inspector')
    m.solid(coal,(0,0,.201),(.64,.447,.782),.25,.48)
    m.solid(iron,(0,0,-.024),(.763,.497,.48),.25,.63)
    m.box(coal,(0,0,.003),(.798,.543,.082))
    m.box(zinc,(0,-.276,.004),(.111,.02,.072))
    m.solid(red,(0,0,.587),(.522,.498,.116),.34)
    m.solid(coal,(0,0,.778),(.441,.424,.402),.69)
    m.box(amber,(0,-.211,.77),(.301,.039,.038))
    m.tube(iron,(0,0,.903),(0,0,1.04),.252,.308,n=16)
    m.tube(red,(0,0,.924),(0,0,.964),.274,n=16)
    m.solid(coal,(0,-.127,.894),(.58,.548,.047),.63)
    m.box(cream,(0,-.278,.994),(.058,.031,.06),(0,45,0))
    for s in [-1,1]:
        m.tube(iron,(s*.237,0,.495),(s*.516,0,.134),.128,.091)
        m.tube(red,(s*.346,0,.361),(s*.421,0,.254),.132,.128)
        m.tube(coal,(s*.511,0,.152),(s*.563,-.242,-.119),.088)
        m.solid(iron,(s*.562,-.21,-.134),(.167,.2,.21),.39)
        m.box(cream,(s*.114,-.222,.373),(.037,.027,.249),(0,-s*29,0))
        m.tube(red,(.558,-.29,-.107),(.558,-.615,-.078+.099*s),.029)
        m.box(zinc,(.558,-.633,-.076+.094*s),(.091,.234,.071),(-s*28,0,0))
    finish(m)
    leg=Mesh('Boot')
    leg.tube(iron,(0,0,0),(0,0,-.574),.107,.074)
    leg.solid(coal,(0,-.077,-.644),(.201,.364,.176),.36)
    finish(leg)

def freight(layout):
    # Each empty marks a support point. The game owns the rigid body and mesh.
    for i,(kind,x,y,h) in enumerate(layout):
        ob=bpy.data.objects.new(f"Cargo {i:02d}",None)
        bpy.context.collection.objects.link(ob)
        ob.location=x,y,h
        roles[ob.name]=dict(freight=kind)


def station_stock():
    freight([
        ('Crate',-1.40,-7.43,0), ('Toolbox',-1.42,-7.43,.77),
        ('Drum',1.46,-5.38,0), ('Toolbox',1.475,-1.89,0),
        ('Reel',-1.46,.08,0), ('Crate',-3.47,2.05,0),
        ('Drum',-3.06,2.89,0), ('Drum',-3.8,2.91,0),
        ('Crate',4.88,2.13,0), ('Crate',5.7,2.15,0), ('Crate',5.24,2.13,.77),
        ('Reel',4.51,3.46,0), ('Toolbox',-8.22,7.95,.86),
        ('Drum',-2.23,15.73,0), ('Crate',-3.14,15.77,0),
        ('Reel',-4.43,20.2,0), ('Drum',4.62,20.72,0), ('Toolbox',3.85,20.55,0),
        ('Drum',-9.93,27.37,0), ('Drum',-10.64,27.4,0), ('Crate',-10.26,28.25,0),
        ('Reel',9.93,32.34,0), ('Toolbox',9.01,31.57,0),
        ('Drum',3.38,29.33,-2), ('Toolbox',-2.34,34.03,-2),
        ('Crate',-6.81,40.36,0), ('Crate',-7.65,40.4,0), ('Toolbox',-7.44,40.41,.77),
        ('Drum',-3.65,49.85,0), ('Drum',-3.7,50.66,0),
        ('Reel',4.71,49.98,0), ('Crate',5.73,50.51,0), ('Crate',6.55,50.52,0),
        ('Crate',6.18,50.52,.77), ('Toolbox',5.02,51.03,0),
        ('Drum',3.37,58.21,0), ('Reel',-4.46,56.77,0),
        ('Crate',-5.22,63.67,0), ('Drum',5.47,63.36,0)
    ])
    m=Mesh("Night maintenance")
    # A pair of feeder lines underneath the handrail, insulated at each post.
    for side in (-1,1):
        x=side*1.944
        for i in range(6):
            y=-12.4+i*2.2
            for j in (0,1):
                z=.35+.09*j
                line(m,(x,y,z),(x,y+2.2,z),.092,.025,coal if j else red)
                m.tube(zinc,(x,y-.043,z),(x,y+.043,z),.044,n=8)
            m.box(iron,(x,y,.33),(.065,.125,.415))
            m.box(amber,(x,y-.065,.48),(.058,.012,.053))
        for i in range(7):
            m.box(iron,(side*1.783,-8.88+i*.088,.005),(.175,.047,.009))
        for y in (-6.35,-.76):
            m.box(iron,(side*1.836,y,.873),(.068,.57,.36))
            for i in range(3):
                m.box(cream,(side*1.796,y-.14+i*.14,.873),(.012,.067,.266),(-23,0,0))
    # A recessed route indicator above each shutter, including a lit arrow.
    for y,count in ((17.65,1),(45.65,2)):
        m.box(coal,(0,y,4.115),(3.39,.205,.95))
        m.box(teal,(0,y-.111,4.115),(3.26,.042,.83))
        for i in range(count):
            m.box(ivory,(-1.15+i*.34,y-.139,4.115),(.152,.023,.53))
        m.box(ivory,(.565,y-.138,4.06),(1.26,.028,.082))
        for s in (-1,1):
            m.box(ivory,(.987,y-.157,4.06+s*.144),(.511,.021,.083),(0,s*34,0))
        for x in (-1.37,1.37):
            m.tube(iron,(x,y,4.58),(x,y,5.08),.036)
    # Pressure taps, isolation wheels and inspection dials on the return pipes.
    for side in (-1,1):
        x=side*11.27
        for y in (23.14,29.64,36.75,41.71):
            m.tube(iron,(x,y,.03),(x,y,3.68),.113,n=16)
            m.tube(iron,(x,y,3.64),(side*11.79,y,3.64),.113,n=16)
            for z in (.18,.99,1.61,3.18):
                m.tube(zinc,(x,y,z),(x,y,z+.085),.143,n=16)
            m.tube(coal,(x,y,1.33),(x-side*.32,y,1.33),.064,n=8)
            m.tube(coal,(x,y,2.13),(x-side*.196,y,2.13),.204,n=24)
            m.tube(cream,(x-side*.189,y,2.13),(x-side*.21,y,2.13),.181,n=24)
            m.tube(red,(x-side*.211,y,2.13),(x-side*.211,y+.069,2.252),.016)
            def rim(i):
                a=i*tau/16
                return x-side*.318,y+.262*cos(a),1.33+.262*sin(a)
            for i in range(16):
                m.tube(red,rim(i),rim(i+1),.029,n=6)
                if not i%4:
                    m.tube(red,(x-side*.318,y,1.33),rim(i),.017,n=6)
            solid("Valve",(x-side*.09,y,1.84),(.49,.44,3.68))
        # Yellow anti-slip marks along the pit.
        for i in range(25):
            m.box(amber,(side*6.29,22.43+i*.787,.008),(.162,.329,.012),(0,0,side*32))
    # Mooring bollards and fork pockets at the freight end.
    for side in (-1,1):
        for y in (48,54,60,66):
            x=side*11.18
            block(m,iron,(x,y,.127),(.874,.844,.254))
            for dy in (-.174,.174):
                m.tube(coal,(x,y+dy,.24),(x,y+dy,.764),.131)
                m.tube(amber,(x,y+dy,.66),(x,y+dy,.751),.134)
                m.tube(iron,(x,y+dy,.749),(x,y+dy,.814),.177)
    for x,y in ((-5.49,47.43),(7.96,51.86),(-5.78,57.72),(5.12,61.66)):
        for j in range(3):
            h=.156*j
            for u in (-.58,0,.58):
                m.box(brick,(x+u,y,h+.056),(.112,1.2,.107))
            for i in range(7):
                m.box(cream if i%2 else cement,(x,y-.525+i*.175,h+.131),(1.469,.147,.05))
        solid("Pallets",(x,y,.234),(1.469,1.2,.468))
    finish(m)


def proving_room():
    """The night depot. A clear centre lane and vault tests to either side."""
    m=Mesh("Test shed")
    block(m,cement,(0,3,-.21),(16,22,.42))
    for i in range(-7,14):
        for x in [-6,-3,0,3,6]:
            m.box(iron if x else teal,(x,i,.003),(2.974,.977,.007))
        for x in [-4.5,-1.5,1.5,4.5]:
            m.box(cream,(x,i,.012),(.07,.68,.012))
        if i%3==0:
            for x in [-3,0,3]:
                m.box(zinc,(x,i,.011),(2.24,.052,.014))
                for dx in [-1,1]:
                    m.box(amber,(x+dx,i,.022),(.12,.085,.02))
    for side in [-1,1]:
        x=side*8
        block(m,brick,(x,3,1.05),(.32,22,2.1))
        solid("Glazing",(x,3,3.6),(.22,22,3.4))
        for y in [-7,-3,1,5,9,13]:
            m.box(iron,(x*.978,y,2.75),(.34,.32,5.5))
            m.box(red,(x*.97,y,.48),(.42,.37,.96))
            m.box(iron,(x*.75,y,4.64),(4.56,.19,.21),(0,-side*21,0))
            if y<13:
                m.box(iron,(x,y+2,2.21),(.53,4,.17))
                for offset in [1,2,3]:
                    m.box(coal,(x,y+offset,3.78),(.08,.08,3.09))
                for h in [3.68,5.19]:
                    m.box(iron,(x,y+2,h),(.18,4,.12))
                line(m,(x*.92,y,3.99),(x*.92,y+4,3.99),.62)
        for h in [.6,1.67]:
            m.tube(teal,(side*7.65,-7,h),(side*7.65,13,h),.13)
            for y in range(-6,13,2):
                m.tube(zinc,(side*7.65,y,h),(side*7.65,y+.11,h),.152)
    for y in [-8,14]:
        block(m,brick,(0,y,2.72),(16,.31,5.44))
        panes(m,0,y+(.18 if y<0 else -.18),4.18,16,.913)
        m.box(teal,(0,y+(.17 if y<0 else -.17),1.45),(15.6,.11,2.8))
    for y in [-7,-3,1,5,9,13]:
        m.box(iron,(0,y,5.34),(16,.28,.38))
        for x in [-5,0,5]:
            m.box(coal,(x,y,5.05),(2.6,.38,.23))
            m.box(ivory,(x,y,4.92),(2.33,.29,.07))
    for x in [-5,5]:
        m.box(coal,(x,3,5.69),(6,22,.2))
    for x in [-2,2]:
        m.box(zinc,(x,3,5.52),(.24,22,.26))
    for x in [-3,0,3]:
        m.box(iron,(x,12.8,1.67),(2.72,.19,3.36))
        solid('Backstop',(x,12.8,1.67),(2.72,.19,3.36))
        for i,mat in enumerate([coal,cream,red,cream,red,amber]):
            y=12.667-i*.022
            m.tube(mat,(x,y,1.58),(x,y-.024,1.58),[1.02,.908,.71,.52,.31,.115][i],n=36)
        m.box(amber,(x,12.68,3.01),(1.69,.07,.076))
        for i in range(2+int(x/3)):
            m.box(cream,(x-.5+i*.2,12.679,.315),(.116,.048,.299),(0,22,0))
    for x,y,h in [(-3,1,.34),(3,-.8,.55),(5.84,6,1.19),(-5.73,8,.89)]:
        block(m,teal,(x,y,h/2),(1.76,.68,h))
        m.box(iron,(x,y,h),(1.82,.69,.033))
        for dx in [-.68,.68]:
            m.box(zinc,(x+dx,y,h*.5),(.096,.707,h+.043))
        for dx in range(-2,3):
            m.box(cream,(x+.147*dx,y-.349,h*.5),(.069,.018,.161),(0,23,0))
    stores(m,-5.12,4.97,0)
    payphone(m)
    generator(m,5.88,-4,0)
    block(m,teal,(-5.89,-4,.492),(2.14,1.35,.984))
    m.box(zinc,(-5.89,-4,1),(2.19,1.4,.049))
    kettle(m,-6.36,-4,1.03)
    for x in [-6.3,6.3]:
        signal(m,x,11,0)
    finish(m)
    marker('Test shed','player',(0,-5.95,.93))
    marker('Test shed','exit',(0,16,.51))  # Inert extraction beyond the backstop
    marker('Test shed','warden',(0,9.32,.93))
    freight([('Crate',-3.1,-2.6,0),('Toolbox',-3.12,-2.59,.77),
             ('Drum',-4.16,-2.26,0),('Reel',3.49,-2.49,0),('Drum',4.36,-2.76,0)])
    write_map(dest/'maps/test-shed.glb')


if __name__ == "__main__":
    dest=Path(sys.argv[sys.argv.index('--')+1]).resolve()
    if '--shed' in sys.argv:
        proving_room()
        sys.exit(0)
    platform()
    tower()
    station()
    canteen()
    engine_room()
    quay()
    highline()
    district()
    station_stock()
    write_map(dest/'maps/second-shift.glb')
    if '--station' in sys.argv:
        sys.exit(0)
    for ob in list(bpy.context.collection.objects):
        bpy.context.collection.objects.unlink(ob)
    last_electric()
    inspector()
    export(dest/'shift-actors.glb')
