"""Build the suspended line and its signal keeper. Local Z is up in Blender."""
from math import sin, cos, tau, radians
from pathlib import Path
from random import Random
import sys
import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from meshkit import Mesh, paint
from export import export

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Use a fresh background Blender session")
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(702)

ink = paint("Bitumen","171a22")
coal = paint("Oilskin","30333c")
slate = paint("Steel","59616e",.67,.43)
steel = paint("Galvanised","a0a9ae",.76,.34)
tin = paint("Tin","d9cfb8",.64,.49)
bone = paint("Whitewash","ede5c7")
oxide = paint("Ember","c04524",.04,.7)
dark = paint("Rust","723523")
tarnish = paint("Copper","b6844e",.78,.39)
brass = paint("Brass","fab444",.71,.35)
canvas = paint("Canvas","ae8861")
concrete = paint("Concrete","898585")
lamp = paint("Filament","fff3ab",0,.071)
stop = paint("Stop","ff5726",0,.07)
vent = paint("Underworld","ffbc63",0,.025)


def finish(mesh):
    # Project onto the dominant plane per polygon, in local metres. Each
    # separately articulated object carries its own hatch/stain coordinates.
    ob = mesh.finish()
    data = ob.data
    uv = data.uv_layers.new(name='Paper').data
    for face in data.polygons:
        drop = max(range(3), key=lambda i: abs(face.normal[i]))
        a, b = ((1,2),(0,2),(0,1))[drop]
        for j in face.loop_indices:
            p = data.vertices[data.loops[j].vertex_index].co
            uv[j].uv = p[a],p[b]


def lathe(m, mat, x, y, sections, n=24):
    m.loft(mat, [[(x+rx*cos(tau*j/n),y+ry*sin(tau*j/n),h)
                 for j in range(n)] for h,rx,ry in sections])


def disk(m, mat, x, y, h, radius, thick, n=24):
    m.tube(mat,(x,y,h),(x,y-thick,h),radius,n=n)


def pipe(m, mat, points, r, n=10):
    for a,b in zip(points,points[1:]):
        m.tube(mat,a,b,r,n=n)


# Work boots, couplers and a weighted split coat. The hem follows a pair of
# asymmetric lobes so the two legs remain readable from either side.
body=Mesh('Keeper')
for s in (-1,1):
    x = .289*s
    y = .125*s
    foot = (0,0,13*s)
    body.solid(ink,(x+s*.022,y-.075,.081),(.367,.656,.154),.36,.43,foot)
    body.solid(coal,(x+s*.02,y-.064,.184),(.35,.593,.214),.55,.45,foot)
    body.solid(slate,(x+s*.056,y-.234,.188),(.346,.285,.16),.39,.48,foot)
    body.tube(ink,(x,y,.17),(s*.18,0,1.24),.096,.13)
    lathe(body,slate,x,y,[(.24,.12,.139),(.33,.154,.156),(.56,.125,.124),(.58,.12,.12)],12)
    for z in (.273,.361,.58):
        body.tube(tarnish,(x,y,z),(x,y,z+.034),.157 if z<.5 else .128)
    disk(body,ink,x,y-.085,.651,.132,.098)
    disk(body,steel,x,y-.18,.651,.104,.032,8)
    disk(body,coal,x,y-.212,.651,.057,.025,6)
    body.box(tin,(x,y-.239,.651),(.075,.011,.015),(0,-21,0))
    for i in range(4):
        body.tube(slate,(x,y,.699+.09*i),(x,y,.74+.09*i),.114)
# Duster and shoulder yoke.
def cloth(m,mat,heights,phase):
    rings=[]
    for h,w,d,hang in heights:
        pts=[]
        for j in range(56):
            a=tau*j/56
            fold=1+.068*sin(9*a+phase+h*2)+.028*cos(16*a-2*phase)
            drop=hang*(.15*cos(a*2)+.08*sin(a*5)+.08*cos(a)+.025*sin(a*16))
            pts.append((w*cos(a)*fold-.17*hang,d*sin(a)*fold+.16*hang,h-drop))
        rings.append(pts)
    m.loft(mat,rings,False)
cloth(body,coal,[(.72,.622,.444,1.04),(.781,.601,.418,.96),(1.17,.415,.309,.27),
                 (1.46,.33,.282,0),(1.99,.466,.324,0),(2.13,.26,.237,0)],.5)
