"""Rebuild the shared frame from the artist's Meridian library and new feed parts."""
import sys
from pathlib import Path
from math import cos, sin, tau
import bpy

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from export import export
from weapon_parts import Part, finish

if bpy.data.filepath or not bpy.app.background:
    raise RuntimeError("Run in an empty background Blender process")
bpy.ops.wm.open_mainfile(filepath=str(HERE/'lever.blend'))
bpy.context.preferences.filepaths.save_version = 0
# Material overrides are local to this copy of the Meridian library. Keep the
# original slot names for artists moving a part between the two source files.
def tone(name, rgb, metal, rough):
    m = bpy.data.materials[name]
    m.diffuse_color = (*rgb,1)
    shader = m.node_tree.nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value = (*rgb,1)
    shader.inputs['Metallic'].default_value = metal
    shader.inputs['Roughness'].default_value = rough
    return m


blue = tone("Midnight blue", (.038,.061,.092), .85,.39)
black = tone("Black oxide", (.014,.019,.026), .75,.47)
steel = tone("Satin steel", (.119,.156,.184), .8,.36)
silver = tone("Nickel", (.336,.351,.354), .88,.30)
brass = tone("Sun brass", (.128,.104,.084), .75,.40)
tone("Antique brass", (.066,.055,.048), .72,.46)
tone("Oxblood leather", (.105,.038,.022), .04,.53)
tone("Coated glass", (.018,.12,.126), .27,.16)
ember = tone("Sight dot", (.88,.225,.028), .23,.13)
inlay = finish('Tarnished brass',(.45,.255,.079),.74,.41)
wood = bpy.data.materials['Walnut']
cut = finish('Walnut recess',(.058,.018,.008),.02,.64)
dark = bpy.data.materials['Cavity']


def replace(p, keys=None):
    # Preserve the layout on the artist's parts tray and any socket transforms.
    old = bpy.data.objects[p.name]
    pos = old.location.copy()
    children = [(child, child.matrix_local.copy()) for child in old.children]
    bpy.data.objects.remove(old, do_unlink=True)
    obj = p.finish(pos, keys=keys)
    for child, matrix in children:
        child.parent = obj
        child.matrix_local = matrix


def screw(p, y, z, x, r, angle, mat=steel):
    p.pin(y,z,x-.0012,r*1.2,dark)
    p.pin(y,z,x,r,mat)
    for side in (-1,1):
        p.curve([(y+k*cos(angle),z+k*sin(angle)) for k in (-.81*r,.81*r)],
                .17*r,dark,x=(x+.002)*side)


# A common forged frame. The flat side plate carries a travelling slide, a
# witness strip for capacity and three small diagonal cuts as a maker's mark.
p = Part('body')
p.shell([(-.009,.044,.052,.008),(.001,.061,.067,.005),(.026,.073,.085,0),
         (.146,.073,.085,0),(.18,.069,.079,.003),(.19,.061,.068,.005)],blue,.26)
p.box(.006,.189,.074,.029,.028,black,p=.32)
p.box(.013,.178,.063,.011,.045,blue)
p.box(.018,.17,.078,.049,-.011,black,r=.003,p=.29)
p.box(.02,.168,.08,.045,-.011,blue,r=.002,p=.29)
p.box(.044,.156,.082,.009,-.026,dark,r=.002)
p.box(.078,.162,.076,.019,.022,dark,p=.39)
p.box(.088,.16,.077,.012,.023,steel,r=.0015,p=.3)
p.box(.149,.158,.078,.012,.023,blue)
p.box(.137,.188,.058,.013,-.04,black)
screw(p,.031,-.013,.04,.006,.51)
screw(p,.162,-.011,.04,.0048,-.9)
for side in (-1,1):
    p.box(.014,.032,.01,.011,.055,black,x=.016*side)
    p.box(.02,.027,.005,.002,.061,steel,x=.016*side)
    for i in range(6):
        y = .016+.0068*i
        p.curve([(y,.015),(y+.005,.039)],.00155,dark,.0369*side)
    for i in range(3):
        y = .05+.005*i
        p.curve([(y,-.013),(y+.005,-.004)],.0013,inlay,.0401*side)
