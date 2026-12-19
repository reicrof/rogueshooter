"""Animation in metres before breed scaling. Generate FK poses and solve the
six root legs to the foot paths before baking ordinary local skeletal tracks."""
from math import sin,cos,pi,tau,sqrt
from mathutils import Matrix as M, Vector as V, Euler
import bpy

SCALE=.69
FPS=30
clips={'Watch':60,'Scuttle':36,'Sprint':15,'Glare':42,'Snap':24,
       'Pounce':36,'Dodge':27,'Hit':18,'Wither':36,'Sprout':24,
       'Skewer':48,'Shear':48,'Focus':48,'Bloom':48,
       'Death':45,'Burst':4}
rest={}
parent={}
legs={}
T=M.Translation
def R(x=0,y=0,z=0):return Euler((x,y,z)).to_matrix().to_4x4()
def local(origin,rotation):return T(origin)@rotation@T(-V(origin))
def point(name,xyz,boss='Root'):
    rest[name]=V(xyz)
    parent[name]=boss
    return V(xyz)

point('Root',(0,0,0),None)
point('Husk',(0,.01,.112))
focus=point('Eye',(0,-.064,.12),'Husk')
point('Slit',focus+(V((0,-.073,0))),'Eye')
for lid in ('Brow','Lid'):point(lid,focus,'Husk')
for sign,side in [(1,'L'),(-1,'R')]:
    point('Fang'+side,(sign*.058,-.069,.085),'Husk')
    point('Crown'+side,(sign*.041,-.002,.183),'Husk')
    point('Bud'+side,(sign*.079,.011,.247),'Crown'+side)
    for j in [-1,0,1]:
        tag=['Fore','Mid','Hind'][j+1]+side
        hip=point(tag+'Hip',(sign*(.062+.012*(1-abs(j))),.009+.044*j,.105),'Husk')
        knee=point(tag+'Knee',(sign*(.16-.035*abs(j)),.009+j*.098,.169-.019*j),tag+'Hip')
        foot=point(tag+'Toe',(sign*(.184-.04*abs(j)),.01+j*.156,.018),tag+'Knee')
        legs[tag]=(hip,knee,foot)
for j in range(8):
    a=(j+.5)*tau/8
    point('Petal'+str(j),(.073*sin(a),.003,.118+.075*cos(a)),'Husk')
