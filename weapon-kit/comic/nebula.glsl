// A galactic sky drawn in angular coordinates in the world and composed
// around the visible page in the two orthographic viewers.
float mistField(vec2 p) {
    mat2 turn=mat2(.79,.613,-.613,.79);
    float f=0., w=.53;
    for(int i=0;i<6;i++) {
        f+=w*wash(p);
        p=turn*p*2.12+vec2(7.31,13.68);
        w*=.485;
    }
    return f;
}

float starDust(vec2 p,float seed,float size,float t) {
    vec2 cell=floor(p);
    vec2 center=vec2(grain(cell+seed),grain(cell-seed))*.814+.093;
    float chance=grain(cell+seed*7.);
    vec2 d=fract(p)-center;
    float mask=smoothstep(.58,1.,chance);
    float r=dot(d,d)/(size*size*(.15+.95*mask));
    return (exp(-r)+.11*exp(-r*.054))*mask*(.89+.11*sin(1.22*t+83.*chance));
}

vec3 nightClouds(vec2 q,float t) {
    // Warm and cold wisps bend around an opening of white light. The
    // fine grains are added after shading so the dark rocks carry them too.
    vec2 p=q+vec2(.0019*t,0.);
    vec2 flow=vec2(fibre(p*3.6),fibre(p*3.83+72.))-.5;
    vec2 v=p+.243*flow;
    float veil=mistField(v*vec2(3.8,5.65)+1.27);
    float powder=mistField(v*vec2(9.7,20.)+2.54);
    float ridge=abs(2.*veil-1.);
    float wisp=powder+.42*(veil-.5);
    float y=q.y+flow.y*.153+.068*(wisp-.5);
    float halo=exp(-dot(q*vec2(2.22,1.96)-vec2(0.,.45),q*vec2(2.22,1.96)-vec2(0.,.45)));
    float band=smoothstep(-.36,.41,y);
    vec3 c=mix(vec3(.235,.158,.296),vec3(.476,.316,.523),band);
    c+=vec3(.001,.056,.098)*(1.-smoothstep(-.54,.17,y));
    c+=vec3(.185,.192,.236)*exp(-square((q.x+.105)*1.94));
    c+=vec3(.255,.356,.306)*halo;
    c+=vec3(.168,.205,.247)*(veil-.5)+vec3(.135,.157,.188)*(powder-.51);
    // The two clouds have different scales and break into a luminous dust lane.
    float rose=exp(-square((y+.197+.063*sin(q.x*7.)+.064*(veil-.5))*6.75)
                   -square((q.x+.64)*2.14));
    float ice=exp(-square((y+.044+q.x*.39)*6.)-square((q.x-.59)*1.96));
    float haze=smoothstep(.22,.77,wisp);
    c+=vec3(.161,.066,.008)*rose+vec3(.403,.201,.028)*rose*haze;
    c+=vec3(.045,.18,.176)*ice*(.35+1.1*haze);
    c+=vec3(.17,.203,.231)*smoothstep(.55,.85,wisp)*(ice+.38*rose);
    c+=vec3(.151,.087,.079)*exp(-square((y-.39)*6.)-square((q.x-.35)*2.74));
    c-=vec3(.13,.116,.096)*ridge*(1.-halo);
    c+=vec3(.122,.093,.065)*exp(-square((q.x+.01)*4.8)-square((q.y-.15)*4.));
    float points=starDust(q*vec2(27.,24.),5.8,.032,t)*.82
                +starDust(q*vec2(9.,8.),11.3,.021,t)*.91
                +starDust(q*vec2(72.,70.),15.3,.064,t)*(.29+.62*ice*haze)
                +starDust(q*vec2(155.,161.)+2.8,31.45,.111,t)*(.09+.21*veil+.33*ice*haze);
    return c+vec3(.923,.94,1.)*points;
}

float shaft(vec2 p,vec2 a,vec2 b) {
    vec2 v=b-a;
    return length(p-a-v*clamp(dot(p-a,v)/dot(v,v),0.,1.));
}

float crag(float x,float seed) {
    float y=0., w=.58;
    // Piecewise linear facets keep the summit sharper than the gas behind it.
    for(int i=0;i<5;i++) {
        float v=floor(x);
        y+=w*mix(grain(vec2(v,seed)),grain(vec2(v+1.,seed)),fract(x));
        x=x*2.19+19.7;
        w*=.51;
    }
    return y;
}

