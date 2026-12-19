"""One skin per animal. Coordinates in the artist's space, -Y forward, +Z up."""
from math import sin, cos, tau, pi
from mathutils import Vector as V, Euler
import bpy
from meshkit import Mesh
from movement import SCALE, legs, rest, focus

BREEDS=['Briar','Ripsaw','Hoarfrost','Nightbloom']
# Four pigment families. The last four swatches are emissive in skin.frag.
PALETTES=[
 '2d1324 110c19 471f2f 6f3040 1e1122 b42b39 e9553a e6a975 5f2024 84301e 090717 db7736 ff9a24 fff3ac ffd245 fffcef',
 '37111e 120917 63202a 8e2925 221023 ce4124 ed6523 ffe2af 821428 ab1b16 0a050d f18d43 ff4213 ffed87 ff9121 fffbd8',
 '14223a 0b0a1d 38425c 8189a0 dbd4c3 527186 b7ccd5 fff0cb 264864 06507b 040919 5893a2 15cdf0 e7fffe 5bfff2 ffffff',
 '25102b 0c0716 47102e 6f1440 170c23 a91a47 fa3666 feb09d 690e37 9e0c49 0d071c e45976 ff336d ffe1ba ff789c fffff4']
HUSK,INK,BARK,VEIN,SPINE,PLUM,RED,BONE,RUST,RING,BLACK,EDGE,FLAME,IVORY,FIRE,GLINT=range(16)
def palette(k):
    rgb=[tuple(int(c[i:i+2],16)/255 for i in (0,2,4))+(1.,) for c in PALETTES[k].split()]
    img=bpy.data.images.new(BREEDS[k]+' pigment',width=256,height=8,alpha=False)
    img.pixels[:] = [ch for row in range(8) for col in rgb for _ in range(16) for ch in col]
    img.pack()
    mat=bpy.data.materials.new(BREEDS[k])
    mat.use_nodes=True
    tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
    tex.image=img
    tex.interpolation='Closest'
    tex.location=(-350,250)
    bs=mat.node_tree.nodes.get('Principled BSDF')
    mat.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
    bs.inputs['Roughness'].default_value=.72
    return mat


class Skin(Mesh):
    def __init__(self,k):
        super().__init__(BREEDS[k])
        self.k=k
        self.w=[]

    def assign(self,weight):
        if type(weight) is str: weight={weight:1.}
        self.w.extend([weight]*(len(self.v)-len(self.w)))

    def bulb(self,bone,color,xyz,r,angle=(0,0,0),n=10):
        c=V(xyz);rot=Euler(angle).to_matrix()
        rings=[[c+rot@V((r[0]*cos(tau*j/n)*cos(a),r[1]*sin(tau*j/n)*cos(a),r[2]*sin(a)))
                for j in range(n)] for a in (-1.51,-1.08,-.59,0,.59,1.08,1.51)]
        self.loft(color,rings)
        self.assign(bone)

    def sweep(self,bone,color,sections,n=9,axis=(1,0,0)):
        path=[V(p[:3]) for p in sections]
        u=V(axis);rings=[]
        for i,(p,c) in enumerate(zip(sections,path)):
            d=(path[min(i+1,len(path)-1)]-path[max(i-1,0)]).normalized()
            u-=u.dot(d)*d
            if u.length<.001:u=d.orthogonal()
            u.normalize()
            v=d.cross(u)
            a=p[3];b=p[4] if len(p)>4 else a
            rings.append([c+u*(a*cos(tau*j/n))+v*(b*sin(tau*j/n)) for j in range(n)])
        self.loft(color,rings)
        if isinstance(bone,list):
            assert len(bone)==len(rings)
            for w in bone:self.w.extend([w if isinstance(w,dict) else {w:1}]*n)
        else:self.assign(bone)

    def build(self,rig):
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata([v*SCALE for v in self.v],[],self.f)
        mesh.materials.append(palette(self.k))
        uv=mesh.uv_layers.new(name='Palette').data
        for p,(slot,smooth) in zip(mesh.polygons,self.faces):
            p.use_smooth=smooth
            for j in p.loop_indices:uv[j].uv=((slot+.5)/16,.5)
        mesh.update()
        ob=bpy.data.objects.new(self.name,mesh)
        bpy.context.collection.objects.link(ob)
        groups={name:ob.vertex_groups.new(name=name) for name in rest}
        assert len(self.w)==len(mesh.vertices)
        for i,w in enumerate(self.w):
            assert abs(sum(w.values())-1)<.0001 and 0<len(w)<=4
            for name,val in w.items():groups[name].add([i],val,'REPLACE')
        ob.parent=rig
        ob.modifiers.new('Shared Burrling rig','ARMATURE').object=rig
        return ob


