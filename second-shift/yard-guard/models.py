"""Rigid pivot library for the four Yard Guard studies. Metres, local front -Y."""
from math import cos, sin, tau, degrees
from pathlib import Path
import sys

import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "weapon-kit/art"))
from meshkit import Mesh, paint
from export import export

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError('Use a fresh Blender background session')
bpy.ops.wm.read_factory_settings(use_empty=True)
ink = paint("Oil", "201e2a", .24, .61)
tyre = paint("Rubber", "272432", .06, .69)
iron = paint("Girder", "484657", .66, .53)
zinc = paint("Galvanized", "a6aba4", .71, .36)
teal = paint("Depot green", "437a78", .41, .53)
navy = paint("Greatcoat", "2c3746", 0, .73)
wine = paint("Garnet lining", "852d35", .08, .71)
red = paint("Vermilion", "cd4930", .36, .57)
cream = paint("Bone", "edd6a9", .12, .65)
yellow = paint("Ochre", "e6a137", .27, .56)
brass = paint("Brass", "cc8d47", .82, .32)
gold = paint("Polished brass", "ffcd72", .74, .28)
lamp = paint("Tungsten", "ffcd77", 0, .08)
white = paint("Opal", "fff3cd", 0, .08)
stop = paint("Signal", "ff372c", 0, .07)


def finish(m, offset):
    obj = m.finish()
    uv = obj.data.uv_layers.new(name="Paper").data
    for f in obj.data.polygons:
        axis = max(range(3), key=lambda i: abs(f.normal[i]))
        a, b = ((1,2),(0,2),(0,1))[axis]
        for j in f.loop_indices:
            v = obj.data.vertices[obj.data.loops[j].vertex_index].co
            uv[j].uv = v[a], v[b]
    obj.location.x += offset
    return obj


def tube_path(m, material, points, radius, n=9):
    for start,end in zip(points,points[1:]):
        m.tube(material,start,end,radius,n=n)


def circle(m, material, height, radius, thick, n=32):
    tube_path(m,material,[(radius*cos(i*tau/n),radius*sin(i*tau/n),height)
                          for i in range(n+1)],thick)


