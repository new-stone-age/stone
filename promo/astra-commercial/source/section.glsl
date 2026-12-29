#version 330 core
// Carved in Stone. All dimensions below are in units of half a monolith.
// Screen UVs start at the upper left so GL readback is ready for compositing.
uniform vec2 resolution;
uniform ivec4 iterations;
uniform ivec2 layers;
uniform float time;
uniform float azimuth;
uniform float elevation;
uniform float distanceToStone;
uniform vec2 centre;
uniform vec2 sun;
uniform float solarRadius;
uniform float spill;
uniform float reveal;
uniform float negativeSpace;
uniform sampler2D field;
out vec4 frag;

const vec3 ground = vec3(8,8,9)/255.;
const vec3 ink = vec3(244,244,246)/255.;
const vec3 blue = vec3(0,47,167)/255.;
const vec3 edge = vec3(19,68,216)/255.;
const vec3 lightBlue = vec3(91,132,255)/255.;
const mat2 turn = mat2(.8,.6,-.6,.8);
float sat(float f) { return clamp(f,0.,1.); }
float sq(float f) { return f*f; }
float line(float d,float r) { return 1.-smoothstep(0.,r,abs(d)); }

float grain(vec2 p) {
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.11369,.13787));
    a+=dot(a,a.yzx+19.19);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return textureLod(field,(i+f+.5)/1024.,0.).r;
}
float stone(vec2 p) {return textureLod(field,p,0.).g;}
float fbm(vec2 p) {
    float f=0., a=.52;
    for(int i=0;i<layers.x;++i) {
        f+=a*noise(p);
        p=turn*p*2.07+vec2(13.2,61.);
        a*=.495;
    }
    return f;
}

// A tapered slab in the exact proportions of the launch wordmark. A pair of
// negative volumes cut a diamond and a narrow mortise through its front face.
float diamond(vec2 q) {
    return dot(abs(q-vec2(0.,1./6.)),normalize(vec2(3.,2.)))-.208013;
}
float slot(vec2 q) {return max(abs(q.x)-1./12.,abs(q.y+.5625)-.1875);}
float bevel(float a,float b,float r) {
    vec2 q=vec2(a,b)+r;
    return min(0.,max(q.x,q.y))+length(max(q,0.))-r;
}
float block(vec3 p) {
    vec3 q=vec3((abs(p.x)-.479167-.104167*p.y)*.99462,abs(p.y)-1.,abs(p.z)-.245);
    float body=bevel(bevel(q.x,q.y,.025),q.z,.022);
    // Worn chamfers, mineral inclusions and irregular edges at two scales.
    if (body<.085) {
        vec2 uv=p.xy+p.z*vec2(.68,.54);
        float wear=max(max(min(q.x,q.y),min(q.y,q.z)),min(q.x,q.z));
        float chip=smoothstep(-.065,.0,wear);
        float n=stone(uv*.55+.1);
        float v=stone(turn*uv*1.96);
        body+=(.4-n)*.008+(.42-v)*.0022+
              chip*(.013+.070*max(.0,.53-n)+.038*max(0.,v-.51));
        body=max(body,min(-diamond(p.xy)+.007,p.z-.173));
        body=max(body,min(-slot(p.xy),p.z-.098));
    }
    return body;
}
vec3 normal(vec3 p,float e) {
    vec2 d=vec2(e,0.);
    return normalize(vec3(block(p+d.xyy)-block(p-d.xyy),
                          block(p+d.yxy)-block(p-d.yxy),
                          block(p+d.yyx)-block(p-d.yyx)));
}
float shadow(vec3 p,vec3 l) {
    float v=1., d=.003;
    for(int i=0;i<iterations.z;i++) {
        float h=block(p+d*l);
        v=min(v,8.*h/d);
        if(v<.02 || d>.45) break;
        d+=clamp(h,.004,.12);
    }
    return sat(v);
}
float occlusion(vec3 p,vec3 n) {
    float h=.008, k=.5, sum=0.;
    for(int i=0;i<iterations.w;i++) {
        sum+=k*sat(1.-block(p+n*h)/h);
        k*=.68;
        h*=2.3;
    }
    return 1.-.87*sat(sum);
}
vec3 face(vec3 p,vec3 ray) {
    vec3 n=normal(p,.0025);
    vec3 light=normalize(vec3(-.84+.15*spill,.75,.29+.33*spill));
    vec3 rim=normalize(vec3(.62,.37,-.87));
    vec2 uv=p.xy+vec2(.44,.15)*p.z;
    float a=stone(uv*.72), b=stone(uv*2.11), c=stone(uv*4.6);
    float cut=diamond(p.xy);
    if(cut<.006 && p.z<.177 && n.z>.9) {
        // The setting, lip and flat enamel inlay are separate surfaces.
        vec3 pigment=mix(blue,edge,.20+.54*sat(.6+p.y-abs(p.x)*1.8));
        pigment=mix(pigment,blue,smoothstep(-.001,.004,p.x));
        pigment=mix(pigment,lightBlue,line(cut+.005,.006)*.86);
        float glint=line(p.y+.57*p.x-.69+1.22*fract(time*.072+.09),.07);
        return mix(ground,pigment*(.96+.09*b)+.18*glint*edge,reveal);
    }
    if(slot(p.xy)<.003 && p.z<.110) return ground*.6;
    vec3 fine=normal(p,.00073);
    float pore=(1.-smoothstep(.05,.25,b))*.42+(1.-smoothstep(.03,.27,c))*.72;
    vec3 N=normalize(mix(n,fine,.25)+vec3(a-.5,b-.5,c-.5)*.22);
    float ao=occlusion(p,n);
    float direct=sat(dot(N,light))*mix(.12,1.,shadow(p+n*.0024,light));
    float bounce=.07+.06*(.5+.5*N.y);
    float fleck=clamp(.62+.47*a+.29*b+.18*c-.82*pore,.18,1.42);
    float sky=pow(sat(dot(reflect(ray,N),light)),12.);
    float diagonal=smoothstep(-.87,.72,p.y-.69*p.x+.48*spill);
    float albedo=.63*fleck*mix(.37,1.12,diagonal);
    float stratum=fbm((uv+p.x*.12)*vec2(4.1,8.2)+vec2(1.,2.));
    albedo*=.80+.37*stratum+.13*line(stratum-.37,.045);
    vec3 rgb=ink*(albedo*(bounce+direct*.97)+sky*.23)*ao;
    rgb*=.32+.68*smoothstep(-1.06,-.19,p.y);
    float fresnel=pow(1.-sat(dot(-ray,n)),3.);
    rgb+=.14*ink*fresnel;
    float side=sat(dot(N,rim));
    rgb+=edge*fleck*(.09*side+.42*side*side*sat(p.y+.82)+.46*fresnel*side);
    if(cut<.012 && p.z>.147) rgb+=edge*.28*reveal;
    if(slot(p.xy)<.01 && p.z<.244) rgb*=.24;
    rgb+=edge*(.07*exp(-max(.0,cut)*15.)+.025)*reveal;
    return rgb;
}