def eyeball(m,k):
    # A curved cornea with painted radial flecks. The iris turns as a
    # unit, the physical slit narrows, and two separate lids can seal it.
    def surf(x,z,r=.072):
        return focus+V((x,-max(0,r*r-x*x-z*z)**.5,z))
    def patch(bone,col,verts,faces):
        start=len(m.v)
        m.v.extend(verts)
        for row in faces:m.face([start+i for i in row],col,True)
        m.assign(bone)
    steps=42
    m.bulb('Eye',RING,focus,(.0705,.0705,.0705),n=28)
    for z0,z1,c in [(.00002,.021,IVORY),(.021,.036,FIRE),(.036,.049,FIRE),
                    (.049,.057,FLAME),(.057,.062,FLAME),(.062,.066,EDGE),(.066,.069,RING)]:
        vs=[surf(cos(a*tau/steps)*r,sin(a*tau/steps)*r) for r in [z0,z1] for a in range(steps)]
        patch('Eye',c,vs,[(a,a+steps,(a+1)%steps+steps,(a+1)%steps) for a in range(steps)])
    for j in range(59):
        a=tau*j/59
        b=.054+.006*sin(17*a)
        e=.036+.012*cos(13*a)
        col=[IVORY,FLAME,EDGE,FIRE,FIRE][j%5]
        patch('Eye',col,[surf(r*cos(u),r*sin(u),.0731) for r,u in
              [(b,a-.036),(b,a+.035),(e,a+.017)]],[(0,1,2)])
    # Knife-shaped black pupil with a dark red limbus.
    for c,width,height,r in [(RING,.016,.047,.0743),(BLACK,.0125,.045,.0753)]:
        vs=[]
        for i in range(19):
            v=i/9-1
            for s in (-1,0,1):
                x=s*width*(1-v*v)**1.28
                vs.append(surf(x,v*height,r))
        patch('Slit',c,vs,[(a,a+1,a+4,a+3) for a in range(54) if a%3<2])
    for x,z,r in [(-.019,.014,.0055),(-.012,.02,.002),(.021,-.017,.0024)]:
        m.bulb('Eye',GLINT,surf(x,z,.0737),(r,r*.5,r*1.45),n=9)
    for top in (True,False):
        name='Brow' if top else 'Lid'
        sign=1 if top else -1
        mat=SPINE if top else INK
        def shell(u,a,r):
            return focus+V((sin(u),-cos(u)*cos(a),cos(u)*sin(a)))*r
        def point(i,d,r):
            u=i*pi/34-pi/2
            lip=.239+.706*abs(sin(u)) if top else .69+.11*abs(sin(u))
            return shell(u,sign*(lip+d),r)
        for a,b,ca,cb,col in [(0,.057,.077,.081,INK),(.057,.12,.081,.084,BARK),
                (.12,.26,.084,.083,mat),(.26,.5,.083,.081,mat),(.5,.86,.081,.08,mat),
                (.86,1.36,.08,.076,mat),(1.36,1.92,.076,.075,mat)]:
            vs=[point(i,d,r) for d,r in ((a,ca),(b,cb)) for i in range(35)]
            quads=[(i,i+1,i+36,i+35) for i in range(34)]
            patch(name,col,vs,quads if top else [q[::-1] for q in quads])
        if top:
            for sign2 in (-1,1):
                for j in range(3):
                    i=17+sign2*(2+3*j)
                    p=point(i,.122,.082)
                    m.sweep('Brow',SPINE if j!=1 else BARK,[(*p,.009),
                      (*p+V((.012*sign2,.007,.011)),.006),
                      (*p+V((.022*sign2,.016,.024)),.0002)],7)


