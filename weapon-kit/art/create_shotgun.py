"""Build the original editable shotgun library. Run only with Blender --background --factory-startup."""
import bpy
from pathlib import Path
from mathutils import Vector
import sys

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

blue = finish("Hot blue steel", (.059,.071,.088), .76,.38)
black = finish("Graphite", (.037,.046,.059), .56,.40)
edge = finish("Machined edge", (.21,.245,.277), .85,.31)
silver = finish("Brushed nickel", (.48,.53,.57), .78,.32)
gold = finish("Aged brass", (.57,.26,.059), .79,.34)
rubber = finish("Moulded rubber", (.023,.026,.03), .04,.69)
dark = finish("Recess", (.005,.007,.009), .06,.62)
wood = finish("Oiled walnut", (.42,.128,.038), .04,.39)
amber = finish("Front bead", (.90,.135,.01), .22,.24)
lens = finish("Smoked lens", (.025,.13,.115), .52,.16)

walnut(wood)

# Receiver, trigger bow, inlays and the ribbed top bridge.
p=Part("body")
p.shell([(-.012,.069,.076,.004),(0,.09,.10,0),(.026,.101,.116,0),
         (.055,.105,.12,0),(.19,.105,.12,0),(.214,.111,.122,0),
         (.233,.131,.113,0),(.237,.129,.106,0)],blue,.4)
p.box(.027,.192,.109,.071,-.006,black,r=.005)
p.box(.037,.181,.111,.062,-.005,blue,r=.004)
p.box(.032,.19,.082,.015,.055,black)
for i in range(9):
    p.box(.043+.016*i,.053+.016*i,.062,.008,.065,edge,r=.001)
p.box(.123,.201,.113,.029,.021,dark)
p.box(.131,.193,.114,.021,.021,edge)
p.pin(.05,.012,.056,.0095,edge)
p.pin(.05,.012,.057,.0055,black)
p.pin(.103,.012,.056,.006,gold)
p.pin(.207,-.018,.054,.013,edge)
p.pin(.207,-.018,.055,.008,black)
for side in (-1,1):
    p.curve([(.041,-.032),(.165,-.032),(.185,-.025)],.0011,gold,x=.055*side)
    p.curve([(.063,.016),(.071,.024),(.079,.016),(.071,.008),(.063,.016)],.00115,gold,x=.056*side)
p.curve([(.061,-.048),(.074,-.081),(.088,-.109),(.1,-.115),(.142,-.115),
         (.16,-.106),(.168,-.09),(.167,-.068),(.161,-.055)],.0054,black,width=2.2)
p.curve([(.121,-.045),(.113,-.062),(.111,-.078),(.114,-.089),(.121,-.095)],.005,gold,width=1.43)
p.box(-.019,.025,.031,.019,.052,black)
for j in range(4):
    p.box(-.018+j*.008,-.015+j*.008,.028,.004,.063,edge,r=.0005)
def stack(x,y,z):
    t=max(0,min(1,(y-.207)/.028))
    return x*(1-.23*t),y,z*(1+.27*t)
def armor(x,y,z):
    t=max(0,min(1,(y-.015)/.03))*max(0,min(1,(.225-y)/.04))
    return x*(1+.054*t),y,z*(1+.06*t)
body=p.finish((0,0,0),keys={'stacked':stack,'armored':armor})
mount=bpy.data.objects.new("optic_mount",None)
scene.collection.objects.link(mount)
mount.parent=body
mount.location=(0,.055,.071)
mount.empty_display_size=.022

p=Part("handle")
p.shell([(.003,.048,.067,0),(.024,.071,.113,.003),(.05,.077,.119,.001),
         (.077,.073,.092,.002),(.115,.068,.08,.003),(.158,.066,.087,-.001),
         (.192,.072,.105,-.009),(.2,.07,.103,-.009)],wood,.7)
p.box(.197,.21,.073,.105,-.009,rubber,r=.003,p=.64)
p.pin(.07,0,.037,.008,gold)
p.pin(.17,-.007,.034,.0075,edge)
for side in (-1,1):
    for j in range(7):
        y=.091+.011*j
        p.curve([(y,-.014),(y+.005,0),(y,.014)],.0019,black,x=.0325*side)
