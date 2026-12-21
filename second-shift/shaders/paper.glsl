// shift.c packs pixel hundredths, intensity percent, fade distance and
// station signal into the exact integer range of one shared float.
struct PrintSettings {
    float grainPixels, intensity, fadeEnd, signal;
};
PrintSettings printSettings(float encoded) {
    uint bits=uint(encoded);
    return PrintSettings(float(bits & 255u)/100.,float((bits>>8)&255u)/100.,
                         max(3.,float((bits>>16)&63u)),1.+float(bits>>22));
}

// Sample two fixed grids in the material's own coordinates. Changing the
// camera only changes their weights. Scaling the coordinates by depth
// directly would make the pigment slide across the surface.
float paperNoise(vec2 paper, float footprint, float grainPixels) {
    // Half-octave spacing keeps the finer grain close to one pixel as
    // surfaces recede, without blending in a grid twice as coarse.
    float level=2.*log2(clamp(grainPixels*footprint,1./2048.,1.));
    vec2 frequency=exp2(-.5*(floor(level)+vec2(0.,1.)));
    float t=smoothstep(0.,1.,fract(level));
    vec2 weights=normalize(vec2(1.-t,t));
    float tooth=dot(weights,vec2(wash(paper*frequency.x),wash(paper*frequency.y))-.5);
    // Occasional unprinted flecks share the surface coordinates too.
    return tooth+.36*smoothstep(.29,.52,tooth)-.012;
}

float surfaceGrain(vec2 paper, float depth, PrintSettings print) {
    vec2 dx=dFdx(paper),dy=dFdy(paper);
    float span=max(dot(dx,dx),dot(dy,dy));
    // Suppress grazing streaks and meshes that use a single UV as a palette index.
    float aspect=abs(dx.x*dy.y-dx.y*dy.x)/max(span,1.e-12);
    float coverage=smoothstep(.01,.24,aspect);
    float fade=1.-.87*smoothstep(2.,print.fadeEnd,depth);
    return .145*paperNoise(paper,sqrt(span),print.grainPixels)*coverage*fade*print.intensity;
}

// Average unresolved enamel and paper fibres to their neutral value.
// Use the unwarped footprint, even when the grain distorts the paint.
float printedFibre(vec2 p, float footprint) {
    vec3 weight=vec3(.55,.30,.15)*(1.-smoothstep(.38,1.12,footprint*vec3(1.,2.71,8.22)));
    return .5+dot(weight,vec3(wash(p),wash(p*2.71),wash(p*8.22))-.5);
}
