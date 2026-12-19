// Cool rim light on cut metal and warm light transmitted through the glass.
// Only deliberate light sources set the negative depth bit in this style.
vec3 astralPaint(vec3 base,vec3 n,vec3 view,float z,float visibility,vec2 uv,out bool emit) {
    float metal=material.factors.x, rough=material.factors.y;
    float value=dot(base,vec3(.28,.6,.12));
    float key=dot(n,env.toSun.xyz);
    float light=smoothstep(.031,.51,key)*visibility;
    float facing=abs(dot(n,view));
    float sky=reflect(-view,n).y;
    float time=env.atmosphereTint.y;
    vec3 pos=env.eye-eyeDelta;
    bool forge=env.atmosphereTint.z>1.5;
    bool studio=dot(env.orthoView.xyz,env.orthoView.xyz)>.5;
    bool weapon=studio || z<1.07;
    bool warm=base.r>base.b*1.22;
    vec3 ink=vec3(.127,.087,.136);
    vec3 blue=vec3(.397,.503,.68);
    vec3 peach=vec3(1.,.532,.467);
    vec3 glass=vec3(1.,.985,.791);
    vec3 face=vec3(.206,.137,.197);
    float dust=fibre(uv*vec2(18.,36.))-.5;
    float rim=1.-smoothstep(.075,.249,facing);
    float upper=smoothstep(.22,.68,n.y);
    vec3 c;
    emit=false;
    if (weapon) {
        float sheen=smoothstep(.48,.61,sky)-smoothstep(.68,.84,sky);
        float bevel=smoothstep(.8,.93,sky)*light;
        float glow=pow(max(0.,dot(n,normalize(view+env.toSun.xyz))),27.)*visibility;
        c=mix(ink,face,sat(.19+value*.62+.31*light+.21*n.y));
        if (metal>.4) {
            c+=vec3(.037,.069,.105)*upper*(.6+.4*light);
            c+=blue*(sheen*.20+bevel*.24+glow*.4)*(.45+value);
            c+=mix(blue,peach,smoothstep(.0,.45,key))*rim*(.115+.28*upper);
            if (warm) c=mix(c,vec3(.422,.179,.208),.19+.38*light);
            if (value>.37 && !warm) c+=vec3(.12,.116,.15)*light;
        } else if (warm) {
            c+=vec3(.132,.058,.053)*(.23+light*.58+value*.42);
            c+=peach*(.19*rim+.082*upper);
            c+=vec3(.9,.59,.33)*(value-.34)*.135;
        } else c+=rim*blue*.112;
        c+=dust*.058;
        // Small inlays in the Forge and painted sights in the other sets.
        if (metal>.54 && warm && base.r>.57) {
            if(forge) {
                c=glass*(.93+.07*light);
                emit=true;
            } else {
                c=mix(vec3(.278,.115,.182),vec3(.643,.256,.312),.13+.49*light+.19*upper);
                if (rim>.69 && upper>.61) { c=glass; emit=true; }
            }
        }
        if (forge && metal>.78 && !warm && value>.34) {
            // Reflected moonlight on satin steel stays below the intensity
            // of the lit sights, even when a large panel faces the light.
            float silver=smoothstep(.12,.68,light)*(.25+.31*glow+.14*upper);
            c=mix(c,vec3(.969,.861,.766),silver);
        }
        if (rough<.21 && value>.125) {
            c=warm ? vec3(1.,.43,.288) : vec3(.897,1.,.886);
            emit=true;
        }
        if (value<.093) c=ink*.64;
    } else {
        bool rail=env.atmosphereTint.z>.5;
        float far=smoothstep(4.,26.,z);
        float red=step(1.85*base.g,base.r)*smoothstep(.41,.69,base.r);
        float level=.32*light+.29*upper+.19*value;
        c=mix(ink,vec3(.313,.204,.278),level);
        c+=vec3(.068,.073,.16)*upper*light;
        c+=blue*(.105*rim*upper+.137*smoothstep(.69,.89,sky)*metal);
        c+=vec3(.302,.036,.041)*red*(.39+.61*light);
        if(warm && value>.51) c+=vec3(.163,.079,.05)*light;
        if(n.y>.61 && pos.y<.16 && pos.y>-.14) {
            float ripple=fibre(pos.xz*vec2(4.,37.));
            vec3 floorColor=mix(vec3(.188,.121,.201),vec3(.422,.36,.528),.21+light*.62);
            c=mix(c,floorColor,.67);
            c+=ripple*vec3(.08,.064,.09);
        }
        if(rail) {
            vec3 lamp=vec3(-.692,.546+.013*sin(3.1*time),.296-.12*sin(time*2.8-1.));
            vec3 d=lamp-pos;
            float source=pow(max(0.,dot(n,normalize(d))),.64)/(1.+4.5*dot(d,d));
            c+=vec3(.848,.586,.343)*source;
            if (n.y>.64 && pos.y<.16)
                c+=vec3(.52,.353,.201)*exp(-4.7*abs(d.x))*smoothstep(-.4,.4,d.z)*wash(pos.xz*vec2(4.,28.));
        }
        vec3 fog=mix(vec3(.619,.55,.718),vec3(.864,.76,.814),smoothstep(-.12,.21,view.y));
        c=mix(c,fog,far*.96);
        if (rough<.15 && base.r>.8 && rough>.04) {
            c=mix(base.g<.65 ? vec3(1.,.25,.337) : glass,fog,far*.81);
            emit=true;
            if(rail && abs(pos.x-4.661)<.08) {
                // The crossing has six panes per five-metre bay, in two rows.
                // Keep the mullions on the actual window faces as the camera pans.
                float bay=mod(4.5-pos.z,5.)-.447;
                float across=mod(bay+.415,.83)-.415;
                float up=pos.y-(pos.y<2.1 ? 1.504 : 2.709);
                float bar=min(abs(across),abs(up-.068));
                float pane=smoothstep(.006,.022+min(.03,z*.001),bar);
                c*=vec3(.938,.949,.935)+.062*fibre(pos.zy*vec2(7.,3.));
                c=mix(mix(ink,fog,far),c,pane);
                emit=pane>.7;
            }
        }
        if (!rail && base.b>base.r*1.8 && base.b>.47 && base.g<.55)
            c=mix(c,mix(vec3(.882,.745,.548),fog,far),smoothstep(4.8,6.4,z));
        if (rough<.04) c=mix(vec3(.572,.372,.599),fog,.35+.48*far);
    }
    return clamp(c,0.,1.);
}
