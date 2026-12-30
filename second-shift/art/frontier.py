"""Frontier view models. All poses share the Courier hand coordinate system.
The revolvers share a frame profile, the carbine has its own moving parts.
"""
from math import cos, sin, pi, tau
from mathutils import Vector
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from courier import Piece as BasePiece, game, paint, study, export
from courier_finish import finish_frames
from meshkit import colors

NAMES = ('Pilgrim', 'Marshal', 'Outrider')
REAR = (30,30,51)
FRONT = (73,79,115)
AXIS = (11.8,13.4,16)
CENTER = (0,0,-4.8)
RADII = ((17.25,18.25,19.2),(20.0,20.72,21.5),(26.4,27.4,28.4,29.4))
COUNTS = ((3,4,5),(6,7,8),(9,10,11,12))
CORNERS = {3:10.6,4:9.3,5:6.5,6:4.7,7:3.7,8:2.8,9:2.1,10:1.7,11:1.4,12:1.1}

# A different finish pass for polished bluing, case colours and oiled walnut.
for mat in colors.values():
    mat.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .727
for key, rgb, metal in (
    ('patina', '96724a', .75), ('brass', 'c39357', .83), ('case', '5a5045', .67),
    ('stock', '714127', .15), ('walnut', '72412b', .16), ('diamond', '532b1b', .17),
    ('ramp', 'a24327', .25), ('ebony', '261c1a', .11)):
    paint(key, rgb, metal, .727)


class Piece(BasePiece):
    def cast(self, color, width, path, edge, x=0):
        # Keep the broad cheeks planar. Let highlights follow the radius
        # across the short spans of the bow, lock, hammer and trigger.
        start = len(self.f)
        super().cast(color, width, path, edge, x)
        for j in range(start, len(self.f)):
            vertices = [self.v[k].x for k in self.f[j]]
            self.faces[j] = color, max(vertices)-min(vertices) > .0001


def outline(start, *segments):
    """Follow a mix of line and cubic spans in a side elevation."""
    path = [start]
    for seg in segments:
        if len(seg) == 2:
            path.append(seg)
            continue
        y, z = path[-1]
        a, b, c, d, e, f = seg
        for j in range(1, 10):
            t = j / 9
            u = 1 - t
            path.append((u**3*y + 3*t*u*u*a + 3*t*t*u*c + t**3*e,
                         u**3*z + 3*t*u*u*b + 3*t*t*u*d + t**3*f))
    return path


def screw(m, side, y, z, radius, angle=14, finish='steel'):
    """Shallow flush fittings, on just the cheek where they belong."""
    s = 1 if side > 0 else -1
    for inset, r, color in ((.09, radius, 'black'), (.24, radius*.89, finish)):
        m.tube(color, (side-s*.65,y,z), (side+s*inset,y,z), r, n=28)
    m.box('black', (side+s*.25,y,z), (.12, radius*1.69, radius*.18), rot=(angle,0,0))


def coin(m, side, y, z, radius):
    s = 1 if side > 0 else -1
    for offset, r, color in ((.15,1,'ebony'),(.4,.91,'brass'),(.46,.80,'patina'),(.52,.66,'brass')):
        m.tube(color, (side-s*2,y,z), (side+s*offset,y,z), radius*r, n=36)
    m.mark('NW', side+s*.56, y, z, radius*.62, 'umber')


def cylinder_shell(m, material, i, count, start, end, radius, roll):
    """Round the vertices of a regular polygon in the local XZ plane.
    The flat side between corners gets shorter at every upgrade.
    """
    corner = CORNERS[count]
    stations = [(start,roll),(start+.31*roll,.24*roll),(start+roll,0),
                (end-roll,0),(end-.31*roll,.24*roll),(end,roll)]
    rings = []
    for y, inset in stations:
        row = []
        for j in range(count):
            a = tau*j/count
            for k in range(17):
                b = a + pi*(k/8-1)/count
                arc = radius - corner - inset
                row.append((corner*sin(a)+arc*sin(b),y,CENTER[i]+corner*cos(a)+arc*cos(b)))
        rings.append(row)
    m.rolled.update(range(len(m.v),len(m.v)+len(row)*len(rings)))
    m.loft(material,rings)


