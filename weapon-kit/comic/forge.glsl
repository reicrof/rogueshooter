// Forge's Cel and Comic passes. Keep the ink breaks broad enough to read as
// planes, with a much narrower value band for cut edges and worn surfaces.
vec3 forgeFinish(vec3 base, vec3 n, vec3 V, vec2 uv, float visibility, out bool shadow) {
    float metal = material.factors.x, rough = material.factors.y;
    float facing = max(0.,dot(n,V));
    float key = dot(n,env.toSun.xyz);
    float lit = smoothstep(-.07,.025,key)*smoothstep(.31,.58,visibility);
    float top = smoothstep(.62,.74,key)*lit;
    float lower = 1.-smoothstep(-.66,-.31,n.y);
    shadow = lit < .48;
    vec3 cold=vec3(.069,.083,.112);
    vec3 ink=vec3(.041,.042,.061);
    float lightness = dot(base,vec3(.28,.61,.11));
    // These marks stay in part UVs while the gun turns or changes length.
    vec2 streak = uv*vec2(6.,125.);
    float breakup = wash(streak)-.5;
    float grainy = fibre(uv*vec2(27.,51.))-.5;
    float mark = smoothstep(.87,.99,wash(streak+3.7))*smoothstep(.31,.58,wash(uv*7.));
    float wear = clamp(.5+breakup*.28+grainy*.45,0.,1.);
    float rim = 1.-smoothstep(.08,.2,facing);
    float quality = 1.-smoothstep(.5,1.95,length(fwidth(streak)));
    bool warm=base.r>base.b*1.32;
    vec3 paint;
    if (metal>.42) {
        float bounce = reflect(-V,n).y;
        float reflection = smoothstep(.39,.44,bounce)-smoothstep(.96,.99,bounce);
        float line = smoothstep(.66,.69,bounce)-smoothstep(.77,.79,bounce);
        float rimLit = rim * (.45+.55*lit);
        float gloss = clamp(1.32-rough*1.51,.25,.95);
        vec3 shade = mix(ink,cold,.48) + base*.16;
        paint = mix(shade,base*.87+vec3(.042,.04,.032),lit);
        paint += top*vec3(.103,.11,.105);
        paint = mix(paint,ink,.46*lower);
        // A cool reflection and a near-black strip define the rolled steel.
        paint += vec3(.137,.21,.281)*reflection*gloss*(.44+.56*lit);
        paint += vec3(.39,.405,.411)*line*gloss*(.24+.76*lit);
        paint += vec3(.27,.276,.25)*rimLit*(.64+.36*wear);
        if (warm) {
            paint = mix(vec3(.16,.096,.068),base*.92,lit);
            paint += (.18*top+.24*line+.22*rimLit)*vec3(1.,.87,.57);
        }
        paint += .039*grainy + quality*(breakup*.046+mark*.21)*(.25+.75*lit);
    } else if (rough < .20) {
        // Keep a single restrained point of colour in the front sight and glass.
        paint = mix(base*.44,base,lit)+vec3(.28,.3,.29)*rim;
    } else if (warm) {
        // Preserve the long-grain texture and wide bands on the furniture.
        float fibreCut=wash(uv*vec2(3.,84.)+vec2(1.,sin(uv.x*6.28)*.64));
        vec3 timber=base*vec3(.974,1.073,1.16);
        paint = mix(timber*vec3(.45,.46,.63)+ink*.56,timber,lit);
        paint += vec3(.13,.108,.074)*top;
        paint += (.084*(fibreCut-.5)+.045*breakup)*quality + .038*grainy;
        paint += vec3(.16,.117,.069)*rim*wear;
        paint = mix(paint,ink,.32*lower);
    } else {
        paint = mix(ink+.21*base,base*.88,lit);
        paint += .063*top+.036*grainy+.076*rim;
    }
    // Dark grooves and slots retain their separation at grazing angles.
    if (lightness < .072) paint = mix(ink*.58,paint,.30);
    return clamp(paint,0.,1.);
}