// A ridged height field under the slab. The shadow is projected along the key
// direction. Slopes and grazing specular highlights move with the eye.
float heightAt(vec2 p) {
    float ridge=stone(p*.109+.49);
    float amplitude=.045+.115*smoothstep(.12,2.9,length(p));
    return -.984+amplitude*(ridge-.49)
            +.012*(stone(p*.395)-.49)+.004*(stone(p*1.21)-.45);
}
vec3 floorLight(vec3 ro,vec3 rd,vec3 haze,float limit) {
    if(rd.y>-.009) return haze;
    float d=max(0.,(-.82-ro.y)/rd.y);
    if(d>min(limit,22.)) return haze;
    for(int i=0;i<iterations.y;i++) {
        vec3 p=ro+rd*d;
        float h=p.y-heightAt(p.xz);
        if(h<.001 || d>limit || d>22.) break;
        d+=max(.002,.83*h/(.29-rd.y));
    }
    if(d>limit || d>22.) return haze;
    vec3 p=ro+rd*d;
    vec2 e=vec2(max(.0031,.0015*d),0.);
    vec3 N=normalize(vec3(heightAt(p.xz-e)-heightAt(p.xz+e),2.*e.x,
                          heightAt(p.xz-e.yx)-heightAt(p.xz+e.yx)));
    vec3 light=normalize(vec3(-.84,.23,.45));
    float k=sat(dot(light,N));
    float glint=pow(sat(dot(reflect(rd,N),normalize(vec3(-.3,.44,-.81)))),7.);
    float grit=.26*stone(p.xz*.92)+.72*stone(p.xz*.136);
    float lightMask=smoothstep(.1,1.,length((p.xz-vec2(.65,-.27))*vec2(.52,1.)));
    vec3 rock=ground*.8+ink*grit*(.03+.19*k*k+.55*glint)*lightMask;
    float contact=smoothstep(.24,.71,length(p.xz));
    rock+=blue*(.03+.44*glint+.09*k)*contact*(1.-smoothstep(-1.2,2.5,p.z));
    return mix(rock*(.52+.48*contact),haze,smoothstep(6.,21.,d));
}