def cylinder(i, rank):
    start, end = REAR[i], FRONT[i]
    height, z0 = AXIS[i]-CENTER[i], CENTER[i]
    n, radius = COUNTS[i][rank], RADII[i][rank]
    name = NAMES[i]
    drum = Piece(f'{name}Drum{n}')
    cylinder_shell(drum,'blue',i,n,start,end,radius,.84)
    cut = Piece('Cutter')
    rounds = Piece(f'{name}Rounds{n}') if i != 2 else None
    for j in range(n):
        a = tau*j/n
        x, z = height*sin(a), z0+height*cos(a)
        r = (4.4,4.65,4.6)[i]
        cut.pipe('black',start-2,end+2,z,r+.25,x=x,n=32)
        if n >= 5:
            # Long shallow flutes sit between the lobes. Keep a solid
            # land around every chamber as the wall gets more crowded.
            a += pi/n
            d = radius - CORNERS[n]*(1-cos(pi/n)) + 4.1
            rings = []
            for y,rad in [(start+12,3.7),(start+15,4.8),(start+18,5.43),
                          (start+21,5.86),(start+24,6.04),(end+2,6.04)]:
                rings.append([(d*sin(a)+rad*cos(tau*k/32), y,
                               z0+d*cos(a)-rad*sin(tau*k/32)) for k in range(32)])
            cut.loft('iron',rings)
        if rounds:
            rounds.pipe('patina',start-.4,end-10,z,r,x=x,n=20)
            rounds.pipe('brass',start-1.65,start,z,r+.24,x=x,n=24)
            rounds.pipe('umber',start-1.83,start-1.5,z,1.95,x=x,n=14)
            rounds.pipe('nickel',start-1.95,start-1.7,z,1.45,x=x,n=12)
    drum.carve(cut)
    drum.pipe('iron',start-1,start+1,z0,7)
    drum.pipe('steel',start-3,start+1,z0,4.65)
    drum.pipe('black',start-3.5,start-2.9,z0,2.1)
    drum.pipe('iron',end-1,end+3,z0,5.4)
    for j in range(n):
        a = tau*j/n
        drum.solid('iron', ((radius-.12)*sin(a),start+5.3,z0+(radius-.12)*cos(a)),
                   (3.4,6.45,.48),.31,.38,(0,a*180/pi,0))
        drum.box('black', ((radius+.06)*sin(a),start+4.5,z0+(radius+.06)*cos(a)),
                 (2.1,4,.21),rot=(0,a*180/pi,0))
    drum.socket('Axis',(start+end)*.5,z0)
    drum.socket('Chamber',start,AXIS[i])
    drum.finish()
    if not rounds:
        return
    rounds.socket('Hold',6,0)
    rounds.finish()
    loader = Piece(f'{name}Loader{n}')
    cylinder_shell(loader,'rubber',i,n,14,28,radius-.6,1)
    cylinder_shell(loader,'iron',i,n,13,17,radius,.55)
    loader.pipe('blue',-4,14,0,10.3)
    for u in range(4):
        loader.pipe('steel',-4+3*u,-2+3*u,0,11)
    loader.pipe('iron',-6,-2,0,10.8)
    loader.finish()


