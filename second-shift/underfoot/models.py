"""Four hand-sized pests. Object space uses metres, -Y is forward, Z is up.
Each object is one renderable with at most four local shape keys and no skeleton.
"""
import sys
from math import sin, cos, tau, pi
from pathlib import Path
import bpy
from mathutils import Vector, Euler, Quaternion

here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[1]/'weapon-kit/art'))
from meshkit import Mesh, paint
from export import export

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Run in a new background Blender process")
bpy.ops.wm.read_factory_settings(use_empty=True)
ink=paint("Soot","0c0a18",0,.69)
fur=paint("Bilberry","272135",0,.71)
plum=paint("Mulberry","572437",0,.72)
rust=paint("Rose madder","a62638",0,.67)
rose=paint("Salmon","f4684a",0,.64)
cream=paint("Bone","ffd496",0,.67)
fire=paint("Cinder","ff4e29",0,.078)
amber=paint("Pollen","ffbb45",0,.08)
light=paint("Honey","fff4c2",0,.08)
blue=paint("Peacock","254254",0,.7)
sea=paint("Verdigris","5fb2a6",0,.68)
leaf=paint("Wine leaf","c74231",0,.67)
bark=paint("Bark","482332",0,.71)
objects=[]


def clamp(x):
    return max(0,min(1,x))


# Tapered elliptical sections follow a centreline. Transport the short axis
# around the bends so fine whiskers and branches keep a continuous contour.
def stem(m,mat,pts,n=9,axis=(1,0,0)):
    centres=[Vector(p[:3]) for p in pts]
    u=Vector(axis)
    rings=[]
    for i,(p,c) in enumerate(zip(pts,centres)):
        d=(centres[min(i+1,len(centres)-1)]-centres[max(0,i-1)]).normalized()
        u=u-u.dot(d)*d
        if u.length<.001: u=d.orthogonal()
        u.normalize()
        v=d.cross(u)
        a=p[3]
        b=p[4] if len(p)>4 else a
        rings.append([c+u*(a*cos(tau*j/n))+v*(b*sin(tau*j/n)) for j in range(n)])
    m.loft(mat,rings)


def oval(m,mat,centre,r,tilt=(0,0,0),n=10):
    centre=Vector(centre)
    axes=Euler(tilt).to_matrix()
    m.loft(mat,[[centre+axes@Vector((r[0]*cos(tau*j/n)*cos(t),r[1]*sin(tau*j/n)*cos(t),r[2]*sin(t)))
                 for j in range(n)] for t in (-1.49,-1.01,-.51,0,.51,1.01,1.49)])


def patch(m,mat,points):
    a=len(m.v)
    m.v.extend(map(Vector,points))
    m.face(list(range(a,a+len(points))),mat)


def finish(m,x,shapes):
    obj=m.finish()
    uv=obj.data.uv_layers.new(name="Wash").data
    for f in obj.data.polygons:
        axis=max(range(3),key=lambda k:abs(f.normal[k]))
        a,b=((1,2),(0,2),(0,1))[axis]
        for j in f.loop_indices:
            v=obj.data.vertices[obj.data.loops[j].vertex_index].co
            uv[j].uv=v[a]*2,v[b]*2
    obj.shape_key_add(name='Basis')
    for name,deform in shapes:
        k=obj.shape_key_add(name=name,from_mix=False)
        k.slider_min=-1
        for i,v in enumerate(obj.data.vertices):
            k.data[i].co=deform(i,*v.co)
    # Keep actual scale in the mesh for both the DCC file and instanced parts.
    size = {"Cinderkit":.78,"Ragwing":.8,"Burrling":.69,"Guttermaw":.69}[m.name]
    for key in obj.data.shape_keys.key_blocks:
        for pt in key.data:
            pt.co*=size
    for v in obj.data.vertices:
        v.co*=size
    obj.data.update()
    obj.location.x=x
    objects.append(obj)
    print(m.name, 'dimensions',tuple(round(a,3) for a in obj.dimensions))