def hound(offset):
    m = Mesh("Hound")
    m.solid(ink,(0,0,.465),(1.03,2.15,.35),.19)
    m.solid(yellow,(0,.677,.81),(1.28,1.031,.762),.21)
    m.solid(iron,(0,.668,1.191),(1.32,1.07,.073),.37)
    m.solid(yellow,(0,.669,1.24),(1.306,1.068,.072))
    m.solid(ink,(0,1.178,.508),(1.54,.21,.247),.28)
    # The cab is always empty.
    m.solid(tyre,(0,-.137,.77),(.661,.5,.146),.41)
    m.solid(tyre,(0,.079,1.005),(.626,.126,.461),.37,rot=(-12,0,0))
    m.tube(iron,(0,-.733,.751),(0,-.446,1.263),.036)
    m.tube(ink,(0,-.47,1.22),(0,-.446,1.263),.081)
    for j in range(18):
        a=j*tau/18
        b=(j+1)*tau/18
        def rim(t):
            return (.245*cos(t),-.446+.21*sin(t),1.263-.125*sin(t))
        m.tube(ink,rim(a),rim(b),.022)
        if not j%6: m.tube(iron,(0,-.446,1.263),rim(a),.021)
    m.solid(yellow,(0,-.98,.871),(1.408,.959,.529),.22)
    m.solid(iron,(0,-.99,1.118),(1.446,1.013,.057))
    m.solid(yellow,(0,-.99,1.163),(1.469,1.034,.072))
    m.box(ink,(0,-1.444,.894),(1.261,.155,.34))
    m.box(ink,(0,-1.06,.622),(1.258,.902,.185))
    for i in range(7):
        m.box(iron,((i-3)*.058,-1.527,.889),(.026,.035,.268))
    for i in range(10):
        m.tube(cream,((i-4.5)*.125,-1.451,.588),((i-4.5)*.125,-1.438,.411),.065,.004,4,False)
    for side in (-1,1):
        x=side*.427
        m.solid(zinc,(x,-1.528,.905),(.41,.095,.306),.4)
        m.solid(lamp,(x,-1.583,.905),(.347,.043,.242),.35)
        for d in (-1,0,1):
            m.box(white,(x+d*.081,-1.61,.905),(.021,.01,.197))
        m.box(ink,(x,-1.594,1.042),(.47,.176,.06),(0,-side*12,0))
        m.box(iron,(side*.69,-.156,.422),(.31,.674,.097))
        m.box(cream,(side*.648,.417,.815),(.015,.118,.62))
        for j in range(4):
            m.box(ink,(side*.65,.868,.853+.077*j),(.034,.371,.034))
        m.tube(iron,(side*.663,-.887,.537),(side*.752,-.887,.537),.128)
        m.tube(zinc,(side*.749,-.887,.537),(side*.762,-.887,.537),.076,n=6)
        for y in (.761,-.741):
            m.solid(yellow,(side*.723,y,.718),(.358,.912,.076))
        for j in range(3):
            m.box(ink,(side*.713,-1.259+.15*j,.885),(.024,.073,.257),(25,0,0))
        m.box(red,(side*.443,1.203,.867),(.182,.053,.11))
        tube_path(m,iron,[(side*.566,.384,1.24),(side*.566,.411,1.429),
                          (side*.566,.995,1.429),(side*.566,1.042,1.24)],.025)
    m.tube(ink,(0,.665,1.254),(0,.665,1.4),.146)
    m.tube(zinc,(0,.665,1.383),(0,.665,1.427),.132)
    finish(m,offset)
    m = Mesh("HoundLamp")
    m.tube(stop,(0,0,0),(0,0,.19),.119,.092,n=20)
    m.tube(ink,(0,0,.185),(0,0,.21),.098)
    finish(m,offset).location.yz=(.665,1.417)
    m = Mesh("Wheel")
    m.tube(tyre,(-.154,0,0),(.154,0,0),.313,n=28)
    for i in range(20):
        a=tau*i/20
        m.box(ink,(0,.308*sin(a),.308*cos(a)),(.313,.071,.037),(-degrees(a),0,0))
    for side in (-1,1):
        def rim_band(mat,a,b,r):
            m.tube(mat,(side*a,0,0),(side*b,0,0),r,n=24)
        rim_band(iron,.15,.165,.219)
        rim_band(yellow,.165,.174,.182)
        rim_band(ink,.174,.181,.156)
        rim_band(iron,.181,.21,.098)
        for j in range(6):
            a=tau*j/6
            y,z=.117*cos(a),.117*sin(a)
            m.tube(zinc,(side*.18,y,z),(side*.205,y,z),.017,n=6)
    wheel=finish(m,offset)
    for i,(x,y) in enumerate([(-.694,-.741),(.694,-.741),(-.694,.761),(.694,.761)]):
        ob=wheel if not i else wheel.copy()
        if i: bpy.context.collection.objects.link(ob)
        ob.location=(offset+x,y,.328)
    m=Mesh("Jaw",(0,-.887,.537))
    for s in [-1,1]:
        m.tube(iron,(s*.643,-.887,.537),(s*.643,-1.437,.309),.081)
    m.solid(iron,(0,-1.425,.304),(1.439,.487,.194),.28)
    m.box(zinc,(0,-1.674,.311),(1.48,.058,.16))
    for j in range(9):
        x=(j-4)*.135
        m.tube(cream,(x,-1.584,.388),(x,-1.554,.574),.066,.004,4,False)
        m.box(ink,(x,-1.706,.31),(.068,.017,.142),(0,24,0))
    ob=finish(m,offset)
    ob.rotation_euler.x=.264