def stocks(m, i, swell=False):
    # (height, back, front, width). The wood curves into the web of the
    # hand above the screw. The inlaid checkering follows the same surface.
    if i == 0:
        rows = [(-98,-47,-24,20),(-97,-49,-21,24),(-95,-50,-20,26),
                (-86,-52,-19,29),(-77,-52,-18,30),(-66,-50,-17,31),
                (-55,-45,-15,31.5),(-48,-41,-12,31),(-42,-36,-7,30),
                (-38,-33,0,29),(-36,-31,1,28),(-30,-27,1,27),
                (-22,-24,-1,26),(-15,-23,-5,24),(-10,-22,-11,24),(-7,-21,-17,21)]
    else:
        rows = [(-132,-76,-16,27),(-130,-78,-13,33),(-127,-78,-12,36),
                (-118,-75,-13,37),(-107,-72,-14,38),(-94,-68,-14,39),
                (-82,-64,-14,39),(-70,-59,-13,38),(-59,-53,-11,37),
                (-53,-49,-7,36),(-48,-45,0,35),(-45,-41,10,34),
                (-40,-38,14,33),(-35,-34,13,32),(-27,-31,7,30),
                (-20,-29,0,28),(-12,-27,-11,27),(-9,-25,-20,24)]
    if swell:
        rows = [(-115,-57,-9,27),(-113,-59,-7,33),(-107,-58,-6,35),
                (-94,-57,-8,36),(-82,-56,-8,37),(-69,-54,-7,38),(-58,-50,-5,37),
                (-50,-44,-1,36),(-44,-40,6,35),(-38,-35,12,34),(-34,-32,13,33),
                (-25,-29,7,32),(-16,-27,-3,30),(-9,-23,-16,26),(-7,-22,-19,23)]
    m.form('walnut', rows, .72, n=48)
    if swell:
        m.form('ebony',[(-119,-55,-11,25),(-118,-57,-8,30),(-114,-59,-7,33)],.61)

    def on_surface(z, t):
        # Signed position across a rounded section, from heel to toe.
        for lo, hi in zip(rows,rows[1:]):
            if lo[0] <= z <= hi[0]:
                f = (z-lo[0])/(hi[0]-lo[0])
                back,front,w = [a+f*(b-a) for a,b in zip(lo[1:],hi[1:])]
                return w*.5*(1-abs(t)**(2/.72))**(.72/2), (front+back+t*(front-back))*.5
        raise ValueError(z)

    low, high = (-105,-42) if swell else ((-83,-36) if not i else (-122,-51))
    for side in (-1,1):
        for border in (True,False):
            start = len(m.v)
            for j in range(33):
                u = (j-16)/16
                z = .5*(low+high)+.5*(high-low)*u*(1 if border else .953)
                w = (.68 if border else .625)*max(.25,(1-abs(u)**6)**.24)
                for k in range(17):
                    x,y = on_surface(z, side*(k-8)*w/8)
                    m.v.append(Vector((side*(x+(.24 if border else .43)),y,z)))
                    if k and j:
                        b = len(m.v)-1
                        m.face([b-18,b-17,b,b-1], 'ebony' if border else 'diamond', True)
            m.rolled.update(range(start,len(m.v)))
        z = (-72 if swell else (-64,-79)[i])
        x,y = on_surface(z,0)
        screw(m,side*(x+.49),y,z,3.55 if i else 2.65,67,'patina')
        z = -24 if not i else -32
        x,y = on_surface(z,0)
        coin(m,side*x,y,z,5.4 if not i else 6.1)


