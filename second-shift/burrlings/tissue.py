"""Bake two exposed surfaces and the original swatches into one debris atlas."""
from math import atan2, hypot
import bpy
import numpy as np

CUT, SCLERA = 16, 17
SIZE = 384
# Dark lining, clot, muscle, torn fibre, connective tissue, reflected light.
DYES = {
    'Briar':      '200c1d 561126 9e202e d34633 ff9252 ffe4ab',
    'Ripsaw':     '210c20 651126 b2212d f14934 ff7756 ffcc99',
    'Hoarfrost':  '15102a 322645 585079 4889a3 74caca d7fff2',
    'Nightbloom': '210d25 5a1233 a52250 e7476c ff849a ffdaae',
}


def section(y, z):
    # The cornea sits forward of the centre and slightly above the hinge.
    return (y+.008)/.112, (z-.099)/.097


def uv(p, slot):
    if slot == CUT:
        u,v = section(p.y, p.z)
        return .5 + .45*u, .25 + .224*v
    if slot == SCLERA:
        # Azimuthal map from the nerve pole to the limbus. The discontinuity
        # at the opposite pole is behind the opaque iris.
        x,z = p.x, p.z-.101
        r = hypot(x,z)
        k = .207*min(2.05,atan2(r, p.y+.0532))/max(1e-7,r)
        return .5+k*x, .727+.5*k*z
    return (slot+.5)/16, .98


def smooth(a, b, x):
    t = np.clip((x-a)/(b-a),0,1)
    return t*t*(3-2*t)


def radial(x,y):
    # The rip in the socket follows the folds rather than a concentric circle.
    u,v = (x+.354)*1.18, y-.054
    a = np.arctan2(v,u)
    r = np.hypot(u,v)
    return r+.032*np.sin(5*a+.3)+.023*np.cos(9*a+2*r)+.017*np.sin(3*a), a


def relief(y,z):
    """Depth into each half, in metres. Leave the rim on the shared seam."""
    x,v = section(y,z)
    r,a = radial(x,v)
    edge = np.minimum(np.hypot((x-.14)*1.32,v*1.19),
                      np.hypot((x+.31)*1.65,v*1.32))
    # Keep the broad ridges just proud of the cut so the inner shell layers
    # stay buried. The dark socket dips well below those ridges.
    depth = .016*(1-smooth(.13,.37,r))-.0014*(1+.82*np.sin(7*a+4*r))
    return depth*(1-smooth(.64,.93,edge))


def vessels(value, x, y, rng, eye):
    """Tapering vessels fork at different depths, with a raised lit edge."""
    for i in range(9 if eye else 6):
        angle = i*2.39996+rng.uniform(-.3,.3)
        u,v = x*np.cos(angle)+y*np.sin(angle), y*np.cos(angle)-x*np.sin(angle)
        end = rng.uniform(.7,1.16)
        bend = rng.uniform(-.2,.2)
        center = bend*np.sin(4*u)*u+.031*np.sin(14*u+angle)+.009*np.cos(41*u)
        for fork in (0,-1,1):
            start = rng.uniform(.26,.56) if fork else (.07 if eye else .29)
            length = rng.uniform(.17,.38) if fork else end-start
            fall = 1-smooth(start,start+length,u)
            width = (.013 if fork else .032)*fall+.003
            path = center + fork*(u-start)*(.54+.12*np.sin(23*u))
            d = (v-path)/width
            taper = smooth(start-.02,start+.05,u)*np.sqrt(fall)
            value -= .53*np.exp(-d*d)*taper
            value += .20*np.exp(-((d+.45)*2)**2)*taper
            value += .25*np.exp(-((d-1.19)*2)**2)*taper
    return value


def pores(value,x,y,holes):
    """Dark, irregular vessel openings with a pale broken lip."""
    for u,v,r in holes:
        d = np.hypot((x-u)*.94+.32*(y-v),(y-v)*1.19)/r
        value += (.24+.15*np.sin(5*d+29*y))*np.exp(-((d-1.25)/.28)**2)
        value *= .03+.97*smooth(.46,1.1,d)
    return value