// Each suspended shelf has two broken ridges, drifting chips and a rough
// underside. Coordinates are in the local frame of the shelf, positive Y down.
vec3 shelf(vec3 sky,vec2 p,float seed,bool station,float aa) {
    if (abs(p.x)>1.39 || abs(p.y)>.98) return sky;
    float side=abs(p.x);
    float across=1.-smoothstep(.69,1.03,side);
    float f=crag(p.x*5.34,seed);
    float base=crag(p.x*4.7,seed+4.);
    float floorY=(.39+.401*base-.17*side+.101*sin(8.*p.x+seed))*sqrt(max(0.,1.-side));
    float summit=(.089-f*.623)*across;
    float line=(-.044-.315*crag(p.x*8.5,seed+13.))*across;
    if (station) {
        float clear=1.-smoothstep(.46,.77,side);
        summit=mix(summit,-.062-.021*f,clear);
        line=mix(line,-.076-.024*f,clear);
    }
    float top=min(line,summit);
    float cut=max(side-1.,max(p.y-floorY,top-p.y));
    vec3 rock=vec3(.166,.103,.163)+.063*vec3(.83,.61,.69)*f;
    float pink=1.-smoothstep(-aa,aa,p.y-line);
    rock=mix(rock,vec3(.884,.218,.364)*(.75+.32*f),pink);
    rock+=vec3(.095,.035,.018)*smoothstep(.24,.89,p.y+f*.31);
    sky=mix(sky,rock,1.-smoothstep(-aa,aa,cut));
    if (p.y>.0) {
        for(int i=0;i<2;i++) {
            vec2 cell=p*vec2(8.,9.)+vec2(seed+float(i)*.44,i*.66);
            vec2 id=floor(cell);
            float m=grain(id);
            vec2 v=fract(cell)-vec2(.2+.55*grain(id-44.),.2+.55*grain(id+61.));
            float d=length(v*vec2(1.,1.14))-(.14+.053*grain(id+7.))*m;
            if (m>.763 && p.y-floorY<.35 && side<1.19)
                sky=mix(sky,rock,1.-smoothstep(-aa*7.,aa*7.,d));
        }
    }
    if (!station || p.y>.015 || side>.86) return sky;
    // A tiny observatory: split dome, offset aerial and a dim row of lamps.
    vec3 silhouette=vec3(.156,.097,.158);
    float dome=max(length((p-vec2(.014,-.278))*vec2(1.,.975))-.207,p.y+.266);
    float wall=max(side-.24,abs(p.y+.157)-.126);
    float rim=max(side-.262,abs(p.y+.27)-.017);
    float mast=shaft(p,vec2(.055,-.348),vec2(.157,-.66))-.01;
    mast=min(mast,shaft(p,vec2(.084,-.436),vec2(.255,-.579))-.013);
    float rail=shaft(p,vec2(-.575,-.146),vec2(.488,-.146))-.005;
    if (p.x>-.58 && p.x<.49 && p.y>-.148) rail=min(rail,abs(fract((p.x+.574)*8.)-.5)*.125-.004);
    float shape=min(min(min(wall,dome),min(rim,mast)),rail);
    sky=mix(sky,silhouette,1.-smoothstep(-aa,aa,shape));
    float slit=max(abs(fract(p.x*11.+.5)-.5)*.091-.019,abs(p.y+.197)-.026);
    float lamp=length(p-vec2(.157,-.66));
    if(side<.21) sky=mix(sky,vec3(1.,.972,.674),1.-smoothstep(-aa,aa,slit));
    sky+=vec3(1.,.734,.424)*(.69*exp(-22.*lamp)+1.16*exp(-square(lamp*64.)));
    return sky;
}

vec3 astralSky(vec2 uv) {
    vec2 size=screen.viewport.xy;
    float t=screen.tint.y;
    bool studio=screen.right.w==0.;
    bool panel=screen.tint.z>1.5 && screen.tint.z<2.5;
    vec2 q;
    float r;
    if (studio) {
        float u=min(size.x/1200.,size.y/720.);
        vec2 center=size*.5+(panel ? vec2(218.,-111.)*u : vec2(0.));
        vec2 area=size-(panel ? vec2(436.,264.)*u : vec2(0.));
        r=min(area.y,area.x*.64);
        q=(gl_FragCoord.xy-center)/r;
    } else {
        vec2 v=uv*2.-1.;
        vec3 ray=normalize(screen.forward.xyz+v.x*screen.right.xyz*screen.right.w-v.y*screen.up.xyz*screen.up.w);
        q=vec2(atan(ray.x,-ray.z),-asin(clamp(ray.y,-1.,1.)));
        r=size.y/(2.*screen.up.w);
    }
    // Blend to a second sky field at the back of the panorama so the
    // longitude wrap never produces a vertical seam during a full orbit.
    vec3 sky;
    if (!studio && abs(q.x)>1.33) {
        vec2 back=vec2(q.x-sign(q.x)*3.14159265,q.y);
        sky=nightClouds(back,t+91.);
        if (abs(q.x)<1.82)
            sky=mix(nightClouds(q,t),sky,smoothstep(1.33,1.82,abs(q.x)));
    } else sky=nightClouds(q,t);
    if (panel) {
        // Reserve the title corner for white UI lettering.
        float title=(1.-smoothstep(-.30,-.16,q.y))*(1.-smoothstep(-.66,-.1,q.x));
        sky=mix(sky,vec3(.102,.077,.179),.47*title);
    }
    float u=1./r;
    float drift=.017*sin(.184*t);
    if (studio) {
        float halfWidth=.5*(size.x-(panel ? 436.*min(size.x/1200.,size.y/720.) : 0.))/r;
        float left=panel ? .318 : .297;
        sky=shelf(sky,(q-vec2(-halfWidth+.036,left+drift))/.263,5.97,false,u/.263);
        sky=shelf(sky,(q-vec2(halfWidth-.111,-.225-drift*.5))/.217,7.84,true,u/.217);
        sky=shelf(sky,(q-vec2(panel ? .69 : .45,.37+.38*drift))/.072,12.4,false,u/.072);
    } else {
        sky=shelf(sky,(q-vec2(-.412,-.302+drift))/.105,5.97,false,u/.105);
        sky=shelf(sky,(q-vec2(.235,-.283+drift*.5))/.112,7.84,true,u/.112);
    }
    return clamp(sky,0.,1.);
}