def revolver(i):
    name, f = NAMES[i], FRONT[i]
    top = RADII[i][-1]+.56
    x = 11.1 if i==0 else 12.8
    m = Piece(name+'Body')
    m.socket('Grip',-20 if not i else -19,-66 if not i else -69)
    m.socket('Support',9,-74)
    m.socket('Hammer',3,-4)
    m.socket('Trigger',36,-29)
    m.socket('Hinge',f+6,-top-4,-6)
    # One continuous frame from the top strap to the butt. The shield
    # behind the cylinder swells out of the narrower flat side plates.
    upper = outline((-21-i*4,-16),(-23-i*4,-8),(-22-i*4,-5),(-5,-4,9,4,16,top+4),
                    (17,top+5),(f+7,top+5),(f+11,top+3),(f+16,top+3),
                    (f+16,-5),(f+11,-9,f+11,-16,f+10,-top-9),
                    (f+2,-top-10),(f+1,-top-5),(f+1,top-.3),(f-1,top+.2),
                    (29,top+.2),(28,top-1),(28,-top),(f+1,-top),
                    (f+1,-top-11),(67,-top-12,67,-36,65,-36),
                    (59,-27,33,-26,25,-32),(18,-36),(14,-42),
                    (7,-36,-4,-35,-12,-39),(-18,-28))
    m.cast('blue',2*x,upper,1.15)
    m.cast('iron',8.5,outline((-24-i*4,-9),(-23-i*4,-5),(-6,-2,6,5,15,top+4),
         (19,top+3),(8,-8),(-16,-13)),.93)
    # Narrow highlights at the seam and rim of the breech face.
    for side in (-1,1):
        m.cast('iron',.72,outline((28,-top),(24,-14,21,-4,27,top),
                 (28,top),(23,0,26,-13,28.3,-top)),.2,side*x)
    m.form('blue',[(20,-12,12,x*2),(24,-17,16,32),
                   (26,-top+2,top-2,top*1.67),(28.3,-top+2,top-2,top*1.86)],.88,'Y')
    # Guard and trigger are curved ribbons, with a thin spring section
    # at the bottom of the bow and thicker roots where they meet the frame.
    m.cast('blue', 9.5, outline((10,-40),(18,-35,16,-32,28,-29),
        (14,-39,16,-57,27,-60), (38,-64,61,-58,64,-50),
        (68,-38,61,-31,55,-29), (74,-29), (68,-34,68,-36,67,-44),
        (66,-60,42,-65,28,-62),(14,-60,20,-43,10,-41)),.82)
    stocks(m,i)
    # Polished latch with a knurled thumb pad on the left side.
    m.cast('iron',3,m.soften([(-3,1),(13,1),(18,-1),(18,-8),(12,-11),(-4,-11)]),1,-x-.7)
    m.cast('steel',3,m.soften([(-4,1),(10,0),(14,-3),(13,-8),(8,-9),(-4,-11)]),1,-x-2)
    m.solid('iron',(-x-4,-.6,-5),(3.4,10,11),.39,.43)
    for j in range(7):
        m.box('blue',(-x-5.74,-4+j*1.16,-5),(.48,.49,8.7),rot=(-19,0,0))
    screw(m,-x-3.6,8,-4.5,3.15,-12,'blue')
    screw(m,-x,29,-23,3.0,71,'steel')
    # Cross pin and curved relief on the barrel shoulder.
    screw(m,-x,f+6,top+1,1.12,-9,'iron')
    m.form('blue',[(f+1,3,top+3,2*x+.32),(f+11,3,top+3,2*x+.32),
                 (f+15.8,3,top+2.9,2*x-.4)],.74,'Y')
    for y,z,r in [(5,-15,2.25),(27,-24,2.9),(20,13,1.95)]:
        screw(m,x,y,z,r,y*7,'iron')
    for s in (-1,1):
        m.mark(name.upper(),s*(x+.1),14,-21,3.45,'steel')
    m.finish()

    a=Piece(name+'Action')
    # Low rear notch and file-cut sighting plane.
    a.rail('iron',[(15,12,top+3,top+5.7,.7),(f+12,12,top+3,top+5.5,.6)])
    for side in (-1,1):
        a.cast('blue',4.5,[(13,top+3),(22,top+3),(21,top+7),(15,top+7)],.64,side*4.6)
    for j in range(9):
        a.pipe('blue',22,f+9,top+5.6,.21,x=j-4,n=8)
    a.finish()

    crane=Piece(name+'Crane')
    crane.cast('blue',x+3,outline((f+.4,3.6),(f+16,3.6),(f+16,-5),
                    (f+9,-12,f+10,-17,f+10,-top-8),(f+.4,-top-8)),1.34,1-x/2)
    crane.pipe('blue',f+.2,f+15,-1.4,5.7,x=-x+4.8,n=40)
    crane.pipe('blue',f+.4,f+10,-top-4,5.5,x=-x+4.8,n=40)
    crane.pipe('steel',f-3,f+17,0,4.2)
    crane.pipe('iron',f-.3,f+10,-top-4,5,x=-6)
    screw(crane,-x-.94,f+6,-top-4,2.32,39,'blue')
    crane.finish()

    h=Piece(name+'Hammer')
    h.cast('case',8,outline((1,-9), (11,-2), (13,16), (8,19),
        (5,13,-1,15,-5,19),(-9,22,-15,23,-18,21),(-18,18),
        (-11,20,-7,16,-2,10),(1,6)),.89)
    for j in range(8):
        h.box('iron',(0,-17+j*1.32,21.4+.5*sin(j*.54)),(9,.6,.82),rot=(-7,0,0))
    h.finish()
    t=Piece(name+'Trigger')
    t.cast('case',7.3,outline((31,-26),(45,-26),(44,-33),(37,-39,35,-48,47,-56),
        (44,-57),(33,-52,33,-46,34,-39),(31,-35)),.91)
    t.finish()


