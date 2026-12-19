"""Create the editable Meridian collection from a fresh headless Blender session."""
from math import sin, cos, tau
from pathlib import Path
import sys
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from export import export
from weapon_parts import Part, finish, walnut

if not bpy.app.background or bpy.data.filepath:
    raise RuntimeError("Start with a new background Blender process")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'

blue = finish("Midnight blue", (.046,.081,.132), .81,.34)
ink = finish("Black oxide", (.016,.024,.038), .73,.38)
steel = finish("Satin steel", (.235,.31,.38), .82,.32)
silver = finish("Nickel", (.55,.64,.68), .76,.29)
gold = finish("Sun brass", (.81,.394,.082), .76,.32)
bronze = finish("Antique brass", (.43,.155,.035), .71,.38)
wood = finish("Walnut", (.36,.103,.029), .05,.39)
walnut(wood)
leather = finish("Oxblood leather", (.211,.041,.016), .02,.56)
rubber = finish("Butt pad", (.013,.019,.026), .035,.72)
black = finish("Cavity", (.002,.003,.006), .1,.68)
enamel = finish("Teal enamel", (.016,.45,.406), .32,.23)
lens = finish("Coated glass", (.012,.194,.196), .48,.16)
ember = finish("Sight dot", (.95,.17,.012), .24,.12)


def stamp(p, y, z, x, r):
    # Eight rays around a teal stone, repeated on the grip and stock.
    p.pin(y,z,x,r,bronze)
    p.pin(y,z,x+.0012,.86*r,ink)
    for side in (-1,1):
        for j in range(8):
            a = tau*j/8
            end = r*(.8 if j%2==0 else .57)
            p.curve([(y+k*cos(a),z+k*sin(a)) for k in (.26*r, end)],
                    r*.072, gold, (x+.0033)*side)
    p.pin(y,z,x+.0027,.33*r,gold)
    p.pin(y,z,x+.0035,.23*r,enamel)


def octagon(p, profile, material, inner=None):
    # A flat-sided outer barrel, bevelled at each corner, with an open bore.
    ring = []
    for i in range(8):
        for a in (-.025,.025):
            angle = (i+.5)*tau/8 + a
            ring.append((cos(angle),sin(angle)))
    points = list(profile)
    if inner:
        points += [(profile[-1][0],inner),(profile[0][0],inner),profile[0]]
    for j,(y,r) in enumerate(points):
        m = len(p.points)
        p.points.extend((x*r,y,z*r) for x,z in ring)
        if not j:
            continue
        for i in range(16):
            k = (i+1)%16
            u, v = points[j-1][0], y
            p.face([m+i-16,m+i,m+k,m+k-16],material,
                   [(u,i/16),(v,i/16),(v,(i+1)/16),(u,(i+1)/16)],False)


def save(p, keys=None):
    return p.finish((0,0,0), keys=keys)


# The brass frame and rear sight remain in every form.
p = Part('body')
p.shell([(-.009,.045,.058,0),(.001,.063,.079,.001),(.029,.078,.096,0),
         (.058,.08,.102,.001),(.143,.08,.102,.001),(.177,.073,.095,.003),
         (.19,.069,.084,.003)],gold,.38)
p.box(.013,.169,.083,.077,-.003,bronze,r=.008,p=.5)
p.box(.018,.166,.084,.071,-.003,gold,r=.007,p=.48)
p.box(.043,.165,.085,.018,-.026,ink,r=.003,p=.54)
p.box(.065,.161,.085,.022,.012,bronze,r=.005,p=.66)
p.box(.07,.157,.086,.017,.012,blue,r=.004,p=.64)
stamp(p,.036,.006,.042,.024)
p.pin(.173,-.007,.038,.013,ink)
p.pin(.173,-.007,.039,.008,silver)
p.pin(.173,-.007,.040,.003,black)
p.box(.016,.183,.055,.018,.044,ink,r=.004)
p.box(.042,.157,.041,.006,.054,steel)
for side in (-1,1):
    p.box(.017,.038,.012,.019,.057,blue,x=.017*side)
    p.tube(.016,.023,.0029,enamel,z=.061,x=.017*side)
    for i in range(3):
        y = .088 + i*.021
        p.curve([(y-.008,.006),(y,.012),(y-.008,.018)],.0015,gold,.043*side)
