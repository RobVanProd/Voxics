#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace voxics {

struct IVec3 {
    int x{}, y{}, z{};
    constexpr int& operator[](std::size_t i) { return i == 0 ? x : i == 1 ? y : z; }
    constexpr int operator[](std::size_t i) const { return i == 0 ? x : i == 1 ? y : z; }
    constexpr bool operator==(const IVec3&) const = default;
};
constexpr IVec3 operator+(IVec3 a, IVec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
constexpr IVec3 operator-(IVec3 a, IVec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }

struct Vec3 {
    double x{}, y{}, z{};
    constexpr double& operator[](std::size_t i) { return i == 0 ? x : i == 1 ? y : z; }
    constexpr double operator[](std::size_t i) const { return i == 0 ? x : i == 1 ? y : z; }
    constexpr Vec3& operator+=(Vec3 b) { x+=b.x; y+=b.y; z+=b.z; return *this; }
    constexpr Vec3& operator-=(Vec3 b) { x-=b.x; y-=b.y; z-=b.z; return *this; }
    constexpr Vec3& operator*=(double s) { x*=s; y*=s; z*=s; return *this; }
    constexpr Vec3& operator/=(double s) { return *this *= 1.0/s; }
    constexpr bool operator==(const Vec3&) const = default;
};
constexpr Vec3 operator+(Vec3 a,Vec3 b) { return a+=b; }
constexpr Vec3 operator-(Vec3 a,Vec3 b) { return a-=b; }
constexpr Vec3 operator-(Vec3 a) { return {-a.x,-a.y,-a.z}; }
constexpr Vec3 operator*(Vec3 a,double s) { return a*=s; }
constexpr Vec3 operator*(double s,Vec3 a) { return a*=s; }
constexpr Vec3 operator/(Vec3 a,double s) { return a/=s; }
constexpr double dot(Vec3 a,Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
constexpr Vec3 cross(Vec3 a,Vec3 b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
constexpr double lengthSquared(Vec3 a) { return dot(a,a); }
constexpr double norm2(Vec3 a) { return dot(a,a); }
inline double length(Vec3 a) { return std::sqrt(dot(a,a)); }
inline double norm(Vec3 a) { return length(a); }
inline bool finite(Vec3 a) { return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z); }
inline Vec3 normalized(Vec3 a) {
    const double n=length(a);
    if (!(n>0.0)||!std::isfinite(n)) throw std::domain_error("cannot normalize zero/nonfinite vector");
    return a/n;
}
inline Vec3 min(Vec3 a,Vec3 b) { return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)}; }
inline Vec3 max(Vec3 a,Vec3 b) { return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)}; }
inline Vec3 abs(Vec3 a) { return {std::abs(a.x),std::abs(a.y),std::abs(a.z)}; }

struct Mat3 {
    std::array<double,9> a{};
    constexpr double& operator()(std::size_t r,std::size_t c) { return a[3*r+c]; }
    constexpr double operator()(std::size_t r,std::size_t c) const { return a[3*r+c]; }
    static constexpr Mat3 identity() { return {{1,0,0,0,1,0,0,0,1}}; }
    static constexpr Mat3 zero() { return {}; }
    constexpr Mat3& operator+=(const Mat3& b) { for(std::size_t i=0;i<9;++i)a[i]+=b.a[i]; return *this; }
    constexpr Mat3& operator-=(const Mat3& b) { for(std::size_t i=0;i<9;++i)a[i]-=b.a[i]; return *this; }
    constexpr bool operator==(const Mat3&) const = default;
};
constexpr Mat3 operator+(Mat3 a,const Mat3& b) { return a+=b; }
constexpr Mat3 operator-(Mat3 a,const Mat3& b) { return a-=b; }
constexpr Mat3 operator*(Mat3 a,double s) { for(double& v:a.a)v*=s; return a; }
constexpr Mat3 operator*(double s,Mat3 a) { return a*s; }
constexpr Mat3 operator/(Mat3 a,double s) { return a*(1.0/s); }
constexpr Vec3 operator*(const Mat3& m,Vec3 v) {
    return {m(0,0)*v.x+m(0,1)*v.y+m(0,2)*v.z,
            m(1,0)*v.x+m(1,1)*v.y+m(1,2)*v.z,
            m(2,0)*v.x+m(2,1)*v.y+m(2,2)*v.z};
}
constexpr Mat3 operator*(const Mat3& a,const Mat3& b) {
    Mat3 c;
    for(std::size_t r=0;r<3;++r)for(std::size_t col=0;col<3;++col)
        for(std::size_t k=0;k<3;++k)c(r,col)+=a(r,k)*b(k,col);
    return c;
}
constexpr Mat3 transpose(const Mat3& m) {
    Mat3 r; for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j)r(i,j)=m(j,i); return r;
}
constexpr Mat3 outer(Vec3 a,Vec3 b) {
    Mat3 r; for(std::size_t i=0;i<3;++i)for(std::size_t j=0;j<3;++j)r(i,j)=a[i]*b[j]; return r;
}
constexpr double trace(const Mat3& m) { return m(0,0)+m(1,1)+m(2,2); }
constexpr double determinant(const Mat3& m) {
    return m(0,0)*(m(1,1)*m(2,2)-m(1,2)*m(2,1))
          -m(0,1)*(m(1,0)*m(2,2)-m(1,2)*m(2,0))
          +m(0,2)*(m(1,0)*m(2,1)-m(1,1)*m(2,0));
}
inline Mat3 inverse(const Mat3& m) {
    const double d=determinant(m);
    if(d==0.0||!std::isfinite(d)) throw std::domain_error("singular/nonfinite matrix");
    Mat3 r{{m(1,1)*m(2,2)-m(1,2)*m(2,1),m(0,2)*m(2,1)-m(0,1)*m(2,2),m(0,1)*m(1,2)-m(0,2)*m(1,1),
            m(1,2)*m(2,0)-m(1,0)*m(2,2),m(0,0)*m(2,2)-m(0,2)*m(2,0),m(0,2)*m(1,0)-m(0,0)*m(1,2),
            m(1,0)*m(2,1)-m(1,1)*m(2,0),m(0,1)*m(2,0)-m(0,0)*m(2,1),m(0,0)*m(1,1)-m(0,1)*m(1,0)}};
    return r/d;
}
inline bool finite(const Mat3& m) { for(double v:m.a)if(!std::isfinite(v))return false; return true; }

