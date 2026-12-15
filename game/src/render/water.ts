// Stylised sea: one flat plane, shaded per 0.5 m cell so it reads as voxels.
// Depth comes from a seabed height texture: shallow water is clear turquoise
// over sand, deep water is opaque blue, and cells at the shoreline foam.

import * as THREE from 'three';
import { SEA } from '../game/island/plan';

const VERT = /* glsl */`
varying vec3 vWorld;
#include <fog_pars_vertex>
void main() {
  vec4 wp = modelMatrix * vec4(position, 1.0);
  vWorld = wp.xyz;
  vec4 mvPosition = viewMatrix * wp;
  gl_Position = projectionMatrix * mvPosition;
  #include <fog_vertex>
}`;

const FRAG = /* glsl */`
uniform float uTime;
uniform sampler2D uSeabed;
uniform vec2 uWorldSize;
uniform vec3 uSunDir;
uniform vec3 uSkyColor;
uniform vec3 uShallow;
uniform vec3 uDeep;
uniform float uSea;
varying vec3 vWorld;
#include <fog_pars_fragment>

float h21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }

float vn(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(h21(i), h21(i + vec2(1.0, 0.0)), f.x), mix(h21(i + vec2(0.0, 1.0)), h21(i + vec2(1.0, 1.0)), f.x), f.y);
}

// swell: two drifting value-noise octaves plus a faint long-crested wave
float wave(vec2 c, float t) {
  return vn(c * 0.085 + vec2(t * 0.22, t * 0.11)) * 0.62
       + vn(c * 0.23 + vec2(-t * 0.17, t * 0.29)) * 0.28
       + sin(c.x * 0.11 + c.y * 0.07 + t * 0.8) * 0.1;
}

void main() {
  vec2 cell = floor(vWorld.xz * 2.0);
  vec2 cc = (cell + 0.5) * 0.5;
  float t = uTime;
  // per-cell slope from neighbouring cell waves: faceted voxel water
  float w0 = wave(cell, t);
  float wx = wave(cell + vec2(1.0, 0.0), t) - w0;
  float wz = wave(cell + vec2(0.0, 1.0), t) - w0;
  float q = floor(w0 * 3.0) / 3.0;
  vec3 n = normalize(vec3(-wx * 0.9, 1.0, -wz * 0.9));

  vec2 uv = vWorld.xz / uWorldSize;
  float seabed = texture2D(uSeabed, uv).r * 64.0;
  float inside = step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
  seabed = mix(uSea - 12.0, seabed, inside);
  float depth = uSea - seabed;

  vec3 V = normalize(cameraPosition - vWorld);
  float fres = pow(1.0 - max(dot(n, V), 0.0), 4.0);
  vec3 col = mix(uShallow, uDeep, smoothstep(0.2, 5.5, depth));
  col *= 0.92 + q * 0.08 + (h21(cell) - 0.5) * 0.04;
  col = mix(col, uSkyColor, clamp(fres * 0.8, 0.0, 0.7));
  vec3 H = normalize(uSunDir + V);
  float spec = pow(max(dot(n, H), 0.0), 220.0);
  col += vec3(1.0, 0.92, 0.75) * spec * 1.6;

  // shoreline foam: shallow cells pulse with the swell
  float foamBand = 1.0 - smoothstep(0.05, 0.55 + 0.25 * sin(t * 1.3 + cc.x * 0.3 + cc.y * 0.2), depth);
  float foamCell = step(0.45, h21(cell + floor(t * 1.5)));
  float foam = foamBand * (0.55 + 0.45 * foamCell);
  col = mix(col, vec3(0.95, 0.97, 0.96), foam * 0.85);

  float alpha = mix(0.45, 0.94, smoothstep(0.1, 3.0, depth));
  alpha = max(alpha, foam * 0.9);
  gl_FragColor = vec4(col, alpha);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
  #include <fog_fragment>
}`;

export class Water {
  readonly mesh: THREE.Mesh;
  readonly uniforms: Record<string, THREE.IUniform>;

  constructor(seabed: Float32Array, nx: number, nz: number, cellsPerMetre: number, sunDir: THREE.Vector3) {
    // seabed texture at 1 m: height / 64 in R
    const w = Math.ceil(nx / cellsPerMetre), h = Math.ceil(nz / cellsPerMetre);
    const data = new Uint8Array(w * h * 4);
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) {
      let s = 0, c = 0;
      for (let b = 0; b < cellsPerMetre; b++) for (let a = 0; a < cellsPerMetre; a++) {
        const x = i * cellsPerMetre + a, z = j * cellsPerMetre + b;
        if (x < nx && z < nz) { s += seabed[x + z * nx]; c++; }
      }
      const v = Math.max(0, Math.min(255, Math.round((s / Math.max(1, c)) / 64 * 255)));
      const o = (i + j * w) * 4;
      data[o] = v; data[o + 1] = v; data[o + 2] = v; data[o + 3] = 255;
    }
    const tex = new THREE.DataTexture(data, w, h, THREE.RGBAFormat);
    tex.magFilter = THREE.LinearFilter;
    tex.minFilter = THREE.LinearFilter;
    tex.needsUpdate = true;
    this.uniforms = {
      uTime: { value: 0 },
      uSeabed: { value: tex },
      uWorldSize: { value: new THREE.Vector2(w, h) },
      uSunDir: { value: sunDir },
      uSkyColor: { value: new THREE.Color(0.62, 0.78, 0.88) },
      uShallow: { value: new THREE.Color(0.22, 0.72, 0.70) },
      uDeep: { value: new THREE.Color(0.04, 0.22, 0.38) },
      uSea: { value: SEA },
    };
    const mat = new THREE.ShaderMaterial({
      vertexShader: VERT,
      fragmentShader: FRAG,
      uniforms: THREE.UniformsUtils.merge([THREE.UniformsLib.fog, {}]),
      transparent: true,
      depthWrite: false,
      fog: true,
    });
    Object.assign(mat.uniforms, this.uniforms);
    this.uniforms = mat.uniforms;
    const geo = new THREE.PlaneGeometry(2400, 2400, 1, 1);
    geo.rotateX(-Math.PI / 2);
    this.mesh = new THREE.Mesh(geo, mat);
    this.mesh.position.set(w / 2, SEA - 0.06, h / 2);
    this.mesh.renderOrder = 5;
    this.mesh.frustumCulled = false;
  }

  update(t: number): void {
    this.uniforms.uTime.value = t;
  }
}
