// Second Shift. Direction-space washes are continuous as the camera turns.
// Project onto two oblique planes so the sky has detail at the poles too.
float shiftCloud(vec2 p) {
    float total=0., weight=.515;
    for(int i=0;i<6;++i) {
        total+=weight*wash(p);
        p=mat2(1.59,1.31,-1.31,1.59)*p+vec2(4.8,9.7);
        weight*=.495;
    }
    return total;
}

// The far ridge and its distant factory lights only emerge through gaps in
// the inversion. Real decks and pylons nearer to the viewer have parallax.
vec3 shiftSky(vec3 ray,float t) {
    float h=ray.y;
    vec2 p=vec2(ray.x+.59*ray.z,h-.11*ray.z);
    vec2 q=vec2(ray.z-.72*ray.x,h+.09*ray.x);
    vec2 wind=vec2(t*.003,0.);
    float mist=shiftCloud(p*vec2(4.,9.)+wind+1.73)-.5;
    float haze=shiftCloud(q*vec2(5.,20.)+mist*.69+wind*.6)-.5;
    float rags=shiftCloud(p*vec2(14.,45.)+haze*.92+wind*1.3)-.5;
    float cloud=mist+.62*haze+.38*rags;
    float west=dot(ray,normalize(vec3(-.27,.035,-1.)));
    float dusk=pow(max(west,0.),4.);
    float y=h+cloud*.15+.045*sin(5.*ray.x+ray.z);
    vec3 sky=mix(vec3(.84,.56,.61), vec3(.38,.369,.566),smoothstep(.01,.44,y));
    sky=mix(sky,vec3(.275,.263,.44),smoothstep(.38,.91,h));
    sky+=vec3(.161,.235,.292)*cloud;
    sky+=vec3(.289,.218,.07)*exp(-abs(y-.065)*7.7)*(.25+.75*dusk);
    sky+=vec3(.314,.083,.019)*smoothstep(.03,.29,haze+.45*mist+.48*rags)*exp(-abs(h-.24)*4.);
    sky+=vec3(.186,.108,.045)*exp(-14.*length(ray-normalize(vec3(-.27,.035,-1.))));

    float vapor=shiftCloud(vec2(p.x*8.,h*32.)+cloud*1.33+wind*1.6)-.5;
    float level=h+.19*vapor+.075*haze;
    vec3 fog=mix(vec3(.49,.46,.642),vec3(.912,.79,.804),smoothstep(-.31,.17,vapor+mist*.52+h*.31));
    fog+=vec3(.132,.053,.02)*dusk+.088*rags;
    if(h<.2) {
        float az=atan(ray.x,-ray.z);
        // Integer frequencies keep the ridgeline periodic at the rear seam.
        float foothill=.024*sin(5.*az)+.034*cos(17.*az)+.012*sin(51.*az)+.006*sin(117.*az);
        float ridge=.009+foothill+.046*rags;
        sky=mix(sky,vec3(.532,.43,.581)+vec3(.089,.02,0.)*dusk,
                .74*(1.-smoothstep(ridge-.001,ridge+.003,h)));
        float edge=-.061+.63*foothill+.012*cos(11.*az)+.064*mist;
        sky=mix(sky,vec3(.357,.314,.471)+.14*mist,1.-smoothstep(edge-.001,edge+.002,h));
        vec2 w=vec2(az*961.3,h*755.);
        float window=step(.987,grain(floor(w)))*smoothstep(.43,.5,grain(floor(w*.05)));
        sky+=window*vec3(.53,.33,.136)*smoothstep(.002,.011,edge-h);
    }
    float bank=1.-smoothstep(-.21,-.017,level);
    return clamp(mix(sky,fog,bank),0.,1.);
}
