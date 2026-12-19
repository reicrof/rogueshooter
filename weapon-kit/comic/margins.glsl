// A few hand-placed marks in the clear margins. Coordinates are fractions
// of the available page, with radii in page units so the orbs stay round.
vec3 ornament(vec3 page,vec2 p,float radius,float angle,int kind,float aa) {
    if(max(abs(p.x),abs(p.y))>radius*1.86+3.) return page;
    vec2 v=mat2(cos(angle),sin(angle),-sin(angle),cos(angle))*p;
    v += .97*(vec2(wash(p*.29),wash(p*.25+11.))-.5);
    v.y+=v.x*.04;
    float d=length(v)-radius;
    if (kind==0) {
        // Each point is a little different. Fold to an arm and measure
        // against the straight segment joining its tip to the valley.
        float a=atan(v.y,v.x+.001);
        float b=mod(a+.6283185,1.256637)-.6283185;
        vec2 arm=vec2(cos(b),abs(sin(b)))*length(v);
        float r=radius*(1.+.11*sin(3.*a+angle)+.071*sin(8.*a));
        vec2 tip=vec2(r,0.);
        vec2 edge=vec2(-.62,.275)*r;
        vec2 q=arm-tip;
        d=length(q-edge*clamp(dot(q,edge)/dot(edge,edge),0.,1.))*sign(dot(q,vec2(.275,.62)));
    }
    float tint=wash(p*.113);
    float hair=wash(p*.33+15.);
    vec3 pencil=vec3(.277,.212,.174);
    vec3 yellow=mix(vec3(.938,.759,.251),vec3(1.,.902,.47),.2+.75*tint);
    float line=1.-smoothstep(.09,.27+.74*aa,abs(d));
    float bleed=1.-smoothstep(-aa,aa+.76,d+tint*1.4-.88);
    page=mix(page,yellow,bleed*.92);
    page=mix(page,pencil,line*(.48+.38*hair));
    if (kind==2) {
        float ring=abs(length(v*vec2(.59,2.57))-radius);
        float orbit=(1.-smoothstep(.085,.44+.87*aa,ring*.58));
        page=mix(page,pencil,.68*orbit*(v.y>0. ? 1. : smoothstep(-1.,1.,d)));
    }
    return page;
}

vec3 storySky(vec2 uv) {
    vec2 size = screen.viewport.xy;
    vec2 pixel = gl_FragCoord.xy;
    vec3 paper = pageColor;
    if(screen.right.w==0.) {
        bool panel = screen.tint.z>1.5 && screen.tint.z<2.5;
        float unit=min(size.x/1200.,size.y/720.);
        vec2 area=size-(panel ? vec2(436.,180.)*unit : vec2(0.));
        vec2 center=.5*size+(panel ? vec2(218.,-93.)*unit : vec2(0.));
        vec2 scale=area/vec2(1.,1.12);
        float r=min(area.y,area.x*.69)/720.;
        vec2 q=(pixel-center)/r;
        vec2 span=scale/r;
        float aa=.83/r;
        paper=ornament(paper,q-span*vec2(-.398,-.245),12., .45,0,aa);
        paper=ornament(paper,q-span*vec2(-.225,panel ? -.293 : -.326), 6.,2.15,0,aa);
        paper=ornament(paper,q-span*vec2(.294,-.294), 20.,.62,2,aa);
        paper=ornament(paper,q-span*vec2(.126,-.396),  9., .21,0,aa);
        paper=ornament(paper,q-span*vec2(-.348, .307),16.,  0.,1,aa);
        paper=ornament(paper,q-span*vec2(-.119, panel ? .248 : .379), 6., .18,0,aa);
        paper=ornament(paper,q-span*vec2(.276,.258), 11.,-.53,0,aa);
        paper=ornament(paper,q-span*vec2(.435,.164),  5., .36,1,aa);
    } else {
        // Sky marks move with the world when the player turns their head.
        vec2 v=uv*2.-1.;
        vec3 ray=normalize(screen.forward.xyz+v.x*screen.right.xyz*screen.right.w-v.y*screen.up.xyz*screen.up.w);
        vec2 q=vec2(atan(ray.x,-ray.z),-asin(ray.y));
        q.x=mod(q.x+1.047198,2.094395)-1.047198;
        float aa=1500.*screen.up.w/size.y;
        paper=ornament(paper,(q-vec2(.347,-.253))*840.,26.,.63,2,aa);
        paper=ornament(paper,(q-vec2(-.321,-.298))*840.,14.,.14,0,aa);
        paper=ornament(paper,(q-vec2(-.118,-.217))*840.,7.,.45,0,aa);
        paper=ornament(paper,(q-vec2(.122,-.41))*840.,10.,1.35,0,aa);
        paper=ornament(paper,(q-vec2(-.53,-.169))*840.,19.,0.,1,aa);
        paper=ornament(paper,(q-vec2(.625,-.37))*840.,12.,.59,0,aa);
    }
    return paper;
}
