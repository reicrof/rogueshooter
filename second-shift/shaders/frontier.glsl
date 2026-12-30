// Polished dark steel, file-cut metal, and oiled timber. The reflection
// changes with the normal. The checkering stays in the stock's local UVs.
vec3 frontierPaint(vec3 base, vec3 n, vec3 v, vec2 uv, float m, float ao) {
    vec2 p = 1000.*uv;
    float pixelSize=max(length(dFdx(p)),length(dFdy(p)));
    float detail=1.-smoothstep(.35,1.7,pixelSize);
    // A finite-distance overhead softbox also sweeps across a flat
    // side plate when using an orthographic inspection camera.
    vec3 ray = v;
    if(dot(env.orthoView.xyz,env.orthoView.xyz)>.5)
        ray=normalize(v+3.8*(eyeDelta-v*dot(eyeDelta,v)));
    vec3 r=reflect(-ray,n);
    float rim=pow(1.-clamp(abs(dot(n,v)),0.,1.),4.);
    float light=max(0.,dot(n,normalize(vec3(-.43,.78,.45))));
    float up=.5+.5*n.y;
    vec3 sky=vec3(.75,.86,1.);
    vec3 warm=vec3(1.,.82,.63);
    if (abs(m-.97)<.002)
        return vec3(.017,.035,.039)+vec3(.043,.133,.134)*smoothstep(.14,.84,r.y+.23);
    if (m<.5) {
        if (m<.115 || m>.18) return base*(.48+.29*up+.48*light)+.036*rim;
        bool checkered=m>.165;
        // Quarter-sawn grain. Bend the fibres into long irregular waves,
        // then compress the relief on a checkered grip panel.
        vec2 q = m<.155 ? p : vec2(p.y,p.x-.30*p.y);
        float knot=fibre(q*vec2(.009,.032));
        float g=q.y*1.56-.089*q.x+24.*knot+7.*fibre(q*vec2(.018,.089));
        float fibres=printedFibre(vec2(.24*q.x,g*2.52),pixelSize);
        float grain=.69+.56*knot+.067*sin(g)+.039*cos(2.85*g)+.32*(fibres-.45);
        float relief=1.;
        if(checkered) {
            float a=sin(4.15*(p.x+.56*p.y)), b=sin(4.15*(p.x-.56*p.y));
            relief=.93+.35*detail*(min(a,b)+.41);
        }
        vec3 timber=base*grain*relief*(.49+.24*up+.39*light);
        float sheen=pow(max(0.,dot(r,normalize(vec3(.17,.89,.4)))),6.);
        return timber+sky*(.026*up+.088*rim+sheen*(checkered?.032:.106));
    }
    // Dark reflected floor, high strip windows and a soft sidelight.
    // Preserve the shadow under a rib without outlining its whole perimeter.
    float scuff = printedFibre(p*vec2(.075,1.22),pixelSize*1.22)-.5;
    float h=r.y+.27*r.x+.13*r.z+.018*scuff;
    float broad=smoothstep(-.32,.42,h)*(1.-smoothstep(.61,1.02,h));
    float strip=1.-smoothstep(.012,.098,abs(h-.56));
    float floorLight=1.-smoothstep(.034,.245,abs(h+.42));
    float bounce=smoothstep(-.4,.78,r.x+.36*r.z);
    float longLight = smoothstep(.14,.45,h)*(1.-smoothstep(.45,.57,h));
    float spot=pow(max(0.,dot(r,normalize(vec3(-.6,.63,.57)))),48.);
    float polish=abs(m-.81)<.005 ? 1. : .64;
    vec3 reflected=sky*(.03+.128*broad+.139*longLight+.28*strip+.083*bounce)
                   +warm*(.085*floorLight+.32*spot);
    vec3 color=base*(.32+.19*light+.16*up)+reflected*polish+sky*.12*rim;
    if (abs(m-.67)<.005 || abs(m-.75)<.005 || abs(m-.83)<.005) {
        float mottled=fibre(p*.2);
        color=base*(.52+.42*light+.17*up+.18*mottled)+reflected*.64;
    }
    float wear=smoothstep(.03,.32,length(fwidth(n)))*smoothstep(.39,.71,fibre(p*.236));
    return (color+.033*scuff+.082*wear)*mix(.24,1.,smoothstep(.03,.98,ao));
}