p.curve([(.093,-.038),(.087,-.05),(.084,-.065),(.088,-.075),
         (.094,-.08),(.1,-.082)],.0035,steel,width=1.56)


def reinforce(x,y,z):
    w = min(1,max(0,(y-.04)/.06))*min(1,max(0,(abs(z)-.027)/.016))
    return x*(1+.14*w), y, z+min(0,z)*.12*w


replace(p, {'reinforced':reinforce})
p = Part('indicator')
for side in (-1,1):
    p.box(0,.004,.003,.005,0,inlay,x=.041*side,r=.0005)
replace(p)

# A straighter walnut grip with checkering between two countersunk heads.
p = Part('handle')
p.shell([(-.008,.043,.05,0),(.016,.06,.079,0),(.035,.06,.078,0),
         (.064,.058,.068,-.004),(.123,.058,.069,-.005),
         (.156,.06,.075,-.006),(.166,.057,.074,-.007)],wood,.49)
p.box(.158,.164,.061,.076,-.007,brass,p=.52)
p.box(.163,.17,.062,.077,-.007,black,p=.51)
for side in (-1,1):
    # Keep the pattern inside the dark border, including the tips of the diamonds.
    contour = [(.055,-.003),(.067,.014),(.123,.013),(.137,-.006),
               (.123,-.023),(.067,-.022),(.055,-.003)]
    p.curve(contour,.00125,cut,.029*side)
    for tilt in (-1,1):
        for i in range(10):
            y = .076+i*.00435
            p.curve([(y-.009*tilt,-.022),(y,-.004),(y+.009*tilt,.013)],
                    .00075,cut,x=.029*side)
screw(p,.045,-.004,.0294,.0046,.75,brass)
screw(p,.144,-.006,.0294,.0046,-.39,brass)


def wrist(x,y,z):
    t = min(1,max(0,(y-.03)/.12))
    return x*(1-.21*t), y, z*(1-.52*t)+.019*t


replace(p, {'wrist':wrist})

p = Part('stock')
p.shell([(0,.052,.052,0),(.029,.054,.054,.005),(.071,.055,.052,.02),
         (.105,.057,.056,.028),(.128,.061,.068,.027),(.145,.068,.095,.017),
         (.167,.072,.103,.021),(.221,.073,.117,.034),(.295,.076,.15,.06),
         (.31,.077,.154,.062)],wood,.57)
p.shell([(.297,.076,.152,.06),(.301,.078,.155,.061),
         (.308,.079,.156,.062),(.31,.077,.154,.062)],black,.59)
for side in (-1,1):
    # An inset sling slot follows the fall of the stock.
    p.curve([(.264,.055),(.27,.08)],.005,brass,.037*side)
    p.curve([(.264,.055),(.27,.08)],.0031,dark,.039*side)


def comb(x,y,z):
    t = min(1,max(0,(y-.115)/.04))*min(1,max(0,(.31-y)/.04))
    return x,y,z-.021*t*max(0,min(1,(.026-z)/.04))


def straight(x,y,z):
    # A straighter wrist on fast builds. Keep both the heel and pad attached.
    weight = min(1,max(0,(y-.012)/.065))*min(1,max(0,(.3-y)/.135))
    return x*(1+.12*weight),y,z+(z-.025)*.27*weight-.018*weight


replace(p, {'comb':comb, 'straight':straight})

# Taper the long stretches and keep the crown dark, even in direct light.
p = Part('barrel')
p.shell([(-.004,.044,.044,0),(.001,.046,.046,0),(.032,.046,.046,0),
         (.043,.04,.04,0),(.067,.038,.038,0),(.16,.035,.035,0)],blue,1,48)
