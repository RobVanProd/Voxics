// The vertex shader instances one quad per C++ Face. The rest mesh is
// uploaded once. Three RGBA texels per stable piece carry the current
// from_rest transform, visibility, stress, glazing and sleep state.
function createYardRenderer(canvas, faces, force=false) {
  const gl = canvas.getContext('webgl2', {alpha:false, antialias:false, depth:true,
                                         powerPreference:'high-performance',
                                         failIfMajorPerformanceCaveat:!force});
  if (!gl) throw new Error('WebGL 2 unavailable');
  // Avoid software emulation of the multi-pass WebGL renderer on systems
  // where the driver does not report a major performance caveat.
  const ext=gl.getExtension('WEBGL_debug_renderer_info');
  if(!force && ext && /swiftshader|llvmpipe|software rasterizer/i.test(gl.getParameter(ext.UNMASKED_RENDERER_WEBGL))) {
    return null;
  }

  const vertexHeader = `#version 300 es
precision highp float;
precision highp int;
uniform vec3 eye, cameraX, cameraY, cameraZ;
uniform vec2 lens;
uniform float focal;
uniform float shift;
const vec3 sun = normalize(vec3(-.75,.96,.67));
const vec3 lightX = normalize(cross(vec3(0.,1.,0.),sun));
const vec3 lightY = cross(sun,lightX);
vec3 lightSpace(vec3 p) {
  p.y -= 5.;
  return vec3(dot(p,lightX)/23.,dot(p,lightY)/23.,-dot(p,sun)/48.);
}
vec4 project(vec3 p) {
  vec3 v=p-eye;
  float d=dot(v,cameraZ);
  return vec4(vec2(dot(v,cameraX),dot(v,cameraY))*lens+vec2(0.,shift*d),d*1.001-.34017,d);
}
`;
  const fragmentHeader = `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DShadow;
uniform sampler2D grain;
uniform sampler2DShadow sunMap;
uniform vec3 eye, cameraX, cameraY, cameraZ;
uniform vec2 lens, pixel;
uniform float shift;
uniform float elapsed;
uniform bool rich;
out vec4 result;
const vec3 sun = normalize(vec3(-.75,.96,.67));
const vec3 lightX = normalize(cross(vec3(0.,1.,0.),sun));
const vec3 lightY = cross(sun,lightX);
const vec3 haze = vec3(.737,.805,.835);
float shadow(vec3 w, float cosine) {
  vec3 pos = w - vec3(0.,5.,0.);
  vec3 q = .5 + .5*vec3(dot(pos,lightX)/23.,dot(pos,lightY)/23.,-dot(pos,sun)/48.);
  vec2 ext = abs(q.xy-.5);
  if(max(ext.x,ext.y)>.497) return 1.;
  q.z -= .00014+.00043*(1.-cosine);
  if(!rich) return texture(sunMap,q);
  vec2 uv=vec2(.00039,.00021);
  return .25*(texture(sunMap,q+vec3(uv,0.))+texture(sunMap,q-vec3(uv,0.))
             +texture(sunMap,q+vec3(-uv.y,uv.x,0.))+texture(sunMap,q+vec3(uv.y,-uv.x,0.)));
}
vec3 atmos(vec3 ray) {
  float high=clamp(ray.y*2.7,0.,1.);
  vec3 sky=mix(vec3(.84,.89,.88),vec3(.31,.554,.754),pow(high,.72));
  vec2 uv=ray.xz/(max(0.,ray.y)+.13)*.114;
  vec4 clouds=texture(grain,uv);
  float cl=smoothstep(.51,.91,clouds.w*.8+clouds.z*.2);
  float glow=pow(max(.0,dot(ray,sun)),7.);
  return mix(sky,vec3(1.,.985,.92),.48*cl)+glow*vec3(.33,.24,.13);
}
`;

  const fullVertex=vertexHeader+`
out vec2 screen;
void main() {
  screen=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2))*2.-1.;
  gl_Position=vec4(screen,1.,1.);
}
`;
  const terrainFragment=fragmentHeader+`
in vec2 screen;
void main() {
  vec2 dir=(screen-vec2(0.,shift))/lens;
  vec3 ray=cameraZ+cameraX*dir.x+cameraY*dir.y;
  vec3 r=normalize(ray);
  vec3 sky=atmos(r);
  // The distant water and sky share one hazy horizon, including the
  // silhouettes. The water reaches that exact color before the far clip.
  if(r.y<.10) {
    float line=texture(grain,r.xz*.93).w*.075+.015;
    float ridge=texture(grain,r.zx*1.86).z*.04;
    sky=mix(sky,vec3(.648,.752,.801),.75*(1.-smoothstep(line-.003,line,r.y)));
    sky=mix(sky,vec3(.53,.642,.692),.46*(1.-smoothstep(ridge-.002,ridge,r.y)));
  }
  gl_FragDepth=1.;
  if(ray.y>=-.0001 || -eye.y/ray.y>339.) {
    result=vec4(sky,1.);
    return;
  }
  float d=-eye.y/ray.y;
  vec3 p=eye+d*ray;
  float fog=smoothstep(37.,150.,d);
  vec3 base;
  if(p.z < -18.2 || p.z>36. || abs(p.x)>39.) {
    vec2 q=vec2(dot(p,cameraX),d)*vec2(.036,.26);
    vec4 ripple=texture(grain,q+vec2(.033,-.058)*elapsed);
    float wave=ripple.b*.52+ripple.g*.26+texture(grain,q*2.+vec2(.17,.21)*elapsed).r*.22;
    float sparkle=smoothstep(.70,.9,wave)*.36;
    base=mix(vec3(.162,.322,.391),vec3(.546,.734,.787),wave)+sparkle;
    base=mix(base,haze,fog*.85);
    base=mix(base,sky,smoothstep(127.,290.,d));
  } else {
    vec2 uv=p.xz/4.85;
    vec4 g=texture(grain,uv);
    vec2 seam=abs(fract(uv)-.5);
    float crack=smoothstep(.493,.5,max(seam.x,seam.y));
    float weather=.67+.185*g.w+.114*g.g+.145*g.r-.124*crack;
    vec2 lane=abs(p.xz);
    float wear=texture(grain,p.xz*.072).b;
    weather-=smoothstep(.52,.86,wear)*.075;
    vec3 pavement=vec3(.580,.575,.550);
    if(lane.x<10.16 && lane.y<6.07) pavement=vec3(.666,.63,.581);
    if(abs(lane.y-9.25)<.34) weather+=.046;
    float shade=shadow(p,sun.y);
    vec3 light=mix(vec3(.545,.633,.735),vec3(1.045,.996,.949),shade);
    base=pavement*weather*light;
    base=mix(base,haze,fog);
  }
  gl_FragDepth=1.0005-.170085/d;
  result=vec4(base,1.);
}
`;

  const bodies=vertexHeader+`
layout(location=0) in vec3 center;
layout(location=1) in vec3 axisU;
layout(location=2) in vec3 axisV;
layout(location=3) in vec3 baseColor;
layout(location=4) in vec4 data;
layout(location=5) in vec2 binding;
layout(location=6) in vec4 uv01;
layout(location=7) in vec2 uv2;
uniform highp sampler2D poses;
uniform bool sunPass;
uniform int selected;
uniform bool loads;
out vec3 world;
out vec2 uv;
flat out vec3 tint;
flat out vec3 norm;
flat out int finish;
flat out float highlighted;
vec3 turn(vec4 q,vec3 p) {
  return p+2.*cross(q.xyz,cross(q.xyz,p)+p*q.w);
}
void main() {
  int index=int(data.y);
  float joint=binding.x;
  vec4 q=vec4(0.,0.,0.,1.);
  vec3 shift=vec3(0.);
  finish=int(data.x);
  tint=baseColor;
  highlighted=0.;
  if(index>=0) {
    vec4 t=texelFetch(poses,ivec2(1,index),0);
    vec4 attr=texelFetch(poses,ivec2(2,index),0);
    if(t.w==0. || (data.z>0. && attr.y>0.) || (sunPass && data.w==0.)) {
      gl_Position=vec4(0.,0.,2.,1.);
      return;
    }
    q=texelFetch(poses,ivec2(0,index),0);
    shift=t.xyz;
    int target=index;
    if(joint>=0. && t.w==1. && texelFetch(poses,ivec2(1,int(joint)),0).w==1.) {
      target=int(joint);
      attr=texelFetch(poses,ivec2(2,target),0);
    }
    if(loads && t.w==1.) {
      float u=clamp(attr.x,0.,1.);
      tint=mix(vec3(.13,.56,.71),vec3(.998,.31,.08),u*u);
    }
    if(selected==target) highlighted=1.;
  } else if(sunPass && length(center.xz)>39.) {
    gl_Position=vec4(0.,0.,2.,1.);
    return;
  }
  vec2 corner=vec2(float(gl_VertexID&1),float(gl_VertexID>>1));
  // Degenerate second strip triangle for three-vertex OBJ faces.
  if(binding.y>0. && gl_VertexID==3) corner=vec2(0.,1.);
  vec2 f=corner*2.-1.;
  vec3 local=center+axisU*f.x+axisV*f.y;
  world=shift+turn(q,local);
  norm=turn(q,normalize(cross(axisU,axisV)));
  vec2 size=vec2(length(axisU),length(axisV));
  uv=corner*max(vec2(1.),size*.5);
  if(finish==5) uv=corner*max(vec2(.83),size*2.);
  if(finish==8) uv=corner*size;
  if(binding.y==2.) uv=corner.y>0.?uv2:(corner.x>0.?uv01.zw:uv01.xy);
  gl_Position=sunPass?vec4(lightSpace(world),1.):project(world);
}
`;
  const surfaceFragment=fragmentHeader+`
in vec3 world;
in vec2 uv;
flat in vec3 tint;
flat in vec3 norm;
flat in int finish;
flat in float highlighted;
void main() {
  vec3 n=normalize(norm);
  vec3 base=tint;
  vec3 viewDir=normalize(eye-world);
  float d=dot(world-eye,cameraZ);
  float cosSun=max(0.,dot(n,sun));
  float direct=cosSun>.003?shadow(world,cosSun)*cosSun:0.;
  float sky=.54+.15*n.y;
  vec3 light=vec3(.85,.964,1.11)*sky + vec3(.844,.745,.612)*direct;
  vec4 g=texture(grain,uv);
  vec2 edge=min(fract(uv),1.-fract(uv));
  float seam=min(edge.x,edge.y);
  float shade=1.;
  if(finish==1 || finish==7 || finish==10) {
    shade=.805+dot(g,vec4(.105,.125,.084,.036));
    shade-=(1.-smoothstep(.00,.045,seam))*.11;
    shade-=smoothstep(.78,.96,g.r)*.13;
    shade-=max(0.,fract(uv.y)-.69)*texture(grain,vec2(uv.x,0.)).r*.56;
    if(finish==7) {
      vec2 slab=abs(fract(uv*4.)-.5);
      shade-=smoothstep(.474,.5,max(slab.x,slab.y))*.094;
    }
    if(finish==10) shade=.45+g.g*.5+g.r*.43;
  } else if(finish==2) {
    shade=.934+g.z*.09-.04*smoothstep(.985,1.,fract(uv.y));
    base+=pow(max(0.,dot(reflect(-sun,n),viewDir)),16.)*.145;
  } else if(finish==3) {
    vec3 ray=reflect(-viewDir,n);
    vec3 reflection=atmos(ray);
    float floorMix=1.-smoothstep(-.03,.025,ray.y+g.b*.015);
    reflection=mix(reflection,vec3(.242,.307,.352),floorMix*.78);
    float fresnel=.245+.5*pow(1.-abs(dot(n,viewDir)),2.);
    base=mix(base*vec3(.51,.68,.82),reflection,fresnel);
    shade=.845+.155*uv.y+.085*step(.74,fract(uv.x+uv.y*.42));
    shade*=.78+.22*smoothstep(.0,.04,seam);
    light=vec3(.82+.24*direct);
  } else if(finish==4) {
    shade=.59+.45*fract(uv.y*14.)+.05*g.z;
  } else if(finish==5) {
    float band=fract((uv.x+uv.y)*2.12);
    shade=.98-.799*step(.47,band)+.065*g.z;
  } else if(finish==6) {
    shade=.864+g.r*.09+g.b*.077;
  } else if(finish==8) {
    shade=.86+.156*g.b-.214*step(.655,fract(uv.x*12.));
  }
  vec3 col=base*shade*light;
  col=mix(col,vec3(1.,.656,.088),highlighted*.58);
  col=mix(col,haze,smoothstep(41.,143.,d)*.86);
  result=vec4(col,1.);
}
`;

  const chipVertex=vertexHeader+`
layout(location=0) in vec3 position;
layout(location=1) in float diameter;
layout(location=2) in vec3 color;
layout(location=3) in vec2 seedOpacity;
out vec4 shade;
out float seed;
void main() {
  gl_Position=project(position);
  bool dust=seedOpacity.y>=0.;
  gl_PointSize=clamp(focal*diameter*(dust?2.:1.)/max(.01,gl_Position.w),1.5,345.);
  shade=vec4(color,seedOpacity.y);
  seed=seedOpacity.x;
}
`;
  const chipFragment=fragmentHeader+`
in vec4 shade;
in float seed;
void main() {
  vec2 xy=2.*gl_PointCoord-1.;
  if(shade.a<0.) {
    xy.x+=xy.y*(seed-.5);
    if(abs(xy.x)+abs(xy.y)*.52>1.) discard;
    float f=xy.y+xy.x*.41<.0?.99:.55;
    result=vec4(shade.rgb*f,1.);
  } else {
    float extent=1.-dot(xy,xy);
    if(extent<=0.) discard;
    vec4 n=texture(grain,gl_PointCoord*.7+vec2(seed*2.,seed));
    float cover=extent*(.18+.53*n.w+.12*n.z)*shade.a*(.45+.55*shade.a);
    vec3 col=mix(shade.rgb,vec3(.86,.801,.714),.72+.14*xy.y);
    result=vec4(col,cover);
  }
}
`;
  const composeFragment=fragmentHeader+`
uniform sampler2D imageMap;
uniform highp sampler2D zMap;
in vec2 screen;
float depth(vec2 p) {return .170085/(1.0005-texture(zMap,p).x);}
float sampleAO(vec2 p,float z) {
  float d=z-depth(p);
  return clamp(d*3.75,-1.,1.)*max(0.,1.-abs(d)*.46);
}
float crease(vec2 p,vec2 delta,float z) {
  return max(0.,sampleAO(p+delta,z)+sampleAO(p-delta,z)-.045);
}
float luma(vec3 c) {return dot(c,vec3(.26,.63,.11));}
void main() {
  vec2 p=screen*.5+.5;
  vec3 c=texture(imageMap,p).rgb;
  if(rich) {
    vec3 n=texture(imageMap,p+vec2(0.,pixel.y)).rgb;
    vec3 s=texture(imageMap,p-vec2(0.,pixel.y)).rgb;
    vec3 e=texture(imageMap,p+vec2(pixel.x,0.)).rgb;
    vec3 w=texture(imageMap,p-vec2(pixel.x,0.)).rgb;
    float contrast=abs(luma(n-s))+abs(luma(w-e));
    c=mix(c,.25*(n+s+e+w),.32*smoothstep(.087,.37,contrast));
    float z=depth(p);
    if(z<69.) {
      vec2 d=pixel*clamp(235./z,3.5,14.);
      float ao=crease(p,d*vec2(1.,.27),z)+crease(p,d*vec2(-.27,1.),z)
              +crease(p,d*vec2(.34,.35),z)+crease(p,d*vec2(.35,-.34),z);
      c*=1.-min(.39,.083*ao);
    }
  }
  c=clamp((c-.44)*1.057+.45,0.,1.);
  c=mix(vec3(luma(c)),c,1.045);
  c*=1.-.095*dot(screen,screen);
  result=vec4(c,1.);
}
`;

  const program = (vs,fs) => {
    const handle=gl.createProgram();
    for(const [type,src] of [[gl.VERTEX_SHADER,vs],[gl.FRAGMENT_SHADER,fs]]) {
      const shader=gl.createShader(type);
      gl.shaderSource(shader,src);
      gl.compileShader(shader);
      if (!gl.getShaderParameter(shader,gl.COMPILE_STATUS))
        throw new Error(gl.getShaderInfoLog(shader));
      gl.attachShader(handle,shader);
      gl.deleteShader(shader);
    }
    gl.linkProgram(handle);
    if(!gl.getProgramParameter(handle,gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(handle));
    const u={};
    for(let i=0;i<gl.getProgramParameter(handle,gl.ACTIVE_UNIFORMS);i++) {
      const name=gl.getActiveUniform(handle,i).name;
      u[name]=gl.getUniformLocation(handle,name);
    }
    return {handle,u};
  };
  const sky=program(fullVertex,terrainFragment);
  const lit=program(bodies,surfaceFragment);
  const light=program(bodies,`#version 300 es
precision highp float;
void main() {}`);
  const chips=program(chipVertex,chipFragment);
  const post=program(fullVertex,composeFragment);

  function mesh(data,sizes,instanced) {
    const vao=gl.createVertexArray(),buffer=gl.createBuffer();
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
    if(data) gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
    const stride=4*sizes.reduce((a,b)=>a+b);
    let offset=0;
    sizes.forEach((n,i)=>{
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i,n,gl.FLOAT,false,stride,offset);
      if(instanced) gl.vertexAttribDivisor(i,1);
      offset+=4*n;
    });
    gl.bindVertexArray(null);
    return {vao,buffer};
  }
  const geometry=mesh(faces,[3,3,3,3,4,2,4,2],true);
  const fx=mesh(null,[3,1,3,2],false);
  let instances=faces.length/24;
  const TEXTURE=gl.TEXTURE_2D, FRAME=gl.FRAMEBUFFER;
  function bind(tex,unit) {
    gl.activeTexture(gl.TEXTURE0+unit);
    gl.bindTexture(TEXTURE,tex);
  }
  function texture(unit,filter=gl.NEAREST,wrap=gl.CLAMP_TO_EDGE) {
    const tex=gl.createTexture();
    bind(tex,unit);
    gl.texParameteri(TEXTURE,gl.TEXTURE_MIN_FILTER,filter);
    gl.texParameteri(TEXTURE,gl.TEXTURE_MAG_FILTER,filter);
    gl.texParameteri(TEXTURE,gl.TEXTURE_WRAP_S,wrap);
    gl.texParameteri(TEXTURE,gl.TEXTURE_WRAP_T,wrap);
    return tex;
  }

  function makeNoise() {
    let seed=271;
    const rand=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)>>>8)/16777216;
    const noise=Float32Array.from({length:65536},rand);
    const get=(x,y)=>noise[(x&255)+((y&255)<<8)];
    function band(x,y,n) {
      const u=x/n,v=y/n,i=Math.floor(u),j=Math.floor(v),mask=256/n-1;
      let f=u-i,g=v-j;
      f=f*f*(3-2*f);g=g*g*(3-2*g);
      const p=(a,b)=>get(a&mask,b&mask);
      return (1-g)*((1-f)*p(i,j)+f*p(i+1,j))+g*((1-f)*p(i,j+1)+f*p(i+1,j+1));
    }
    const pixels=new Uint8Array(256*256*4);
    for(let y=0;y<256;++y) for(let x=0;x<256;++x) {
      const i=4*(256*y+x);
      pixels[i]=255*get(x,y);
      pixels[i+1]=255*band(x,y,4);
      pixels[i+2]=255*band(x,y,16);
      pixels[i+3]=255*(.63*band(x,y,64)+.22*band(x,y,32)+.15*band(x,y,8));
    }
    texture(0,gl.LINEAR,gl.REPEAT);
    gl.texImage2D(TEXTURE,0,gl.RGBA8,256,256,0,gl.RGBA,gl.UNSIGNED_BYTE,pixels);
    gl.generateMipmap(TEXTURE);
    gl.texParameteri(TEXTURE,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
  }
  makeNoise();
  const poseMap=texture(1);
  const shadowTex=texture(2,gl.LINEAR);
  gl.texParameteri(TEXTURE,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);
  gl.texParameteri(TEXTURE,gl.TEXTURE_COMPARE_FUNC,gl.LEQUAL);
  const shadowBuffer=gl.createFramebuffer();
  const fb=gl.createFramebuffer();
  const colorTex=texture(3,gl.LINEAR);
  const depthTex=texture(4);
  let width=0,height=0,size=0,parts=0;
  function ensure(widthNow,heightNow,rich) {
    const target=rich?1536:768;
    if(width===widthNow && height===heightNow && size===target) return;
    width=widthNow;height=heightNow;
    canvas.width=width;canvas.height=height;
    function check() {
      if(gl.checkFramebufferStatus(FRAME)!==gl.FRAMEBUFFER_COMPLETE)
        throw new Error('WebGL framebuffer unavailable');
    }
    if(size!==target) {
      size=target;
      gl.bindFramebuffer(FRAME,shadowBuffer);
      bind(shadowTex,2);
      gl.texImage2D(TEXTURE,0,gl.DEPTH_COMPONENT24,size,size,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
      gl.framebufferTexture2D(FRAME,gl.DEPTH_ATTACHMENT,TEXTURE,shadowTex,0);
      gl.drawBuffers([gl.NONE]);
      gl.readBuffer(gl.NONE);
      check();
    }
    gl.bindFramebuffer(FRAME,fb);
    bind(colorTex,3);
    gl.texImage2D(TEXTURE,0,gl.RGBA8,width,height,0,gl.RGBA,gl.UNSIGNED_BYTE,null);
    gl.framebufferTexture2D(FRAME,gl.COLOR_ATTACHMENT0,TEXTURE,colorTex,0);
    bind(depthTex,4);
    gl.texImage2D(TEXTURE,0,gl.DEPTH_COMPONENT24,width,height,0,gl.DEPTH_COMPONENT,gl.UNSIGNED_INT,null);
    gl.framebufferTexture2D(FRAME,gl.DEPTH_ATTACHMENT,TEXTURE,depthTex,0);
    check();
  }

  let lastPose=null;
  function paint(frame,rich) {
    const [w,h,yaw,pitch,cy,distance,fov,shift]=frame.view;
    ensure(w,h,rich);
    const a=Math.sin(yaw),b=Math.cos(yaw),s=Math.sin(pitch),t=Math.cos(pitch);
    const f=1/Math.tan(fov/2);
    const use=({handle,u})=>{
      gl.useProgram(handle);
      if(u.cameraX) gl.uniform3f(u.cameraX,b,0,-a);
      if(u.cameraY) gl.uniform3f(u.cameraY,-a*s,t,-b*s);
      if(u.cameraZ) gl.uniform3f(u.cameraZ,-a*t,-s,-b*t);
      if(u.eye) gl.uniform3f(u.eye,a*t*distance,cy+s*distance,b*t*distance);
      if(u.lens) gl.uniform2f(u.lens,f*h/w,f);
      if(u.shift) gl.uniform1f(u.shift,2*Math.round(h*shift)/h);
      if(u.focal) gl.uniform1f(u.focal,h*f/2);
      if(u.pixel) gl.uniform2f(u.pixel,1/w,1/h);
      if(u.sunMap) gl.uniform1i(u.sunMap,2);
      if(u.poses) gl.uniform1i(u.poses,1);
      if(u.grain) gl.uniform1i(u.grain,0);
      if(u.imageMap) gl.uniform1i(u.imageMap,3);
      if(u.zMap) gl.uniform1i(u.zMap,4);
      if(u.elapsed) gl.uniform1f(u.elapsed,frame.stats[0]/60);
      if(u.rich) gl.uniform1i(u.rich,+rich);
      if(u.selected) gl.uniform1i(u.selected,frame.id);
      if(u.loads) gl.uniform1i(u.loads,+frame.load);
      if(u.sunPass) gl.uniform1i(u.sunPass,+(handle===light.handle));
    };
    bind(poseMap,1);
    if(parts!==frame.poses.length/12) {
      parts=frame.poses.length/12;
      gl.texImage2D(TEXTURE,0,gl.RGBA32F,3,parts,0,gl.RGBA,gl.FLOAT,frame.poses);
    } else gl.texSubImage2D(TEXTURE,0,0,0,3,parts,gl.RGBA,gl.FLOAT,frame.poses);

    gl.enable(gl.DEPTH_TEST);
    gl.depthFunc(gl.LEQUAL);
    gl.enable(gl.CULL_FACE);
    // Light-space visibility only changes when a body moves or breaks.
    const key=[frame.epoch,frame.stats[0],size].join('/');
    if(lastPose!==key) {
      gl.bindFramebuffer(FRAME,shadowBuffer);
      gl.viewport(0,0,size,size);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.bindVertexArray(geometry.vao);
      use(light);
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,instances);
      lastPose=key;
    }

    gl.bindFramebuffer(FRAME,fb);
    gl.viewport(0,0,w,h);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.bindVertexArray(null);
    use(sky);
    gl.drawArrays(gl.TRIANGLES,0,3);
    gl.bindVertexArray(geometry.vao);
    use(lit);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP,0,4,instances);
    gl.disable(gl.CULL_FACE);
    if(frame.particles.length) {
      gl.bindVertexArray(fx.vao);
      gl.bindBuffer(gl.ARRAY_BUFFER,fx.buffer);
      gl.bufferData(gl.ARRAY_BUFFER,frame.particles,gl.STREAM_DRAW);
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
      gl.depthMask(false);
      use(chips);
      gl.drawArrays(gl.POINTS,0,frame.particles.length/9);
      gl.depthMask(true);
      gl.disable(gl.BLEND);
    }
    gl.disable(gl.DEPTH_TEST);
    gl.bindVertexArray(null);
    gl.bindFramebuffer(FRAME,null);
    use(post);
    gl.drawArrays(gl.TRIANGLES,0,3);
  }
  paint.replaceGeometry=data=>{
    gl.bindBuffer(gl.ARRAY_BUFFER,geometry.buffer);
    gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
    instances=data.length/24;
    lastPose=null;
  };
  return paint;
}
