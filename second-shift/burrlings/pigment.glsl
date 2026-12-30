// The animated skin and the detached pieces use the same paint.
vec4 pigment(float highlight,float depth){
    vec3 v=normalize(eyeDelta);
    vec3 n=normalize(smoothNormal);
    if(dot(n,v)<0.) n=-n;
    vec3 base=pow(max(textureLod(baseMap,tex,0.).rgb,vec3(0)),vec3(1./2.2));
    int paint=int(tex.x*16.);
    bool emit=paint>=12;
    float sun=dot(n,normalize(vec3(-.61,.83,.29)));
    float sky=clamp(n.y,0.,1.);
    float key=.65*smoothstep(.025,.155,sun)+.35*max(sun,0.);
    float rim=1.-smoothstep(.045,.29,dot(n,v));
    float edge=.41+.59*sky;
    vec3 c=vec3(.037,.024,.067)+base*(vec3(.63,.56,.72)+key*vec3(.61,.56,.45));
    c+=vec3(.072,.052,.099)*sky+vec3(.023,.015,.033)*key;
    c+=rim*edge*mix(vec3(.239,.149,.136),vec3(.18,.215,.289),smoothstep(-.5,.5,n.x));
    float warning=max(-highlight,0.);
    if(emit) {
        c=base*(.89+.11*max(0.,dot(n,v)));
        c+=warning*.29*base;
        if(paint==15)c=vec3(1.);
    } else if(paint==10) {
        c=vec3(.046,.019,.061);
    } else {
        c+=rim*warning*vec3(.13,.058,.04);
    }
    c=mix(c,vec3(1.,.87,.69),highlight>1.5?0.:max(0.,highlight));
    if(highlight>1.5) {
        float decay=smoothstep(1.5,2.5,highlight);
        c=mix(c,vec3(.105,.06,.118),decay*(emit?.97:.41));
        if(decay>.6)emit=false;
    }
    if (!emit) {
        vec3 world=env.eye-eyeDelta;
        c=c*mix(.48,1.,printOutdoor(world,n))+printLamps(base,world,n,v);
    }
    return vec4(c,(emit?-1.:1.)*depth);
}