def fibers(x, y, seed, eye=False):
    rng = np.random.default_rng(seed)
    # The large forms need to read when the whole fragment is 40 pixels wide.
    # Finer striations converge on the optic nerve instead of crossing the seam.
    phase = rng.uniform(-1,1)
    x = x + .018*np.sin(17*y+5*x+phase) + .007*np.sin(33*y-7*x)
    y = y + .021*np.sin(16*x+4*y+phase) + .006*np.sin(46*x+11*y)
    if eye:
        r,a = np.hypot(x,y),np.arctan2(y,x)
        angle = a+.26*np.sin(4*r+phase)+.05*np.sin(9*a+8*r)
        value = .59+.068*np.cos(7*angle)+.057*np.sin(18*angle+2*r)
        value += .122*smooth(.46,.77,r)-.18*smooth(.79,.99,r)
        value -= .37*(1-smooth(.13,.26,r))
        value += .27*np.exp(-((r-.163)/.028)**2)
    else:
        r,a = radial(x,y)
        angle = a+.235*np.sin(5*r+2*a+phase)+.23*r
        folds = np.cos(8*angle+1.4*np.sin(3*a)+phase)
        value = .35+.15*folds+.09*np.sin(16*angle+3*r)
        # Rounded muscle bundles banked against the back of the socket.
        for u,v,w,h in ((.17,.39,.31,.24),(.49,.12,.23,.24),(.31,-.32,.34,.24),
                        (-.24,-.55,.21,.16),(-.51,.49,.19,.14),(-.67,-.25,.13,.26)):
            d = np.hypot((x-u+.38*(y-v))/w,(y-v)/h)
            value += .19*(1-smooth(.45,1.1,d))-.22*np.exp(-((d-1)/.15)**2)
            value += .16*np.exp(-((d-.79)/.07)**2)*smooth(v-.04,v+.2,y)
        # Torn ligaments and the deep, dark bed the eye came out of.
        value += .23*np.exp(-((r-.422)/.049)**2)
        value *= .12+.88*smooth(.205,.401,r)
        value += .09*np.sin(15*a+6*r)*smooth(.1,.33,r)
        value += .22*np.exp(-((r-.26)/.018)**2)*smooth(-.45,.7,np.sin(5*a))
        edge = np.minimum(np.hypot((x-.137)*1.27,y*1.15), np.hypot((x+.31)*1.6,y*1.27))
        value += .22*np.exp(-((edge-.823)/.032)**2)
        value *= 1-.83*smooth(.84,.98,edge)
    if eye:
        value = vessels(value, x, y, rng, True)
        value = pores(value,x,y,[(.03,.036,.068),(-.063,-.018,.048),(.045,-.072,.029)])
    else:
        value = vessels(value, x+.354, y-.054, rng, False)
        value = pores(value,x,y,[(.31,-.18,.074),(.43,-.11,.041),(.43,-.21,.027),
                                 (.09,.34,.039),(-.34,.46,.042),(-.46,-.39,.083),
                                 (-.31,-.46,.033),(-.58,-.31,.034)])
        value += .3*np.exp(-((r-.336)/.023)**2)*smooth(-.5,.53,np.sin(7*a+phase))
    strands = np.sin(47*angle+8*r+3*np.sin(7*angle))
    value += (.051*strands+.027*np.sin(119*angle+23*r))*smooth(.2,.61,r)
    value += rng.normal(0,.018,x.shape)
    return glints(value)


def glints(value):
    """A few broken, bright catchlights on the ridges."""
    dy,dx = np.gradient(value)
    value += .35*smooth(.046,.16,dy-.5*dx)*smooth(.22,.45,value)
    value += .32*smooth(.061,.17,dx+dy)*smooth(.3,.52,value)
    return np.clip(value,0,1)


def material(source):
    mat=source.data.materials[0].copy()
    mat.name='Burrling debris'
    return bake_atlas(mat, source.name, DYES[source.name], list(DYES).index(source.name)+541, fibers)


def bake_atlas(mat, name, dyes, seed, surface):
    """Replace the palette image, preserving all 16 swatches in the top strip."""
    mat.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.713
    node=next(n for n in mat.node_tree.nodes if n.type=='TEX_IMAGE')
    rgb=np.array([list(bytes.fromhex(c)) for c in dyes.split()])/255
    atlas=np.ones((2*SIZE,SIZE,4),dtype=np.float32)
    y,x=np.mgrid[0:SIZE,0:SIZE]/SIZE+.5/SIZE
    for upper in (False,True):
        t=surface((x-.5)/(.415 if upper else .45),
                  (y-(.454 if upper else .5))/(.415 if upper else .448),seed,upper)
        for j in range(3):
            atlas[int(upper)*SIZE:(1+upper)*SIZE,:,j]=np.interp(t,[0,.17,.37,.57,.78,1],rgb[:,j])
    colors=np.array(node.image.pixels[:]).reshape(8,256,4)[0,8::16]
    atlas[-SIZE//10:]=np.repeat(colors,SIZE//16,axis=0)
    img=bpy.data.images.new(name+' anatomy',width=SIZE,height=2*SIZE,alpha=False)
    img.pixels.foreach_set(atlas.ravel())
    img.pack()
    node.image=img
    node.interpolation='Linear'
    return mat