def cinderkit():
    # Glowing ribs from the Coal Hound, long ears and brush from the Lantern Fox.
    m=Mesh('Cinderkit')
    stem(m,fur,[(0,-.151,.19,.041,.053),(0,-.107,.197,.081,.095),
                (0,-.041,.189,.085,.091),(0,.041,.188,.057,.063),
                (0,.103,.191,.069,.086),(0,.145,.197,.064,.075),(0,.183,.204,.027,.042)],14)
    stem(m,ink,[(0,-.309,.181,.018,.014),(0,-.274,.197,.034,.026),
                (0,-.231,.225,.061,.055),(0,-.184,.242,.081,.073),
                (0,-.146,.243,.075,.07),(0,-.119,.229,.063,.062)],14)
    oval(m,ink,(0,-.307,.191),(.021,.014,.013))
    stem(m,plum,[(0,-.296,.165,.014,.007),(0,-.252,.166,.032,.009),(0,-.188,.199,.05,.023)])
    for s in [-1,1]:
        # Ears have a folded rim, dark backing and warm inner skin.
        stem(m,fur,[(s*.047,-.176,.271,.036,.026),(s*.061,-.164,.31,.037,.024),
                    (s*.076,-.151,.344,.024,.018),(s*.093,-.112,.403,.001,.001)],10)
        patch(m,rust,[(s*.036,-.189,.303),(s*.078,-.187,.304),
                      (s*.088,-.15,.353),(s*.09,-.13,.38)])
        for j in range(3):
            stem(m,fur,[(s*.057,-.186,.214+.019*j,.023),
                        (s*(.096+j*.004),-.119,.175+.026*j,.0008)],7)
        oval(m,amber,(s*.051,-.235,.244),(.028,.014,.011),(.12,-s*.47,s*.65))
        oval(m,light,(s*.046,-.248,.243),(.005,.004,.008))
        for j in range(2):
            stem(m,cream,[(s*(.021+.007*j),-.279+j*.023,.183,.0045),
                          (s*(.024+.008*j),-.285+j*.023,.156,.0004)],6)
        # Three slits follow the ribcage, their tips fade into the coat.
        for j in range(3):
            y=-.104+.044*j
            a=[.081,.085,.078][j]
            stem(m,fire if j!=1 else amber,[(s*a*.8,y+.009,.245,.0015),
                 (s*a,y,.211,.0075),(s*(a+.001),y-.011,.174,.006),
                 (s*a*.77,y-.027,.143,.0007)],7,axis=(0,1,0))
        for j in range(3):
            stem(m,ink,[(s*.028,-.269,.199-.009*j,.0019),
                        (s*.076,-.272,.209-.015*j,.0012),
                        (s*.14,-.253,.208-.022*j,.0003)],5,axis=(0,0,1))
    for j in range(6):
        stem(m,fur,[(0,-.132+j*.046,.255,.026,.021),
                    (0,-.063+j*.046,.315-.007*j,.0006)],6)
    # The feet move in diagonal pairs and share a single running phase.
    spans=[]
    for s in [-1,1]:
        for front in [True,False]:
            begin=len(m.v)
            y=-.114 if front else .138
            x=s*.054
            leg=([(x,-.103,.21,.031,.051),(x,-.083,.137,.024,.028),
                  (x,-.125,.046,.011,.013),(x,-.134,.022,.014,.015)] if front else
                 [(x,.131,.212,.039,.054),(x,.068,.117,.032,.03),
                  (x,.167,.067,.014,.015),(x,.135,.015,.014,.014)])
            stem(m,ink,leg,9)
            oval(m,ink,(x,y-.025,.014),(.019,.038,.014))
            spans.append((begin,len(m.v),s,front))
    brush=len(m.v)
    stem(m,ink,[(0,.135,.21,.021),(0,.204,.219,.024),(0,.275,.26,.04),
                (.017,.327,.286,.052),(.031,.385,.291,.037),(.044,.43,.28,.014)],12)
    stem(m,rust,[(.01,.303,.276,.045),(.029,.37,.291,.047),
                 (.044,.424,.298,.031),(.052,.493,.352,.0005)],12)
    stem(m,amber,[(.03,.38,.304,.037),(.042,.424,.318,.03),(.053,.501,.366,.0007)],10)
    for s in (-1,1):
        stem(m,fur,[(s*.02,.306,.282,.028),(s*.055+.027,.405,.278,.001)],7)
    def legs(i,x,y,z,side):
        for lo,hi,s,front in spans:
            if lo<=i<hi:
                v=clamp((.192-z)/.166)
                forward = (s if front else -s)*side
                return x,y-forward*v*.061,z+(.029*v if forward>0 else 0)
        return x,y,z
    def leap(i,x,y,z):
        for lo,hi,s,front in spans:
            if lo<=i<hi:
                v=clamp((.19-z)/.165)
                return x,y+v*(-.151 if front else .141),z+v*(.129 if front else .076)
        return x,y,z
    def flick(i,x,y,z):
        w=clamp((y-.149)/.34) if i>=brush else 0
        return x+.175*w*w,y-.055*w*w,z+.082*w*w
    finish(m,-1.05,[('Lope',lambda *v:legs(*v,1)),('Pounce',leap),('Brush',flick),('Return',lambda *v:legs(*v,-1))])


