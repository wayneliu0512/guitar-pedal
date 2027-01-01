#pragma once
#include <cmath>
#include "FastMath.h"
// 真空管方程式。電流單位 A、電壓單位 V。
namespace tube {
// 12AX7 / ECC83：Dempwolf & Zölzer, "A Physically-Motivated Triode Model for
// Circuit Simulations", DAFx-11（含格流，對「推爆下一級」的動態很重要）。
struct Triode {
    static constexpr double G=2.242e-3, C=3.40, mu=103.2, gamma=1.26;
    static constexpr double Gg=6.177e-4, Cg=9.901, xi=1.314, Ig0=8.025e-8;
    static constexpr double satV2 = 25.0; // 屏壓趨近 0 V 時讓屏流平滑歸零
    static inline void eval(double vgk, double vpk, double& ig, double& ip,
                            double& gg, double& gpg, double& gpp) noexcept {
        double y, dy;
        fm::softplus(C*(vpk/mu + vgk), y, dy);
        y = y/C + 1e-30;
        const double ik = G*fm::exp(gamma*fm::log(y));
        const double dik = gamma*ik/y*dy;
        double w, dw;
        fm::softplus(Cg*vgk, w, dw);
        w = w/Cg + 1e-30;
        const double igx = Gg*fm::exp(xi*fm::log(w));
        gg = xi*igx/w*dw;
        ig = igx + Ig0;
        const double v = vpk > 0.0 ? vpk : 0.0;
        const double d = 1.0/(v*v + satV2), sat = v*v*d, dsat = 2.0*v*satV2*d*d;
        const double ia = ik - ig;
        ip  = ia*sat;
        gpg = (dik - gg)*sat;
        gpp = dik/mu*sat + ia*dsat;
    }
};
// 一維函數查表（三次 Hermite，值與導數一致，誤差遠小於 Newton 容許值）。
// 三極管的陰極電流只與 v=Vpk/mu+Vgk 有關、格流只與 Vgk 有關，因此可精確降成一維表。
template <int N> struct Table {
    double lo, inv, dx; struct { double y, d; } t[N+1];
    template <class F> Table(double a,double b,F f):lo(a),inv(N/(b-a)),dx((b-a)/N){ for(int i=0;i<=N;i++) f(a+i*dx,t[i].y,t[i].d); }
    inline void get(double x,double&y,double&d) const noexcept {
        double u=(x-lo)*inv; const bool over=u>=N-1e-9;
        u=u>0?(over?N-1e-9:u):0;                       // 下限外視為端點（電流趨近 0）；NaN 亦落在 0
        const int i=(int)u; const double f=u-i, y0=t[i].y, y1=t[i+1].y, m0=t[i].d*dx, m1=t[i+1].d*dx;
        const double c=3*(y1-y0)-2*m0-m1, e=2*(y0-y1)+m0+m1;
        y=y0+f*(m0+f*(c+f*e)); d=(m0+f*(2*c+3*f*e))*inv;
        if(over) y+=(x-(lo+N*dx))*d;                   // 上限外線性延伸
    }
};
struct TriodeTables {
    Table<4096> ik{-12,20,[](double v,double&y,double&d){ double a,b; fm::softplus(Triode::C*v,a,b); a=a/Triode::C+1e-30; y=Triode::G*fm::exp(Triode::gamma*fm::log(a)); d=Triode::gamma*y/a*b; }};
    Table<2048> ig{-4,12,[](double v,double&y,double&d){ double a,b; fm::softplus(Triode::Cg*v,a,b); a=a/Triode::Cg+1e-30; y=Triode::Gg*fm::exp(Triode::xi*fm::log(a)); d=Triode::xi*y/a*b; }};
};
inline const TriodeTables triTab;
template <int N>
inline void triodes(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept {
    for(int t=0;t<N;t++){
        const double vg=p[2*t], vp=p[2*t+1]; double ik,dik,ig,dig;
        triTab.ik.get(vp*(1.0/Triode::mu)+vg,ik,dik); triTab.ig.get(vg,ig,dig); ig+=Triode::Ig0;
        const double v=vp>0?vp:0, d=1.0/(v*v+Triode::satV2), sat=v*v*d, ds=2*v*Triode::satV2*d*d, ia=ik-ig;
        i[2*t]=ig; i[2*t+1]=ia*sat; gg[t]=dig; gpg[t]=(dik-dig)*sat; gpp[t]=dik*(1.0/Triode::mu)*sat+ia*ds;
    }
}
// 12AT7 / ECC81：Koren 三極管模型（Mullard 1969 資料擬合），無法降成一維，故直接計算；
// 格流沿用上面 12AX7 的量測形式。只用在 Fender 倒相級。
struct AT7 {
    static constexpr double mu=77.09, ex=1.077, kg=320.1, kp=231.05, kvb=300.0;
    static inline void eval(double vg,double vpIn,double&ig,double&ip,double&gg,double&gpg,double&gpp) noexcept {
        const double vp=vpIn>1e-3?vpIn:1e-3, q=1.0/std::sqrt(kvb+vp*vp); double y,dy;
        fm::softplus(kp*(1.0/mu+vg*q),y,dy); const double e=vp/kp*y+1e-30;
        ip=2.0/kg*fm::exp(ex*fm::log(e)); const double k=ex*ip/e;
        gpg=k*vp*dy*q; gpp=vpIn>1e-3?k*(y/kp-vp*vp*vg*dy*q*q*q):0.0;
        triTab.ig.get(vg,ig,gg);
    }
};
template <int N> inline void at7s(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept { for(int t=0;t<N;t++) AT7::eval(p[2*t],p[2*t+1],i[2*t],i[2*t+1],gg[t],gpg[t],gpp[t]); }

// ---- 功率管：Koren 五極管／束射管模型  Ip = 2/kg1 · E1^ex · atan(Vp/kvb) ----
struct EL34 { static constexpr double mu=11.0, ex=1.35, kg1=650.0, kg2=4200.0, kp=60.0, kvb=24.0, exs=1.5; };
struct EL84 { static constexpr double mu=21.29, ex=1.240, kg1=401.7, kg2=4500.0, kp=111.04, kvb=17.9, exs=1.240; }; // Mullard
struct V6V6 { static constexpr double mu=10.70, ex=1.310, kg1=1672.0, kg2=4500.0, kp=41.16, kvb=12.7, exs=1.310; }; // GE
struct V6L6 { static constexpr double mu=9.88, ex=1.442, kg1=1686.6, kg2=4500.0, kp=30.98, kvb=19.4, exs=1.442; };  // GE 6L6GC
inline double atanFast(double x) noexcept { // x>=0，誤差 < 2e-6
    const double inv = x > 1.0 ? 1.0/x : x, z = inv*inv;
    const double a = inv*(0.9999993329 + z*(-0.3332985605 + z*(0.1994653599 + z*(-0.1390853351
                   + z*(0.0964200441 + z*(-0.0559098861 + z*(0.0218612288 + z*(-0.0040540580))))))));
    return x > 1.0 ? 1.5707963267948966 - a : a;
}
// 屏流 = Vs^ex · g(Vg/Vs) · atan(Vp/kvb)：g 查表，Vs^ex 每取樣只算一次
template <class T> struct PowerTube {
    Table<4096> g{-1.0,1.0,[](double r,double&y,double&d){ double a,b; fm::softplus(T::kp*(1.0/T::mu+r),a,b); a=a/T::kp+1e-30; y=2.0/T::kg1*fm::exp(T::ex*fm::log(a)); d=T::ex*y/a*b; }};
    Table<1024> ig{-4,12,[](double v,double&y,double&d){ double a,b; fm::softplus(8.0*v,a,b); y=1e-3*a/8.0; d=1e-3*b; }};
    static const PowerTube& tab() { static const PowerTube t; return t; }
    static inline double vsEx(double vs) noexcept { return fm::exp(T::ex*fm::log(vs)); }
    inline void eval(double vg,double vp,double ivs,double vse,double&i1,double&ip,double&gg,double&gpg,double&gpp) const noexcept {
        double b,db; g.get(vg*ivs,b,db); b*=vse; db*=vse*ivs; ig.get(vg,i1,gg);
        const double rt=std::sqrt(vp*vp+64.0), v=0.5*(vp+rt), at=atanFast(v*(1.0/T::kvb)); // 0 V 折點平滑化，幫助收斂
        ip=b*at; gpg=db*at; gpp=b*T::kvb/(T::kvb*T::kvb+v*v)*v/rt;
    }
    static inline double screen(double vg,double vs) noexcept { const double x=vg+vs*(1.0/T::mu); return x<=0.0?0.0:fm::exp(T::exs*fm::log(x))*(1.0/T::kg2); }
};
}
