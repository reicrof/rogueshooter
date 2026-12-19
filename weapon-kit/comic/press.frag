#version 450
#extension GL_GOOGLE_include_directive : require
#include "stock.glsl"
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2,binding=0) uniform sampler2D scene;
layout(set=3,binding=0,std140) uniform Press {
    float mode, lines, flash, time;
    float scoped, forge;
} settings;
#include "pencil.glsl"
#include "stardust.glsl"

float hot(vec3 c) {
    return smoothstep(.851,.99,c.r)*smoothstep(.635,.878,c.g)*(1.-.97*smoothstep(.64,.96,c.b));
}

vec3 lightSpill(vec2 px) {
    vec3 sum=vec3(0.);
    for(int j=0;j<10;j++){
        float a=float(j)*2.39996;
        vec2 d = vec2(cos(a),sin(a))*px;
        vec3 core=texture(scene,uv+d*4.).rgb;
        vec3 halo=texture(scene,uv+d*(10.+float(j)*1.92)).rgb;
        sum+=hot(core)*core*.084+hot(halo)*halo*.068;
    }
    return sum;
}

float weather(vec2 p,float t,bool snow) {
    float sum=0.;
    for (int j=0;j<3;j++){
        float s=1.+.68*float(j);
        vec2 q = p*mat2(.94,.34,-.34,.94)/s;
        q += vec2(15.*t,-t*(snow?28.:421.));
        if(snow) q.x+=6.*sin(.026*q.y+t);
        vec2 box=vec2(35.,snow?37.:66.);
        vec2 id=floor(q/box);
        vec2 center=.23+.54*vec2(grain(id+13.),grain(id));
        vec2 dist=(fract(q/box)-center)*box;
        if(!snow)dist*=vec2(1.7,.072);
        sum+=(1.-smoothstep(.17,1.12,length(dist)))*grain(id+76.);
    }
    return sum;
}
// The brass dial repeats the sun inlay on the stock. Distances in pixels keep
// the etched lines fine across resolutions and the field stop circular.
vec3 scope(vec3 c) {
    vec2 size = vec2(textureSize(scene,0));
    vec2 d = gl_FragCoord.xy - .5*size;
    float r = length(d), aperture = .45*min(size.x,size.y);
    float t = r / aperture;
    float a = atan(d.y,d.x + .0001);
    vec3 ink = vec3(.028,.02,.06), brass = vec3(1.,.677,.246);
    c *= 1. - .42*smoothstep(.61,1.,t);
    c = mix(c, ink, smoothstep(aperture-1.,aperture+1.,r));
    float ticks = abs(fract(a*(64./6.2831853)+.5)-.5)*6.2831853*r/64.;
    float rays = smoothstep(.99,1.,cos(8.*a));
    float rim = 1.-smoothstep(.45,1.65,abs(r-aperture*1.03));
    float marks = (1.-smoothstep(.5,1.6,ticks))*step(1.04,t)*step(t,1.06+.034*rays);
    c = mix(c,brass,max(.72*rim,marks));
    float crosshair = min(abs(d.x),abs(d.y));
    float width = .47 + 2.*smoothstep(.65,.68,t);
    float line = (1.-smoothstep(width,width+1.,crosshair))*step(.09,t)*step(t,1.);
    float diamond = abs(abs(d.x)+abs(d.y)-.065*aperture)*.707;
    c = mix(c,ink,max(line,1.-smoothstep(1.4,2.5,diamond)));
    return mix(c,brass,max(1.-smoothstep(.3,1.3,diamond),1.-smoothstep(1.5,2.6,r)));
}

