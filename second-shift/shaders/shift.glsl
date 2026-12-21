// Enamel, concrete and dirty glass at the end of a shift. Local UVs follow
// the carriage. Fog uses radial distance, so orbiting won't drag the haze.
vec3 shiftPaint(vec3 base,vec3 n,vec3 v,float vis,vec2 uv,out bool emit) {
    float metal=material.factors.x, rough=material.factors.y;
    vec3 p=env.eye-eyeDelta;
    float dist=length(eyeDelta);
    vec3 ink=vec3(.121,.087,.162);
    float key=dot(n,env.toSun.xyz);
    float light=vis*(.52*smoothstep(-.09,.19,key)+.48*max(key,0.));
    float top=max(0.,n.y);
    float rim=1.-smoothstep(.04,.27,abs(dot(n,v)));
    float enamel=step(1.23*base.r,base.g);
    float oxide=smoothstep(.06,.28,base.r-base.g);
    float span=max(length(dFdx(uv)),length(dFdy(uv)));
    vec2 brush=uv*vec2(19.,1.1);
    float streak=printedFibre(brush,max(length(dFdx(brush)),length(dFdy(brush))));
    float patina=printedFibre(uv*4.1+streak*.53,span*4.1);
    float chip=printedFibre(uv*32.,span*32.);
    float wear=smoothstep(.62,.73,.47*patina+.21*streak+.32*chip);
    vec3 tint=mix(base,vec3(.46,.228,.171),wear*.84);
    vec3 c=ink+tint*vec3(.332,.29,.306)+vec3(.022,.016,.049)*n.y;
    c+=light*(.51*tint*vec3(1.,.807,.73)+vec3(.046,.023,.014));
    c+=vec3(.072,.053,.092)*top;
    c+=vec3(.205,.017,.015)*oxide*(.39+.61*light);
    c+=vec3(.023,.113,.102)*enamel;
    c+=vec3(.164,.139,.177)*((patina-.5)*.68+(streak-.5)*.39+(chip-.5)*.57);
    c+=vec3(.171,.114,.082)*smoothstep(.82,.97,dot(n,normalize(v+env.toSun.xyz)))*metal*vis;
    c+=vec3(.086,.058,.074)*rim*(metal+.39);
    c+=metal*vec3(.125,.152,.17)*smoothstep(.29,.67,reflect(-v,n).y);
    // The booth, painted rolling stock and bare slabs take the ink
    // differently. Keep the silhouettes dark against the evening sky.
    float rust=smoothstep(.61,.721,.41*patina+.42*streak+.17*chip);
    c=mix(c,vec3(.433,.192,.194),rust*.49*step(.12,metal));
    c*=vec3(.891,.893,.921);
    if(rough>.75 && base.r>.43 && base.b<.37 && abs(n.y)<.18) {
        vec2 brick=vec2(uv.x*2.36,uv.y*5.9);
        brick.x+=.5*mod(floor(brick.y),2.);
        vec2 seam=abs(fract(brick)-.5);
        c+=(grain(floor(brick))-.5)*vec3(.107,.068,.063);
        c-=.072*smoothstep(.41,.49,max(seam.x,seam.y))*(1.-smoothstep(7.,20.,dist));
    }
    // Broad amber bounce under the glazed bays, and the small reflected
    // pool beneath each ceiling lamp in the machinery hall.
    float y=-p.z;
    float district=env.atmosphereTint.x;
    if(district<1.5) {
        float strip=exp(-1.5*abs(p.y-4.29))*exp(-.86*abs(y-6.7))*smoothstep(0.,1.,5.-abs(p.x-7.87));
        c+=vec3(.27,.122,.054)*strip;
        c+=vec3(.344,.182,.068)*exp(-.74*abs(p.x+7.17)-.81*min(abs(y-8.),abs(y-14.)));
        if(y>6. && y<16.18 && p.x< -4. && p.x> -10. && p.y<3.81) {
            float stripe=smoothstep(.73,.84,fract((y+.43*p.x)*.976));
            float sunbeam=(1.-stripe)*exp(-.62*abs(p.x+8.66))*smoothstep(0.,1.,n.y);
            c+=vec3(.416,.227,.129)*sunbeam;
        }
        if(y>18. && y<46. && abs(p.x)<12. && p.y<5.4) {
            float glow=exp(-.454*abs(abs(p.x)-3.67)-.31*abs(mod(y+1.,6.)-3.));
            c*=vec3(.744,.775,.892);
            c+=glow*vec3(.311,.148,.034);
            c+=vec3(.19,.104,.042)*exp(-.4*abs(abs(p.x)-11.8));
        }
    } else if(district>3.5) {
        c*=vec3(.78,.87,1.13);
        c+=vec3(.014,.038,.065)*top;
    } else if(district>2.5) {
        float heat=exp(-abs(p.y)*.43)*(.73+.27*patina);
        c=c*vec3(1.12,.82,.76)+vec3(.21,.049,.012)*heat;
    } else {
        c=c*vec3(.82,1.,1.07)+vec3(.018,.061,.055)*(1.-vis);
    }
    // Broken reflections of sunset and platform lights on the wet deck.
    if(n.y>.72 && abs(p.y)<.095) {
        float ripple=fibre(p.xz*vec2(5.5,39.));
        float wet=smoothstep(.37,.609,.61*fibre(p.xz*vec2(1.89,1.2))+.39*ripple);
        float graze=1.-abs(v.y);
        vec3 haze=mix(vec3(.471,.416,.58),vec3(.959,.587,.454),pow(max(0.,v.z),5.));
        c=mix(c*.735,haze,(.1+.54*graze)*wet);
        if(district<1.5) {
            float rx=abs(p.x-1.39)+(ripple-.5)*.15;
            c+=vec3(.62,.316,.142)*wet*exp(-abs(rx)*4.)*smoothstep(-13.,-7.,y)*(1.-smoothstep(0.,7.,y));
            if(abs(abs(p.x)-.92)<.074 && p.y>.01 && y<17.5)
                c+=vec3(.56,.351,.224)*(.73+.26*ripple);
        }
    }
    emit=rough<.15 && rough>.04 && base.r>.8;
    if(district>1.5 && abs(rough-.086)<.001) { c=vec3(.43,1.,.88); emit=true; }
    else if(emit) {
        c=base.g<.65 ? vec3(1.,.201,.162) :
          mix(vec3(1.,.719,.39),vec3(1.,.948,.733),smoothstep(.82,.95,base.g));
        c*=.9+.165*patina;
    }
    // The three signal heads share a lens layout. Release them in sequence
    // when the platform clears, the points unlock, and extraction opens.
    if(district<1.5 && p.y>1.86 && p.y<2.84 && p.x<0.) {
        vec2 mast=y<5. ? vec2(-2.17,-.32) : y<30. ? vec2(-3.486,17.344) : vec2(-4.27,65.47);
        float clearAt=y<5. ? 2. : y<30. ? 3. : 4.;
        if(printSettings(env.atmosphereTint.z).signal>=clearAt && abs(p.x-mast.x)<.126 && abs(y-mast.y+.218)<.014) {
            if(emit && base.g<.65) { c=ink; emit=false; }
            if(p.y<2.125 && metal>.45 && metal<.55) { c=vec3(.37,1.,.77); emit=true; }
        }
    }
    float low=1.-smoothstep(-21.,-2.,p.y+3.9*(fibre(p.xz*.17)-.5));
    float veil=1.-exp(-max(0.,dist-4.)*.019);
    if(!emit && metal>.1) c+=vec3(.074,.031,.012)*rim*step(0.,p.y);
    if(!emit && p.y>=0. && p.y<.43 && abs(n.y)<.42)
        c*=mix(.64,1.,smoothstep(.0,.43,p.y));
    vec3 mist=mix(vec3(.554,.496,.681),vec3(.779,.621,.712),smoothstep(.45,1.,v.z)*.67);
    if(district>3.5) mist=vec3(.375,.34,.59);
    else if(district>2.5) mist=vec3(.822,.409,.34);
    else if(district>1.5) mist=vec3(.54,.713,.802);
    float depth=mix(veil*.83,veil*.5,float(emit));
    c=mix(c,mist,depth);
    c=mix(c,vec3(.761,.663,.789)+.139*(streak-.5),low*.95);
    return clamp(c,0.,1.);
}
