#version 330 core
// Section view. Dimensions in object units, with the lens shifted in image space.
// All of the surfaces in this pass are analytic. No lighting baked into stills.
uniform vec2 resolution;
uniform ivec3 steps;
uniform int shot;                  // 0 hero, 1 paper, 2 plates, 3 speed, 4 night, 5 end
uniform sampler2D mineral;
uniform float seconds;
uniform vec2 center;               // object centre in the 1920 x 1080 design
uniform mat3 toObject;
uniform float radius;              // half height in design pixels
uniform float spread;
uniform float tracing;
uniform float focus;
uniform float sweep;
uniform float opacity;
out vec4 frag;

const float PI=3.141592654;
const vec3 brass=vec3(1.,.724,.288);
const vec3 ink=vec3(.032,.045,.085);
float sat(float a) { return clamp(a,0.,1.); }
float sqr(float a) { return a*a; }
float band(float a, float r) { return 1.-smoothstep(.0,r,abs(a)); }
float speckle(vec2 p) {
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.11369,.13787));
    a+=dot(a,a.yzx+19.19);
    return fract((a.x+a.y)*a.z);
}
mat2 rot(float a) { return mat2(cos(a),sin(a),-sin(a),cos(a)); }

float bevel(float a,float b,float r) {
    vec2 q=vec2(a,b)+r;
    return min(max(q.x,q.y),0.)+length(max(q,0.))-r;
}
float wedge(vec2 p) {
    return max(abs(p.y)-1.,(abs(p.x)-.70588-.17647*p.y)*.98478);
}
float notch(vec2 p, vec2 b) {
    p.x=abs(p.x);
    return length(p-b*sat(dot(p,b)/dot(b,b)));
}