p.finish((0,.059,-.019),-123)

p=Part("upper")
p.tube(-.005,.32,.0305,blue,.0215)
p.tube(0,.049,.0324,black,.030)
p.tube(.042,.047,.0328,edge,.030)
p.tube(.05,.055,.0316,gold,.030)
p.tube(.060,.309,.0218,dark)
p.tube(.316,.3205,.0309,edge,.0216)
p.finish((.034,.237,0))

p=Part("crown")
p.tube(0,.035,.0342,black,.0303)
for j in range(3):
    p.tube(.004+j*.006,.006+j*.006,.0348,edge,.033)
p.box(.01,.026,.011,.014,.036,black)
p.tube(.01,.023,.0035,amber,z=.043)
p.finish((.034,.521,0))

p=Part("fore")
p.shell([(0,.067,.046,.002),(.006,.093,.078,.001),(.021,.099,.082,0),
         (.12,.099,.082,0),(.14,.094,.075,.001),(.149,.079,.063,.005)],wood,.52)
p.box(.004,.014,.101,.083,0,black,p=.52)
p.box(.132,.144,.099,.08,0,black,p=.52)
for s in [-1,1]:
    for i in range(9):
        y=.024+i*.012
        p.curve([(y,-.016),(y+.004,0),(y,.016)],.00185,rubber,x=.049*s)
p.finish((0,.329,-.039))
p=Part("ribs")
p.box(0,.01,.106,.086,0,rubber,r=.002,p=.51)
p.finish((0,.369,-.039))

p=Part("stock")
p.shell([(0,.078,.111,0),(.012,.083,.125,0),(.026,.078,.105,.001),
         (.048,.067,.091,.009),(.061,.073,.105,.003),(.076,.079,.14,-.001),
         (.108,.089,.174,.004),(.12,.091,.175,.005)],wood,.64)
p.shell([(.001,.083,.12,0),(.006,.086,.13,0),(.011,.084,.126,0)],black,.62)

def cheek(x,y,z):
    t=max(0,min(1,(y-.04)/.04))*max(0,min(1,(.119-y)/.016))
    return x*(1+.12*t),y,z-.028*t*max(0,min(1,-z/.032))
p.finish((0,-.033,-.024),-166,{'cheek':cheek})
p=Part("pad")
p.box(0,.006,.096,.18,.005,edge,r=.001,p=.6)
p.box(.005,.025,.10,.185,.005,rubber,r=.006,p=.58)
for i in range(3):
    p.box(.008+.005*i,.010+.005*i,.102,.186,.005,black,r=.0006,p=.58)
p.finish((0,-.149,-.053),-166)

p=Part("shroud")
p.box(0,.353,.111,.14,0,black,r=.012,p=.41)
p.box(.022,.333,.117,.090,.002,blue,r=.008)
p.box(.021,.336,.058,.018,-.071,rubber)
for j in range(13):
    y=.037+j*.022
    p.box(y,y+.012,.074,.016,.075,black)
    p.box(y,y+.011,.061,.012,-.076,black)
p.box(.008,.016,.112,.145,.001,edge,p=.47)
p.box(.325,.344,.114,.145,0,edge,p=.47)
p.finish((0,.237,.195))
p=Part("slots")
p.box(0,.031,.119,.027,0,edge,r=.002,p=.55)
p.box(.0018,.029,.12,.023,0,dark,r=.0015,p=.55)
p.finish((0,.265,.219))

p=Part("optic")
p.box(0,.116,.073,.021,.006,black,r=.004)
p.box(.019,.086,.058,.028,.022,blue)
p.tube(.021,.065,.045,black,.036,z=.056)
p.tube(.016,.023,.045,edge,.036,z=.056)
p.tube(.03,.033,.036,lens,z=.056)
p.pin(.047,.054,.045,.012,black)
p.pin(.047,.054,.047,.007,edge)
p.finish((0,.055,.071))

p=Part("clasp")
p.box(0,.022,.068,.124,0,black,r=.003,p=.61)
p.box(.007,.015,.070,.126,0,blue,r=.002,p=.61)
p.pin(.011,0,.035,.005,edge)
p.finish((0,.485,.022))

