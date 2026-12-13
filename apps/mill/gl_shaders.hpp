#pragma once

namespace voxics::millgame::graphics::shader {
// The eye uses a .25 near plane and an infinite far plane. Depth is
// 1 - .25 / view distance, including the ground and the dust tests.
constexpr auto coordinates=R"glsl(
uniform vec3 eye;
uniform mat3 camera;
uniform vec2 scale;
uniform mat3 sun;
vec3 lightSpace(vec3 p) {
    vec3 relative=transpose(sun)*(p-vec3(0,5,0));
    return relative/vec3(22,22,-36);
}
vec4 project(vec3 p) {
#ifdef CAST
    return vec4(lightSpace(p),1.);
#else
    vec3 q=transpose(camera)*(p-eye);
    return vec4(q.xy*scale,q.z-.5,q.z);
#endif
}
)glsl";

constexpr auto panel=R"glsl(
layout(location=0) in ivec4 first;  // origin and width in source cells
layout(location=1) in ivec4 second; // height, normal, material and scar
uniform mat3 rotation;
uniform vec3 offset;
uniform vec3 palette[TAG_COUNT*2];
out vec3 position;
out vec2 coord;
flat out vec3 normal;
flat out vec3 base;
flat out int layer;

void main() {
    int axis=second.y/2, u=(axis+1)%3, v=(axis+2)%3;
    bool backwards=(second.y&1)!=0;
    vec3 p=vec3(first.xyz);
    p[u]+=float(((gl_VertexID&1)^int(backwards))*first.w);
    p[v]+=float((gl_VertexID>>1)*second.x);
    p*=PITCH;
    position=offset+rotation*p;
    gl_Position=project(position);
#ifndef CAST
    normal=rotation[axis]*(backwards?-1.:1.);
    coord=(u==1 || axis==1 ? vec2(p[v],p[u]) : vec2(p[u],p[v]))/3.2;
    layer=second.w==1 ? TAG_COUNT : second.z;
    base=palette[second.z+TAG_COUNT*second.w];
    int horizontal=(axis==0 ? first.z:first.x);
    if(layer==GLASS) {
        float angle=max(0.,-dot(normal,camera[2]));
        uint h=uint((horizontal+128)/16+(first.y/32)*451);
        h=(h^(h>>16))*0x7feb352du;
        h=(h^(h>>15))*0x846ca68bu;
        float bay=float((h^(h>>16))>>8)/16777216.;
        base=mix(base,vec3(165,199,219)/255.,.46*(1.-angle)+.23*bay);
    }
    if(second.z==TRIM && first.y<25 && abs(horizontal)<11)
        base=vec3(72,96,97)/255.;
#endif
}
)glsl";

// One instance per physical chip. The two ends and three sides share
// the same six corners in both passes, including the parent rotation.
constexpr auto chip=R"glsl(
layout(location=0) in vec4 centerAxis;
layout(location=1) in vec4 extentLean;
layout(location=2) in vec4 quaternion;
layout(location=3) in vec4 stone;
out vec3 position;
out vec2 coord;
flat out vec3 normal;
flat out vec3 base;
flat out int layer;
vec3 turn(vec3 p) {
    vec3 q=quaternion.xyz;
    return p+2.*cross(q,quaternion.w*p+cross(q,p));
}
void main() {
    const int order[24]=int[24](0,2,1, 3,4,5, 0,1,4, 0,4,3,
                                 1,2,5, 1,5,4, 2,0,3, 2,3,5);
    int k=order[gl_VertexID], u=int(centerAxis.w), v=(u+1)%3, w=(u+2)%3;
    vec3 p;
    float lean=extentLean.w;
    p[u]=k%3==2 ? lean : (k%3==1 ? 1. : -1.);
    p[v]=k%3==2 ? 1.18 : -.72;
    p[w]=k>=3 ? 1. : -1.;
    position=centerAxis.xyz+turn(p*extentLean.xyz);
    gl_Position=project(position);
#ifndef CAST
    int face=gl_VertexID/6;
    vec3 n=vec3(0);
    if(face==0) n[w]=k>=3 ? 1. : -1.;
    else if(face==1) n[v]=-1.;
    else {
        float signU=face==2 ? 1. : -1.;
        n[u]=signU*1.90*extentLean[v];
        n[v]=(1.-signU*lean)*extentLean[u];
    }
    normal=normalize(turn(n));
    base=stone.rgb*stone.a;
    layer=-1;
    coord=vec2(0);
#endif
}
)glsl";

constexpr auto screen=R"glsl(
out vec2 uv;
void main() {
    uv=vec2((gl_VertexID<<1)&2, gl_VertexID&2);
    gl_Position=vec4(uv*2.-1.,0.,1.);
}
)glsl";