// Layer codes are shared by the subject, its exploded view and the shadow ray.
vec2 section(vec3 p) {
    float w=wedge(p.xy), z=p.z;
    float zz=z-spread;
    float front=bevel(w,max(.196-zz,zz-.515+.044*abs(p.x)),.016);
    // Two engraved channels with inset floors in different materials.
    if (zz>.31 && abs(p.x)<.57 && p.y>-.5 && p.y<.68) {
        float hi=notch(p.xy-vec2(0,.573),vec2(.457,-.290))-.064;
        float lo=notch(p.xy-vec2(0,-.006),vec2(.376,-.288))-.054;
        front=max(front,min(zz-.441,-min(hi,lo)));
    }
    vec2 object=vec2(front,1.);
    // Thin rim, dark structural plate, satin metal core and a stone back.
    float d=bevel(w+.014,abs(zz-.171)-.020,.006);
    if (d<object.x) object=vec2(d,2.);
    d=bevel(w+.004,abs(z)-.134,.016);
    if (d<object.x) object=vec2(d,3.);
    d=bevel(w+.010,abs(z+.160)-.019,.006);
    if (d<object.x) object=vec2(d,2.);
    zz=z+spread;
    d=bevel(w+.008,abs(zz+.315)-.117,.014);
    if (d<object.x) object=vec2(d,4.);
    d=bevel(w+.014,abs(zz+.458)-.021,.006);
    if (d<object.x) object=vec2(d,2.);
    d=bevel(w+.010,abs(zz+.537)-.042,.011);
    if (d<object.x) object=vec2(d,3.);
    return object;
}
vec3 normalAt(vec3 p) {
    vec2 e=vec2(.00082,0);
    return normalize(vec3(section(p+e.xyy).x-section(p-e.xyy).x,
                          section(p+e.yxy).x-section(p-e.yxy).x,
                          section(p+e.yyx).x-section(p-e.yyx).x));
}
float ambient(vec3 p,vec3 n) {
    float occ=0.,w=.56, h=.014;
    for(int i=0;i<steps.x;i++) {
        occ+=w*sat(1.-section(p+h*n).x/h);
        h*=2.25; w*=.70;
    }
    return 1.-.87*sat(occ);
}
float shade(vec3 p, vec3 l) {
    float d=.006, v=1.;
    for (int i=0;i<steps.y;i++) {
        float h=section(p+d*l).x;
        v=min(v,5.3*h/d);
        if(v<.015 || d>1.7) break;
        d+=clamp(h,.006,.17);
    }
    return sat(v);
}
// Three scaled UV projections get rid of seams on a bevel. The texture carries
// two gradient components, a long-wave colour variation and a fine pore mask.
vec4 cut(vec3 p,vec3 n,float level) {
    vec3 w=pow(abs(n),vec3(7.));
    w/=max(.001,w.x+w.y+w.z);
    return w.z*textureLod(mineral,p.xy*.474,level)
          +w.x*textureLod(mineral,p.zy*.474+.4,level)
          +w.y*textureLod(mineral,p.xz*.474+.7,level);
}
vec3 metalEnvironment(vec3 r) {
    vec3 a=vec3(.24,.207,.146);
    a+=vec3(.86,.82,.79)*smoothstep(-.13,.78,r.y);
    a+=vec3(1.80,1.64,1.41)*band(r.x+.43*r.y-.54,.28);
    a+=vec3(.62,.71,.93)*band(r.x-.19*r.z+.65,.34);
    a+=vec3(1.6,1.53,1.3)*band(r.y+.22*r.x+.52,.10);
    return a;
}
vec3 material(vec3 p, vec3 ray, float id) {
    vec3 n=normalAt(p), v=-ray;
    float depth=p.z-spread;
    bool recess=id==1. && depth<.445 && depth>.43 && n.z>.67;
    bool gold=id==2. || (recess && p.y<.12);
    bool slate=id==3. || (recess && !gold);
    float lod=max(0.,log2(980./radius));
    vec4 stone=cut(p,n,lod), fleck=cut(p*4.3,n,lod+1.72);
    vec2 b=(stone.rg-.5)*.38+(fleck.rg-.5)*.30;
    vec3 perturb=b.x*normalize(vec3(n.z+.003,n.x,n.y))+
                 b.y*normalize(vec3(n.y,n.z+.003,n.x));
    vec3 N=normalize(n+perturb*(gold?.14:(slate?.46:1.)));
    vec3 light=toObject*normalize(vec3(-.78+.32*sweep,.92,.68+.26*sweep));
    vec3 edge=toObject*normalize(vec3(.92,.70,-.66));
    vec3 fill=toObject*normalize(vec3(.83,.26,.28));
    float ao=ambient(p,n);
    float key=sat(dot(N,light))*(.15+.85*shade(p+n*.0018,light));
    float rim=sat(dot(N,edge));
    float F=pow(1.-sat(dot(v,N)),4.);
    vec3 refl=transpose(toObject)*reflect(ray,N);
    float grain=1.0+ .24*(stone.b-.5)+.088*(fleck.b-.5)-.43*stone.a-.25*fleck.a;
    vec3 K=vec3(1.0,.917,.78);
    vec3 cool=vec3(.62,.72,.96);
    vec3 lum=(.24+.18*N.y)*vec3(.90,.88,.86)+1.04*K*key+
             .43*cool*sat(dot(N,fill))+.26*rim*K;
    vec3 base=id==1.?vec3(.79,.72,.606):vec3(.56,.538,.489);
    if(slate) base=vec3(.041,.052,.081);
    vec3 rgb=pow(max(.001*vec3(1.),base*lum*grain*grain*ao),vec3(.585));
    float spec=pow(sat(dot(reflect(ray,N),light)),52.);
    rgb+=K*(.10*spec+.16*F)+cool*.07*rim;
    // Flag the key light with a travelling diagonal shadow on the lower face.
    float wash=smoothstep(-1.10,.62,p.y-.48*p.x+.38*sweep);
    rgb*=mix(vec3(.53,.57,.67),vec3(1.03,1.,.994),wash);
    if(id==1. && p.x>.0 && n.z>.8) rgb*=vec3(.9,.912,.928);
    if(gold) {
        vec3 env=metalEnvironment(refl);
        float stripe=band(refl.x+.52*refl.y-1.6*sweep,.22);
        rgb=(vec3(.83,.598,.238)*(env*.78+(.16+.53*key))+
            vec3(.28,.25,.19)*(stripe+F))*mix(ao,1.,.54);
        rgb+=vec3(.34,.29,.18)*pow(sat(dot(reflect(ray,N),light)),80.);
        rgb*=.88+.21*fleck.b;
    }
    if(recess && !gold) rgb*=.37;
    if(recess && gold) rgb=max(vec3(.64,.39,.081),rgb*vec3(.95,.88,.73));
    // Expose a precision line drawing by sweeping a section plane through it.
    float scan=tracing-1.15*p.x+.12*p.y-.48*p.z;
    if(scan>-.025) {
        float f=abs(dot(n,v));
        float borders=band(wedge(p.xy),.012)+band(abs(p.z)-.134,.008)*float(abs(n.z)<.85)
                     +band(p.z-spread-.515+.044*abs(p.x),.007)*float(n.z<.9)
                     +band(abs(p.z+spread+.315)-.118,.008)*float(abs(n.z)<.9);
        float hatch=band(fract((p.y+p.x*.20)*34.)-.5,.055);
        vec3 wire=ink*1.5+vec3(.19,.21,.27)*f*.12+brass*(.12*hatch+.05);
        wire+=brass*sat(borders+F+.70*float(recess)+.34*float(gold)*float(abs(n.z)<.82));
        rgb=mix(rgb,wire,smoothstep(-.015,.015,scan));
        rgb+=band(scan,.04)*brass;
    }
    return min(rgb,vec3(1.));
}