p.curve([(.093,-.038),(.088,-.052),(.085,-.066),(.088,-.079),
         (.096,-.084),(.101,-.084)],.004,bronze,width=1.4)
p.box(.14,.185,.047,.017,-.041,ink)
def reinforce(x,y,z):
    # Leave the pin line and shared mounting plane fixed.
    w = min(1,max(0,(y-.04)/.06))*min(1,max(0,(abs(z)-.027)/.016))
    return x*(1+.17*w), y, z + min(0,z)*.19*w
receiver = save(p, {'reinforced':reinforce})
mount = bpy.data.objects.new("scope_mount",None)
scene.collection.objects.link(mount)
mount.parent = receiver
mount.location = (0,.081,.051)
mount.empty_display_size = .017

p = Part('indicator')
for side in (-1,1):
    p.box(0,.006,.004,.011,0,gold,x=.043*side,r=.001)
save(p)

p = Part('handle')
p.shell([(-.009,.042,.052,-.001),(.009,.06,.083,-.001),(.034,.067,.092,-.002),
         (.053,.065,.081,-.005),(.091,.061,.07,-.005),(.129,.066,.08,-.008),
         (.148,.071,.096,-.019),(.162,.07,.101,-.026),(.169,.062,.096,-.028)],wood,.66)
p.shell([(.156,.071,.101,-.024),(.16,.073,.105,-.025),(.167,.071,.106,-.027),
         (.17,.065,.097,-.027)],gold,.61)
p.shell([(.169,.067,.1,-.027),(.173,.062,.09,-.028)],blue,.64)
stamp(p,.066,-.004,.032,.017)
p.pin(.141,-.016,.034,.0055,gold)
for side in (-1,1):
    for j in range(5):
        y = .094+.008*j
        p.curve([(y,-.024),(y+.004,-.007),(y,.01)],.001,bronze,x=.031*side)
def wrist(x,y,z):
    t = min(1,max(0,(y-.03)/.12))
    return x*(1-.21*t), y, z*(1-.52*t)+.019*t
save(p,{'wrist':wrist})

p = Part('hammer')
p.curve([(.004,-.006),(-.013,.003),(-.019,.023),(-.026,.038),(-.044,.047)],
        .0083,steel,width=1.52)
p.box(-.053,-.027,.027,.012,.046,blue,p=.48)
for i in range(4):
    y = -.051 + .006*i
    p.box(y,y+.003,.026,.003,.052,gold,r=.0006)
p.pin(-.02,.025,.012,.0055,gold)
save(p)

# The guard is hinged. The larger loop grows out of its rear edge.
# Both parts use +Y toward the heel and +Z down when assembled.
p = Part('lever')
p.curve([(0,-.004),(-.003,.017),(.001,.039),(.014,.052),(.034,.056),(.06,.055),
         (.073,.05),(.083,.038),(.09,.009),(.09,-.005)],.005,bronze,width=2.1)
p.pin(0,.002,.026,.009,blue)
p.pin(0,.002,.027,.006,gold)
p.box(-.008,.009,.051,.014,.002,bronze)
save(p)
p = Part('loop')
p.curve([(0,.007),(.017,.04),(.036,.063),(.067,.077),(.106,.081),
         (.136,.077),(.151,.064),(.155,.047),(.149,.032),(.131,.024),
         (.092,.018),(.056,.011),(.026,-.002),(.015,-.013),(.009,-.018)],
        .0068,blue,width=1.71)
p.curve([(.033,.061),(.067,.077),(.106,.081),(.13,.078)],.009,leather,width=1.52)
for i in range(7):
    y = .059+i*.011
    z = .079 - (y-.102)**2*2.4
    p.box(y,y+.003,.029,.021,z,gold if i in (0,6) else bronze,p=.68,r=.0007)
p.pin(.149,.049,.011,.006,gold)
save(p)

p = Part('bolt')
for side in (-1,1):
    p.box(0,.078,.014,.014,0,ink,x=.037*side)
    p.box(.004,.074,.011,.009,0,steel,x=.04*side)
    for k in range(3):
        y = .01+k*.008
        p.box(y,y+.003,.005,.01,0,bronze,x=.044*side)
save(p)

p = Part('lug')
p.box(-.008,.036,.043,.037,.004,blue,p=.48,r=.006)
p.pin(.009,-.003,.021,.009,bronze)
p.pin(.009,-.003,.022,.005,silver)
save(p)