def crown(m, tip, h, radius):
    m.pipe('blue',tip-4,tip-.32,h,radius,radius*.55,n=56)
    m.pipe('iron',tip-.32,tip,h,radius-.18,radius*.56,n=56)
    m.pipe('steel',tip-.91,tip-.65,h,radius*.58,radius*.48,n=48)
    m.pipe('black',tip-4,tip-3.85,h,radius*.55)
    m.socket('Tip',tip,h)


def barrel(i,long):
    f,h=FRONT[i],AXIS[i]
    m=Piece(NAMES[i]+('LongTube' if long else 'Tube'))
    tip=((125,147),(193,243))[i][long]
    r=(8.8,10.6)[i]
    m.tube('blue',(0,f+14,h),(0,tip-3.99,h),r+(1.4 if i else .35),r,n=64)
    m.pipe('iron',f+15.8,f+16.65,h,r+(1.68 if i else .65),n=48)
    m.pipe('steel',f+16,tip-12 if not i else f+65,0,2.9)
    m.pipe('iron',f+29,f+37,0,3.26)
    for j in range(11):
        m.pipe('blue',f+29+j*.66,f+29.3+j*.66,0,3.4)
    if not i:
        m.pipe('blue',tip-16,tip-1.4,0,3.93,n=36)
        m.cast('blue',7,[(tip-16,0),(tip-16,7),(tip-1.4,7),(tip-1.4,0)],.72)
        m.cast('blue',3.25,outline((tip-29,20),(tip-2,20),(tip-2,23),
                   (tip-2,25,tip-5,26.5,tip-9,25.4),(tip-29,21)),.51)
        for j in range(17):
            m.slab('iron',tip-25+j,21.02+j*.273,.45,.48,3.44)
    else:
        end=f+68
        m.cast('blue',15,outline((f+14,11),(end+11,10),(end+8,2,end+3,2,end,-7),
                  (f+15,-7)),1.46)
        m.pipe('blue',f+16,end,-1,6.4,n=36)
        m.slot('iron',7.52,f+39,0,43,5.7)
        m.pipe('steel',f+18,f+59,0,2.18,x=-7.53)
        m.pipe('iron',f+55,f+60,0,2.48,x=-7.53)
        m.rail('blue',[(f+8,13,21,28,.8),(tip-34,11,21,27,.8),(tip-1,10,21,27,.6)])
        m.cast('iron',4.6,[(tip-32,26),(tip-8,34),(tip-4,34),(tip-2,26)],.8)
        m.cast('ramp',4.8,[(tip-22,29.4),(tip-10,33.9),(tip-9,31.8),(tip-19,28.6)],.32)
    crown(m,tip,h,r)
    for s in (-1,1):
        m.mark('NORTH WORKS',s*(r+(.36 if not i else 1.1)),f+(34 if not i else 44),h,
               3.15 if not i else 4.25,'iron')
    m.finish()


