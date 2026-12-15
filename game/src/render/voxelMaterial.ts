// Shader patches shared by every voxel mesh: sRGB palette decode, per-voxel
// hashed colour jitter, ambient occlusion, soft voxel edges and emissive voxels.

import * as THREE from 'three';

const VERT_HEAD = /* glsl */`
attribute vec4 vcol;
attribute vec2 vaux;
varying vec4 vVcol;
varying vec2 vVaux;
varying vec3 vObjPos;
varying vec3 vObjNrm;
`;

const VERT_BODY = /* glsl */`
vVcol = vcol;
vVaux = vaux;
vObjPos = position;
vObjNrm = normal;
`;

const FRAG_HEAD = /* glsl */`
varying vec4 vVcol;
varying vec2 vVaux;
varying vec3 vObjPos;
varying vec3 vObjNrm;
uniform float uEdge;
uniform float uTint;
uniform vec3 uTintColor;
float vxHash(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.zyx + 31.32);
  return fract((p.x + p.y) * p.z);
}
vec3 vxSrgb(vec3 c) {
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c));
}
`;

const FRAG_COLOR = /* glsl */`
vec3 vxCellP = vObjPos * 4.0;
vec3 vxCell = floor(vxCellP - vObjNrm * 0.5 + 0.001);
float vxH = vxHash(vxCell);
vec3 vxBase = vxSrgb(vVcol.rgb);
vxBase *= 1.0 + (vxH - 0.5) * 2.0 * vVcol.a;
vec3 vxF = fract(vxCellP);
vec3 vxE = min(vxF, 1.0 - vxF);
vec3 vxAn = abs(vObjNrm);
float vxEdge = vxAn.x > 0.5 ? min(vxE.y, vxE.z) : (vxAn.y > 0.5 ? min(vxE.x, vxE.z) : min(vxE.x, vxE.y));
float vxFw = length(fwidth(vxCellP));
float vxEdgeK = (1.0 - smoothstep(0.05, 0.16, vxFw)) * uEdge;
float vxEdgeF = mix(1.0, mix(0.86, 1.0, smoothstep(0.0, 0.06, vxEdge)), vxEdgeK);
diffuseColor.rgb *= vxBase * vxEdgeF * vVaux.x;
diffuseColor.rgb = mix(diffuseColor.rgb, uTintColor, uTint);
`;

const FRAG_EMISSIVE = /* glsl */`
#include <emissivemap_fragment>
totalEmissiveRadiance += vxBase * vVaux.y * 2.2;
`;

export interface VoxelMaterialOptions {
  transparent?: boolean;
  opacity?: number;
  edge?: number;
}

export function patchVoxelShader(mat: THREE.Material, edge = 1): THREE.Material {
  const uniforms = {
    uEdge: { value: edge },
    uTint: { value: 0 },
    uTintColor: { value: new THREE.Color(1, 0.2, 0.1) },
  };
  (mat as THREE.Material & { userData: Record<string, unknown> }).userData.vx = uniforms;
  mat.onBeforeCompile = (shader) => {
    Object.assign(shader.uniforms, uniforms);
    shader.vertexShader = VERT_HEAD + shader.vertexShader.replace('#include <begin_vertex>', '#include <begin_vertex>\n' + VERT_BODY);
    shader.fragmentShader = FRAG_HEAD + shader.fragmentShader
      .replace('#include <color_fragment>', FRAG_COLOR)
      .replace('#include <emissivemap_fragment>', FRAG_EMISSIVE);
  };
  return mat;
}

export function makeOpaqueVoxelMaterial(edge = 1): THREE.MeshLambertMaterial {
  const m = new THREE.MeshLambertMaterial({ color: 0xffffff });
  patchVoxelShader(m, edge);
  return m;
}

export function makeGlassVoxelMaterial(): THREE.MeshPhongMaterial {
  const m = new THREE.MeshPhongMaterial({
    color: 0xffffff, transparent: true, opacity: 0.38, shininess: 90,
    specular: new THREE.Color(0.6, 0.65, 0.7), depthWrite: false,
  });
  patchVoxelShader(m, 0.3);
  return m;
}

export function setTint(mat: THREE.Material, amount: number, color?: THREE.Color): void {
  const u = (mat.userData as { vx?: { uTint: { value: number }; uTintColor: { value: THREE.Color } } }).vx;
  if (!u) return;
  u.uTint.value = amount;
  if (color) u.uTintColor.value.copy(color);
}

export function geometryFromMesh(d: {
  positions: Float32Array; normals: Int8Array; colors: Uint8Array; aux: Uint8Array;
  indices: Uint32Array | Uint16Array;
}): THREE.BufferGeometry {
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(d.positions, 3));
  g.setAttribute('normal', new THREE.BufferAttribute(d.normals, 3, true));
  g.setAttribute('vcol', new THREE.BufferAttribute(d.colors, 4, true));
  g.setAttribute('vaux', new THREE.BufferAttribute(d.aux, 2, true));
  g.setIndex(new THREE.BufferAttribute(d.indices, 1));
  return g;
}
