// Paper tooth is still on the page, independent of the view or simulation
// time. Only pigment on the meshes and the angular sky follow the camera.
vec3 storyPrint(vec2 st, float lines) {
    vec2 size=vec2(textureSize(scene,0)), px=1./size;
    float unit=size.y/810.;
    vec2 p=gl_FragCoord.xy/unit;
    float tooth=grain(floor(gl_FragCoord.xy));
    float coarse=fibre(p*.014);
    float pulp=fibre(p*.323);
    float inkFlow=wash(p*.162);
    vec2 path=vec2(wash(p*.073),wash(p*.086+9.))-.5;
    vec2 low=vec2(wash(p*.022+31.),wash(p*.032+5.))-.5;
    vec2 slip=path*1.51+low*1.3+.4*vec2(pulp-.5,tooth-.5);
    vec2 point=st+px*unit*slip;
    vec4 paint=texture(scene,point);
    vec2 wick=unit*px*vec2(1.62+.84*coarse,1.33+.77*pulp);
    vec4 a=texture(scene,point+vec2(wick.x,0.));
    vec4 b=texture(scene,point-vec2(wick.x,0.));
    vec4 c=texture(scene,point+vec2(0.,wick.y));
    vec4 d=texture(scene,point-vec2(0.,wick.y));
    vec4 blur=.25*(a+b+c+d);
    vec3 washColor=mix(paint.rgb,blur.rgb,.084+.167*pulp);
    float density=length(pageColor-washColor);
    float pressure=.66+.36*inkFlow+.14*(tooth-.5);
    float edge=smoothstep(.04,.96,paint.a);
    float deposit=blur.a*.125;
    // A drier, displaced second pass appears in short sections only.
    vec2 drag=px*unit*(vec2(-.64,1.1)+path*3.6);
    float echo=texture(scene,point+drag).a*smoothstep(.47,.77,wash(p*.043));
    float graphite=clamp(edge*pressure+deposit+echo*.35,0.,1.);
    vec3 nib=vec3(.231,.171,.135)+.102*(coarse-.5);
    vec3 color=mix(washColor,nib,lines*graphite);
    // Flecks of dry pencil gather in the darker pools in short broken strokes.
    vec2 axis=mat2(.957,.29,-.29,.957)*p;
    float field=smoothstep(.43,.71,wash(axis*.056))*smoothstep(.30,.66,density);
    float hatch=smoothstep(.6,.88,wash(axis*vec2(.324,.049)+path*.34));
    color-=lines*field*hatch*vec3(.099,.088,.081);
    float grainy=.048*(tooth-.5)+.065*(pulp-.5)+.052*(coarse-.5);
    float dust=smoothstep(.79,.93,wash(p*.49))*smoothstep(.61,.88,wash(p*.11));
    color+=grainy*(.314+1.01*density)-dust*.054;
    float margin=min(st.x,1.-st.x);
    color-=vec3(.052,.071,.082)*exp(-132.*margin);
    return clamp(color,0.,1.);
}