p=Part("cap")
p.tube(-.004,.012,.028,black)
p.tube(.012,.017,.029,gold)
p.tube(.017,.022,.023,edge)
p.finish((0,.551,.01))
p=Part("bolt")
p.box(0,.094,.016,.028,0,edge,r=.004)
p.box(.05,.069,.045,.018,0,black,x=-.018)
p.box(.049,.071,.018,.027,0,blue,x=-.04)
p.finish((-.059,.103,.022))
p=Part("indicator")
p.box(0,.007,.005,.014,0,gold,r=.001,p=.48)
p.finish((-.058,.032,-.018))

# Second stock and grip with the same pivots and the same cheek key.
olive=finish("Field green polymer",(.096,.136,.106),.12,.55)
p=Part("field_stock")
p.tube(0,.095,.033,black)
p.tube(.002,.012,.042,edge)
p.tube(.019,.026,.037,blue)
p.box(.043,.12,.077,.08,-.012,olive,r=.005)
p.box(.047,.108,.081,.034,-.051,rubber,r=.005)
p.box(.104,.12,.089,.164,.003,olive,r=.004)
p.curve([(.043,.004),(.046,.026),(.1,.072),(.111,.074)],.009,olive,width=3)
for i in range(5):
    p.box(.067+i*.007,.070+i*.007,.078,.033,-.011,black,r=.001)
p.finish((0,-.032,.196),-166,{'cheek':cheek})
p=Part("field_grip")
p.shell([(.005,.055,.062,0),(.042,.077,.12,.003),(.092,.07,.084,0),(.185,.065,.084,0),
         (.2,.076,.097,-.006),(.208,.074,.091,-.006)],olive,.49)
for i in range(10):
    y=.082+i*.011
    p.box(y,y+.006,.073,.091,0,rubber,p=.53)
p.box(.198,.21,.079,.098,-.005,black,p=.54)
p.pin(.063,0,.037,.008,edge)
p.finish((0,.059,.208),-123)

# Optional trim objects are included in the shared library for the Patrol skin.
p=Part("stripe")
p.tube(0,.026,.035,gold,.030)
p.tube(.009,.017,.036,black,.034)
p.finish((.034,.26,0))
p=Part("crest")
p.box(0,.048,.046,.029,0,gold,r=.004)
p.box(.004,.045,.048,.024,0,black,r=.002)
p.pin(.022,.002,.024,.008,gold)
p.finish((0,.163,.062))

# A parts tray for editing. Node placement is ignored by the runtime, while
# the child Empty stays in its parent's local coordinates.
tray = [
    [('body',-.51),('upper',-.204),('crown',.16),('cap',.258),('clasp',.35),('stripe',.445)],
    [('stock',-.51),('pad',-.33),('handle',-.228),('fore',.05),('ribs',.253),('optic',.352)],
    [('field_stock',-.51),('field_grip',-.33),('shroud',-.056),('slots',.38)],
    [('bolt',-.51),('indicator',-.33),('crest',-.056)]
]
for row, cells in enumerate(tray):
    for name, horizontal in cells:
        obj=scene.objects[name]
        obj.location=(0,horizontal,.305-.214*row)
        obj.rotation_euler=(0,0,0)
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type!='VIEW_3D':
            continue
        view=area.spaces.active
        view.shading.color_type='MATERIAL'
        view.shading.show_cavity=True
        view.overlay.show_floor=False
        view.overlay.show_axis_x=False
        view.overlay.show_axis_y=False
        view.region_3d.view_rotation=Vector((-1,.16,-.14)).to_track_quat('-Z','Y')
        view.region_3d.view_distance=1.07
        view.region_3d.view_perspective='ORTHO'
bpy.context.view_layer.objects.active=body
body.select_set(True)
scene['notes']="Local +Y along length. Shape keys at zero. The objects form a parts tray. Recipe places each object."
bpy.ops.wm.save_as_mainfile(filepath=str(HERE/'shotgun.blend'),compress=True)
export(HERE.parent/'assets'/'shotgun.glb')