def shell(m,k):
    S,B=m.sweep,m.bulb
    B('Husk',HUSK,(0,.014,.117),(.105,.105,.101),n=18)
    B('Husk',INK,(0,-.038,.117),(.094,.088,.091),n=16)
    for j in range(8):
        a=tau*(j+.5)/8
        def p(r,y,*w):
            return (r*sin(a),y,.118+r*cos(a),*w)
        axis=(cos(a),0,-sin(a))
        petal='Petal'+str(j)
        # The larger blades flare from their sockets, with a second
        # crimson, pointed leaf nested between adjacent dark scales.
        lower=cos(a)<-.25
        if cos(a)<-.82:
            S(petal,INK,[p(.051,-.058,.02,.012),p(.078,-.041,.027,.012),p(.091,.013,.002)],8,axis)
            continue
        length=(.148,.168,.15,.195)[k]
        if lower:length=.104
        if k==3:length+=.018*sin(3*a)
        end=.05 if k!=3 else -.006
        c=SPINE if k!=3 else PLUM
        S(petal,c,[p(.061,-.051,.026,.022),p(.091,-.014,.039,.025),
                   p(.107,.014,.025,.016),p(length-.009,end,.008),p(length,end+.026,.0004)],9,axis)
        S(petal,VEIN if k!=3 else RED,[p(.079,-.027,.016,.011),p(.105,-.009,.021,.012),
                   p(length-.024,end-.009,.009),p(length+.006,end+.002,.0003)],7,axis)
        if not lower:
            for offset in (-.016,.016):
                pt=V(p(length-.045,end-.015))+V(axis)*offset
                S(petal,BARK,[(*pt,.009),(*pt+V(p(.032,.018))-V((0,0,.118)),.0003)],6)
            B(petal,FLAME,p(.108,-.013),(.006,.008,.008),n=7)
    for s,side in [(1,'L'),(-1,'R')]:
        def at(x,y,z,*w):return (s*x,y,z,*w)
        for j in range(4):
            h=.081+j*.028
            S('Husk',SPINE if j%2==0 else BARK,[at(.061,-.064,h,.021),
              at(.087,-.069,h+.017,.015),at(.119,-.056,h+.041,.0005)],7)
        # Black cheek plates enclose the luminous membrane.
        S('Husk',SPINE,[at(.027,-.073,.043,.013),at(.062,-.079,.061,.018),
          at(.08,-.073,.119,.017),at(.084,-.057,.158,.014),at(.121,-.042,.213,.0003)],10)
        S('Husk',VEIN,[at(.047,-.093,.058,.004),at(.076,-.092,.091,.005),
          at(.085,-.089,.141,.006),at(.102,-.065,.179,.0005)],7)
        for j in range(3):
            x=.083+j*.006
            S('Husk',INK,[at(x,-.059,.127+.018*j,.01),
               at(x+.023,-.073,.126+.02*j,.006),at(x+.048,-.068,.149+.018*j,.0003)],6)
        claw='Fang'+side
        w=[1,1.25,.873,1.05][k]
        x=.077*w;y=-.147-(k==1)*.033
        S(claw,BARK,[at(.044,-.054,.083,.025),at(.068*w,-.102,.066,.021),
            at(x,-.133,.069,.015),at(.066*w,y,.079,.009),at(.049*w,y-.019,.106,.0004)],10)
        S(claw,BONE if k<3 else RED,[at(x,-.132,.069,.011),at(.072*w,y,.071,.012),
            at(.049*w,y-.021,.092,.01),at(.032*w,y-.024,.124,.0003)],8)
        for j in range(3):
            S(claw,EDGE if k!=1 else BONE,[at(.065*w,-.106-.011*j,.07,.007),
              at(.044*w,-.116-.012*j,.073,.0004)],6)
        # The forked sprigs are the visual link to the original Burrling.
        stem='Crown'+side
        bud='Bud'+side
        h=(.329,.271,.351,.28)[k]
        breadth=(.118,.174,.092,.157)[k]
        stemcol=SPINE if k!=1 else RUST
        S([stem,stem,stem,bud,bud],stemcol,[at(.037,-.006,.167,.023),at(.042,-.014,.211,.017),
          at(.079,.011,.247,.013),at(breadth*.86,.009,h-.035,.009),at(breadth,-.021,h,.0004)],8)
        S(stem,VEIN,[at(.033,-.019,.192,.009),at(.049,-.023,.218,.008),
               at(.064,-.014,.269,.0002)],7)
        S(bud,stemcol,[at(.071,.012,.238,.012),at(.116,.008,.263,.008),
               at(.155,-.012,.303-(.033 if k in (1,3) else 0),.0004)],8)
        if k==0:
            # A small amber lantern at each terminal fork. Attach to the
            # outer joint so the tip follows both the sway and the snap.
            for x,y,z,r in [(breadth,-.021,h,.0103),(.155,-.012,.303,.0078)]:
                B(bud,FLAME,at(x,y,z),(r,r,1.19*r),(0,s*.432,0),10)
                B(bud,FIRE,at(x-.001,y-.006,z+.002),(.56*r,.51*r,.78*r),n=8)
        if k==1:
            for j in range(4):
                S(stem,RUST,[at(.042+.015*j,-.011,.202+.009*j,.014),
                    at(.053+.017*j,-.053,.245+.008*j,.012),
                    at(.064+.022*j,-.098,.27+.008*j,.0004)],8)
        if k==2:
            S(bud,SPINE,[at(.083,.001,.246,.014),at(.072,-.008,.28,.01),
                at(.042,-.028,.305,.0005)],7)
            S(stem,VEIN,[at(.048,-.007,.205,.011),at(.028,-.02,.249,.008),
                at(.016,-.039,.291,.0004)],7)
        if k==3:
            for j in range(4):
                S(stem,PLUM if j%2 else RED,[at(.041,-.021,.19,.013),
                  at(.025+.028*j,-.036,.237,.022,.014),
                  at(.012+.044*j,-.051,.291-.017*j,.0004)],8)
        if k==0:continue
        for j in range(3):
            x=.112+.017*j
            z=.22+j*.018
            S(stem,INK,[at(.071,.004,.185,.006),at(x,-.032,z,.002)],6)
            B(stem,RED if j else FLAME,at(x,-.032,z),(.007,.007,.01),n=7)