p.tube(.008,.012,.0238,black)
p.tube(.029,.033,.0234,brass)
p.tube(.156,.181,.0178,blue,.011)
p.tube(.157,.17,.012,dark)
p.tube(.176,.179,.018,black,.016)
replace(p)
p = Part('bands')
p.tube(0,.005,.024,black,.019)
p.tube(.001,.0025,.0243,steel,.022)
replace(p)
p = Part('sight')
p.tube(.01,.028,.0195,black,.0165)
p.shell([(.006,.011,.009,.021),(.013,.011,.018,.025),
         (.021,.01,.018,.025),(.03,.01,.008,.021)],black,.21)
p.tube(.011,.022,.0022,ember,z=.033)
replace(p)


# A tapered fore-end with an inset finger groove.
p = Part('fore')
p.shell([(-.003,.061,.053,0),(.008,.074,.064,0),(.029,.075,.065,0),
         (.114,.068,.062,.002),(.156,.067,.061,.003),(.175,.062,.059,.003)],wood,.49)
p.box(.002,.01,.075,.068,0,black,p=.51)
p.box(.16,.178,.07,.063,.003,blue,p=.56)
p.box(.159,.162,.071,.064,.003,brass,p=.55)
for side in (-1,1):
    for j in range(2):
        z=.006-j*.007
        path=[(.024,z),(.033,z+.001),(.11,z+.003),(.139,z+.003),(.147,z+.002)]
        groove=len(p.points)
        p.curve(path,.0021,cut,x=.037*side)
        for i in range(groove,len(p.points)):
            x,y,z0=p.points[i]
            p.points[i]=(x-side*.0036*min(1,max(0,(y-.03)/.084)),y,z0)
replace(p)

# On compact builds the top slide retreats into the receiver as the
# cylinder grows. A short rib and rod under the barrel pick up its profile.
p = Part('slide_shell')
p.shell([(-.015,.068,.066,-.008),(.018,.068,.066,-.008),
         (.087,.066,.064,-.007),(.102,.063,.051,0),(.144,.055,.05,0),
         (.153,.05,.044,0)],blue,.26)
p.box(-.004,.142,.054,.009,.023,black)
p.box(.001,.075,.07,.006,-.012,black)
for side in (-1,1):
    for i in range(4):
        y=.097+.008*i
        p.curve([(y,.003),(y+.006,.019)],.0014,black,(.031-.00055*i)*side)
p.finish((0,-.58,-.715))

p = Part('underlug')
p.shell([(-.004,.048,.058,-.01),(.015,.045,.058,-.01),
         (.039,.042,.047,-.013),(.144,.037,.035,-.016),
         (.162,.032,.021,-.01)],blue,.32)
p.tube(.013,.146,.008,black,z=-.023)
for side in (-1,1):
    p.tube(.022,.139,.0055,steel,z=-.022,x=.019*side)
    p.tube(.12,.14,.006,black,z=-.022,x=.019*side)
p.finish((0,-.312,-.715))

# Box magazine with a curved spine, pressed ribs, inspection ports and a rolled foot.
p = Part('boxmag')
p.shell([(-.008,.056,.077,0),(.013,.063,.089,0),(.078,.062,.087,.001),
         (.126,.062,.086,.009),(.175,.064,.085,.023),(.20,.065,.085,.035)],blue,.24)
p.box(-.008,.023,.069,.095,0,black,p=.3)
p.box(.019,.025,.07,.096,0,brass)
for side in (-1,1):
    for z in (-.025,0,.025):
        p.curve([(.031,z),(.076,z),(.124,z+.008),(.17,z+.021),(.198,z+.034)],
                .0027,black,x=.031*side)
    for i in range(4):
        p.box(.037+.014*i,.041+.014*i,.004,.006,0,inlay,x=.033*side)