def ragwing():
    # Wailing Sail reduced to a little moth with two ribbon tails.
    m=Mesh("Ragwing")
    stem(m,plum,[(0,-.105,0,.014),(0,-.065,.002,.041,.034),
                 (0,-.012,0,.035,.037),(0,.065,-.017,.024),
                 (0,.142,-.06,.006)],12)
    oval(m,amber,(0,-.073,-.011),(.033,.047,.036))
    oval(m,ink,(0,-.096,.022),(.036,.029,.029))
    for s in [-1,1]:
        oval(m,light,(s*.024,-.118,.022),(.009,.007,.012))
        stem(m,ink,[(s*.013,-.095,.039,.0037),(s*.023,-.137,.067,.0035),
                    (s*.059,-.171,.092,.0022),(s*.074,-.169,.1,.0011)],6)
        oval(m,amber,(s*.074,-.169,.1),(.005,.005,.005),n=7)
        for j in range(2):
            stem(m,ink,[(s*.022,-.045,.002,.0045),(s*.046,-.043+.027*j,-.037,.0035),
                         (s*.064,-.09+.054*j,-.072,.0004)],6)
    wings=len(m.v)
    for s in (-1,1):
        # From the wing root to each scalloped point, including a slender torn lobe.
        margin=[(.025,-.066,.003),(.109,-.092,.042),(.186,-.119,.076),
                (.281,-.18,.128),(.257,-.096,.107),(.237,-.055,.098),
                (.248,-.023,.1),(.206,-.004,.078),(.18,.029,.068),(.189,.069,.059),
                (.14,.068,.042),(.113,.09,.027),(.107,.166,.006),
                (.089,.121,.003),(.052,.097,-.014),(.021,.067,-.018)]
        c=Vector((s*.02,-.029,0))
        def pt(i,u):
            a,b,h=margin[i]
            v=c.lerp(Vector((a*s,b,h)),u)
            v.z+=.022*sin(pi*u)
            return v
        for j in range(len(margin)-1):
            for k in range(4):
                u,v=k*.25,(k+1)*.25
                poly=[pt(j,u),pt(j,v),pt(j+1,v)]
                if k: poly.append(pt(j+1,u))
                mat=ink if k==3 and j>2 else plum if j>9 else rust
                patch(m,mat,poly if s>0 else poly[::-1])
            a,b=pt(j,1),pt(j+1,1)
            m.tube(rose if j<3 else ink,a,b,.0035,.0026,6)
        for j in [2,3,6,9,12,15]:
            stem(m,rose if j==3 else plum,[(*pt(j,k/4),.0036-.0006*k) for k in range(5)],6)
        # Ocelli sit on both sides of the thin, bowed membranes.
        p=pt(5,.596)
        oval(m,ink,p,(.047,.037,.015),(0,-s*.34,0))
        oval(m,rose,p,(.037,.029,.017),(0,-s*.34,0))
        oval(m,plum,p,(.024,.022,.02),(0,-s*.34,0))
        oval(m,amber,p,(.011,.013,.022),(0,-s*.34,0))
        for j in (3,5,7,8,9,11):
            oval(m,cream,pt(j,.86),(.005,.006,.006),n=7)
    tails=len(m.v)
    for s in (-1,1):
        stem(m,plum,[(s*.05,.047,0,.007),(s*.083,.154,-.04,.005),
              (s*.067,.233,-.065,.003),(s*.093,.291,-.106,.0025)],7)
        stem(m,rose,[(s*.093,.288,-.106,.003),(s*.109,.312,-.123,.014,.006),
                     (s*.127,.362,-.14,.0007)],8)
    def flap(i,x,y,z,angle):
        if wings<=i<tails:
            a=angle*(1 if x>0 else -1)
            return x*cos(a)-z*sin(a),y,z*cos(a)+x*sin(a)
        return x,y,z
    def trail(i,x,y,z):
        w=clamp((y-.05)/.32) if i>=tails else 0
        return x+.062*w*w,y,z+.158*w*w
    finish(m,-.28,[('Lift',lambda *v:flap(*v,.716)),('Beat',lambda *v:flap(*v,-1.245)),('Streamers',trail)])


