"""Rebuild the four formerly schematic libraries, and the independent hand rig.
Metres. X right, Y down the barrel, Z up. Each mesh pivots at its own socket.
"""
from pathlib import Path
import json
import sys
import bpy
from math import sin, cos, tau

game = Path(__file__).resolve().parents[1]
kit = game.parent/'weapon-kit'
sys.path.insert(0,str(kit/'art'))
from meshkit import Mesh, paint
from export import export

def fresh():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for k,c,metal in [('iron','48505e',.64),('grain','924931',0),('blued','243247',.55),
                      ('steel','a5b1b5',.72),('ochre','edaa51',.52),('seal','242134',0),
                      ('cloth','43616a',0),('hide','814533',0),('welt','bd7650',0),
                      ('inset','462933',0),('bone','efdcb3',0),('jade','358581',.27)]:
        paint(k,c,metal)
    paint('signal','ffcb75',0,.082)
    paint('field','ad92ff',0,.083)

def part(name,w,h,d):
    m=Mesh(name)
    def band(a,b,r,col='iron',end=None):
        m.tube(col,(0,a*d,0),(0,b*d,0),r*w,None if end is None else end*w,n=24)
    def box(col,x,y,z,width,depth,height,rot=(0,0,0)):
        m.solid(col,(w*x,d*y,h*z),(w*width,d*depth,h*height),.32,.48,rot=rot,n=12)
    if name=='body':
        box('blued',0,.5,-.13,.93,.98,.7)
        box('iron',0,.5,.21,1,1,.57)
        box('blued',0,.14,.54,.92,.13,.12)
        box('signal',0,.12,.6,.18,.06,.07)
        for s in [-1,1]:
            box('steel',s*.37,.1,.63,.16,.1,.14)
            for i in range(5):
                box('seal',s*.5,.13+i*.044,.25,.035,.019,.34,(14,0,0))
            for i in range(2):
                box('ochre',s*.47,.44+i*.28,-.22,.043,.044,.096)
        m.tube('iron',(0,d*.85,-.03),(0,d*.76,-.086),.009)
        m.tube('iron',(0,d*.76,-.086),(0,d*.46,-.086),.009)
        m.tube('ochre',(0,d*.57,-.036),(0,d*.61,-.076),.007)
    elif name=='handle':
        box('grain',0,.48,0,1,.94,1)
        box('seal',0,.95,0,1.04,.1,1.03)
        for s in (-1,1):
            box('hide',s*.49,.47,0,.09,.74,.7)
            for i in range(7):
                box('inset',s*.54,.27+i*.074,0,.035,.019,.55,(18,0,0))
    elif name=='barrel':
        band(0,1,.46)
        band(.02,.18,.57,'blued')
        band(.86,1,.51,'blued')
        band(.92,.946,.525,'ochre')
        band(1,1.003,.32,'seal')
        box('iron',0,.92,.55,.24,.075,.31)
    elif name in ['chamber','cylinder','core','optic','cap','belt','field','haft','pommel','ridges','fins']:
        col={'core':'jade','chamber':'ochre','belt':'ochre','field':'field','haft':'grain','pommel':'ochre'}.get(name,'blued')
        band(0,.09,.39,col,.49)
        band(.09,.91,.49,col)
        band(.91,1,.49,col,.39)
        if name in ['core','cylinder','optic','haft','cap']:
            for i in [.09,.81]:
                band(i,i+.09,.515,'iron')
            band(0,-.015,.35,'seal')
            band(-.015,-.022,.27,'signal' if name=='optic' else 'iron')
        if name in ['core','cap']:
            for i in range(12):
                a=tau*i/12
                box('iron',.47*sin(a),.5,.47*cos(a),.14,.8,.08,(0,i*30,0))
            band(1,1.045,.29,'signal')
    elif name=='blade':
        m.loft('steel', [[(w*x*k,d*t,h*z*k) for x,z in [(0,.5),(.46,.16),(.46,-.24),(0,-.5),(-.46,-.24),(-.46,.16)]]
                         for t,k in [(0,.8),(.12,1),(.71,.96),(1,.007)]],False)
        for s in [-1,1]:
            box('iron',s*.46,.36,-.02,.066,.49,.117)
            box('ochre',s*.49,.17,-.02,.035,.084,.067)
    elif name in ['head','cut']:
        m.loft('steel' if name=='cut' else 'iron', [[(w*x*k,d*t,h*z*r) for x,z in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]]
                   for t,k,r in [(0,1,.69),(.48,.83,.83),(1,.04 if name=='cut' else .68,1.48)]],False)
    elif name=='stock':
        box('grain',0,.5,0,.94,.99,1)
        box('inset',0,.69,.48,.93,.54,.32)
    else:
        box({'crossguard':'ochre','magazine':'blued','petal':'jade','lever':'steel'}.get(name,'iron'),0,.5,0,1,1,1)
        if name in ['magazine','petal']:
            for s in [-1,1]:
                box('steel',s*.495,.5,0,.061,.83,.26)
            box('ochre',0,.81,0,1.03,.075,1.03)
    m.finish()