def armature():
    data=bpy.data.armatures.new('Burrling')
    rig=bpy.data.objects.new('Burrling',data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for label,v in rest.items():
        b=data.edit_bones.new(label)
        b.head=v*SCALE
        # Consistent rest axes keep local channels easy to edit.
        b.tail=b.head+V((0,.017,0))
        if parent[label]:b.parent=data.edit_bones[parent[label]]
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.show_in_front=True
    data.display_type='STICK'
    return rig


def smooth(a,b,t):
    u=max(0,min(1,(t-a)/(b-a)))
    return u*u*(3-2*u)


def beat(a,b,c,d,t):
    return smooth(a,b,t)-smooth(c,d,t)


def segment(a,b,start,end):
    # Orient a rigid limb between joints. Any tiny reach error is applied
    # along the long axis only, with ground contacts pinned.
    before,after=b-a,end-start
    unit=before.normalized()
    stretch=after.length/before.length-1
    scale=M.Identity(4)
    for i in range(3):
        for j in range(3): scale[i][j]+=stretch*unit[i]*unit[j]
    return T(start)@before.rotation_difference(after).to_matrix().to_4x4()@scale@T(-a)


def pose(clip,t):
    # The final six Death frames are identical, so holding the last
    # pose is safe even when the game stops advancing the player.
    death=clip=='Death'
    burst=clip=='Burst'
    if death:t=min(t,39/45)
    u=tau*t
    idle=clip=='Watch'
    run=clip=='Sprint'
    walk=clip=='Scuttle'
    breath=sin(u)
    # Track in small saccades, with a soft return and a narrow blink.
    look=(.43*beat(.07,.167,.349,.41,t)-.467*beat(.437,.51,.728,.93,t)) if idle else 0
    blink=beat(.323,.369,.38,.44,t) if idle else 0
    glare=beat(.028,.26,.688,.977,t) if clip=='Glare' else 0
    snap=clip=='Snap'
    leap=clip=='Pounce'
    air=max(0,min(1,(t-.35)/.42)) if leap else 0
    jump=4*air*(1-air)
    coil=beat(0,.258,.307,.452,t) if snap or leap else 0
    drive=beat(.289,.463,.546,.941,t) if snap else 0
    gape=beat(.061,.294,.41,.545,t) if snap else 0
    nip=beat(.449,.543,.62,.91,t) if snap else 0
    land=beat(.684,.807,.841,.996,t) if leap else 0
    if leap:gape+=beat(.22,.41,.596,.696,t)
    side=beat(.089,.397,.564,.974,t) if clip=='Dodge' else 0
    hop=sin(t*pi)**2 if clip=='Dodge' else 0
    hit=beat(.031,.167,.23,.811,t) if clip=='Hit' else 0
    twitch=sin(2.5*u)*sin(pi*t) if clip=='Hit' else 0
    collapse=0
    if clip in ('Wither','Sprout'):
        a=t if clip=='Wither' else 1-t
        collapse=smooth(.114,.64,a)-.105*beat(.638,.718,.744,.85,a)
        hit+=beat(0,.127,.146,.37,a)
    spear=cut=lock=flower=shake=0
    if clip=='Skewer':
        coil=beat(.023,.32,.361,.478,t)
        spear=beat(.323,.485,.544,.871,t)
        drive=.72*spear
        gape=.669*coil
        shake=.32*sin(5*u)*spear
    if clip=='Shear':
        cut=beat(.043,.203,.296,.381,t)+beat(.395,.566,.619,.715,t)
        nip=beat(.288,.376,.412,.517,t)+beat(.615,.714,.79,.962,t)
        drive=.925*nip
        look=.231*sin(2*u)*cut
    if clip=='Focus':
        lock=beat(.064,.343,.548,.726,t)
        glare=.74*lock
        look=.237*beat(.037,.119,.189,.31,t)
        hit=.69*beat(.579,.637,.674,.864,t)
        shake=sin(7*u)*lock
    if clip=='Bloom':
        coil=.52*beat(.015,.195,.241,.409,t)
        flower=beat(.242,.411,.677,.967,t)
        gape=flower*.675
        shake=sin(6*u)*flower
    recoil=jerk=kick=crack=panic=0
    if death:
        recoil=beat(0,.09,.127,.287,t)
        kick=smooth(.035,.29,t)
        jerk=beat(.301,.365,.387,.493,t)+.42*beat(.59,.64,.65,.728,t)
        collapse=smooth(.188,.382,t)-.156*beat(.388,.447,.449,.587,t)
        # The seed goes rigid, then lands. Its last blink trails impact.
        look=-.29*recoil+.23*jerk
        gape=.76*recoil+.28*jerk
        shake=.65*jerk
        panic=beat(0,.135,.24,.454,t)
        breath*=1-collapse
    if burst:
        coil=beat(0,.26,.28,.751,t)*.63
        crack=smooth(.27,1,t)
        flower=.403*crack
        gape=.61*crack
        panic=.872*crack
    # Move the seed first. Sprigs settle behind the eye, then the tips.
    bob=(.006*breath+.006*walk*sin(2*u)+.011*run*sin(2*u))
    tilt=.134*coil+.099*drive-.182*glare-.326*hit+.214*collapse+.179*spear
    altitude=.195*jump+.083*hop
    x=.215*side+.024*twitch+.006*shake
    y=.034*coil-.061*drive+.041*hit-.017*land
    z=altitude+(.016+bob-.022*coil-.012*drive-.014*land+.013*glare+.023*flower)*(1-collapse)-.025*collapse
    if death:
        tilt+=-.387*recoil+.096*jerk
        z+=.016*collapse
    d={'Root':M.Identity(4)}
    center=rest['Husk']
    lean=.092*walk*breath+.151*run*breath+.21*twitch-.235*side*sin(u)
    lean+=.28*recoil-.284*collapse+.105*jerk
    d['Husk']=T((x,y,z))@local(center,R(tilt+.658*jump*(air-.5),lean,.37*look-.224*side+.34*twitch+.051*shake))
    d['Husk']=d['Husk']@local(center,M.Diagonal((1+.08*coil,1,1-.28*collapse-.099*coil,1)))
    if burst:
        d['Husk']=d['Husk']@local(center,M.Scale(1+.14*crack,4))
    d['Eye']=d['Husk']@local(focus,R(-.065*breath-.103*look,.08*twitch,look+.221*side))
    slit=max(.17,.96+.056*breath-.36*glare-.308*lock-.384*drive-.348*flower-.129*side+.215*hit)
    slit*=1-.70*panic
    d['Slit']=d['Eye']@local(rest['Slit'],M.Diagonal((slit,1,1,1)))
    closed=max(blink,collapse,.913*hit)
    if death:closed=smooth(.226,.432,t)-.187*jerk
    anger=.154*glare+.083*coil+.121*spear+.112*cut+.079*run
    d['Brow']=d['Husk']@local(focus,R(.018*breath+.92*closed+anger-.185*flower-.111*drive-.176*panic))
    d['Lid']=d['Husk']@local(focus,R(-.85*closed-.116*glare+.133*drive+.116*panic))
    for s,sideName in [(1,'L'),(-1,'R')]:
        fang='Fang'+sideName
        d[fang]=d['Husk']@local(rest[fang],R(-.312*(gape+cut)+.089*nip,0,
                  s*(.052*breath+.544*gape+.852*cut-.3*nip+.361*glare-.316*collapse)))
        stem='Crown'+sideName
        bud='Bud'+sideName
        wag=.106*sin(u)*s+.063*shake
        d[stem]=d['Husk']@local(rest[stem],R(.069*breath-.233*coil+1.18*spear+.305*glare-.886*collapse-.219*jump,
                     wag+s*(.112*glare+.174*flower+.314*collapse-.127*lock),.208*look))
        d[bud]=d[stem]@local(rest[bud],R(.141*sin(u-.8)+.093*shake+.256*spear,.124*sin(u-.7)*s,0))
    for j in range(8):
        name='Petal'+str(j)
        a=(j+.5)*tau/8
        radius=V((sin(a),0,cos(a)))
        normal=V((cos(a),0,-sin(a)))
        # The lower petals fold up to avoid dragging while the seed contracts.
        flare=.334*glare+.624*flower+.25*gape-.38*coil-.881*collapse+.109*shake
        if cos(a)<-.25:flare*=.24
        grow=1+.47*flower+.115*glare if cos(a)>-.25 else 1
        r=M.Rotation(flare+.048*sin(u+j*.612),4,normal)
        d[name]=d['Husk']@local(rest[name],r@M.Scale(grow,4,radius))
    for tag,(a,b,c) in legs.items():
        front=tag.startswith('Fore')
        mid=tag.startswith('Mid')
        s=1 if tag.endswith('L') else -1
        toe=c.copy()
        toe.x+=.215*side
        toe.z+=altitude
        if run or walk:
            # Alternating tripods. The stance velocity cancels world motion.
            q=(t+(.5 if (s>0)==mid else 0)+(.036 if front else -.036 if not mid else 0))%1
            duty,length,height=(.514,.292,.063) if run else (.644,.177,.039)
            if q<duty:toe.y+=length*(q-duty*.5)
            else:
                q=(q-duty)/(1-duty)
                swing=sin(pi*q)**2
                toe.z+=height*swing
                toe.y+=length*(.5*duty-duty*smooth(0,1,q))
                toe.x+=s*.013*swing
        if front:
            toe.y-=.083*jump+.073*drive+.033*cut
            toe.z+=.093*jump+.044*drive+.051*cut+.043*glare
            toe.x+=s*(.022*cut-.022*drive)
        else:
            toe.x-=s*.036*jump
            toe.z+=.062*jump
        toe.x-=s*.042*collapse
        toe.y*=1-.314*collapse
        toe.z+=.048*collapse
        if death:
            # Stagger the six legs. The near pair kick twice before settling.
            delay=.032*(2*mid+front+(s<0))
            curl=beat(.078+delay,.191+delay,.258+delay,.424+delay,t)
            toe.x+=s*(.023*curl+.019*jerk-.022*collapse)
            toe.z+=.045*curl+(.021 if s>0 else .043)*jerk+(.018 if s<0 else -.022)*collapse
        start=d['Husk']@a
        ab,bc=(b-a).length,(c-b).length
        axis=toe-start
        reach=axis.length
        axis.normalize()
        bend=V((s*.473,-.33 if front else .273,1))
        bend=(bend-axis*axis.dot(bend)).normalized()
        # On collapse the claws curl beside the husk. Limit the knee
        # solution at full fold so it never inverts through the surface.
        along=max(-ab,min(ab,(ab*ab+reach*reach-bc*bc)/(2*reach)))
        knee=start+axis*along+bend*sqrt(max(0,ab*ab-along*along))
        if collapse:
            knee=knee.lerp(V((s*.17,.008+c.y*.674,.123)),collapse)
        d[tag+'Hip']=segment(a,b,start,knee)
        d[tag+'Knee']=segment(b,c,knee,toe)
        d[tag+'Toe']=T(toe)@R(.491*jump-.41*cut*front+.94*collapse,0,.383*s*collapse)@T(-c)
    if death:
        air=max(0,min(1,(t-.029)/.279))
        flight=.068*4*air*(1-air)+.015*beat(.317,.366,.374,.444,t)
        offset=T((-.028*kick,.101*kick,flight))
        # Whole-body travel is baked into the child joints.
        for bone in d:
            if bone!='Root':d[bone]=offset@d[bone]
    return d


def animate(rig):
    rig.animation_data_create()
    for clip,end in clips.items():
        action=bpy.data.actions.new(clip)
        action.use_fake_user=True
        poses=[pose(clip,f/end) for f in range(end+1)]
        for name,origin in rest.items():
            last=None
            tracks=[]
            bone=rig.pose.bones[name]
            bone.rotation_mode='QUATERNION'
            for deform in poses:
                relative=deform[name]
                if parent[name]:relative=deform[parent[name]].inverted_safe()@relative
                loc,rot,size=(T(-origin)@relative@T(origin)).decompose()
                if last and last.dot(rot)<0:rot.negate()
                last=rot
                tracks.append((*list(loc*SCALE),*rot,*size))
            for channel,count,first in [('location',3,0),('rotation_quaternion',4,3),('scale',3,7)]:
                for i in range(count):
                    path=bone.path_from_id(channel)
                    points=action.fcurves.new(path,index=i,action_group=name).keyframe_points
                    points.add(end+1)
                    points.foreach_set('co',[v for f,row in enumerate(tracks) for v in (f,row[first+i])])
                    for point in points:point.interpolation='LINEAR'
        rig.animation_data.action=action
    rig.animation_data.action=bpy.data.actions['Watch']