p.shell([(.181,.069,.092,.025),(.2,.07,.096,.034),(.21,.069,.095,.039)],black,.26)
p.box(.189,.192,.071,.098,.029,blue)
p.finish((0,.128,-.334))

p = Part('cylinder')
p.tube(0,.119,.068,blue)
for i in range(6):
    a = i*tau/6
    x,z = cos(a)*.046, sin(a)*.046
    p.tube(-.001,.12,.013,black,z=z,x=x)
    p.tube(-.003,.003,.009,brass,z=z,x=x)
    x,z = cos(a)*.059, sin(a)*.059
    p.tube(.032,.115,.012,black,z=z,x=x)
p.tube(.003,.015,.07,black)
p.tube(.015,.018,.069,steel)
p.tube(.109,.117,.071,blue)
p.finish((0,.375,-.317))

# A heat shield telescopes over the common barrel as the rate rises.
p = Part('jacket')
p.box(0,.267,.088,.094,0,blue,r=.004,p=.36)
p.box(.005,.014,.092,.098,0,black,p=.34)
p.box(.248,.263,.092,.098,0,black,p=.34)
p.box(.247,.25,.094,.1,0,steel,p=.35)
p.box(.01,.256,.05,.009,.047,black)
for i in range(9):
    y = .021+i*.025
    p.box(y,y+.018,.091,.018,.013,steel,p=.53)
    p.box(y+.001,y+.017,.093,.015,.013,dark,p=.5)
    p.box(y,y+.014,.044,.008,.053,blue,r=.001)
    p.box(y,y+.017,.09,.006,-.015,dark,r=.001)
screw(p,.013,-.009,.046,.0043,.65)
screw(p,.255,-.009,.046,.0043,.24)
p.finish((0,-.55,-.528))

p = Part('drum')
p.box(-.017,.061,.06,.084,0,black)
p.pin(.111,0,.055,.095,black)
p.pin(.111,0,.058,.083,blue)
p.pin(.111,0,.061,.077,blue)
p.pin(.111,0,.063,.032,black)
p.pin(.111,0,.065,.026,brass)
p.pin(.111,0,.067,.013,blue)
for side in (-1,1):
    for i in range(8):
        a=i*tau/12
        p.curve([(.111+r*cos(a),r*sin(a)) for r in (.037,.069)],.002,black,.063*side)
start = len(p.points)
p.shell([(-.056,.18,.18,0),(-.05,.19,.19,0),(.05,.19,.19,0),(.056,.18,.18,0)],black,1,48,axis='X')
for i in range(start,len(p.points)):
    x,y,z=p.points[i]
    p.points[i]=(x,y+.111,z)
p.finish((0,-.223,-.525))

p = Part('pump')
sections = [(0,.057,.066,0),(.012,.08,.076,0)]
for i in range(12):
    y=.021+i*.012
    sections.extend([(y,.08,.076,0),(y+.0017,.076,.072,0),
                     (y+.004,.076,.072,0),(y+.0057,.08,.076,0)])
    p.box(y+.0016,y+.004,.0765,.0725,0,cut,r=.0003,p=.48)
sections.extend([(.16,.08,.076,0),(.175,.062,.064,0)])
p.shell(sections,wood,.48)
for y in (.005,.163):
    p.box(y,y+.007,.079,.075,0,black,p=.5)
p.finish((0,.041,-.543))

p = Part('second')
p.tube(-.008,.25,.029,blue,.019)
p.tube(.023,.22,.02,dark)
p.tube(.233,.247,.031,steel,.026)
p.tube(.23,.236,.032,brass,.025)
p.finish((0,.253,-.525))
bpy.context.scene['notes'] = "One frame for all stat combinations. The bottom rows hold alternate feeds, shrouds and barrel profiles."
bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'forge.blend'), compress=True)
export(HERE.parent/'assets'/'forge.glb')
