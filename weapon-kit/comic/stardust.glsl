// Bloom only on surfaces tagged by astralPaint. A bright nebula behind a
// silhouette must not be mistaken for a lamp in front of it.
vec3 radiance(vec4 sampleColor) {
    return sampleColor.rgb*smoothstep(.47,.56,sampleColor.a);
}

vec3 astralPrint(vec2 st,vec4 src,float edge) {
    vec2 size=vec2(textureSize(scene,0));
    vec2 px=vec2(size.y/810.)/size;
    vec2 p=gl_FragCoord.xy;
    float seed=grain(floor(p));
    vec3 glow=vec3(0.);
    vec2 ray=vec2(cos(seed*6.283),sin(seed*6.283));
    for(int i=0;i<16;i++) {
        float t=(float(i)+.4)/16.;
        ray=mat2(-.73737,.67549,-.67549,-.73737)*ray;
        glow+=radiance(texture(scene,st+px*ray*(1.2+24.*t*t)))*(1.-.76*t);
    }
    vec3 c=src.rgb;
    float line=.42*smoothstep(.36,.97,edge)*settings.lines;
    c=mix(c,vec3(.087,.046,.109),line*float(src.a<.5));
    c+=glow*vec3(.108,.102,.07)*(1.-.7*c);
    // Two sizes of pigment and rare mica glints. Use paper coordinates to
    // avoid animated noise on the large unlit planes of a stationary view.
    float fleck=grain(floor(p.yx)+18.7);
    float dust=wash(p*.538);
    float ink=seed+.54*fleck+.42*dust-.98;
    float glints=smoothstep(.974,.998,seed)*smoothstep(.54,.92,fleck);
    float coverage=smoothstep(.12,.64,dot(c,vec3(.28,.60,.12)));
    c+=ink*(.099+.062*coverage)+glints*vec3(.201,.19,.219);
    c+=vec3(fleck-.5,dust-.5,.5-fleck)*.031;
    c*=1.-.246*dot(st-.5,st-.5);
    return clamp(c,0.,1.);
}
