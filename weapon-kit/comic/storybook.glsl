// Transparent paint over ivory paper. The fields are anchored to each mesh
// so large pools follow the material through rotation and shape-key changes.
vec3 pageWash(vec3 base, vec3 n, vec3 view, float z, float visibility, vec2 uv) {
    float metal = material.factors.x, rough = material.factors.y;
    bool studio = dot(env.orthoView.xyz,env.orthoView.xyz)>.5;
    bool weapon = studio || z<1.07;
    float value = dot(base,vec3(.27,.62,.11));
    float key = dot(n,env.toSun.xyz);
    float sun = smoothstep(-.18,.56,key)*smoothstep(.23,.75,visibility);
    float f = abs(dot(n,view));
    vec3 pos = env.eye-eyeDelta;
    vec2 cell = uv;
    // The desert meshes predate the hand-authored UVs on the crossing.
    if (!weapon && env.atmosphereTint.z<.5)
        cell = pos.xy + pos.z*vec2(.45,.7);
    vec2 q = cell * (weapon ? vec2(7.6,4.2) : vec2(3.,3.4));
    float wide = fibre(q+.74*wash(2.1*q));
    float pigment = fibre(q*vec2(3.5,9.8));
    float pool = wash(q*1.83+.46*pigment);
    float dry = smoothstep(.67,.92,wide*.55 + pool*.45);
    // A weak tide line where wet paint dried against the last brushstroke.
    float tide = (1.-smoothstep(.004,.074,abs(pool-.42)))*smoothstep(.48,.77,wide);
    float salt = (wide-.5)*.24 + (pigment-.5)*.16 + (pool-.5)*.11 + tide*.087;
    bool ochre = base.r>1.26*base.b;
    bool red = base.r>1.92*base.g && base.r>.55;
    vec3 dye;
    if (rough < .15)
        dye = red && base.g<.6 ? vec3(.06,.465,.401) : vec3(.004,.079,.512);
    else if (metal>.42) {
        // Soft Payne's grey. Brass and rubbed edges retain a hint of straw.
        dye = mix(vec3(.386,.341,.262),vec3(.122,.099,.084),smoothstep(.12,.64,value));
        if (ochre) dye=mix(vec3(.374,.335,.256),vec3(.018,.154,.505),smoothstep(.20,.57,base.r));
        float shine = reflect(-view,n).y;
        float brush = smoothstep(.26,.75,shine)-smoothstep(.8,.98,shine);
        dye *= 1.-.27*brush*sun;
    } else if (weapon) {
        if (ochre) {
            // Sienna in the grain and ochre where the paper shows through.
            dye = mix(vec3(.29,.419,.398),vec3(.037,.165,.306),smoothstep(.29,.67,base.r));
        } else if (base.g > 1.25*base.r && base.g>.32)
            dye = vec3(.437,.151,.149);
        else dye = vec3(.486,.442,.365) * (1.-.76*value);
    } else {
        dye = mix(vec3(.445,.392,.314),vec3(.069,.057,.062),smoothstep(.07,.87,value));
        if (red) dye = vec3(.079,.428,.368);
        else if (ochre) dye = base.g>.64 ? vec3(.016,.138,.478) : vec3(.135,.231,.304);
        else if (base.g>1.18*base.r) dye = vec3(.288,.146,.264);
        // Sage cloth, grey-lavender stone and patches of warm reflected sky.
        if (env.atmosphereTint.z>.5 && value>.158 && value<.245)
            dye=mix(vec3(.19,.097,.249),dye,smoothstep(6.,10.,z));
    }
    if (rough<.04) dye=vec3(.235,.193,.151);
    float shade = .74 + .23*(1.-sun) - .17*n.y + .1*(1.-f);
    shade += salt - .18*dry;
    vec3 paint = pageColor - dye*shade;
    paint -= vec3(.088,.078,.061)*(1.-sun)*(.66+.34*max(-n.y,0.));
    paint -= vec3(.026,.017,.007)*smoothstep(.02,.65,1.-f);
    if (value<.092) paint-=vec3(.09,.087,.069);
    if (!weapon) {
        // Distant brushwork runs out of water and dissolves into the page.
        float fade = smoothstep(4.4,24.,z);
        paint = mix(paint,pageColor,fade*.939);
    }
    // Transparent overpainting softens the switch from light to shade.
    float thin = (1.-smoothstep(.23,.66,wide))*.158;
    paint=mix(paint,pageColor,thin);
    return clamp(paint,.055,1.);
}