def droplight(offset):
    # A suspended inspection hoist. The two lamps share one horizontal axle.
    m=Mesh("Hoist")
    m.tube(ink,(0,0,.18),(0,0,2.56),.05)
    m.tube(iron,(0,0,.18),(0,0,.53),.111)
    m.solid(teal,(0,0,.064),(.664,.546,.504),.321)
    m.tube(zinc,(-.824,0,0),(.824,0,0),.11)
    m.tube(iron,(0,-.198,.061),(0,-.338,.061),.192)
    m.tube(red,(0,-.339,.061),(0,-.361,.061),.142)
    for i in range(3):
        m.box(ink,(0,-.371,-.008+i*.067),(.197,.027,.024))
    for s in [-1,1]:
        tube_path(m,ink,[(.18*s,.042,.272),(.34*s,.044,.498),(.628*s,.037,.571),
                  (.913*s,.028,.471),(.952*s,.041,.151)],.027)
        m.tube(iron,(s*.363,0,0),(s*.429,0,0),.163)
    m.tube(iron,(0,0,-.306),(0,0,-.126),.187)
    m.tube(yellow,(0,0,-.349),(0,0,-.298),.174)
    finish(m,offset).location.z=2.465
    m=Mesh("Lamps")
    for s in [-1,1]:
        x=s*.825
        m.solid(iron,(x,0,0),(.784,.555,.657),.32)
        m.solid(teal,(x,.129,0),(.699,.491,.574),.31)
        m.solid(brass,(x,-.272,0),(.81,.123,.674),.43)
        m.solid(lamp,(x,-.336,0),(.748,.097,.61),.41)
        m.solid(white,(x,-.38,0),(.57,.031,.464),.23)
        m.tube(zinc,(x+s*.38,0,0),(x+s*.476,0,0),.124,n=8)
        for i in range(-2,3):
            dx=x+i*.16
            tube_path(m,ink,[(dx,-.281,-.335),(dx,-.468,-.32),(dx,-.468,.32),(dx,-.281,.335)],.014)
        for i in range(-1,2):
            h=i*.188
            tube_path(m,ink,[(x-.401,-.252,h),(x-.405,-.468,h),(x+.405,-.468,h),(x+.401,-.252,h)],.016)
        m.box(iron,(x,-.201,.35),(.877,.657,.05),(-6,0,0))
        for j in range(4):
            m.box(ink,(x,.37,.122-j*.079),(.393,.072,.028))
    ob=finish(m,offset)
    ob.location.z=2.465
    ob.rotation_euler.x=.31
    m=Mesh('Line')
    m.tube(ink,(0,0,0),(0,0,-1),.034)
    ob=finish(m,offset)
    ob.location.z=2.18
    ob.scale.z=.478
    m=Mesh("Grapple")
    m.tube(iron,(0,0,0),(0,0,-.233),.107)
    m.tube(red,(0,0,-.045),(0,0,-.133),.117)
    m.tube(brass,(0,0,-.168),(0,0,-.228),.129)
    for j in range(3):
        a=tau*j/3+.23
        pts=[(0,-.186),(.067,-.362),(.206,-.477),(.301,-.454),(.376,-.357),(.404,-.19)]
        for i,((r,z),(r2,z2)) in enumerate(zip(pts,pts[1:])):
            m.tube(iron if i<3 else zinc,(r*cos(a),r*sin(a),z),
                   (r2*cos(a),r2*sin(a),z2),.064-i*.007,.003 if i==4 else .059-i*.007,n=8)
    finish(m,offset).location.z=1.702


def turnstile(offset):
    m=Mesh("Turnstile")
    m.solid(ink,(0,0,.096),(.939,.928,.192))
    m.solid(teal,(0,0,.229),(.735,.724,.19))
    for x in [-.355,.355]:
        for y in [-.352,.352]:
            m.tube(zinc,(x,y,.18),(x,y,.24),.052,n=6)
    m.tube(iron,(0,0,.271),(0,0,1.345),.218,.158,n=20)
    m.solid(teal,(0,0,1.591),(.598,.623,1.018),.26)
    m.box(cream,(0,-.316,1.347),(.371,.02,.197))
    m.box(ink,(0,-.335,1.374),(.293,.023,.04))
    m.box(ink,(0,-.338,1.266),(.113,.021,.02))
    for s in (-1,1):
        for i in range(6):
            m.box(iron,(.305*s,0,1.361+i*.082),(.032,.347,.043))
        m.tube(zinc,(s*.265,0,1.946),(s*.356,0,1.946),.059,n=6)
    m.tube(ink,(0,0,1.989),(0,0,2.645),.071)
    for s in [-1,1]:
        a=s*.59
        for j in range(-3,4):
            m.box(cream if j%2 else red,(j*.215*cos(a),.048*s,2.53+j*.215*sin(a)),
                  (.217,.088,.164),(0,-degrees(a),0))
    m.tube(iron,(0,-.056,2.53),(0,-.131,2.53),.106,n=6)
    m.tube(ink,(0,-.301,1.819),(0,-.49,1.819),.33,n=24)
    m.tube(zinc,(0,-.485,1.819),(0,-.503,1.819),.269,n=24)
    m.solid(iron,(0,-.446,2.131),(.791,.744,.072),.31,rot=(6,0,0))
    m.tube(brass,(0,0,1.015),(0,0,1.107),.301)
    finish(m,offset)
    m=Mesh("SignalLens")
    m.tube(stop,(0,0,0),(0,-.073,0),.226,.172,n=28)
    m.tube(lamp,(0,-.073,0),(0,-.082,0),.073,n=20)
    ob=finish(m,offset)
    ob.location.yz=(-.503,1.819)
    m=Mesh("Sweeper")
    m.tube(iron,(0,0,-.314),(0,0,.307),.326,n=24)
    for z in [-.263,.263]:m.tube(yellow,(0,0,z-.049),(0,0,z+.049),.336,n=24)
    for j in range(3):
        a=tau*j/3
        def strip(x,y,z,sz,mat):
            m.box(mat,(x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z),sz,(0,0,degrees(a)))
        strip(1.457,0,0,(2.33,.163,.209),iron)
        for k in range(8):
            strip(.569+.257*k,0,0,(.258,.187,.223),cream if k%2 else red)
        strip(.387,0,0,(.308,.283,.369),teal)
        strip(2.562,0,0,(.241,.266,.326),ink)
        strip(2.581,0,0,(.099,.283,.334),stop)
        m.tube(zinc,(.407*cos(a),.407*sin(a),.17),(.407*cos(a),.407*sin(a),.226),.078,n=6)
    finish(m,offset).location.z=.666