constexpr auto lighting=R"glsl(
uniform sampler2DShadow shade;
uniform sampler2DArray atlas;
float sunlight(vec3 pos,vec3 n) {
    vec3 s=lightSpace(pos+n*.013)*.5+.5;
    if(max(abs(s.x-.5),abs(s.y-.5))>.499) return 1.;
    s.z-=.00016;
    vec2 d=vec2(.65)/vec2(textureSize(shade,0));
    return .25*(texture(shade,s+vec3(d,0.))+
                texture(shade,s+vec3(-d.x,d.y,0.))+
                texture(shade,s+vec3(d.x,-d.y,0.))+
                texture(shade,s-vec3(d,0.)));
}
vec3 illuminate(vec3 pigment,vec3 n,vec3 pos) {
    float incidence=max(0.,dot(n,sun[2]));
    float direct=incidence>0. ? incidence*sunlight(pos,n) : 0.;
    vec3 sky=vec3(.49,.56,.66)+.17*n.y;
    return pigment*(sky+vec3(.91,.77,.52)*direct);
}
)glsl";

constexpr auto material=R"glsl(
in vec3 position;
in vec2 coord;
flat in vec3 normal;
flat in vec3 base;
flat in int layer;
out vec4 color;
void main() {
    float grain=layer<0 ? 1. : texture(atlas,vec3(coord,float(layer))).r;
    color=vec4(illuminate(base*grain,normal,position),1.);
}
)glsl";

constexpr auto ground=R"glsl(
in vec2 uv;
out vec4 color;
float ridge(float a,float base,float rise) {
    return base+rise*(.45*sin(a*9.)+.29*sin(a*23.)+.12*sin(a*51.)+
                      .07*sin(a*83.)+.04*sin(a*171.));
}
void main() {
    vec3 ray=camera*vec3((uv*2.-1.)/scale,1.);
    float y=ray.y;
    float dist=y<0. ? -eye.y/y : 1.e6;
    gl_FragDepth=1.-.25/max(.25,dist);
    vec3 mist=vec3(218,216,207)/255.;
    vec3 c;
    if(y>-.045) {
        float a=atan(-ray.x,-ray.z);
        float h=y/length(ray.xz);
        c=mix(vec3(225,233,231),vec3(103,155,206),1.-exp(-max(0.,y)*8.))/255.;
        if(h<ridge(a,.022,.036)) c=vec3(205,216,218)/255.;
        if(h<ridge(a+1.3,.004,.021)) c=vec3(195,204,207)/255.;
        if(h<ridge(a+3.1,-.013,.012)) c=mix(vec3(200,204,202)/255.,mist,clamp((-y-.015)/.03,0.,1.));
    } else {
        vec3 p=eye+dist*ray;
        float fade=clamp(max((dist-55.)*.008,1.+(y+.045)*9.),0.,1.);
        float textureValue=texture(atlas,vec3(p.xz*(42./256.),float(TAG_COUNT+1))).r;
        float direct=sunlight(p,vec3(0,1,0));
        vec3 paving=vec3(210,195,173)/255.*textureValue;
        c=mix(paving*mix(vec3(.48,.54,.64),vec3(1),direct),mist,fade);
    }
    color=vec4(c,1.);
}
)glsl";

constexpr auto contact=R"glsl(
uniform sampler2D image;
uniform sampler2D distanceMap;
in vec2 uv;
out vec4 color;
float distanceAt(vec2 p) {
    return .25/max(1.e-6,1.-texture(distanceMap,p).r);
}
void main() {
    float here=distanceAt(uv);
    vec2 pixel=1./vec2(textureSize(image,0));
    const vec2 offsets[4]=vec2[4](vec2(1,0),vec2(0,1),vec2(.707,.707),vec2(.707,-.707));
    float shadow=0.;
    if(here<110.) {
        float radius=clamp(150./here,1.5,9.);
        for(int i=0;i<4;++i) {
            vec2 delta=offsets[i]*(pixel*radius);
            float a=here-distanceAt(uv-delta);
            float b=here-distanceAt(uv+delta);
            // Opposite samples cancel on a slope. Reduce the contribution
            // from a separate foreground object far in front of this one.
            float strength=max(0.,min(a,.5)+min(b,.5));
            shadow+=clamp(strength*4.,0.,1.)*max(0.,1.-max(a,b)*.28);
        }
    }
    color=vec4(texture(image,uv).rgb*(1.-.086*shadow),1.);
}
)glsl";
constexpr auto puff=R"glsl(
layout(location=0) in vec4 cloud;
layout(location=1) in float intensity;
out vec2 delta;
flat out vec2 data;
void main() {
    delta=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    vec4 center=project(cloud.xyz);
    data=vec2(center.w,intensity);
    center.xy+=delta*cloud.w*scale;
    gl_Position=center;
}
)glsl";
constexpr auto smoke=R"glsl(
uniform sampler2D distanceMap;
in vec2 delta;
flat in vec2 data;
out vec4 color;
void main() {
    float t=max(0.,1.-dot(delta,delta));
    float z=texelFetch(distanceMap,ivec2(gl_FragCoord.xy),0).r;
    float fade=clamp((.25/max(1.e-6,1.-z)-data.x)*1.75+.65,0.,1.);
    color=vec4(vec3(221,199,174)/255.,data.y*t*t*fade*(57./256.));
}
)glsl";
constexpr auto overlay=R"glsl(
uniform sampler2D image;
in vec2 uv;
out vec4 color;
void main() {
    color=texture(image,vec2(uv.x,1.-uv.y));
}
)glsl";
} // namespace voxics::millgame::graphics::shader