def roots(m,k):
    S,B=m.sweep,m.bulb
    for tag,(a,b,c) in legs.items():
        side=1 if tag.endswith('L') else -1
        front=tag.startswith('Fore')
        w=(1,1.22,.83,.93)[k]*(1.15 if front else 1)
        hip=tag+'Hip';knee=tag+'Knee';toe=tag+'Toe'
        S(hip,INK,[(*a,.016*w),(*a.lerp(b,.47),.013*w),(*b,.009*w)],8,axis=(0,1,0))
        S(knee,SPINE if k!=2 else VEIN,[(*b+V((0,0,.012)),.002),(*b,.013*w),
              (*b.lerp(c,.28),.011*w),(*b.lerp(c,.83),.006),(*c,.004)],8,axis=(1,0,0))
        S(knee,BARK if k!=2 else SPINE,[(*b.lerp(c,.227),.009),
              (*b+V((.006*side,0,.006)),.011),(*b+V((.017*side,.012,.038)),.0002)],7)
        if front:
            for j in range(3):
                p=b.lerp(c,.22+j*.118)
                S(knee,VEIN,[(*p,.008),(*p+V((.012*side,-.004,.019)),.0003)],6)
        S(toe,INK,[(*c+V((0,0,.006)),.006),(*c,.006),
             (*c+V((.006*side,-.012,-.012)),.004),(*c+V((.019*side,-.029,-.018)),.0004)],7)
        B(hip,FLAME if front else RED,b,(.004,.005,.006),n=7)


def animal(k,rig):
    m=Skin(k)
    roots(m,k)
    shell(m,k)
    eyeball(m,k)
    return m.build(rig)