def sights(i):
    m=Piece(NAMES[i]+'Kit')
    if not i:
        stocks(m,0,True)
    else:
        m.rail('iron',[(6,17,26,31,.9),(42,13,26,31,.7),(59,12,26,29,.7)])
        for x in (-7,7):
            m.cast('blue',9.4,[(5,29),(5,36),(8,37),(17,31),(14,28)],.9,x)
            m.pipe('ivory',4.9,5.8,33,1,x=x,n=12)
        m.tube('iron',(-13,12,30),(13,12,30),3.75)
        screw(m,12.99,12,30,3,4)
        m.tube('steel',(0,26,30),(0,26,31.68),4,n=24)
        m.slab('black',26,31.7,.84,.26,7)
    m.finish()


def rifle():
    m=Piece('OutriderBody')
    m.socket('Grip',-44,-33)
    m.socket('Support',242,-6)
    m.socket('Hammer',-9,3)
    m.socket('Lever',43,-17)
    m.socket('Trigger',7,-19)
    m.socket('Gate',50,-4.8,-20.8)
    m.socket('Eject',49,16)
    # The comb rises behind the web of the hand. The stock, wrist and
    # lower tang share one shallow diagonal right down to the butt plate.
    m.form('stock',[(-375,-124,-8,34),(-372,-128,-5,40),(-365,-128,-4,43),
        (-339,-122,-4,46),(-278,-108,-4,47),(-209,-91,-4,46),
        (-157,-79,-4,43),(-146,-76,-4,42),(-140,-74,-6,41),
        (-133,-73,-16,39),(-128,-72,-20,37),(-120,-70,-23,36),
        (-109,-67,-23,35),(-86,-61,-18,34),(-52,-53,-10,34),
        (-28,-46,-5,33),(-20,-41,-4,30),(-15,-37,-4,26)],.76,'Y',48)
    m.form('iron',[(-382,-121,-10,33),(-380,-129,-6,41),(-375,-130,-4,43),
                   (-371,-129,-3,43)],.68,'Y')
    m.form('ebony',[(-373,-130,-3,44),(-370,-129,-3,44)],.68,'Y')
    m.cast('blue',14,[(-98,-20),(-12,3),(1,2),(0,-6),(-91,-23)],1.25)
    m.cast('iron',13,[(-93,-64),(-17,-46),(5,-33),(-10,-30),(-92,-59)],1.22)
    m.tube('blue',(0,-313,-111),(0,-313,-126),3)
    m.pipe('iron',-316,-309,-128,6.7,4.2)

    # The cylinder is visible through a full-height opening, with a slim
    # bridge over it and the existing finger lever underneath the wrist.
    m.cast('blue',34,outline((-19,-39),(-21,-26),(-19,-6),(-10,12),
        (-2,25),(17,29),(43,29),(47,19),(47,-29),
        (42,-37),(20,-36,-3,-42,-19,-39.5)),1.46)
    m.form('blue',[(38,-30,19,32),(43,-30,19,39),(47,-29,18,43),
                  (48.5,-26,16,43)],.87,'Y')
    m.cast('blue',32,outline((116,-30),(116,26),(121,32),(133,26),
             (135,15),(135,-23),(131,-31),(119,-36)),1.6)
    for side in (-1,1):
        for y,z,r in ((-8,-23,3.7),(16,13,2.2),(41,-20,3.2),(123,-24,3.1),(124,12,2.4)):
            screw(m,(17 if y<100 else 16)*side,y,z,r,y+45,'steel')
        m.mark('OUTRIDER',17.1*side,18,-23,4.2,'iron')
    m.rail('iron',[(32,15,-41,-33,2),(51,14,-41,-36,1.5),
                   (114,14,-41,-36,1.5),(127,15,-36,-28,2)])
    m.cast('blue',35,outline((-24,-41),(-24,-4),(-19,-1,-12,2,-7,8),
                            (0,-35),(-11,-40)),1.22)
    m.pipe('steel',113,120,-4.8,5.81)
    m.pipe('iron',115.5,121,16,8.5)
    # The dark cut in the left shield remains visible behind the gate.
    m.cast('black',1.2,m.soften([(14,-12),(45,-12),(46,2),(15,2),(11,-4)]),.4,-17.3)
    m.form('stock',[(129,-28,10,32),(132,-32,10,37),(141,-33,10,40),
        (185,-34,10,43),(275,-33,10,42),(321,-31,10,39),
        (366,-30,10,38),(373,-29,10,36),(377,-26,9,33)],.72,'Y',48)
    for y,w,b in ((134,20,-34),(318,21,-33)):
        m.form('blue',[(y-5,b+1,13,w*2-1),(y-4,b,13,w*2),
                       (y+5,b,13,w*2),(y+6,b+1,13,w*2-1)],.65,'Y')
        m.pipe('blue',y-5,y+6,16,13.65,10.1,n=48)
        screw(m,-w,y,-9,2.8,18,'blue')
    m.tube('iron',(0,318,-32),(0,318,-43),2.9)
    m.pipe('blue',315,321,-45,6.55,4.1)
    m.finish()

    strap=Piece('OutriderAction')
    strap.rail('blue',[(2,27,21,27,1),(18,31,22,33,2.2),(43,32,23,34,2),
                       (51,29,26,34,2),(115,29,26,34,2),(132,27,21,29,2)])
    strap.rail('iron',[(17,14,32,34,1),(118,14,32,34.5,1)])
    for s in (-1,1):
        strap.mark('NORTH  WORKS',s*14.58,83,30,3.75,'steel')
    strap.finish()
    gate=Piece('OutriderGate')
    gate.solid('blue',(-19,29,-5),(4.9,32,13.1),.36,.54)
    gate.solid('iron',(-21.45,29,-5),(.77,27,10),.24,.44)
    screw(gate,-22,18,-5,2.5,54,'steel')
    for j in range(6):
        gate.box('blue',(-22,31+1.7*j,-5),(.81,.71,8),rot=(15,0,0))
    gate.finish()
    # Each Outrider round is instanced so empty chambers stay empty.
    cartridge=Piece('OutriderRound')
    cartridge.pipe('brass',0,32,0,4.54,n=24)
    cartridge.pipe('patina',-1.6,.1,0,4.82)
    cartridge.pipe('nickel',-1.84,-1.51,0,2.0)
    cartridge.tube('case',(0,32,0),(0,41,0),4.53,2,n=24)
    cartridge.socket('Hold',-13,-14,-13)
    cartridge.finish()

    hammer=Piece('OutriderHammer')
    hammer.cast('case',10,outline((-5,-2),(-2,17),(-8,21),(-14,17,-19,27,-22,32),
                (-27,31),(-26,22,-14,15,-15,3)),1.1)
    for j in range(6):
        hammer.box('steel',(0,-25+j*.67,31.9),(11,.32,.74))
    hammer.finish()
    trigger=Piece('OutriderTrigger')
    trigger.cast('case',7,outline((3,-19),(14,-22),(6,-35,4,-48,13,-58),
                 (9,-57),(-1,-50,1,-36,3,-31)),.86)
    trigger.finish()

    # A compact finger loop runs along the underside of the straight
    # wrist. Its forward bow is also the trigger guard.
    lever=Piece('OutriderLever')
    lever.cast('blue',12,outline((35,-13),(48,-13),(48,-29),
        (51,-60,36,-71,14,-72),(-5,-73,-7,-65,-19,-69),
        (-20,-48),(-15,-43),(-7,-42),(-12,-61,1,-67,14,-67),
        (34,-66,43,-57,39,-32),(35,-25)),1.73)
    lever.cast('blue',13,outline((-12,-44),(-86,-62),
        (-111,-68,-103,-104,-79,-99),(-18,-84),
        (-6,-81,-11,-67,1,-66),(-13,-60),
        (-14,-75,-14,-79,-24,-81),(-79,-95),
        (-98,-99,-103,-72,-85,-66),(-14,-49)),1.28)
    lever.pin(8,42,-18,4.7,'iron')
    lever.finish()