p = Part('barrel')
octagon(p,[(-.005,.021),(.002,.023),(.033,.023),(.043,.021),
           (.157,.019),(.18,.019),(.181,.018)],blue,.010)
octagon(p,[(0,.024),(.004,.026),(.012,.026),(.014,.024)],bronze,.0215)
octagon(p,[(.015,.024),(.02,.024)],steel,.021)
octagon(p,[(.174,.0197),(.18,.0197),(.181,.0187)],gold,.016)
p.tube(.035,.16,.011,black)
save(p)
p = Part('bands')
p.tube(0,.008,.025,gold,.019)
p.tube(.003,.007,.0254,ink,.024)
save(p)
p = Part('sight')
p.tube(.006,.032,.022,ink,.017)
p.tube(.023,.028,.023,gold,.019)
p.box(.006,.029,.011,.019,.026,steel)
p.tube(.009,.027,.004,ember,z=.035)
save(p)

p = Part('tube')
p.tube(-.002,.232,.019,blue)
p.tube(.212,.232,.02,steel)
save(p)
p = Part('clamp')
p.box(0,.02,.061,.105,.024,ink,r=.005,p=.72)
p.box(.004,.01,.062,.106,.024,gold,p=.72)
p.tube(.017,.029,.021,bronze)
p.tube(.028,.033,.019,blue)
p.pin(.013,.022,.03,.005,steel)
save(p)
p = Part('fore')
p.shell([(-.004,.062,.055,0),(.005,.073,.068,0),(.016,.077,.067,0),
         (.03,.076,.066,0),(.11,.069,.062,.002),(.152,.066,.059,.003),
         (.169,.071,.064,.002),(.178,.064,.055,.004)],wood,.56)
p.box(.002,.012,.076,.069,0,bronze,p=.59)
p.box(.158,.177,.074,.067,.003,blue,p=.62)
p.box(.163,.167,.075,.068,.003,gold,p=.62)
for side in (-1,1):
    p.curve([(.019,.004),(.07,.006),(.148,.006)],.0016,bronze,.034*side)
    for j in range(7):
        y = .039+j*.014
        p.curve([(y,-.013),(y+.009,-.004)],.0012,ink,(.037-.00055*j)*side)
save(p)

p = Part('stock')
p.shell([(0,.052,.052,0),(.029,.054,.054,.005),(.067,.055,.053,.02),
         (.101,.059,.058,.031),(.125,.065,.068,.032),(.141,.071,.098,.025),
         (.163,.073,.104,.029),(.221,.073,.12,.042),(.296,.076,.151,.061),
         (.31,.077,.154,.062)],wood,.67)
p.shell([(.292,.077,.152,.06),(.298,.078,.155,.061),
         (.307,.079,.156,.062),(.31,.077,.154,.062)],bronze,.63)
stamp(p,.238,.037,.037,.023)
for side in (-1,1):
    p.curve([(.145,.023),(.185,.032),(.207,.036)],.0018,gold,.036*side)
    p.curve([(.264,.041),(.292,.045)],.0018,gold,.037*side)
    p.curve([(.149,.063),(.196,.081),(.287,.117)],.0019,leather,.023*side)
def comb(x,y,z):
    t = min(1,max(0,(y-.115)/.04))*min(1,max(0,(.31-y)/.04))
    return x,y,z-.021*t*max(0,min(1,(.026-z)/.04))
save(p,{'comb':comb})
p = Part('pad')
p.box(0,.005,.08,.158,0,gold,p=.61)
p.box(.004,.022,.082,.16,0,rubber,r=.004,p=.62)
p.box(.012,.016,.083,.161,0,ink,p=.62)
save(p)
p = Part('cheek')
p.box(-.007,.153,.075,.045,.011,blue,r=.007,p=.53)
p.box(-.01,.155,.077,.031,.027,leather,r=.008,p=.58)
for y in (.013,.133):
    p.box(y,y+.011,.08,.05,.016,bronze,r=.002,p=.53)
    p.pin(y+.005,.005,.04,.004,gold)
save(p)