def bellman(offset):
    # Everything above the clapper is a single carved figure.
    m=Mesh("Bellman")
    def lathe(mat,h,r,h2,r2=None):
        m.tube(mat,(0,0,h),(0,0,h2),r,r2,n=40)
    lathe(ink,.596,.718,.703,.671)
    lathe(gold,.61,.734,.667,.727)
    lathe(brass,.663,.725,.821,.574)
    lathe(brass,.821,.574,1.047,.484)
    lathe(brass,1.047,.484,1.298,.45)
    lathe(gold,.779,.621,.819,.59)
    lathe(wine,.844,.571,.941,.529)
    lathe(gold,.943,.534,.973,.52)
    for i in range(16):
        a=tau*i/16
        m.box(gold,(.557*sin(a),-.557*cos(a),.893),(.059,.039,.058),(0,45,degrees(a)))
    # Fitted uniform, peaked cap and the single ticket in place of a face.
    lathe(navy,1.123,.539,1.596,.366)
    lathe(ink,1.453,.435,1.565,.424)
    m.solid(navy,(0,0,1.794),(.888,.678,.721),.37,.61)
    m.solid(ink,(0,-.013,2.271),(.488,.501,.547),.47,.73)
    for s in [-1,1]:
        m.tube(navy,(s*.361,0,1.992),(s*.563,.08,1.617),.185,.126)
        m.tube(navy,(s*.563,.08,1.617),(s*.314,.312,1.355),.125,.089)
        m.tube(gold,(s*.523,.114,1.564),(s*.501,.137,1.542),.125)
        m.tube(wine,(s*.444,.026,1.866),(s*.491,.047,1.772),.184,.161)
        m.tube(cream,(s*.109,-.341,1.766),(s*.199,-.294,2.045),.017)
        m.solid(gold,(s*.422,0,2.043),(.365,.431,.088),.42,rot=(0,14*s,0))
        m.tube(brass,(s*.199,0,2.277),(s*.285,0,2.277),.082)
        for h in (1.636,1.77,1.904):
            m.tube(gold,(s*.094,-.314,h),(s*.094,-.358,h),.033,n=10)
    m.box(gold,(0,-.424,1.516),(.182,.078,.133))
    m.box(ink,(0,-.471,1.516),(.122,.014,.074))
    m.solid(wine,(0,0,2.065),(.697,.647,.179),.52,.57)
    m.plate(red,-.36,.065,[(-.32,2.088),(-.186,1.711),(-.213,1.617),(-.138,1.664),(-.097,1.633),(-.112,2.053)])
    m.box(lamp,(0,-.239,2.302),(.129,.047,.242))
    for i in range(3): m.box(ink,(0,-.268,2.23+.06*i),(.067,.012,.015))
    lathe(ink,2.386,.279,2.566,.317)
    lathe(red,2.423,.295,2.503,.316)
    lathe(navy,2.513,.321,2.629,.426)
    lathe(iron,2.627,.434,2.685,.426)
    m.solid(ink,(0,-.195,2.433),(.767,.644,.064),.37,.77,(-9,0,0))
    m.box(gold,(0,-.341,2.549),(.135,.074,.135),(0,45,0))
    m.tube(ink,(0,-.371,2.55),(0,-.388,2.55),.041,n=8)
    finish(m,offset)
    m=Mesh("Clapper")
    m.tube(ink,(0,0,0),(0,0,-.756),.044)
    m.solid(brass,(0,0,-.743),(.329,.329,.364),.96,1)
    m.tube(lamp,(0,0,-.785),(0,0,-.712),.172,n=24)
    finish(m,offset).location.z=1.225


hound(-5.65)
droplight(-2.72)
turnstile(1.39)
bellman(5.677)
export(HERE/'yard-guard.glb')
sys.path.insert(0, str(HERE))
from poses import save_blocking
save_blocking(HERE / 'yard-guard.blend')

# A separate effect mesh for the floor projection and sound wave.
bpy.ops.wm.read_factory_settings(use_empty=True)
lamp = paint("Tungsten", "ffcd77", 0, .08)
red = paint("Vermilion", "cd4930", .36, .57)
m=Mesh("Pulse")
circle(m,lamp,0,1,.009,72)
circle(m,red,0,.969,.006,72)
finish(m,0)
export(HERE/'pulse.glb')