// The fan of survey lines is a screen-space drawing that stays behind the stone.
vec3 studio(vec2 px) {
    vec2 uv=px/vec2(1920.,1080.);
    vec2 a=(px-center)/1080.;
    float t=seconds;
    vec4 m=textureLod(mineral,px/2410.,.8);
    float paper=(m.z-.5)*.08-.022*m.a;
    if(shot==1) {
        float falloff=.037*length(uv-vec2(.27,.24));
        return vec3(.971,.956,.916)+.67*paper-falloff;
    }
    if(shot==3) {
        return mix(vec3(.975,.815,.440),vec3(.903,.686,.255),uv.y*.45+uv.x*.28)
             +.48*paper;
    }
    vec3 bg=mix(vec3(.033,.043,.081),vec3(.065,.083,.137),
                smoothstep(.07,.96,1.-uv.y));
    vec2 q=a;
    q=rot(.27)*q;
    bg+=vec3(.079,.107,.156)*exp(-2.8*dot(q,q));
    float d=abs(q.y-.46*q.x+.19-.046*sin(t*.79));
    bg+=vec3(.031,.030,.026)*(band(d,.34)+.7*band(d,.105))*sat(uv.x*1.17);
    bg*=1.-.38*smoothstep(.37,1.22,length(uv-.5));
    bg+=.44*paper;
    if(shot==0 || shot==2 || shot==5) {
        float theta=atan(q.y,q.x);
        float rad=length(q)*(1.+.045*cos(4.*theta-.48*t)+.072*sin(3.*theta+.42*t));
        float depth=rad-.045*sin(theta-.25*t);
        float phase=(depth+.008*t)*39.;
        float edge=abs(fract(phase)-.5);
        float amp=smoothstep(.08,.30,rad)*(1.-smoothstep(.51,.86,rad));
        float brightness=.09+.35*(.5+.5*cos(3.*theta-1.27*t+7.*rad));
        float level=1.-smoothstep(.0,.066,edge);
        float shine=band(fract(.064*phase+.06*t)-.5,.06);
        float fade=(shot==5) ? (1.-smoothstep(.26,.67,uv.y)):1.;
        if(shot==2) fade=1.-smoothstep(798.,941.,px.x);
        if(shot==0) fade=.22+.78*smoothstep(740.,1120.,px.x);
        bg+=amp*level*brass*(brightness*.56+shine*.21)*fade;
        // A travelling notch, never a registration target.
        float dots=band(fract(theta*86./PI)-.5,.155)*band(rad-.444,.006);
        bg+=dots*brass*(.11+.34*band(theta-.5*sin(t),.45))*fade;
        bg*=1.-.80*exp(-sqr((a.y-.401)*16.)-sqr(a.x*3.7))*focus;
        bg+=vec3(.047,.039,.025)*exp(-sqr((a.y-.413)*5.)-sqr(a.x*2.1));
    }
    if(shot==4) bg+=vec3(.049,.043,.029)*exp(-4.*dot(q,q));
    return bg;
}
vec3 trace(vec2 px,vec3 bg) {
    if(opacity<.0001) return bg;
    vec2 uv=(px-center)*vec2(1.,-1.)/radius;
    float lens=6.8;
    vec3 origin=toObject*vec3(0.,0.,lens);
    vec3 ray=toObject*normalize(vec3(uv,-lens));
    float start=dot(origin,ray);
    float disc=start*start-dot(origin,origin)+sqr(1.55+spread);
    if(disc<0.) return bg;
    float d=-start-sqrt(disc), end=-start+sqrt(disc);
    for(int i=0;i<steps.z;i++){
        vec3 p=origin+d*ray;
        vec2 hit=section(p);
        if(hit.x<.00046) return mix(bg,material(p,ray,hit.y),opacity);
        d+=.94*hit.x;
        if(d>end) break;
    }
    return bg;
}
void main() {
    // Pixel coordinates have their origin in the upper left, as does the CPU pass.
    vec2 p=(gl_FragCoord.xy/resolution)*vec2(1920.,1080.);
    vec3 bg=studio(p);
    vec3 rgb=trace(p,bg);
    float g=speckle(floor(p*1.003)+mod(floor(seconds*15.),128.)*vec2(92.,158.))-.5;
    frag=vec4(rgb+.013*g,1.);
}

