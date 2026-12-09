#!/usr/bin/env python3
"""Export saved peak sidecars to a static C++ geometry repro; never run physics.

Example:
  python3 scripts/export_peak_repro.py --sat reports/run-peak-sat.json \
      --floor reports/run-peak-floor.json --output reports/run-peak-repro.cpp

The generated source links against the normal Voxics objects and needs
-std=c++20 -ffp-contract=off -Iinclude -Itests. It calls no World constructor,
addBody, or step. Fresh queries use the explicit base margin, not a reconstructed
historical speculative margin. Existing output files are never overwritten.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import sys


def number(value):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError('expected a finite JSON number')
    result = float(value)
    if not math.isfinite(result):
        raise ValueError('nonfinite snapshot number')
    return result


def literal(value):
    """Hexadecimal C++ literals preserve every binary64 bit, including -0."""
    value = number(value)
    result = value.hex()
    if struct.pack('>d', float.fromhex(result)) != struct.pack('>d', value):
        raise ValueError('binary64 round trip failed')
    return result


def integer(value, low, high):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f'expected integer in [{low}, {high}]')
    return value


def vector(value, size):
    if not isinstance(value, list) or len(value) != size:
        raise ValueError(f'expected vector with {size} elements')
    return '{' + ','.join(literal(v) for v in value) + '}'


def read_peak(path, kind):
    raw = path.read_bytes()
    peak = json.loads(raw)
    if peak.get('captured') is not True or peak.get('peak_kind') != kind:
        raise ValueError(f'{path}: missing captured {kind} peak')
    integer(peak['tick'], 0, 2**64 - 1)
    state_hash = peak['state_hash']
    if not isinstance(state_hash, str) or not state_hash.isdecimal() or not 0 <= int(state_hash) < 2**64:
        raise ValueError(f'{path}: state hash must be a uint64 decimal string')
    if number(peak['depth_m']) <= 0:
        raise ValueError(f'{path}: captured peak must have positive depth')
    bodies = peak['bodies']
    if not isinstance(bodies, list) or len(bodies) != 2:
        raise ValueError(f'{path}: expected exactly two bodies')
    ids = [integer(b['id'], 0, 2**32 - 1) for b in bodies]
    if ids != sorted(set(ids)):
        raise ValueError(f'{path}: body IDs must be distinct and ascending')
    kinds = [b['kind'] for b in bodies]
    expected = ['Voxel', 'Voxel'] if kind == 'independent_voxel_sat' else ['InfinitePlane', 'Voxel']
    if sorted(kinds) != sorted(expected):
        raise ValueError(f'{path}: unsupported collider combination {kinds}')
    return peak, hashlib.sha256(raw).hexdigest()


def body_source(name, body):
    lines = [f'Body {name}() {{', '    Body b;']
    if type(body['static']) is not bool or type(body['sleeping']) is not bool:
        raise ValueError('static/sleeping must be booleans')
    voxel = body['kind'] == 'Voxel'
    cells = body['occupied_voxels']
    if body['occupied_voxel_fields'] != ['x', 'y', 'z', 'packed_value']:
        raise ValueError('unsupported occupied voxel schema')
    if voxel:
        dims = body['voxel_dimensions']
        if not isinstance(dims, list) or len(dims) != 3:
            raise ValueError('expected three voxel dimensions')
        dims = [integer(n, 1, 2**31 - 1) for n in dims]
        h = number(body['voxel_size_m'])
        density = number(body['material_1_density_kg_m3'])
        if h <= 0 or density <= 0 or not cells or body['static']:
            raise ValueError('expected a nonempty dynamic voxel body with positive scale/density')
        rows, seen = [], set()
        for cell in cells:
            if not isinstance(cell, list) or len(cell) != 4:
                raise ValueError('expected occupied voxel quadruple')
            for axis in range(3):
                integer(cell[axis], 0, dims[axis] - 1)
            packed = integer(cell[3], 1, 65535)
            if packed & 0x3ff != 1:
                raise ValueError('sidecar stores only material 1 density; other materials unsupported')
            key = tuple(cell[:3])
            if key in seen:
                raise ValueError('duplicate occupied voxel')
            seen.add(key)
            rows.append('{' + ','.join(str(n) for n in cell) + '}')
        materials = '{{0.0},{' + literal(density) + '}}'
        lines += [f'    b.map=BrickMap({{{dims[0]},{dims[1]},{dims[2]}}},{literal(h)},{materials});',
                  f'    constexpr std::array<std::array<int,4>,{len(rows)}> cells{{{{']
        lines += ['        ' + ','.join(rows[i:i+6]) + ',' for i in range(0, len(rows), 6)]
        lines += ['    }};', '    for(const auto& cell:cells)',
                  '        b.map.setVoxel(cell[0],cell[1],cell[2],static_cast<std::uint16_t>(cell[3]));']
    elif cells or not body['static'] or number(body['mass_kg']) != 0 or number(body['inverse_mass']) != 0:
        raise ValueError('infinite plane must be static with empty occupancy and zero mass')
    lines += [f'    b.id={body["id"]}U;', f'    b.kind=BodyKind::{body["kind"]};',
              f'    b.is_static={str(body["static"]).lower()};', f'    b.sleeping={str(body["sleeping"]).lower()};',
              f'    b.sleep_timer={literal(body["sleep_timer_s"])};']
    for field, key, size in [('position', 'position_com', 3), ('orientation', 'orientation_wxyz', 4),
                             ('local_com', 'local_com', 3), ('linear_velocity', 'linear_velocity', 3),
                             ('angular_velocity', 'angular_velocity', 3)]:
        lines.append(f'    b.{field}={vector(body[key], size)};')
    lines += [f'    b.mass={literal(body["mass_kg"])};', f'    b.inv_mass={literal(body["inverse_mass"])};',
              f'    b.inertia_local={{{vector(body["inertia_local"], 9)}}};',
              '    // The inverse tensor was not serialized; derive it, unused by static geometry.',
              '    b.inv_inertia_local=b.is_static?Mat3{}:inverse(b.inertia_local);']
    grid = body['grid_transform']
    lines += [f'    const Transform recorded_grid{{{vector(grid["position"], 3)},{vector(grid["rotation_wxyz"], 4)}}};',
              '    require(sameBits(b.gridTransform(),recorded_grid),"recorded grid transform changed bits");']
    if voxel:
        lines.append('    b.shape=std::make_shared<const CollisionShape>(b.map);')
    lines += ['    return b;', '}']
    return '\n'.join(lines)


CPP = r'''// Generated by scripts/export_peak_repro.py. Binary64 literals are exact.
// Link with Voxics objects; use -std=c++20 -ffp-contract=off -Iinclude -Itests.
// Static geometric reproduction only; impulse cache and surrounding bodies not captured.
// World state hash is provenance, not reconstructed state. No World::step is called.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace voxics;
namespace {
constexpr double depth_tolerance_m=1e-12;
void require(bool ok,const char* message) { if(!ok)throw std::runtime_error(message); }
bool sameBits(double a,double b) { return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b); }
bool sameBits(const Transform& a,const Transform& b) {
    for(int i=0;i<3;++i)if(!sameBits(a.position[i],b.position[i]))return false;
    return sameBits(a.rotation.w,b.rotation.w)&&sameBits(a.rotation.x,b.rotation.x)
        &&sameBits(a.rotation.y,b.rotation.y)&&sameBits(a.rotation.z,b.rotation.z);
}
struct Observation {
    double depth{};
    std::uint64_t primitive_tests{};
    ContactManifold manifold;
    NarrowphaseStats stats;
};
Observation observeSat(const Body& a,const Body& b,double margin) {
    // Exhaustive occupied-cube SAT: no SDF, selected contacts, or AABB fallback.
    // Match oracle source ordering; omit its indexing/culling optimizations.
    auto fa=overlap_oracle_detail::frame(a),fb=overlap_oracle_detail::frame(b);
    if(fa.occupied.size()>fb.occupied.size())std::swap(fa,fb);
    const double ha=fa.body->map.voxelSize(),hb=fb.body->map.voxelSize();
    const overlap_oracle_detail::PairAxes axes(fa.axes,ha,fb.axes,hb);
    Observation out;
    for(IVec3 pa:fa.occupied) {
        const Vec3 ca=fa.grid.apply({(pa.x+.5)*ha,(pa.y+.5)*ha,(pa.z+.5)*ha});
        for(IVec3 pb:fb.occupied) {
            const Vec3 cb=fb.grid.apply({(pb.x+.5)*hb,(pb.y+.5)*hb,(pb.z+.5)*hb});
            const auto overlap=axes.overlap(cb-ca);
            ++out.primitive_tests;
            if(overlap)out.depth=std::max(out.depth,*overlap);
        }
    }
    out.manifold=collide({a.shape.get(),a.gridTransform(),a.is_static},
                         {b.shape.get(),b.gridTransform(),b.is_static},margin,out.stats,margin);
    return out;
}
Observation observeFloor(const Body& a,const Body& b,double margin) {
    const bool plane_a=a.kind==BodyKind::InfinitePlane;
    const Body& plane=plane_a?a:b;
    const Body& voxel=plane_a?b:a;
    const Transform pt=plane.gridTransform(),vt=voxel.gridTransform();
    const double h=voxel.map.voxelSize();
    Observation out;
    // All occupied-cube corners, independent of surface sample extraction.
    for(IVec3 p:voxel.map.solidVoxels())for(int k=0;k<8;++k) {
        const Vec3 corner{(p.x+((k&1)?1:0))*h,(p.y+((k&2)?1:0))*h,(p.z+((k&4)?1:0))*h};
        out.depth=std::max(out.depth,-pt.inverse(vt.apply(corner)).y);
        ++out.primitive_tests;
    }
    out.manifold=collideInfinitePlane({voxel.shape.get(),vt,voxel.is_static},pt,plane_a,margin,out.stats,margin);
    return out;
}
bool report(const char* label,std::uint64_t tick,const char* hash,const char* sidecar_sha256,
            const Body& a,const Body& b,double expected,double margin,const Observation& o,bool floor) {
    double deepest=0;
    require(o.manifold.count<=8,"fresh manifold exceeds eight contacts");
    for(unsigned i=0;i<o.manifold.count;++i) {
        const auto& c=o.manifold.contacts[i];
        require(finite(c.local_a)&&finite(c.local_b)&&finite(c.normal)&&std::isfinite(c.separation),
                "nonfinite fresh contact");
        require(std::abs(lengthSquared(c.normal)-1)<1e-10,"fresh contact normal is not unit length");
        deepest=std::max(deepest,-c.separation);
    }
    const double error=std::abs(o.depth-expected);
    const bool geometry_pass=std::isfinite(o.depth)&&error<=depth_tolerance_m;
    const bool contacts_pass=o.manifold.count>0&&(!floor||std::abs(deepest-o.depth)<=depth_tolerance_m);
    std::cout<<"case="<<label<<" tick="<<tick<<" recorded_world_hash="<<hash
             <<" sidecar_sha256="<<sidecar_sha256<<" body_a="<<a.id<<" body_b="<<b.id
             <<" expected_depth_m="<<expected<<" independent_depth_m="<<o.depth
             <<" depth_error_m="<<error<<" depth_tolerance_m="<<depth_tolerance_m
             <<" independent_primitive_tests="<<o.primitive_tests<<" geometry_pass="<<geometry_pass
             <<" fresh_query_margin_m="<<margin<<" fresh_priority_margin_m="<<margin
             <<" fresh_contacts="<<unsigned(o.manifold.count)<<" raw_candidates="<<o.stats.candidate_contacts
             <<" fresh_deepest_penetration_m="<<deepest<<" contacts_pass="<<contacts_pass
             <<" sdf_queries="<<o.stats.sdf_queries<<" analytic_queries="<<o.stats.analytic_queries
             <<" omitted_normal_groups="<<o.stats.omitted_normal_groups<<'\n';
    for(unsigned i=0;i<o.manifold.count;++i) {
        const auto& c=o.manifold.contacts[i];
        const bool reverse=(c.feature_id&(std::uint64_t{1}<<63))!=0;
        std::cout<<"case="<<label<<" contact="<<i<<" feature_id="<<c.feature_id
                 <<" source_body="<<(reverse?b.id:a.id)<<" kind="<<unsigned(c.kind)
                 <<" separation_m="<<c.separation<<" normal="<<c.normal.x<<','<<c.normal.y<<','<<c.normal.z
                 <<" local_a="<<c.local_a.x<<','<<c.local_a.y<<','<<c.local_a.z
                 <<" local_b="<<c.local_b.x<<','<<c.local_b.y<<','<<c.local_b.z<<'\n';
    }
    return geometry_pass&&contacts_pass;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sat', type=Path)
    parser.add_argument('--floor', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--margin-m', type=float, default=.005,
                        help='explicit static fresh-query and priority margin, default .005 m')
    args = parser.parse_args()
    if not args.sat and not args.floor:
        parser.error('provide --sat and/or --floor')
    if args.output.exists():
        parser.error('output already exists; refusing to overwrite evidence')
    if args.output.suffix != '.cpp':
        parser.error('--output must name a .cpp file')
    try:
        if number(args.margin_m) <= 0:
            raise ValueError('margin must be positive')
        source, calls = [CPP], []
        for label, path, kind in [('sat', args.sat, 'independent_voxel_sat'),
                                  ('floor', args.floor, 'occupied_corner_floor_intrusion')]:
            if path is None:
                continue
            peak, digest = read_peak(path, kind)
            for index, body in enumerate(peak['bodies']):
                source.append(body_source(f'{label}_body_{index}', body))
            calls += [f'        const Body {label}_a={label}_body_0(),{label}_b={label}_body_1();',
                      f'        const auto {label}_result=observe{label.title()}({label}_a,{label}_b,margin);',
                      f'        passed=report("{label}",{peak["tick"]}ULL,{json.dumps(peak["state_hash"])},',
                      f'                      "{digest}",{label}_a,{label}_b,{literal(peak["depth_m"])},',
                      f'                      margin,{label}_result,{str(label == "floor").lower()})&&passed;']
        source += ['} // namespace', 'int main() {', '    try {',
                   f'        constexpr double margin={literal(args.margin_m)};',
                   '        std::cout<<std::boolalpha<<std::setprecision(17);',
                   '        std::cout<<"scope=static_geometric_reproduction world_steps=0 grid_transform_bit_checks=true\\n";',
                   '        std::cout<<"scope_detail=impulse_cache_and_surrounding_bodies_not_captured;_fresh_base_margin_queries_do_not_reconstruct_historical_discovery\\n";',
                   '        bool passed=true;', *calls,
                   '        std::cout<<"reproduction_pass="<<passed<<" gate_qualification=not_evaluated\\n";',
                   '        return passed?0:1;', '    } catch(const std::exception& e) {',
                   '        std::cerr<<"PEAK_REPRO_ERROR: "<<e.what()<<\'\\n\';return 2;', '    }', '}', '']
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open('x') as stream:
            stream.write('\n'.join(source))
    except (ValueError, KeyError, TypeError, OSError) as exc:
        parser.error(str(exc))
    print(f'Generated {args.output}; no engine execution performed.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