for recipe in ['sidearm','revolver','throwable','melee']:
    fresh()
    spec=json.loads((kit/'recipes'/f'{recipe}.json').read_text())
    for name,node in spec['parts'].items():
        if 'size' in node:
            part(name,*node['size'])
    export(kit/'assets'/f'{recipe}.glb')

fresh()
def pad(m,col,at,size,rot=(0,0,0)):
    m.solid(col,at,size,.77,.72,rot=rot,n=16)
def finger(m,points,r):
    for i,(a,b) in enumerate(zip(points,points[1:])):
        m.tube('hide',a,b,r,r*.94)
        pad(m,'inset',a,(r*1.94,)*3)
        mid=[(x+y)/2 for x,y in zip(a,b)]
        pad(m,'welt' if i==0 else 'hide',mid,(r*2.09,)*3)
        r*=.934
    pad(m,'hide',points[-1],(r*2.2,)*3)

# Grip hand and the independently moving trigger finger.
m=Mesh('Grip')
pad(m,'hide',(.046,-.016,-.004),(.055,.112,.118),(-10,0,-8))
pad(m,'inset',(.023,-.056,-.018),(.092,.067,.1))
pad(m,'hide',(.031,-.061,.008),(.079,.057,.087))
pad(m,'welt',(.067,-.018,.006),(.018,.085,.074))
finger(m,[(.01,-.066,.012),(-.034,-.044,.042),(-.044,-.007,.054),(-.043,.018,.046)],.021)
for j in range(3):
    z=.009-j*.029
    finger(m,[(.051,.017,z),(.032,.046,z),(-.004,.055,z),(-.034,.038,z)],.016-j*.0007)
m.finish()
m=Mesh('Trigger')
finger(m,[(.054,.011,.04),(.048,.059,.043),(.023,.08,.037),(.001,.072,.028)],.015)
m.finish()

# Palm faces up. The long thumb sits on the visible side of the fore-end.
m=Mesh('Cradle')
pad(m,'hide',(-.01,-.012,-.049),(.114,.147,.059),(6,12,0))
pad(m,'inset',(-.038,-.045,-.052),(.091,.098,.061))
pad(m,'hide',(-.052,-.021,-.03),(.059,.111,.08),(22,3,9))
finger(m,[(-.057,-.033,-.032),(-.066,-.004,.001),(-.061,.029,.021),(-.056,.059,.024)],.019)
for i in range(4):
    y=.053-i*.029
    finger(m,[(.015,y,-.047),(.047,y,-.028),(.058,y,.004),(.05,y,.026-i*.004)],.015-i*.00055)
pad(m,'welt',(-.079,-.018,-.019),(.013,.062,.038),(22,0,0))
m.finish()
# Sleeve extends along local +Y. The transformer pins the cuff to the wrist.
m=Mesh('Sleeve')
def cuff(y,a,b,col):
    m.tube(col,(0,y,0),(0,a,0),b,n=22)
m.tube('cloth',(0,0,0),(0,.45,0),.058,.106,n=20)
for y,r in [(.013,.06),(.093,.073),(.127,.076),(.177,.081),(.28,.092)]:
    m.tube('cloth',(0,y-.024,0),(0,y,0),r*.86,r,n=18)
    m.tube('cloth',(0,y,0),(0,y+.019,0),r,r*.88,n=18)
cuff(-.016,.055,.062,'seal')
cuff(-.013,.002,.063,'hide')
cuff(.012,.041,.064,'grain')
cuff(.018,.025,.0646,'ochre')
cuff(.053,.064,.066,'bone')
for i in range(10):
    a=i*tau/10
    m.tube('iron',(.056*cos(a),.048,.056*sin(a)),(.069*cos(a),.161,.069*sin(a)),.002)
m.finish()
m=Mesh('Load')
m.tube('grain',(0,0,0),(0,.084,0),.015)
m.tube('ochre',(0,-.005,0),(0,.018,0),.016)
m.tube('steel',(0,-.006,0),(0,-.005,0),.006)
m.finish()
m=Mesh('Flash')
m.tube('signal',(0,0,0),(0,.135,0),.026,.002,n=7)
for i in range(6):
    a=i*tau/6
    m.tube('signal',(0,.017,0),(.053*cos(a),.04+.024*(i%2),.053*sin(a)),.012,.0004,n=4)
m.finish()
export(game/'assets/gloves.glb')
