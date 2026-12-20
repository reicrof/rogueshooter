// Sample two fixed grids in the material's own coordinates. Changing the
// camera only changes their weights. Scaling the coordinates by depth
// directly would make the pigment slide across the surface.
float paperNoise(vec2 paper, float footprint) {
    float level=log2(clamp(1.34*footprint,1./1024.,1.));
    vec2 p=paper*exp2(-floor(level));
    float t=smoothstep(0.,1.,fract(level));
    vec2 weights=normalize(vec2(1.-t,t));
    float tooth=dot(weights,vec2(wash(p),wash(.5*p))-.5);
    // Occasional unprinted flecks share the surface coordinates too.
    return tooth+.36*smoothstep(.29,.52,tooth)-.012;
}

float surfaceGrain(vec2 paper, float depth) {
    vec2 dx=dFdx(paper),dy=dFdy(paper);
    float span=max(dot(dx,dx),dot(dy,dy));
    // Suppress grazing streaks and meshes that use a single UV as a palette index.
    float aspect=abs(dx.x*dy.y-dx.y*dy.x)/max(span,1.e-12);
    float coverage=smoothstep(.01,.24,aspect);
    float fade=1.-.87*smoothstep(2.,38.,depth);
    return .145*paperNoise(paper,sqrt(span))*coverage*fade;
}

// Average unresolved enamel and paper fibres to their neutral value.
// Use the unwarped footprint, even when the grain distorts the paint.
float printedFibre(vec2 p, float footprint) {
    vec3 weight=vec3(.55,.30,.15)*(1.-smoothstep(.38,1.12,footprint*vec3(1.,2.71,8.22)));
    return .5+dot(weight,vec3(wash(p),wash(p*2.71),wash(p*8.22))-.5);
}