def burr():
    # Grown from an orchard pit. Bent roots are its spring and its legs.
    m=Mesh("Burrling")
    oval(m,bark,(0,.014,.113),(.098,.09,.093),n=14)
    oval(m,amber,(0,-.068,.118),(.061,.041,.066),n=15)
    oval(m,light,(0,-.088,.117),(.047,.028,.051),n=13)
    oval(m,plum,(0,-.117,.12),(.008,.003,.034),n=8)
    for j in range(10):
        a=j*tau/10
        x,y=sin(a),cos(a)
        if y<-.8: continue
        stem(m,ink if j%2 else bark,[(.04*x,.041*y,.042,.018),
             (.097*x,.106*y,.103,.022),(.082*x,.078*y,.18,.016),
             (.128*x,.12*y,.223+.031*sin(2*a),.0007)],7)
    for s in [-1,1]:
        stem(m,bark,[(s*.016,-.096,.052,.014),(s*.056,-.104,.104,.012),
                     (s*.067,-.104,.152,.009),(s*.08,-.111,.174,.0005)],7)
        for j in range(3):
            stem(m,ink,[(s*(.051-.013*j),-.101,.155+.013*j,.006),
                 (s*(.025-.011*j),-.121,.141+.019*j,.0005)],6)
        stem(m,bark,[(s*.03,.012,.162,.021),(s*.028,.024,.221,.014),
                     (s*.066,.022,.265,.011),(s*.084,.028,.307,.0045),
                     (s*.113,.018,.329,.0005)],7)
        stem(m,bark,[(s*.059,.022,.256,.009),(s*.114,.012,.269,.006),
                     (s*.143,-.003,.292,.0003)],6)
        for dx,z,tilt in [(.086,.305,-.47),(.121,.019+.252,.93),(.067,.263,.36)]:
            oval(m,leaf,(s*dx,.018,z),(.014,.009,.03),(0,s*tilt,0),8)
        for j in range(3):
            x=s*(.099+.011*j)
            stem(m,plum,[(s*.065,.006,.18,.005),(x,-.006,.222+.022*j,.002)],5)
            oval(m,rose,(x,-.006,.222+.022*j),(.007,.007,.009),n=7)
    roots=len(m.v)
    for s in [-1,1]:
        for j in [-1,0,1]:
            stem(m,ink,[(s*.054,j*.035,.092,.019),(s*(.144-.033*abs(j)),.077*j,.148,.012),
                 (s*(.159-.043*abs(j)),.106*j,.067,.009),
                 (s*(.151-.026*abs(j)),j*.147,.014,.005),(s*.147,j*.158-.015,.002,.001)],7)
    def coil(i,x,y,z):
        w=clamp(z/.084) if i>=roots else 1
        return x*(1+.16*w),y*(1+.11*w),z*(1-.38*w)
    def tuck(i,x,y,z):
        w=clamp((.11-z)/.087) if i>=roots else 0
        return x*(1-w*.51),y*(1-w*.45),z+w*.075
    def sway(i,x,y,z):
        w=clamp((z-.168)/.151)
        return x+sin(21*z)*w*.044,y+.045*w,z
    finish(m,.328,[('Coil',coil),('Tuck',tuck),('Sprig',sway)])