def rifle_barrel(long):
    tip = 638 if long else 543
    m=Piece('Outrider'+('LongTube' if long else 'Tube'))
    m.tube('blue',(0,120,16),(0,tip-3.99,16),12.4,9.75,n=56)
    crown(m,tip,16,9.75)
    m.pipe('blue',tip-39,tip-15,16,10.8,8.8,n=48)
    m.cast('blue',12,[(tip-51,23),(tip-31,31),(tip-10,31),(tip-7,23)],.88)
    m.cast('iron',3,[(tip-34,30),(tip-27,38),(tip-20,38),(tip-18,30)],.73)
    m.pipe('patina',tip-30,tip-22,38,1.55)
    m.cast('blue',13,[(163,26),(163,33),(171,33),(224,30),(225,26)],.75)
    for j in range(6):
        m.slab('iron',179+6*j,31-j*.35,6,3.5,15)
    for s in (-1,1):
        m.slab('blue',166,33,5,5,6,s*5)
    m.finish()


def optic():
    m=Piece('OutriderKit')
    for y in (15,124):
        m.cast('iron',7,[ (y-10,8),(y+10,8),(y+9,38),(y-8,38)],1.3,18)
        screw(m,21.55,y,15,3.6,65)
        m.slab('blue',y,36,16,6,26,9)
        m.pipe('blue',y-6,y+6,51,14.6,10.3,x=5,n=40)
    m.pipe('blue',-69,205,51,11.2,x=5,n=48)
    m.pipe('iron',-94,-55,51,15,x=5,n=48)
    m.pipe('blue',-102,-93,51,15.35,12.8,x=5,n=48)
    m.pipe('lens',-96,-93,51,12.8,x=5)
    for j in range(7):
        m.pipe('blue',-88+3*j,-86.7+3*j,51,15.3,14,x=5)
    m.tube('blue',(5,165,51),(5,189,51),11,14.5,n=44)
    m.pipe('iron',188,217,51,14.5,11,x=5,n=48)
    m.pipe('lens',211,213,51,12.6,x=5)
    m.tube('iron',(5,61,60),(5,61,70),8,n=28)
    m.tube('blue',(5,61,67),(5,61,71),9,n=28)
    m.finish()


