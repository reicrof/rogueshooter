#ifndef ROGUE_PRINT_LIGHT
#define ROGUE_PRINT_LIGHT
// Keep the print palette while allowing the engine's enclosure and lamps
// to modulate its ambient wash. Direct sunlight remains in the paint shader.
float printOutdoor(vec3 world, vec3 n) {
    vec4 sky = fwSkyAt(env.sky, world + n * .255);
    return sky.w > 0. ? clamp(sky.x * 2.5 + dot(n.xz, sky.yz), 0., 1.) : authoredOutdoor(world);
}
vec3 printLamps(vec3 color, vec3 world, vec3 n, vec3 v) {
    Surface s = surface(color, n, v, vec2(.05,.65), 1.);
    vec3 sum = vec3(0.);
    uvec2 span = env.grid.z != 0u ? lightRange(world) : uvec2(0,env.count);
    for (uint i=0u; i<span.y; ++i) {
        LocalLight lamp = lights[env.grid.z != 0u ? lightIndices[span.x+i] : i];
        if (lamp.type==4) sum += rectLight(lamp,world,n,s);
        else if (lamp.type==3) sum += lineLight(lamp,world,n,s);
        else sum += punctualLight(lamp,world,n,s);
    }
    return sum;
}
#endif