void main() {
    if (int(settings.mode)==STORYBOOK) {
        vec3 page=storyPrint(uv,settings.lines);
        page=mix(page,vec3(1.,.906,.649),settings.flash*.28);
        pixel=vec4(settings.scoped>.5 ? scope(page) : page,1.);
        return;
    }
    vec4 src = texture(scene,uv);
    vec3 c = src.rgb, ink = vec3(.042,.033,.104);
    float edge = src.a >= .5 ? (src.a-.54)/.46 : src.a/.46;
    if (int(settings.mode)==ASTRAL) {
        c=astralPrint(uv,src,edge);
        c=mix(c,vec3(1.,.705,.629),settings.flash*.32);
        pixel=vec4(settings.scoped>.5 ? scope(c) : c,1.);
        return;
    }
    bool shade = src.a >= .5;
    float l = dot(c,vec3(.257,.615,.128));
    vec2 p = gl_FragCoord.xy*810./float(textureSize(scene,0).y);
    vec2 grid = mat2(.866,.5,-.5,.866)*p;
    if (settings.forge>.5 && settings.mode<1.5) {
        ink=vec3(.034,.034,.05);
        if (shade && settings.mode>.5) {
            float d=length(fract(grid/4.85)-.5);
            float dots=1.-smoothstep(.16,.36,d);
            c=mix(c,ink,dots*.42);
        }
        // Thin interior linework, stronger outer silhouette.
        edge=smoothstep(.35,.96,edge)*.9;
    } else if (settings.mode < .5) {
        edge = smoothstep(.52,.98,edge);
        ink = vec3(.055,.06,.16);
    } else if (settings.mode < 1.5) {
        if (shade) {
            float d = length(fract(grid/6.6)-.5);
            float radius = clamp(.395-.31*l,.123,.38);
            float dots = 1.-smoothstep(radius-.071,radius+.071,d);
            c = mix(c*1.10,ink,dots*.58);
        }
        c = (c-.4)*1.07+.4;
        edge = smoothstep(.075,.86,edge);
    } else if(settings.mode<2.5) {
        bool red = c.r > c.g*2.1 && c.r > c.b*1.3 && c.r > .54;
        vec3 paper = vec3(1.,.95,.806);
        float hatch = smoothstep(.43,.62,fract((p.x+p.y*.59)/5.));
        float fill = l > .62 ? 1. : (l > .295 ? .24+.65*hatch : 0.);
        c = mix(ink,paper,fill);
        if (red) c = mix(vec3(.65,.052,.086),vec3(.99,.175,.077),shade ? .22 : 1.);
        edge = smoothstep(.12,.82,edge);
    } else {
        int mode=int(settings.mode);
        vec2 px = 1./vec2(textureSize(scene,0));
        float rough=grain(floor(gl_FragCoord.xy))-.5;
        if(mode==KILN) {
            // Draw interior facet changes with a finer nib than the outer contour.
            vec3 dx=abs(c-textureOffset(scene,uv,ivec2(1,0)).rgb);
            vec3 dy=abs(c-textureOffset(scene,uv,ivec2(0,1)).rgb);
            float facet=smoothstep(.22,.53,max(length(dx),length(dy)));
            edge=max(.84*facet,smoothstep(.59,.97,edge));
            c += lightSpill(px)*vec3(.82,.385,.115);
            c+=.024*rough;
            ink=vec3(.032,.014,.055);
        }else if(mode==DRYPOINT) {
            ink=vec3(.06,.08,.078);
            float fuzz=.13*rough+.09*(wash(p*.21)-.5);
            vec2 jump=vec2(wash(p*.09),wash(p*.23))-.5;
            vec4 smear=texture(scene,uv+px*jump*2.8);
            c=mix(c,smear.rgb,.36);
            edge=smoothstep(.24,.94,edge+fuzz);
            c+=rough*.118+.049*(wash(p*vec2(.096,.44))-.5);
        }else if(mode==NIGHT){
            ink=vec3(.009,.022,.046);
            edge*=.62;
            c+=lightSpill(px)*vec3(.926,.561,.134);
            c+=.026*rough;
            if(settings.time>=0.) c+=weather(p,settings.time,false)*vec3(.223,.345,.369);
            c*=1.-.81*dot(uv-.5,uv-.5);
        }else if(mode==FAULT) {
            ink=vec3(.035,.018,.038);
            edge=smoothstep(.26,.89,edge);
            c+=lightSpill(px)*vec3(.877,.248,.034)+.05*rough;
            if(settings.time>=0.) {
                // Updrafts carry cinders out of the fissures.
                vec2 air=vec2(p.x,-p.y)*.91;
                air.x+=19.*sin(air.y*.009+settings.time);
                c+=vec3(1.,.493,.052)*weather(air,settings.time,true);
            }
        }else{
            ink=vec3(.175,.27,.366);
            edge=.39*smoothstep(.70,1.,edge);
            c+=.05*rough+.053*(wash(p*vec2(.05,.246))-.5);
            if(settings.time>=0.) c=mix(c,vec3(.995,.989,.934),weather(p,settings.time,true));
        }
    }
    c = mix(c,ink,clamp(edge,0.,1.)*settings.lines);
    c = mix(c,vec3(1.,.88,.55),settings.flash*.28);
    pixel = vec4(settings.scoped > .5 ? scope(c) : c, 1.);
}