cloth(body,slate,[(.755,.623,.447,1.017),(.774,.614,.445,.99)],.5)
body.solid(ink,(0,0,1.436),(.781,.663,.108),.15,.77)
body.box(tarnish,(.03,-.341,1.441),(.192,.049,.123))
body.box(ink,(.03,-.372,1.441),(.138,.022,.082))
for i in range(3):
    body.solid(dark,(-.117-i*.1,-.33+.024*i,1.396),(.087,.09,.194),.13)
    body.box(brass,(-.117-i*.1,-.387+.024*i,1.411),(.014,.015,.054))
body.solid(canvas,(.306,-.304,1.295),(.28,.143,.295),.18,.32,(0,-9,0))
body.box(dark,(.312,-.381,1.361),(.271,.04,.105),(0,-9,0))
disk(body,tarnish,.31,-.408,1.34,.022,.009)
body.box(ink,(0,.38,1.877),(.731,.338,.90),(4,0,0))
for s in (-1,1):
    lathe(body,slate,s*.293,.38,[(1.48,.073,.083),(1.54,.133,.132),(2.25,.132,.131),(2.303,.08,.08)])
    for z in (1.57,2.19):
        body.tube(tarnish,(s*.293,.38,z),(s*.293,.38,z+.05),.142)
    body.tube(ink,(s*.38,0,2.03),(s*.625,-.032,1.486),.211,.126)
    body.tube(slate,(s*.64,-.038,1.644),(s*.682,-.122,1.148),.166,.094)
    for i in range(4):
        z=1.302+i*.075
        body.tube(coal,(s*.664,-.085,z),(s*.664,-.085,z+.044),.141)
    disk(body,tarnish,s*.631,-.168,1.566,.092,.053,8)
    body.solid(canvas,(s*.561,.021,1.87),(.389,.504,.467),.52,.63,(0,-24*s,0))
cloth(body,canvas,[(1.78,.753,.478,.32),(1.87,.708,.46,.28),(2.098,.536,.38,.06),(2.201,.24,.239,0)],1.14)
cloth(body,dark,[(1.805,.751,.48,.32),(1.829,.735,.476,.3)],1.14)
body.box(dark,(.018,-.402,1.892),(.113,.079,.608),(-18,-39,0))
# Mantle pin, a railway wheel with spokes.
for m,r,y in [(ink,.12,-.47),(brass,.11,-.495),(coal,.089,-.517)]:
    disk(body,m,-.042,y,1.911,r,.029)
for i in range(4):
    body.box(tarnish,(-.042,-.554,1.911),(.186,.011,.015),(0,45*i,0))
disk(body,tin,-.042,-.561,1.911,.034,.011)
# Scarf is a double-sided pleated strip, not a camera-facing billboard.
for k in range(2):
    pts=[(-.19,.06,2.174),(-.52,.035,2.226),(-.88,.146,2.111),
         (-1.19,.191,2.075),(-1.36,.074,2.101),(-1.64,.15,2.21),(-1.94,.078,2.166)]
    strips=[]
    for j,(x,y,z) in enumerate(pts):
        h=(.132-.007*j)*(.68 if k else 1)
        z-=j*k*.064
        x+=k*j*.059
        strips.append([(x,y,z+h),(x,y-.035,z+.016),(x+.042*(j==6),y,z-h),
                       (x,y+.025,z-.02)])
    body.loft(dark if k else oxide,strips,False)
body.solid(oxide,(0,-.019,2.176),(.906,.858,.207),.62,.62,(0,-9,0))
body.solid(dark,(0,-.014,2.247),(.82,.829,.106),.54,.71,(7,6,0))
finish(body)

# Unlit face, an oversized single Fresnel lens, and a peaked conductor's cap.
head=Mesh('Lens',(0,0,2.16))
lathe(head,ink,0,-.027,[(2.134,.196,.217),(2.29,.289,.301),(2.525,.335,.325),(2.66,.284,.29)])
for s in (-1,1):
    head.tube(slate,(s*.264,0,2.45),(s*.346,0,2.45),.134)
    head.tube(tarnish,(s*.341,0,2.45),(s*.368,0,2.45),.091,n=8)
    pipe(head,ink,[(s*.306,-.025,2.439),(s*.425,-.039,2.372),(s*.44,-.058,2.233),
                    (s*.39,-.087,2.135),(s*.293,-.15,2.108)],.037)