def guttermaw():
    # The Star Eater at the other end of the food chain.
    m=Mesh('Guttermaw')
    stem(m,blue,[(0,-.1,.087,.074,.071),(0,-.06,.088,.089,.087),
                  (0,.033,.082,.079,.074),(0,.12,.061,.059,.06),
                  (0,.245,.044,.042,.043),(0,.334,.036,.033,.035),
                  (0,.469,.023,.017,.017),(0,.55,.017,.001)],15)
    for s in [-1,1]:
        for j in range(6):
            y=-.038+j*.059
            r=.086-.01*j
            h=.095-.008*j
            stem(m,sea,[(s*r*.81,y,h+.032,.008),(s*r,y+.009,h,.006),
                    (s*r*.86,y+.024,h-.026,.0005)],6,axis=(0,1,0))
            oval(m,light,(s*r*.97,y,h+.009),(.006,.01,.007),n=7)
        for j in range(3):
            stem(m,rust,[(s*.055,.061+j*.074,.057,.013),
                  (s*(.116-.011*j),.075+j*.074,.041,.023,.007),
                  (s*(.147-.012*j),.137+j*.074,.009,.0007)],7,axis=(0,1,0))
    for i in range(8):
        y=i*.062-.061
        h=.172-i*.018
        stem(m,leaf,[(0,y,h-.024,.017,.023),(0,y+.038,h+.016,.009,.028),
                     (0,y+.093,h+.038,.0005)],7)
    oval(m,ink,(0,-.112,.087),(.076,.025,.076),n=18)
    for j in range(18):
        a=tau*j/18
        def ray(r,y,angle=a):
            return (r*cos(angle),y,.087+r*sin(angle))
        b=a+tau/18
        m.tube(plum,ray(.073,-.121),ray(.073,-.121,b),.016,n=7)
        m.tube(amber,ray(.068,-.138),ray(.068,-.138,b),.006,n=6)
        m.tube(cream,ray(.066,-.14),ray(.034+.009*sin(a*5),-.159,a+.12),.009,.0002,n=6)
        if j<10 and j%2==1:
            stem(m,rose,[(*ray(.071,-.102),.005),(*ray(.113,-.063,a+.052),.003),
                         (*ray(.121,.02,a+.195),.0005)],6)
    for s in [-1,1]:
        for i in range(3):
            z=.111+.021*i
            stem(m,amber if i==0 else rose,[(s*.067,-.124,z,.0027),
                 (s*.113,-.061,z+.023,.0021),(s*(.129-.024*i),.008,z+.052,.002),
                 (s*(.145-.031*i),.106,z+.027,.0015),
                 (s*(.129-.022*i),.19,z+.043,.0003)],5)
    def ripple(i,x,y,z,phase):
        w=clamp((y+.087)/.55)
        return x+(.041+.07*w)*sin(13*y+phase)*clamp(w*5),y,z
    def gape(i,x,y,z):
        w=clamp((.012-y)/.124)
        return x*(1+.24*w),y-.061*w*w,(z-.087)*(1+.176*w)+.087+.062*w
    finish(m,.871,[('Bend L',lambda *v:ripple(*v,0)),('Bend R',lambda *v:ripple(*v,tau/3)),
                   ('Ripple',lambda *v:ripple(*v,2*tau/3)),('Gape',gape)])