// Receding basalt ridges and a low circular pool of Klein blue.
vec3 sky(vec2 px,vec3 rd) {
    vec2 q=(px-sun)/1080.;
    float r=length(q), d=r-solarRadius;
    float dust=fbm(.0019*px+time*vec2(.030,-.007));
    float atmosphere=exp(-sq((rd.y-.04)*3.9)-sq(q.x*1.9));
    vec3 rgb=ground+ink*(.026+.052*dust)*exp(-2.3*r);
    rgb+=ink*atmosphere*(.078+.22*dust)+blue*.30*exp(-max(d,.0)*9.);
    float rad=smoothstep(-.23,.32,-q.y);
    vec3 disc=mix(blue,edge,.54*rad+.17*dust);
    rgb=mix(rgb,disc,(1.-smoothstep(-.0005,.0005,d))*reveal);
    rgb+=lightBlue*line(d,.0018)*.63*reveal;
    vec2 star=px*.024+vec2(time*.068,time*.036);
    vec2 offset=vec2(grain(floor(star)),grain(floor(star)-29.))*.87+.065;
    float spark=line(length(fract(star)-offset),.038)*smoothstep(.52,.97,offset.y);
    rgb+=ink*spark*sat(rd.y*3.5)*smoothstep(.003,.09,d)*.62;
    float shade=.56+.44*cos(atan(q.y,q.x)-.29*time);
    rgb+=lightBlue*(.45*line(d-.017,.0012)+.2*line(d-.026,.001))*shade*reveal;
    for(int j=0;j<layers.y;j++) {
        float k=float(j);
        vec2 uv=vec2(rd.x*3.1+7.53*k+.009*time,rd.y*2.4+12.*k);
        float n=fbm(uv);
        float fracture=abs(noise(uv*12.)-.5)*.035+abs(noise(uv*23.)-.5)*.016;
        float ridge=-.094+.325*n-.036*k+.053*abs(q.x)+fracture;
        float h=ridge-rd.y;
        if(h>0.) {
            float z=fbm(uv*vec2(5.6,1.)+vec2(h*7.,-h*4.2));
            z=sat(.44+1.75*(z-.5)+.38*(stone(uv*vec2(.83,.18))-.5));
            float snow=sat((z-.5)*6.)*exp(-h*22.);
            vec3 mountain=mix(ground,ink,(.095+.21*z+.26*snow)/(1.+1.34*k));
            mountain+=blue*(.12+.46*rad)*exp(-sq(2.25*q.x))/(1.+.63*k);
            rgb=mix(rgb,mountain,smoothstep(0.,.0013,h));
        }
    }
    return rgb;
}
void main() {
    vec2 px=gl_FragCoord.xy/resolution*vec2(1920.,1080.);
    vec2 st=(px-centre)*vec2(1.,-1.)/1080.;
    vec3 ro=distanceToStone*vec3(sin(azimuth)*cos(elevation),sin(elevation),cos(azimuth)*cos(elevation));
    vec3 f=normalize(-ro),right=normalize(cross(f,vec3(0,1,0))),up=cross(right,f);
    vec3 rd=normalize(f*1.61+right*st.x+up*st.y);
    vec3 bg=sky(px,rd);
    float d0=dot(ro,rd);
    float hit=d0*d0-dot(ro,ro)+1.53;
    float nearest=1.e5;
    if (hit>0.) {
        float d=max(.0,-d0-sqrt(hit));
        for(int i=0;i<iterations.x;i++) {
            vec3 p=ro+d*rd;
            float h=block(p);
            if(h<.00042) {nearest=d; break;}
            d+=.82*h;
            if(d>-d0+sqrt(hit)) break;
        }
    }
    if (nearest<1.e4) bg=face(ro+nearest*rd,rd);
    vec3 rgb=floorLight(ro,rd,bg,nearest);
    // Flag the left or right side of the set to leave space for the type.
    float clear=smoothstep(360.,1240.,negativeSpace>0.?px.x:1920.-px.x);
    rgb=mix(ground,rgb,mix(1.,clear*clear,abs(negativeSpace)));
    float g=grain(floor(px*1.27))-.5;
    frag=vec4(clamp(rgb+.013*g,0.,1.),1.);
}