# Scope mount is the object origin. The bell flares in the last morph.
p = Part('optic')
p.box(-.059,.099,.052,.013,.005,ink)
for y in (-.045,.062):
    p.box(y,y+.024,.039,.034,.022,steel)
    p.tube(y,y+.024,.033,ink,z=.057)
    p.tube(y+.004,y+.008,.034,gold,z=.057)
    p.pin(y+.014,.025,.021,.006,bronze)
p.tube(-.116,.163,.025,blue,z=.057)
p.tube(-.122,-.067,.034,ink,z=.057)
p.tube(-.13,-.12,.035,steel,.028,z=.057)
p.tube(-.124,-.12,.029,lens,z=.057)
p.tube(-.083,-.076,.035,gold,z=.057)
for j in range(4):
    y = -.115+.006*j
    p.tube(y,y+.003,.035,steel,z=.057)
p.tube(.003,.04,.032,ink,z=.057)
p.pin(.02,.057,.032,.018,steel)
p.pin(.02,.057,.034,.013,gold)
p.pin(.02,.057,.036,.009,blue)
p.box(.006,.036,.031,.024,.093,steel,p=.55)
p.box(.004,.038,.036,.006,.099,gold,p=.51)
p.box(.005,.037,.033,.006,.106,ink,p=.55)
p.shell([(.095,.049,.049,.057),(.122,.071,.071,.057),
         (.159,.071,.071,.057)],blue,1,40)
p.tube(.131,.141,.036,bronze,z=.057)
p.tube(.148,.153,.036,gold,z=.057)
p.tube(.154,.17,.036,ink,.031,z=.057)
p.tube(.163,.165,.032,lens,z=.057)
def objective(x,y,z):
    t = min(1,max(0,(y-.09)/.052))
    return x*(1+.29*t),y+.038*t,.057+(z-.057)*(1+.21*t)
save(p,{'objective':objective})

p = Part('brake')
p.tube(-.017,.018,.032,ink,.021)
p.tube(-.008,.002,.033,gold,.023)
octagon(p,[(.009,.033),(.017,.04),(.088,.04),(.096,.036)],blue,.018)
for side in (-1,1):
    for j in range(3):
        y = .024+.02*j
        p.box(y,y+.013,.006,.029,0,steel,x=.036*side)
        p.box(y+.002,y+.012,.007,.025,0,black,x=.0363*side)
octagon(p,[(.081,.041),(.085,.041)],gold,.037)
p.tube(.01,.075,.0185,black)
save(p)
p = Part('bipod')
p.box(0,.042,.081,.024,-.008,ink,r=.005)
p.pin(.018,-.013,.04,.014,bronze)
p.pin(.018,-.013,.042,.0095,steel)
for side in (-1,1):
    # Splayed legs stowed at a shallow angle under the fore-end.
    p.curve([(.016,-.015),(.036,-.037),(.119,-.063)],.012,steel,side*.03)
    p.curve([(.085,-.052),(.188,-.084)],.009,ink,side*.03)
    p.box(.165,.19,.029,.026,-.081,rubber,side*.03,r=.005)
    p.box(.102,.113,.026,.026,-.059,gold,side*.03,p=.62)
save(p)

# Parts tray. Object transforms are ignored by the loader, child mounts are local.
tray = [
    [('stock',-.55),('pad',-.185),('cheek',-.09),('optic',.295)],
    [('body',-.55),('hammer',-.259),('bolt',-.2),('lever',-.012),('loop',.125),('indicator',.36),('lug',.416)],
    [('handle',-.55),('barrel',-.319),('sight',-.094),('bands',-.014),('brake',.087),('bipod',.258)],
    [('tube',-.55),('clamp',-.269),('fore',-.13)]]
for row, cells in enumerate(tray):
    for name, horizontal in cells:
        scene.objects[name].location = (0,horizontal,.296-.202*row)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.shading.color_type = 'MATERIAL'
            view.shading.show_cavity = True
            view.overlay.show_floor = False
            view.overlay.show_axis_x = view.overlay.show_axis_y = False
            view.region_3d.view_rotation = Vector((-1,.16,-.14)).to_track_quat('-Z','Y')
            view.region_3d.view_distance = 1.13
            view.region_3d.view_perspective = 'ORTHO'
bpy.context.view_layer.objects.active = receiver
receiver.select_set(True)
scene['notes'] = "Meridian. Parts tray, local +Y down each part. The recipe handles assembly."
bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'lever.blend'),compress=True)
export(HERE.parent/'assets'/'lever.glb')
