// The gear stays in the station's painted palette, but reflects broad bands
// of sky and warm platform light. Surface detail moves in the part's UVs.
vec3 courierPaint(vec3 base,vec3 n,vec3 v,vec2 uv,float metal,float exposure) {
    vec3 key = normalize(vec3(.39,.87,.30));
    vec3 refl = reflect(-v,n);
    float lambert = dot(n,key);
    float sky = .5+.5*n.y;
    float grazing = clamp(1.-abs(dot(n,v)),0.,1.);
    vec2 p = uv*1000.;
    float footprint = max(length(dFdx(p)),length(dFdy(p)));
    float tooth = 1.-smoothstep(.35,1.9,footprint);
    float stripe = printedFibre(p*vec2(.056,1.39),footprint*1.39);
    float wear = fibre(p*.227+stripe*.24);
    float fine = (wash(p*3.)-.5)*tooth;
    if (abs(metal-.99)<.002) return vec3(.94,.50,.16);
    if (abs(metal-.97)<.002)
        return vec3(.023,.048,.058)+vec3(.09,.24,.23)*smoothstep(.13,.96,refl.y+.26);
    bool wood = abs(metal-.12)<.002, grip = abs(metal-.04)<.002;
    // Continuous satin walnut on the long stock. The diamond checkering
    // is reserved for the smaller inset grip panels.
    if (abs(metal-.15)<.002) {
        float vein = fibre(p*vec2(.012,.052));
        float grain = p.y*1.25-.11*p.x+9.*vein+3.*stripe;
        base *= .96+.54*(vein-.5)+.093*sin(grain)+.074*cos(2.45*grain)*tooth;
    }
    if (wood) {
        float curl = fibre(p*vec2(.078,.019)+.09*stripe);
        float ring = p.x*1.47+p.y*.27+23.*curl+stripe;
        base *= .96+.14*sin(ring)+.084*cos(ring*2.15)+.46*(wear-.5);
        float diamond = cos(3.35*(p.x+p.y))*cos(3.35*(p.x-p.y));
        base *= .94+tooth*.25*diamond;
    }
    float stipple = wash(p*1.57)+.46*fine;
    if (grip) base *= 1.+.84*(stipple-.51)*tooth;
    float polish = smoothstep(.29,.86,metal);
    float grind = (stripe-.5)*.16*polish+(wear-.5)*.106+fine*.19;
    float k = .25*smoothstep(-.22,.2,lambert)+.45*max(0.,lambert);
    vec3 ambient = mix(vec3(.34,.30,.325),vec3(.68,.705,.72),sky);
    vec3 color = base*(ambient+k*vec3(.98,.94,.89)+grind);
    // Blue overhead panels and warm station windows. Shear the reflection
    // slightly so the bands travel down a flat as the wrist turns.
    float height = refl.y+.24*refl.x+.11*refl.z+.053*grind;
    float panel = smoothstep(.19,.47,height)*(1.-smoothstep(.68,.97,height));
    float line = 1.-smoothstep(.009,.072,abs(height-.49));
    float warm = 1.-smoothstep(.024,.165,abs(height+.285));
    float shade = .5+.5*dot(refl,normalize(vec3(-.58,.1,-.77)));
    vec3 reflection = vec3(.039,.052,.089)*(.3+shade)
                    + vec3(.121,.17,.226)*panel
                    + vec3(.32,.34,.37)*line
                    + vec3(.19,.103,.059)*warm*(.28+shade);
    color *= 1.-.15*polish;
    color += reflection*polish*(.78+grind);
    // Soft diffusely reflected sky on the moulded material. The smooth
    // metal gets a much narrower highlight on sections facing the key.
    color += vec3(.052,.057,.081)*sky*sky*(1.-.79*polish);
    color += vec3(.29,.239,.19)*pow(max(0.,dot(refl,key)),mix(9.,93.,polish))*(.13+polish);
    color += vec3(.144,.151,.178)*pow(grazing,3.6)*(.24+metal);
    // Thin abrasion on exposed corners, soft scuffs in the broad flats.
    float edge = smoothstep(.048,.44,length(fwidth(n)));
    float worn = smoothstep(.39,.71,wear+grind*.38);
    color += vec3(.37,.35,.30)*edge*worn*(.22+.78*polish);
    color += vec3(.012,.014,.022)+.038*grind+.013*worn;
    color *= mix(.36,1.11,clamp(exposure,0.,1.));
    return color-.64*max(vec3(0.),color-vec3(.82));
}


// Waxed leather and canvas share the same warm dusk key as the receivers.
// Keep the fingertips matte and use a broad sheen over the knuckles.
vec3 courierCloth(vec3 base,vec3 n,vec3 v,vec2 uv,float surface) {
    vec2 p=uv*1000.;
    float span=max(length(dFdx(p)),length(dFdy(p)));
    float fleck=printedFibre(p*1.15,span*1.15)-.5;
    float fold=fibre(p*.21)-.5;
    float facing=clamp(abs(dot(n,v)),0.,1.);
    float up=.5+.5*n.y;
    float sun=max(dot(n,normalize(vec3(.62,.76,.25))),0.);
    float bend=pow(1.-facing,3.);
    float textile=1.-smoothstep(.001,.003,abs(surface-.28));
    float crease=fibre(p*vec2(.073,.43)+.65*fold);
    float leather=(1.-textile)*(1.-smoothstep(.24,.49,surface));
    float warp=cos(8.*(p.x+.47*p.y))*cos(5.*p.y)*(1.-smoothstep(.24,.91,span));
    vec3 light=mix(vec3(.24,.20,.235),vec3(.85,.915,1.04),up);
    vec3 c=base*(light+vec3(.57,.38,.27)*sun+fold*.31+fleck*.56+.16*warp*textile);
    c*=1.+leather*(.31*(crease-.5)-.19*(1.-smoothstep(.13,.29,crease)));
    c+=vec3(.011,.011,.019)+vec3(.057,.053,.048)*bend;
    float wax=pow(max(dot(n,normalize(vec3(-.52,.84,.17)+v)),0.),7.);
    c+=vec3(.127,.114,.101)*wax*(.61+.54*fold+.51*fleck+.44*(crease-.5))*(1.-.73*textile);
    c+=vec3(.12,.087,.046)*smoothstep(.47,.63,surface);
    return c;
}