def assembly(name, fitted):
    parts = ['Body','Action','Hammer','Trigger','LongTube' if fitted else 'Tube']
    count = COUNTS[NAMES.index(name)][-1 if fitted else 0]
    parts.append(f'Drum{count}')
    if name == 'Outrider':
        parts += ['Lever','Gate']
    else:
        parts += ['Crane',f'Rounds{count}']
    return parts + (['Kit'] if fitted else [])


case=Piece('Spent')
case.pipe('brass',0,25,0,4.5,3.8,n=16)
case.pipe('patina',0,2,0,4.86,n=20)
case.pipe('nickel',-.3,.2,0,1.75,n=12)
case.finish()

for i in range(2):
    revolver(i)
    sights(i)
    for fitted in (False,True):
        barrel(i,fitted)
for fitted in (False,True):
    rifle_barrel(fitted)
for i, sizes in enumerate(COUNTS):
    for rank in range(len(sizes)):
        cylinder(i,rank)
rifle()
optic()
if '--draft' not in sys.argv:
    finish_frames(NAMES,('Body','Action','Hammer','Trigger','Tube'))
if '--study' in sys.argv:
    study(Path(sys.argv[sys.argv.index('--study')+1]).resolve(),NAMES,assembly)
else:
    export(game/'assets/frontier.glb')