struct Quat {
    double w{1},x{},y{},z{};
    constexpr bool operator==(const Quat&) const = default;
};
constexpr Quat conjugate(Quat q) { return {q.w,-q.x,-q.y,-q.z}; }
constexpr Quat operator*(Quat a,Quat b) {
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
            a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
inline Quat normalized(Quat q) {
    double n=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
    if(!(n>0.0)||!std::isfinite(n))throw std::domain_error("zero/nonfinite quaternion");
    return {q.w/n,q.x/n,q.y/n,q.z/n};
}
inline Vec3 rotate(Quat q,Vec3 v) {
    const Vec3 u{q.x,q.y,q.z}; const Vec3 t=2.0*cross(u,v); return v+q.w*t+cross(u,t);
}
inline Vec3 inverseRotate(Quat q,Vec3 v) { return rotate(conjugate(q),v); }
inline Mat3 rotationMatrix(Quat q) {
    const Vec3 x=rotate(q,{1,0,0}),y=rotate(q,{0,1,0}),z=rotate(q,{0,0,1});
    return {{x.x,y.x,z.x,x.y,y.y,z.y,x.z,y.z,z.z}};
}
inline Quat axisAngle(Vec3 axis,double radians) {
    axis=normalized(axis); const double s=std::sin(radians*0.5);
    return {std::cos(radians*0.5),axis.x*s,axis.y*s,axis.z*s};
}
inline Quat integrateRotation(Quat q,Vec3 world_angle) {
    const double a=length(world_angle);
    if(a<1e-12)return normalized(Quat{1,world_angle.x*0.5,world_angle.y*0.5,world_angle.z*0.5}*q);
    const double s=std::sin(a*0.5)/a;
    return normalized(Quat{std::cos(a*0.5),world_angle.x*s,world_angle.y*s,world_angle.z*s}*q);
}
inline Quat integrateOrientation(Quat q,Vec3 omega,double dt) { return integrateRotation(q,omega*dt); }
inline bool finite(Quat q) { return std::isfinite(q.w)&&std::isfinite(q.x)&&std::isfinite(q.y)&&std::isfinite(q.z); }

struct Transform {
    Vec3 position{};
    Quat rotation{};
    Vec3 apply(Vec3 local) const { return position+rotate(rotation,local); }
    Vec3 inverse(Vec3 world) const { return inverseRotate(rotation,world-position); }
};
struct Aabb {
    Vec3 min{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity(),std::numeric_limits<double>::infinity()};
    Vec3 max{-std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()};
    void include(Vec3 p) { min=voxics::min(min,p); max=voxics::max(max,p); }
    Aabb expanded(double d) const { return {min-Vec3{d,d,d},max+Vec3{d,d,d}}; }
    bool overlaps(const Aabb& b) const {
        return min.x<=b.max.x&&max.x>=b.min.x&&min.y<=b.max.y&&max.y>=b.min.y&&min.z<=b.max.z&&max.z>=b.min.z;
    }
    bool contains(Vec3 p) const { return p.x>=min.x&&p.x<=max.x&&p.y>=min.y&&p.y<=max.y&&p.z>=min.z&&p.z<=max.z; }
};
inline Aabb transformed(const Aabb& b,const Transform& t) {
    Aabb out; for(int i=0;i<8;++i)out.include(t.apply({(i&1)?b.max.x:b.min.x,(i&2)?b.max.y:b.min.y,(i&4)?b.max.z:b.min.z})); return out;
}

} // namespace voxics
