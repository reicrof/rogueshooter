#include "stock.glsl"

// Let distant, subpixel strokes converge to their average value instead of
// reversing phase each time a rail or coat fold crosses a pixel.
float stroke(float u, float width) {
    float footprint=max(.018,.5*fwidth(u));
    float mark=1.-smoothstep(width-footprint,width+footprint,abs(fract(u)-.5));
    return mix(mark,2.*width,smoothstep(.19,.65,footprint));
}

vec3 pigment(int mode, vec3 base, vec3 N, vec3 V, float depth, float visibility, vec2 uv) {
    float time = env.atmosphereTint.y;
    vec3 P = env.eye-eyeDelta;
    float metal=material.factors.x, rough=material.factors.y;
    bool turntable=dot(env.orthoView.xyz,env.orthoView.xyz)>.5;
    bool weapon=turntable || depth<1.07;
    bool bulb=rough<.15 && base.r>.85;
    bool lava=rough<.04;
    bool signal=bulb && base.g<.65;
    float v=dot(base,vec3(.268,.62,.112));
    float nv=abs(dot(N,V)), sun=dot(N,env.toSun.xyz);
    float bounce=max(-N.y,0.);
    float directional=visibility*max(0.,sun);
    float horizontal=abs(N.y);
    float highlight=dot(N,normalize(env.toSun.xyz+V));
    float glint = step(.934,highlight)*step(.43,visibility);
    float reflection=reflect(-V,N).y;
    bool warm=base.r>base.b*1.34;
    bool flag=base.r>base.g*1.99 && base.r>.55;
    vec2 paper=weapon ? uv*.75 : uv;
    float lift = smoothstep(5.,27.,depth);
    vec3 color;
    if(mode==KILN){
        // Cool tops, black side planes and superheated metal on downward faces.
        float key=.73*directional+.38*max(N.y,0.)+.27*v;
        vec3 trench=vec3(.045,.028,.11), violet=vec3(.197,.164,.401);
        vec3 periwinkle=vec3(.425,.431,.817);
        color = key<.21 ? trench : key<.46 ? violet :
                key<.76 ? periwinkle : key<1.0 ? vec3(.721,.719,1.) : vec3(.952,.858,1.);
        if(warm) color=mix(color,flag?vec3(1.,.251,.145):vec3(.98,.56,.24),.26+.58*directional);
        color *= .65+.58*v;
        if(metal>.35 && reflection>.76) color=vec3(.81,.856,1.);
        if(metal>.41 && glint>.5) color=vec3(.99,.96,1.);
        float heat=0.;
        if(!weapon){
            float phase = sin(P.x*4.+time*1.6+sin(P.z*2.1))*.12;
            float furnace=exp(-.54*max(P.y,0.));
            heat=furnace*(.21+1.05*bounce+.31*(1.-nv)+phase);
            if(abs(P.x)>1.48 && P.y<.105 && env.atmosphereTint.z>.5) heat+=.32;
        }else heat=bounce*.81+.12*(1.-nv)+.083*sin(2.4*time-P.y*8.);
        float edge=step(nv,.145);
        color+=vec3(.97,.213,.055)*square(heat)*1.58;
        if(heat>.64) color=mix(color,vec3(1.,.856,.44),smoothstep(.64,1.03,heat));
        if(edge>.5) color=N.y<0.?vec3(1.,.515,.193):vec3(.94,.669,1.);
        // Hairline joins and broken enamel on bright planar faces.
        vec2 cell = paper*1.55;
        vec2 offset = fract(cell)-.5;
        float seam = abs(offset.x-.23*offset.y-.16*sin(floor(cell.y)*36.));
        float chip = 1.-smoothstep(.001,.001+fwidth(seam),seam);
        if(!weapon && key>.45 && grain(floor(cell))<.32)
            color*=1.-.72*chip*(1.-smoothstep(.0,.11,fwidth(seam)));
        color=mix(color,vec3(.72,.426,.838),lift*.67);
        if(!weapon && env.atmosphereTint.z>.5 && abs(P.x)<1.48 && abs(P.y)<.01){
            float crack=faultLine(P.xz*vec2(.72,.57));
            float pulse=.5+.5*sin(1.75*time+.55*P.z);
            float fissure=1.-smoothstep(.003,.009+min(.04,fwidth(crack)),crack);
            color=mix(color,mix(vec3(.075,.032,.104),vec3(1.,.471,.065),pulse),fissure);
        }
        if(bulb) color=signal ? vec3(1.,.27,.073) : vec3(1.,.965,.802);
        if(lava) color=vec3(1.,.345,.025)+vec3(.09,.61,.49)*wash(P.xz*.9+vec2(0,time*.38));
    }else if(mode==DRYPOINT){
        // Three plates of differently spaced cuts on the part's own UVs.
        vec3 black=vec3(.085,.107,.116), sheet=vec3(.952,.903,.763);
        float shade=.055+.56*v+.42*directional+.112*N.y+.071*nv;
        float tooth=fibre(paper*vec2(8.,15.));
        shade+=.146*(tooth-.5);
        vec2 h=paper*(weapon?28.:22.);
        float swirl=2.3*wash(h*.049)+.26*wash(h*.36);
        float cut=stroke(h.x*.58+h.y+swirl,.031+.255*sat(1.-shade));
        float crossCut=stroke(h.x-h.y*.56+swirl,.127);
        float gouge=stroke(h.y*1.82-h.x*.29+swirl,.078);
        float value=smoothstep(.14,.45,shade)*.81+.16*sat(shade);
        value *= 1.-max(cut*(1.-smoothstep(.61,.89,shade)),crossCut*(1.-smoothstep(.32,.56,shade)))*.97;
        value += .33*gouge*smoothstep(.07,.28,shade)*(1.-smoothstep(.28,.42,shade));
        if(metal>.45 && (glint>.5 || reflection>.83)) value=max(value,.94);
        if(nv<.105 && N.y>.15) value=.95;
        color=mix(black,sheet,sat(value));
        if(flag) color=mix(color,vec3(.73,.175,.07),.67);
        color=mix(color,sheet,smoothstep(5.4,29.,depth)*.955);
        if(bulb) color=signal ? vec3(.803,.123,.043):vec3(1.,.962,.78);
        if(depth>12. && bulb) color=mix(color,sheet,smoothstep(12.,25.,depth));
        if(lava) color=sheet;
    }else if(mode==NIGHT){
        // Lantern and trackside pools, with one moving source matched to the rig.
        vec3 loc=vec3(-.692,.546+.013*sin(3.1*time),.296-.12*sin(time*2.8-1.));
        vec3 toLamp=loc-P;
        float dist=length(toLamp);
        float power=pow(max(.0,dot(N,normalize(toLamp))),.62)/(1.+dist*dist*2.);
        vec3 lampColor=vec3(1.,.52,.094);
        if(env.atmosphereTint.z<.5) power=0.;
        vec3 teal=vec3(.087,.235,.226);
        float level=directional*.42+.37*v+.17*N.y;
        color = level>.69 ? vec3(.34,.533,.425) : level>.42 ? teal :
                level>.22 ? vec3(.033,.10,.11) : vec3(.016,.035,.07);
        if(weapon) {
            power=.26*max(0.,dot(N,normalize(vec3(-.82,.27,.62))));
            if(warm) color=mix(color,vec3(.40,.18,.056),.46);
        }else{
            vec2 windows=vec2(P.x-4.09,mod(P.z+1.8,5.)-2.5);
            power+=.76*max(N.y,0.)*exp(-.68*length(windows));
        }
        if(metal>.3 && reflection>.64) color=mix(color,vec3(.427,.673,.615),.82);
        if(nv<.184 && N.y>-.21) color+=vec3(.45,.655,.421);
        if(glint>.5 && metal>.3) color=vec3(.643,.773,.62);
        if(!weapon && N.y>.65 && abs(P.y)<.14) {
            float wet=wash(P.xz*vec2(4.,47.));
            color+=teal*smoothstep(.44,.66,wet);
            float ripple=.2*(wet-.5);
            power+=.7*exp(-4.*abs(P.x-loc.x+ripple))*step(P.z,4.)*wet;
        }
        color+=lampColor*power*(1.3+.8*v);
        float fog=smoothstep(5.,30.,depth);
        color=mix(color,vec3(.237,.436,.398),fog*.92);
        if(bulb) color=signal ? vec3(1.,.168,.037):vec3(1.,.935,.44);
        if(lava) color=vec3(.12,.32,.288);
    }else if(mode==FAULT){
        // Hot seams are fixed in object space. Dark strata read as large
        // flat shapes against the red horizon, even where modules overlap.
        vec3 soot=vec3(.056,.034,.065), ash=vec3(.291,.159,.182);
        float k=.51*directional+.14*N.y+.49*v;
        color=k>.76?vec3(.663,.391,.273):k>.41?ash:soot;
        float rim=smoothstep(.80,.94,reflection)*metal;
        if(nv<.19 && N.y>.0) rim=1.;
        color+=vec3(1.,.295,.047)*rim*.88;
        float seam=faultLine(paper*(weapon?4.7:1.23));
        float pulse=.5+.5*sin(1.6*time+6.*paper.y+3.*paper.x);
        float power=max(bounce*.63,flag?.49:.0);
        if(!weapon && (P.y<.12 || v>.39)) {
            float breaks=(1.-smoothstep(.004,.019+min(fwidth(seam),.061),seam));
            power+=breaks*(.565+.57*pulse)+.36*exp(-18.*seam)*pulse;
        }
        if(weapon) {
            power+=.69*smoothstep(.72,.87,highlight)*metal;
            if(warm)color=mix(color,vec3(.561,.124,.022),.48);
        }
        vec3 flame=mix(vec3(.98,.146,.018),vec3(1.,.958,.51),smoothstep(.56,.94,power));
        color=mix(color,flame,sat(power*1.24));
        color=mix(color,vec3(.958,.269,.059),.894*smoothstep(5.5,33.,depth));
        if(bulb) color=signal?vec3(.977,.097,.028):vec3(1.,.90,.381);
        if(lava) color=vec3(.982,.337,.026)+vec3(.084,.797,.42)*wash(P.xz+vec2(0.,.41*time));
    }else {
        // Background gouache with a harder pair of cel bands on close subjects.
        float grainy=fibre(paper*vec2(2.85,14.7))-.5;
        float key = .52*directional+.32*N.y+.44*v+.1*grainy;
        vec3 deep=vec3(.149,.227,.336), frost=vec3(.846,.891,.862);
        vec3 shadow=mix(deep,vec3(.456,.616,.705),v);
        vec3 paint=mix(vec3(.37,.525,.64),frost,v);
        if(warm){
            shadow = mix(vec3(.226,.208,.318),vec3(.573,.257,.19),v);
            paint = flag?vec3(.942,.274,.092):vec3(.965,.664,.322)*(.44+.83*v);
        }
        color=key<.16 ? shadow*.76 : key<.403 ? shadow : key<.77 ? paint : mix(paint,vec3(1.,.961,.805),.57);
        if(N.y>.56 && !weapon) color=key>.69?vec3(.993,.959,.842):vec3(.742,.846,.909);
        if(metal>.42 && reflection>.80) color=mix(color,vec3(.986,.995,.929),.85);
        if(nv<.16 && N.y>0.) color+=vec3(.132,.193,.21);
        color+=grainy*.128;
        float haze=smoothstep(3.8,19.,depth)*.98;
        color=mix(color,vec3(.827,.874,.872),haze);
        if(bulb) color=signal ? vec3(.914,.203,.069) : vec3(1.,.86,.347);
        if(lava) color=vec3(.767,.836,.86);
    }
    if((mode==KILN || mode==FAULT) && weapon && env.ambient.r<1.) {
        // In the turntable view, project onto the shotgun's rotating axis.
        // In a first-person view the barrel points away along view depth.
        float along=turntable?dot(P.xz,env.ambient.gb*2.-1.) : depth-.35;
        float front=env.ambient.r*1.67-.74;
        float band=exp(-square((along-front)*6.2));
        float heat=band*(.32+.68*metal+.67*step(nv,.46));
        color+=vec3(1.,.29,.026)*heat;
        color=mix(color,vec3(1.,.969,.63),smoothstep(.65,1.33,heat));
    }
    return clamp(color,0.,1.);
}