for i,(mat,r) in enumerate(((slate,.216),(ink,.195),(tarnish,.181),(ink,.158),(lamp,.138),(stop,.084),(lamp,.061))):
    disk(head,mat,0,-.25-i*.039,2.447,r,.052,40)
for i in range(10):
    a=tau*i/10
    disk(head,tin,.204*cos(a),-.299,2.447+.204*sin(a),.011,.012,8)
lathe(head,coal,0,-.012,[(2.608,.354,.341),(2.705,.36,.35),
                         (2.835,.461,.429),(2.916,.423,.41),(2.941,.274,.362)])
lathe(head,tarnish,0,-.012,[(2.702,.369,.366),(2.737,.38,.376)])
# Sloped visor.
head.solid(ink,(0,-.261,2.65),(.902,.778,.063),.85,.81,(7,-3,0))
head.solid(slate,(0,-.261,2.673),(.859,.738,.041),.75,.8,(7,-3,0))
for s in (-1,1):
    for j in range(3):
        head.box(brass,(s*(.076+j*.011),-.441,2.819+j*.025),(.121+j*.022,.018,.012),(0,-11*s,0))
disk(head,tarnish,0,-.432,2.837,.062,.011,8)
disk(head,bone,0,-.447,2.837,.031,.011,8)
finish(head)

for s,name in [(-1,'Lamp'),(1,'Claw')]:
    hand=Mesh(name)
    hand.tube(ink,(0,0,.161),(0,0,-.054),.112,.143)
    hand.tube(tarnish,(0,0,.068),(0,0,.125),.129)
    hand.solid(slate,(0,-.036,-.124),(.284,.262,.191),.38,.52)
    for i in range(4):
        x=(i-1.5)*.064
        hand.solid(ink,(x,-.13,-.19),(.059,.155,.127),.4,.53,(12,0,0),12)
        hand.box(steel,(x,-.207,-.164),(.048,.031,.043))
    hand.solid(ink,(-.131*s,-.07,-.125),(.107,.151,.132),.34)
    if s<0:
        # A protective cage, bail, glass chimney and a hanging wick.
        pipe(hand,slate,[(-.166,-.145,-.481),(-.213,-.145,-.279),(-.144,-.145,-.16),
                          (.138,-.145,-.16),(.216,-.145,-.279),(.162,-.145,-.48)],.017)
        for m,z,b,t,h in [(ink,-.88,.21,.17,.077),(tarnish,-.806,.163,.189,.046),
                         (lamp,-.76,.152,.11,.285),(ink,-.49,.204,.11,.081),
                         (tarnish,-.418,.113,.081,.067),(steel,-.355,.109,.106,.026)]:
            hand.tube(m,(0,-.145,z),(0,-.145,z+h),b,t,n=20)
        for j in range(6):
            a=tau*j/6
            hand.tube(ink,(.192*cos(a),-.145+.192*sin(a),-.82),
                      (.16*cos(a),-.145+.16*sin(a),-.472),.011,n=7)
    else:
        for i in range(3):
            x=(i-1)*.092
            pipe(hand,steel,[(x,-.12,-.19),(x,-.151,-.368),(x,-.099,-.441)],.029,6)
    finish(hand)

# Exposed track, bridge abutments, open service channels and staggered plate seams.
track=Mesh("Track")
track.box(slate,(0,8,-.199),(3.17,69,.26))
track.box(vent,(0,9,-3.2),(160,160,.21))
for s in (-1,1):
    track.box(ink,(s*1.94,7,-.37),(.61,68,.554))
    track.box(slate,(s*1.94,7,-.099),(.63,68,.078))
    track.box(ink,(s*.92,8,-.025),(.112,68,.057))
    track.box(steel,(s*.92,8,.011),(.142,68,.026))
    track.box(tarnish,(s*1.403,8,-.049),(.038,68,.055))
    for j in range(-9,20):
        y=j*1.83
        track.box(slate,(s*1.915,y,.507),(.099,.094,1.17))
        track.box(tin,(s*1.915,y,1.049),(.124,.102,.066))
        track.box(ink,(s*1.913,y,.046),(.153,.207,.161))
        if j%3==0:
            track.box(oxide,(s*1.914,y,.816),(.114,.109,.138))
    for z in [.412,.956]:
        track.tube(slate,(s*1.915,-17,z),(s*1.915,35,z),.033,n=8)