cinderkit()
ragwing()
burr()
guttermaw()
export(here/'underfoot.glb')

# Compact loops in place for inspecting the morphs. The GLB above stores the
# reusable neutral geometry. Runtime movement paths are defined in study.c.
def beats(ob,shape,points):
    key=ob.data.shape_keys.key_blocks[shape]
    for t,value in points:
        key.value=value
        key.keyframe_insert('value',frame=t)


def move(ob,axis,points):
    for t,value in points:
        ob.location[axis]=value
        ob.keyframe_insert('location',index=axis,frame=t)


kit,moth,sprout,maw=objects
beats(kit,'Lope',[(f,1. if i%2 else 0.) for i,f in enumerate([1,5,10,15,20,25,30])])
beats(kit,'Return',[(f,1. if i%2 else 0.) for i,f in enumerate([5,10,15,20,25,30,34])])
beats(kit,'Brush',[(i, .5-.5*cos(tau*(i-1)/32)) for i in range(1,98,8)])
beats(kit,'Pounce',[(1,0),(43,0),(53,1),(63,0),(97,0)])
move(kit,2,[(1,0),(43,0),(53,.228),(63,0),(97,0)])
move(kit,1,[(1,0),(43,.071),(63,-.44),(76,-.44),(97,0)])
for i,name in enumerate(['Lift','Beat']):
    beats(moth,name,[(j,min(1,max(0,(-1)**i*sin((j-1)*tau/8)))) for j in range(1,98,2)])
beats(moth,'Streamers',[(j,.5+.5*sin((j-1)*tau/16)) for j in range(1,98,4)])
move(moth,2,[(1,.331),(25,.407),(42,.375),(56,.165),(78,.397),(97,.331)])
beats(sprout,'Coil',[(1,0),(21,.95),(28,0),(41,.45),(47,0),(66,.89),(72,0),(86,.37),(97,0)])
beats(sprout,'Tuck',[(1,0),(28,0),(34,1),(40,0),(72,0),(79,1),(85,0),(97,0)])
beats(sprout,'Sprig',[(i,.5+.5*cos(tau*(i-1)/24)) for i in range(1,98,6)])
move(sprout,2,[(1,0),(27,0),(34,.181),(40,0),(72,0),(79,.145),(85,0),(97,0)])
for k,name in enumerate(['Bend L','Bend R','Ripple']):
    beats(maw,name,[(i,(1+cos(tau*((i-1)/32-k/3)))/3) for i in range(1,98,4)])
beats(maw,'Gape',[(1,0),(27,.09),(44,1),(56,.96),(60,0),(97,0)])
move(maw,1,[(1,0),(44,0),(57,-.244),(73,-.154),(97,0)])
for mat in bpy.data.materials:
    if mat.use_nodes:
        mat.diffuse_color=mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value
scene=bpy.context.scene
scene.frame_start,scene.frame_end,scene.render.fps=1,96,24
scene.frame_set(21)
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=kit
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.overlay.show_overlays=False
            space.shading.color_type='MATERIAL'
            space.shading.show_cavity=True
            rv=space.region_3d
            rv.view_distance=2.39
            rv.view_perspective='ORTHO'
            rv.view_location=(-.084,0,.205)
            rv.view_rotation=Quaternion((1,0,0),1.184)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(here/'underfoot.blend'),copy=True,compress=True)
