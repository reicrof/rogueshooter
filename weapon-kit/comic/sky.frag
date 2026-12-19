#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"
#include "stock.glsl"
#include "margins.glsl"
#include "nebula.glsl"
layout(location=0) out vec4 color;

float ellipse(vec2 p, vec2 origin, vec2 r) {
    return length((p-origin)/r);
}
float cloud(vec2 p) {
    float a = ellipse(p,vec2(-.24,.02),vec2(.19,.067));
    a = min(a, ellipse(p,vec2(-.04,.06),vec2(.161,.144)));
    a = min(a, ellipse(p,vec2(.14,.036),vec2(.154,.097)));
    a = min(a, ellipse(p,vec2(.29,.01),vec2(.142,.059)));
    a = min(a, ellipse(p,vec2(.05,.01),vec2(.56,.035)));
    return max(a,1.-p.y*40.);
}
void main() {
    // Fieldwork's unlit wireframe pass supplies a dark clear tint and
    // writes alpha 1 for every line. Keep the depth resolve neutral here.
    if (screen.tint.x < .1) {
        color = vec4(screen.tint.rgb,1.);
        return;
    }
    vec2 uv = gl_FragCoord.xy/screen.viewport.xy;
    vec2 p = uv * 2. - 1.;
    vec3 sky;
    int mood=int(screen.tint.x)-1;
    if (mood==ASTRAL) {
        color=vec4(astralSky(uv),600.);
        return;
    }
    if (mood==STORYBOOK) {
        color=pageSample(storySky(uv),600.);
        return;
    }
    if (screen.tint.z > 1.5) {
        // Workbench paper. Keep the printed disc behind the turntable at all aspects.
        vec2 size=screen.viewport.xy;
        float unit=min(size.x/1200.,size.y/720.);
        vec2 at=(gl_FragCoord.xy-size*.5)/unit-(screen.tint.z>2.5 ? vec2(0.) : vec2(218.,-98.));
        vec2 page=gl_FragCoord.xy/unit;
        float radius=length(at);
        float paper=fibre(page*.08)-.5;
        vec2 stipple = fract(mat2(.87,.5,-.5,.87)*page/6.)-.5;
        float density = smoothstep(295.,605.,radius)*.28;
        float dots=1.-smoothstep(density,density+.09,length(stipple));
        vec3 stock=vec3(.915,.889,.828)-.066*paper-.106*dots;
        // A screened wash and registration circle on uncoated paper.
        float tone=smoothstep(-146.,124.,at.y);
        vec3 print=mix(vec3(.899,.82,.684),vec3(.817,.633,.466),tone);
        print -= .074*(1.-smoothstep(.08,.19,length(stipple)))*tone+.085*paper;
        stock=mix(stock,print,1.-smoothstep(144.,145.,radius));
        stock*=.82+.18*smoothstep(.1,1.,abs(radius-153.));
        float ticks=abs(fract(atan(at.y,at.x+.001)*15.27887+.5)-.5);
        if (radius>148. && radius<153.) stock*=.86+.14*smoothstep(.018,.124,ticks);
        color=vec4(stock,600.);
        return;
    }
    if(mood>=KILN){
        vec3 ray=normalize(screen.forward.xyz+p.x*screen.right.xyz*screen.right.w-p.y*screen.up.xyz*screen.up.w);
        bool studio = screen.right.w == 0.;
        float t=screen.tint.y;
        vec2 q = studio ? .56*p*vec2(screen.viewport.x/screen.viewport.y,-1.) : vec2(atan(ray.x,-ray.z),ray.y);
        float h=q.y;
        if(mood==KILN){
            sky = mix(vec3(1.,.582,.232),vec3(.80,.285,.709),smoothstep(-.31,.13,h));
            sky = mix(sky,vec3(.242,.179,.626),smoothstep(.03,.59,h));
            // Vary the beam spacing and drift the hot cores independently.
            for(int j=0;j<2;j++){
                float rate=j==0 ? 4.29718:2.38732;
                float x=q.x*rate+(j==0 ? .63 : -.377);
                float phase=grain(vec2(floor(x),j))*8.;
                float dist=abs(fract(x)-.49-.13*sin(phase)-.019*sin(t*.73+phase));
                float glow=(.64+.16*sin(t*1.794+phase))*exp(-1.38*max(h,0.));
                sky+=glow*vec3(.86,.664,.718)*(.83*exp(-124.*dist)+.52*exp(-19.*dist));
            }
            // Faceted breaks drawn in angular sky coordinates.
            vec2 cell=mat2(.81,.58,-.58,.81)*q*3.;
            sky *= 1.-.46*(1.-smoothstep(.0,.009,faultLine(cell)))*smoothstep(.012,.43,h);
        }else if(mood==DRYPOINT){
            float grainy=fibre(q*vec2(5.,44.));
            sky=vec3(.964,.912,.776)-grainy*.053;
            if (!studio && length(ray-normalize(vec3(.062,.272,-1.)))<.083)
                sky=vec3(.766,.193,.074)+grainy*.12;
        }else if(mood==NIGHT){
            float g=wash(q*vec2(6.,19.)+vec2(t*.056,0));
            sky=mix(vec3(.448,.727,.6),vec3(.008,.028,.064),smoothstep(-.066,.49,h+.079*g));
            sky+=.04*g;
            if(!studio)sky+=vec3(.698,.649,.32)*exp(-8.*length(q-vec2(-.128,.21)));
        }else if(mood==FAULT){
            float ash=fibre(q*vec2(3.,22.)-vec2(t*.069,0.));
            sky=mix(vec3(1.,.715,.284),vec3(.89,.129,.048),smoothstep(.014,.326,h+.142*ash-.082));
            sky=mix(sky,vec3(.145,.015,.041),smoothstep(.22,.66,h+ash*.15));
            float r=studio?.395:.096;
            float d=studio?length(q):length(ray-normalize(vec3(.023,.302,-1.)));
            sky+=vec3(1.,.76,.29)*exp(-abs(d-r)*52.);
            if(d<r)sky=vec3(.083,.043,.068)+vec3(.48,.088,.001)*smoothstep(.35,1.,d/r);
            if(abs(d-r)<.003)sky=vec3(1.,.97,.64);
        }else{
            float drift=fibre(q*vec2(2.4,14.)+vec2(.023*t,0.));
            sky=mix(vec3(.98,.876,.71),vec3(.445,.655,.769),smoothstep(.04,.51,h+drift*.24-.085));
            sky+=.145*drift;
        }
        color=vec4(sky,600.);
        return;
    }
    if (screen.right.w == 0.) {
        // Orthographic turntable only.
        p.x *= screen.viewport.x/screen.viewport.y;
        float theta = atan(p.y,p.x);
        float ray = fract(theta * 5.41127 + .05*sin(9.*theta));
        sky = mix(vec3(1.,.78,.12),vec3(1.,.36,.078),clamp(.65*length(p),0.,1.));
        if (ray < .23) sky = mix(sky,vec3(1.,.96,.6),.27);
        if (length(p) < .71) sky = vec3(1.,.878,.48);
    } else {
        vec3 d=normalize(screen.forward.xyz+p.x*screen.right.xyz*screen.right.w-p.y*screen.up.xyz*screen.up.w);
        float az = atan(d.x,-d.z);
        sky = mix(vec3(.84,.99,.88),vec3(.04,.65,.946),smoothstep(-.12,.52,d.y));
        if (dot(d,normalize(vec3(-.156,.338,-1.))) > .9968) sky=vec3(1.,.962,.65);
        vec2 a=vec2(mod(az+1.79,2.0944)-1.0472,d.y-.247);
        vec2 b=vec2(mod(az+.15,1.25664)-.62832,d.y-.114)*1.76;
        if (min(cloud(a),cloud(b)) < 1.) sky=vec3(1.,.978,.85);
        if (min(cloud(a+vec2(.065,.039)),cloud(b+vec2(.052,.048))) < 1.)
            sky=mix(sky,vec3(.80,.88,.91),.54);
    }
    color = vec4(sky,600.);
}