for j in range(-27,44):
    y=j*.567
    track.box(concrete,(0,y,-.026),(1.672,.549,.052))
    for s in (-1,1):
        track.box(coal,(s*1.191,y,-.049),(.399,.536,.056))
        for x in (.731,1.191):
            track.tube(ink,(s*x,y-.14,-.02),(s*x,y-.14,.003),.032,n=6)
    if j%5==0:
        track.box(bone,(1.26,y,-.013),(.13,.423,.012))
    if j%4==1:
        track.box(ink,(0,y-.19,.001),(.286,.043,.003))
    for i in range(4):
        x=rng.uniform(-.671,.666)
        track.box(slate,(x,y+rng.uniform(-.211,.201),.001),(.009,rng.uniform(.032,.087),.002),(0,0,rng.uniform(-58,40)))
finish(track)

# Truss towers and an elevated loading hall with a freestanding bay number.
yard=Mesh("Foundry")
for s in (-1,1):
    for j in range(-2,5):
        x=s*3.25
        y=2.5+j*9
        yard.box(ink,(x,y,-.314),(1.175,1.05,6.41))
        yard.box(concrete,(x,y,.78),(1.092,1.182,4.79))
        for u in (-1,1):
            yard.box(slate,(x+.541*u,y,3.1),(.176,.819,6.4))
            yard.box(coal,(x+.541*u,y-.445,3.1),(.27,.107,6.42))
            yard.box(tin,(x+.55*u,y-.515,4.46),(.168,.023,.33))
        for h in [1.52,2.93,4.31,5.71]:
            yard.box(ink,(x,y,h),(1.39,1.08,.113))
            yard.box(slate,(x,y,h+.119),(1.366,.995,.132))
        for i in range(2):
            yard.box(slate,(x,y,3.69+i*1.40),(.142,.39,1.711),(0,38*(-1 if i else 1),0))
        for i in range(5):
            yard.box(oxide if i%2==0 else bone,(x,y-.602,.74+i*.177),(1.047,.026,.113),(0,0,0))
        yard.box(steel,(x,y,6.282),(1.633,1.23,.153))
        yard.box(ink,(x,y,6.48),(1.356,1.072,.25))
        for sign in (-1,1):
            yard.tube(coal,(x+.488*sign,y,6.6),(x+.488*sign,y,6.852),.069,n=6)
        if j<4:
            for a in (-1,1):
                wire=[]
                for k in range(15):
                    t=k/14
                    wire.append((x+.488*a,y+t*9,6.81-4*t*(1-t)*(1.71+a*.5)))
                pipe(yard,ink,wire,.023,5)
        if j>1:
            yard.box(slate,(s*1.93,y,4.939),(.171,.368,3.74),(0,-s*52,0))
        if s==1 and j!=1:
            yard.box(ink,(0,y,6.045),(6.22,.738,.287))
            yard.box(slate,(0,y,6.252),(6.22,.844,.133))
for j in range(4):
    y=j*5-2
    yard.box(concrete,(6.394,y,1.7),(3.198,5,7.882))
    yard.box(coal,(4.832,y,2.179),(.273,5,2.76))
    for k in range(6):
        for h in (1.504,2.709):
            yard.box(lamp if (j+k+int(h))%4 else steel,(4.661,y-2.053+k*.83,h),(.118,.706,1.075))
    yard.box(ink,(4.331,y,3.878),(2.574,4.984,.194))
    yard.box(slate,(4.252,y,4.09),(2.88,4.92,.234))
    yard.box(coal,(3.118,y,1.962),(.177,.23,3.813))
    yard.box(slate,(3.496,y,3.387),(.166,.166,1.039),(0,48,0))
# Enamel platform board, 12 in a condensed railway alphabet.
yard.box(ink,(2.554,.496,2.776),(1.073,.145,1.142))
yard.box(tarnish,(2.554,.415,2.776),(1.014,.029,1.083))
yard.box(coal,(2.554,.379,2.776),(.958,.058,1.031))
for x in (2.196,2.92):
    for h in (2.341,3.213):
        disk(yard,tin,x,.344,h,.023,.014,8)
yard.box(bone,(2.302,.331,2.781),(.089,.026,.66))
yard.box(bone,(2.249,.332,3.032),(.158,.024,.097),(0,-27,0))
for z in [2.491,2.777,3.068]:
    yard.box(bone,(2.719,.332,z),(.328,.025,.082))
for i in (-1,1):
    yard.box(bone,(2.719+i*.119,.331,2.781+i*.14),(.09,.024,.262))
for x in (2.236,2.876):
    yard.tube(ink,(x,.491,3.29),(x,.491,4.02),.033)
yard.box(slate,(2.641,.5,4.013),(1.383,.32,.132))
# Signal heads. Their lenses switch from ink to luminous glass in the dark.
for x,y in [(-2.33,-.032),(-2.48,9),(2.18,8.3),(2.41,15)]:
    yard.tube(slate,(x,y,-2),(x,y,3.081),.069)
    yard.solid(ink,(x,y,2.387),(.501,.233,1.377),.85,.38,n=14)
    for j in range(3):
        h=1.997+j*.393
        disk(yard,slate,x,y-.109,h,.169,.107)
        disk(yard,stop if j==2 else coal,x,y-.224,h,.134,.014)
        yard.box(ink,(x,y-.16,h+.164),(.361,.491,.042),(8,0,0))
finish(yard)

# The adjacent freight line and the stacks sit on separate depth planes.
back=Mesh("Chimneys")
for j in range(-1,4):
    y=j*7+2.667
    x=-5.82
    back.box(ink,(x,y,.282),(2.571,6.96,.458))
    back.tube(slate,(x,y-3.204,1.621),(x,y+3.204,1.621),1.176,n=24)
    for k in (-1,1):
        back.tube(coal,(x,y+3.203*k,1.621),(x,y+3.48*k,1.621),1.17,1.03,n=24)
        for q in [2.861,1.231]:
            back.tube(ink,(x,y+k*q,1.621),(x,y+k*(q+.103),1.621),1.21,n=24)
        back.box(steel,(x+1.021,y+2.21*k,2.749),(.046,.062,1.308))
    back.box(coal,(x+1.018,y,3.371),(.057,6.201,.056))
    back.box(oxide,(x+1.173,y,1.533),(.03,2.192,.361))
    back.tube(ink,(x,y,2.64),(x,y,3.102),.533)
    back.tube(steel,(x,y,3.042),(x,y,3.18),.633)
for i in range(32):
    a=i*tau/32
    r=rng.uniform(21,42)
    x,y=sin(a)*r,cos(a)*r
    height=rng.uniform(1,5.4)
    back.box(concrete,(x,y,height/2-4),(rng.uniform(4,10),rng.uniform(6,12),height+8))
    for j in range(3):
        sx=x-1.331+j*1.41
        h=rng.uniform(3,11.8)
        rad=rng.uniform(.284,.876)
        back.tube(steel,(sx,y,0),(sx,y,h),rad*1.4,rad,n=10)
        for z in (.834,.971):
            back.tube(coal,(sx,y,h*z),(sx,y,h*z+.252),rad*1.242,n=10)
        if j==1:
            back.tube(stop,(sx,y,h),(sx,y,h+.223),rad*.526,n=8)
for s in (-1,1):
    for i in range(12):
        x = s*rng.uniform(8.5,19.3)
        y = rng.uniform(-9,24)
        r = rng.uniform(.63,1.53)
        h = rng.uniform(1.5,6.68)
        back.tube(slate,(x,y,-7),(x,y,h),r*1.03,r,n=8,smooth=False)
        back.tube(ink,(x,y,h),(x,y,h+.27),r*1.25,n=8,smooth=False)
        back.tube(coal,(x,y,h+.38),(x,y,h+.49),r*1.18,n=8,smooth=False)
        back.tube(steel,(x,y,h+.09),(x,y,h+.441),r*.85,n=8,smooth=False)
        back.tube(lamp,(x,y,h+.48),(x,y,h+.57),r*.71,n=8,smooth=False)
        back.tube(ink,(x,y,-1),(x-s*4.3,y,-5),.219,n=6)
finish(back)
export(sys.argv[sys.argv.index('--')+1])
