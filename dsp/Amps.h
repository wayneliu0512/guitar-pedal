#pragma once
// 各款音箱的電路級模型。每款 = 前級類別 + 後級類別，由 AmpT 組成整機（含電源下垂）。
// 共同規則：前級最後一個節點以電壓源方式驅動後級，音色網路在兩邊都保留，負載效應才正確。
//
// Marshall JCM800 2203：元件編號（R1、C1…）對應 Marshall 原廠線路圖 2203 STD（1988-05 前級 / 1988-12 後級）。
#include "Nodal.h"
#include "Tubes.h"
#include <memory>
namespace amp {
static constexpr double tolV=4e-3; // Newton 收斂步長（等效柵壓 V）；誤差為其平方級，約 -90 dB
struct Knobs { double gain=.6, bass=.5, mid=.6, treble=.6, master=.35, presence=.5; }; // 0..1
inline double logPot(double x){ return (std::pow(81.0,x)-1.0)/80.0; }   // A 型：中點 10%
inline double lim(double x){ return std::min(0.9995,std::max(0.0005,x)); }

// 三極管 + 極間電容。埠順序固定為 (柵-陰)、(屏-陰)
template<class N> void triode(N&c,int g,int p,int k){ c.C(g,p,2.4e-12); c.C(g,k,2.3e-12); c.port(g,k); c.port(p,k); }
// 陰極隨耦：柵極直接接前一級屏極
template<class N> void follower(N&c,int g,int b,int k){ c.C(g,b,2.4e-12); c.port(g,k); c.port(b,k); }

// ======================== Marshall JCM800 2203 ========================
// ---- 前級：V1A → Gain → V1B(冷偏壓削波) → V2A → V2B(陰極隨耦) + 音色網路負載 ----
class Pre2203 {
public:
    Nodal<32,17,3,8,1> c; // u = {輸入, V1 B+, V2 B+}
    int rGainT,rGainB,rTrT,rTrB,rBass,rMidT,rMidB;
    Pre2203(){
        int in=c.node(), b1=c.node(), b2=c.node(); c.V(in,0); c.V(b1,1); c.V(b2,2);
        // V1A：R3 68k、R4 100k、R1 2k7、C1 .68u、C2 100p（屏-陰極）
        int g1=c.node(),p1=c.node(),k1=c.node();
        c.R(in,g1,68e3); c.R(b1,p1,100e3); c.R(k1,0,2.7e3); c.C(k1,0,.68e-6); c.C(p1,k1,100e-12); triode(c,g1,p1,k1);
        // C3 .022u → R5 470k || C4 470p → VR1 1M(A)，C5 1n 跨接高端與滑臂；滑臂直接進 V1B 柵極
        int a0=c.node(), gt=c.node(), g2=c.node(),p2=c.node(),k2=c.node();
        c.C(p1,a0,22e-9); c.R(a0,gt,470e3); c.C(a0,gt,470e-12);
        rGainT=c.R(gt,g2,5e5); rGainB=c.R(g2,0,5e5); c.C(gt,g2,1e-9);
        // V1B：R7 100k、R6 10k 無旁路（冷偏壓削波級）
        c.R(b1,p2,100e3); c.R(k2,0,10e3); triode(c,g2,p2,k2);
        // → V2A
        int a=c.node(), g3=c.node(),p3=c.node(),k3=c.node();
        c.C(p2,a,22e-9); c.R(a,g3,470e3); c.C(a,g3,470e-12); c.R(g3,0,470e3);
        c.R(b2,p3,100e3); c.R(k3,0,820); triode(c,g3,p3,k3);
        // V2B 陰極隨耦（柵極直接接 V2A 屏極）
        int k4=c.node(); c.R(k4,0,100e3); follower(c,p3,b2,k4);
        tone(c,k4,rTrT,rTrB,rBass,rMidT,rMidB,nullptr);
        c.out(k4);
    }
    template<class N> static int tone(N& c,int in,int&tt,int&tb,int&bs,int&mt,int&mb,int* wiper){
        int s=c.node(), top=c.node(), w=c.node(), b=c.node(), m=c.node(), mw=c.node();
        c.R(in,s,33e3); c.C(in,top,470e-12);
        tt=c.R(top,w,110e3); tb=c.R(w,b,110e3);          // Treble 220k(B)
        c.C(s,b,22e-9); bs=c.R(b,m,5e5);                 // Bass 1M(A)
        mt=c.R(m,mw,11e3); mb=c.R(mw,0,11e3); c.C(s,mw,22e-9); // Middle 22k(B)
        if(wiper) *wiper=w; else c.R(w,0,1e6);
        return w;
    }
    template<class N> static void setTone(N& c,const Knobs&k,int tt,int tb,int bs,int mt,int mb){
        double t=lim(k.treble), m=lim(k.mid);
        c.Rs[tt].r=220e3*(1-t); c.Rs[tb].r=220e3*t; c.Rs[bs].r=1e6*lim(logPot(k.bass));
        c.Rs[mt].r=22e3*(1-m); c.Rs[mb].r=22e3*m;
    }
    void set(const Knobs& k){
        double g=lim(logPot(k.gain)); c.Rs[rGainT].r=1e6*(1-g); c.Rs[rGainB].r=1e6*g;
        setTone(c,k,rTrT,rTrB,rBass,rMidT,rMidB);
    }
    static inline void dev(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept {
        tube::triodes<4>(p,i,gg,gpg,gpp);
    }
    void supplies(double*u,const double*r) const { u[1]=r[1]; u[2]=r[0]; }
    void loads(double*i) const { i[0]+=c.cur[5]+c.cur[6]+c.cur[7]; i[1]+=c.cur[1]+c.cur[3]; }
    int step(const double*u,double&y) noexcept { return c.step(u,&y,dev,16,tolV); }
};


// ---- 共用後級：倒相屏極 → 功率管 → 輸出變壓器 → 喇叭阻抗（皆折算到半邊初級） ----
struct Speaker { double Re,L1,R1,L2,R2,Rr,Lr,Cr; };   // 以實際阻抗為單位；Rr/Lr/Cr 為低頻共振
constexpr Speaker closed4x12_16{12.5,.35e-3,80,1.1e-3,30,65,29e-3,72e-6};      // 封閉 4x12，共振約 110 Hz
constexpr Speaker open2x12_16{12.5,.35e-3,80,1.0e-3,28,75,44e-3,90e-6};        // 半開放 2x12 Alnico，約 80 Hz
constexpr Speaker open1x12_8{6.5,.18e-3,40,.45e-3,14,38,18e-3,140e-6};         // 開放 1x12，約 100 Hz

// Spec 需提供：Tube、perSide、Zpp、Zspk、spk、Cc、Rleak、Rstop、Rscr(每支)、fixed bias / Rk,Ck、
// NS、front(c,src,bp,drv…)：建出倒相級並回傳 {p1,p2,fb}，以及 set()
template <class Sp>
class Power {
public:
    using Tb=tube::PowerTube<typename Sp::Tube>;
    static constexpr double n2=Sp::Zpp/4/Sp::Zspk;
    Nodal<56,Sp::NS,5,8,1> c;            // u = {前級輸出, B+ - Vk, 倒相 B+, 偏壓, Vk}
    Sp sp; double vs[2]{}, vk=0; const Tb& tb=Tb::tab();
    Power(){
        int in=c.node(),bp=c.node(),bm=c.node(),bi=c.node(),bias=c.node(),kk=c.node();
        c.V(in,0); c.V(bp,1,1); c.V(bm,1,-1); c.V(bi,2); c.V(bias,3); c.V(kk,4);
        int p1,p2,fb; sp.front(c,in,bi,p1,p2,fb);
        int la=c.node(),lb=c.node(),ga=c.node(),gb=c.node();
        c.C(p1,la,Sp::Cc); c.C(p2,lb,Sp::Cc); c.R(la,bias,Sp::Rleak); c.R(lb,bias,Sp::Rleak);
        sp.grids(c,la,lb);
        c.R(la,ga,Sp::Rstop/Sp::perSide); c.R(lb,gb,Sp::Rstop/Sp::perSide);
        int v=c.node(), x=c.node(), s=c.node();
        c.C(ga,v,1e-12*Sp::perSide); c.C(gb,0,15e-12*Sp::perSide); c.C(ga,0,15e-12*Sp::perSide);
        c.C(v,0,4e-9*1700/Sp::Zpp); c.R(v,0,3.75e3*Sp::Zpp/1700); c.R(v,x,18*Sp::Zpp/1700);   // 繞組電容、鐵損、銅損
        constexpr Speaker q=Sp::spk; int a=c.node(), b=c.node(), d=c.node();
        c.R(s,a,q.Re*n2); c.R(a,b,q.R1*n2); c.R(b,d,q.R2*n2); c.R(d,0,q.Rr*n2); c.C(d,0,q.Cr/n2);
        if(Sp::Rfb>0){ int tap=c.node(); c.E(tap,s,Sp::tap/std::sqrt(n2)); c.R(tap,fb,Sp::Rfb); }   // 負回授
        c.L(v,0,5.0*Sp::Zpp/1700); c.L(x,s,2.5e-3*Sp::Zpp/1700); c.L(a,b,q.L1*n2); c.L(b,d,q.L2*n2); c.L(d,0,q.Lr*n2);
        c.port(ga,kk); c.port(v,bm); c.port(gb,kk); c.port(bp,v);
        c.out(s);
        c.gridStep=10.0; c.gridKnee=-5.0; for(int i:{4,6}){ c.wt[i]=.05; c.wt[i+1]=.01; }   // 功率管曲線平緩得多
    }
    void set(const Knobs& k){ sp.set(c,k); }
    int step(const double*u,double&y) noexcept {
        double iv[2],ve[2]; for(int s=0;s<2;s++){ iv[s]=1.0/(vs[s]-vk); ve[s]=Tb::vsEx(vs[s]-vk); }
        const Tb& T=tb;
        auto dev=[&iv,&ve,&T](const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept {
            if constexpr(Sp::piAT7) tube::at7s<2>(p,i,gg,gpg,gpp); else tube::triodes<2>(p,i,gg,gpg,gpp);
            constexpr double m=Sp::perSide;
            for(int t=0;t<2;t++){ int j=t+2; double a,b,g1,g2,g3; T.eval(p[2*j],p[2*j+1],iv[t],ve[t],a,b,g1,g2,g3);
                i[2*j]=m*a; i[2*j+1]=m*b; gg[j]=m*g1; gpg[j]=m*g2; gpp[j]=m*g3; }
        };
        const int it=c.step(u,&y,dev,20,tolV); y*=iScale; return it;
    }
    double plateCurrent() const { return c.cur[5]+c.cur[7]; }
    double screenCurrent(int t) const { return Sp::perSide*Tb::screen(c.p[4+2*t],vs[t]-vk); }
    const double iScale=1.0/std::sqrt(n2);
};
// 長尾倒相（Marshall / Fender / Mesa 共用）；src 為已耦合電容的輸入端
template<class N> void longTail(N&c,int g1,int bi,double R1,double R2,double Rk,double Rt,double Cg,int&p1,int&p2,int&fb){
    int g2=c.node(),k=c.node(),t=c.node(); p1=c.node(); p2=c.node(); fb=c.node();
    c.R(g1,t,1e6); c.R(g2,t,1e6); c.R(k,t,Rk); c.R(t,fb,Rt); c.C(g2,fb,Cg);
    c.R(bi,p1,R1); c.R(bi,p2,R2); triode(c,g1,p1,k); triode(c,g2,p2,k);
}
struct Pow2203 {
    using Tube=tube::EL34; static constexpr int perSide=2, NS=21+2; static constexpr bool piAT7=false;
    static constexpr double Zpp=1700,Zspk=16,Cc=22e-9,Rleak=220e3,Rstop=5.6e3,Rscr=1000,Rfb=100e3,tap=.5; // 回授取 4Ω 端
    static constexpr double Bias=-44,Rk=0,Ck=0; static constexpr Speaker spk=closed4x12_16;
    int tt,tb,bs,mt,mb,r1,r2,rp;
    template<class N> void front(N&c,int in,int bi,int&p1,int&p2,int&fb){
        int w; Pre2203::tone(c,in,tt,tb,bs,mt,mb,&w);
        int mw=c.node(), g1=c.node(); r1=c.R(w,mw,5e5); r2=c.R(mw,0,5e5); c.C(mw,g1,22e-9);       // Master 1M(A)
        longTail(c,g1,bi,82e3,100e3,470,10e3,.1e-6,p1,p2,fb);
        int pr=c.node(); c.R(fb,0,4.7e3); c.C(fb,pr,.1e-6); rp=c.R(pr,0,11e3);                    // Presence 22k
    }
    template<class N> void grids(N&c,int la,int lb){ c.C(la,lb,47e-12); }
    template<class N> void set(N&c,const Knobs&k){ Pre2203::setTone(c,k,tt,tb,bs,mt,mb);
        const double m=lim(logPot(k.master)); c.Rs[r1].r=1e6*(1-m); c.Rs[r2].r=1e6*m; c.Rs[rp].r=22e3*std::max(0.002,1.0-k.presence); }
};

// ======================== Fender Deluxe Reverb AB763（Vibrato 聲道；殘響與顫音關閉） ========================
class PreDeluxe {
public:
    Nodal<32,16,3,6,1> c; int tt,tb,bs,v1,v2;
    PreDeluxe(){
        int in=c.node(),b=c.node(),b2=c.node(); c.V(in,0); c.V(b,1); c.V(b2,2); c.R(b2,0,1e6);
        int g1=c.node(),p1=c.node(),k1=c.node(); c.R(in,g1,34e3); c.R(b,p1,100e3); c.R(k1,0,1.5e3); c.C(k1,0,25e-6); triode(c,g1,p1,k1);
        // 音色網路：250p / 100k 斜率 / .1 / .047 / 中頻固定 6.8k
        int s=c.node(),t=c.node(),w=c.node(),q=c.node(),m=c.node(),g2=c.node(),p2=c.node(),k2=c.node();
        c.C(p1,t,250e-12); c.R(p1,s,100e3); tt=c.R(t,w,1e5); tb=c.R(w,q,1e5); c.C(s,q,.1e-6); bs=c.R(q,m,1e5); c.C(s,m,.047e-6); c.R(m,0,6.8e3);
        v1=c.R(w,g2,5e5); v2=c.R(g2,0,5e5); c.C(w,g2,47e-12);                                     // Volume 1M(A) + 47p
        // V2B、V4B 的 820Ω 陰極電阻與另一支三極管共用，直流上等效 1640Ω
        c.R(b,p2,100e3); c.R(k2,0,1640); c.C(k2,0,25e-6); triode(c,g2,p2,k2);
        int a=c.node(),g3=c.node(),p3=c.node(),k3=c.node(),x=c.node();
        c.C(p2,a,.02e-6); c.R(a,g3,3.3e6); c.C(a,g3,10e-12); c.R(g3,0,220e3); c.R(g3,0,470e3);     // 殘響混合網路
        c.R(b,p3,100e3); c.R(k3,0,1640); c.C(k3,0,25e-6); triode(c,g3,p3,k3);
        c.C(p3,x,.1e-6); c.R(x,0,50e3); c.R(x,0,440e3);                                          // 顫音深度電位器 50k + 混音電阻負載
        c.out(x);
    }
    void set(const Knobs&k){ const double t=lim(logPot(k.treble)),v=lim(logPot(k.gain)); c.Rs[tt].r=250e3*(1-t); c.Rs[tb].r=250e3*t; c.Rs[bs].r=250e3*lim(logPot(k.bass)); c.Rs[v1].r=1e6*(1-v); c.Rs[v2].r=1e6*v; }
    static inline void dev(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept { tube::triodes<3>(p,i,gg,gpg,gpp); }
    void supplies(double*u,const double*r) const { u[1]=r[1]; u[2]=0; }
    void loads(double*i) const { i[1]+=c.cur[1]+c.cur[3]+c.cur[5]; }
    int step(const double*u,double&y) noexcept { return c.step(u,&y,dev,16,tolV); }
};
struct PowDeluxe {
    using Tube=tube::V6V6; static constexpr int perSide=1, NS=18; static constexpr bool piAT7=true;
    static constexpr double Zpp=6600,Zspk=8,Cc=.1e-6,Rleak=220e3,Rstop=1.5e3,Rscr=470,Rfb=820,tap=1;
    static constexpr double Bias=-35,Rk=0,Ck=0; static constexpr Speaker spk=open1x12_8;
    template<class N> void front(N&c,int in,int bi,int&p1,int&p2,int&fb){
        int m=c.node(), g1=c.node(); c.R(in,m,220e3); c.R(m,0,260e3); c.C(m,g1,.001e-6);           // 另一聲道的 220k 混音電阻（加屏極阻抗）
        longTail(c,g1,bi,82e3,100e3,470,22e3,.1e-6,p1,p2,fb); c.R(fb,0,47); }
    template<class N> void grids(N&,int,int){}
    template<class N> void set(N&,const Knobs&){}
};

// ======================== Vox AC30/6 Top Boost（JMI OS/065 + OS/010） ========================
class PreAC30 {
public:
    Nodal<32,12,3,6,1> c; int tt,tb,b1,b2,v1,v2;
    PreAC30(){
        int in=c.node(),h1=c.node(),h2=c.node(); c.V(in,0); c.V(h1,1); c.V(h2,2);
        int g1=c.node(),p1=c.node(),k1=c.node(); c.R(in,g1,34e3); c.R(h1,p1,220e3); c.R(k1,0,3e3); c.C(k1,0,25e-6); triode(c,g1,p1,k1); // 1.5k 與 Normal 聲道共用
        int a=c.node(),g2=c.node(),p2=c.node(),k2=c.node();
        c.C(p1,a,500e-12); v1=c.R(a,g2,2.5e5); v2=c.R(g2,0,2.5e5); c.C(a,g2,100e-12);             // Volume 500k(A) + 100p
        c.R(h2,p2,100e3); c.R(k2,0,1.5e3); c.C(k2,0,25e-6); triode(c,g2,p2,k2);
        int k3=c.node(); c.R(k3,0,56e3); follower(c,p2,h2,k3);
        tone(c,k3,tt,tb,b1,b2,nullptr); c.out(k3);
    }
    // 50p / 100k 斜率 / .022 / .022；Bass 1M(A) 的滑臂接第二顆 .022 與 10k
    template<class N> static void tone(N&c,int in,int&tt,int&tb,int&b1,int&b2,int*wiper){
        int s=c.node(),t=c.node(),w=c.node(),q=c.node(),m=c.node();
        c.C(in,t,50e-12); c.R(in,s,100e3); tt=c.R(t,w,5e5); tb=c.R(w,q,5e5); c.C(s,q,22e-9); c.C(s,m,22e-9); b1=c.R(q,m,5e5); b2=c.R(m,0,5e5); c.R(m,0,10e3);
        if(wiper) *wiper=w; else c.R(w,0,440e3); }
    template<class N> static void setTone(N&c,const Knobs&k,int tt,int tb,int b1,int b2){ const double t=lim(logPot(k.treble)),b=lim(logPot(k.bass)); c.Rs[tt].r=1e6*(1-t); c.Rs[tb].r=1e6*t; c.Rs[b1].r=1e6*b; c.Rs[b2].r=1e6*(1-b); }
    void set(const Knobs&k){ const double v=lim(logPot(k.gain)); c.Rs[v1].r=500e3*(1-v); c.Rs[v2].r=500e3*v; setTone(c,k,tt,tb,b1,b2); }
    static inline void dev(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept { tube::triodes<3>(p,i,gg,gpg,gpp); }
    void supplies(double*u,const double*r) const { u[1]=r[1]; u[2]=r[2]; }
    void loads(double*i) const { i[1]+=c.cur[1]; i[2]+=c.cur[3]+c.cur[4]+c.cur[5]; }
    int step(const double*u,double&y) noexcept { return c.step(u,&y,dev,16,tolV); }
};
struct PowAC30 {   // 無負回授、陰極自給偏壓
    using Tube=tube::EL84; static constexpr int perSide=2, NS=22; static constexpr bool piAT7=false;
    static constexpr double Zpp=4000,Zspk=16,Cc=.15e-6,Rleak=220e3,Rstop=1.5e3,Rscr=100,Rfb=0,tap=0;
    static constexpr double Bias=0,Rk=50,Ck=250e-6; static constexpr Speaker spk=open2x12_16;
    int tt,tb,b1,b2,cut;
    template<class N> void front(N&c,int in,int bi,int&p1,int&p2,int&fb){
        int w; PreAC30::tone(c,in,tt,tb,b1,b2,&w); int m=c.node(),g1=c.node(); c.R(w,m,220e3); c.R(m,0,220e3); c.C(m,g1,.047e-6);
        longTail(c,g1,bi,100e3,100e3,1.2e3,47e3,.047e-6,p1,p2,fb); c.R(fb,0,1.0); }
    template<class N> void grids(N&c,int la,int lb){ int q=c.node(); cut=c.R(la,q,125e3); c.C(q,lb,4.7e-9); }    // Cut 250k(A) + .0047
    template<class N> void set(N&c,const Knobs&k){ PreAC30::setTone(c,k,tt,tb,b1,b2); c.Rs[cut].r=250e3*lim(logPot(1-k.presence)); }
};

// ======================== Mesa/Boogie Dual Rectifier（兩聲道版，Red 聲道 Modern：無負回授） ========================
class PreRecto {
public:
    Nodal<48,23,4,10,1> c; int gT,gB,tt,tb,bs,mt,mb,pr; 
    PreRecto(){
        int in=c.node(),e=c.node(),d=c.node(),f=c.node(); c.V(in,0); c.V(e,1); c.V(d,2); c.V(f,3);
        int g1=c.node(),p1=c.node(),k1=c.node(); c.R(in,g1,1e3); c.R(e,p1,220e3); c.R(k1,0,1.8e3); c.C(k1,0,1e-6); triode(c,g1,p1,k1);
        int a=c.node(),q=c.node(),w=c.node(),g2=c.node(),p2=c.node(),k2=c.node();
        c.C(p1,a,20e-9); c.R(a,0,2.2e6); c.R(a,q,680e3*2.2e6/(680e3+2.2e6)); c.C(a,q,2.082e-9);   // 680k||2n 與 2M2||82p 並聯
        gT=c.R(q,w,5e5); gB=c.R(w,0,5e5); c.C(q,w,1e-9); c.R(w,g2,470e3); c.C(g2,0,20e-12);        // Gain 1M(A) + 1n
        c.R(d,p2,100e3); c.R(k2,0,1.8e3); c.C(k2,0,1e-6); triode(c,g2,p2,k2);
        int b=c.node(),g3=c.node(),p3=c.node(),k3=c.node(); c.C(p2,b,20e-9); c.R(b,g3,470e3); c.R(g3,0,1e6);
        c.R(d,p3,100e3); c.C(d,p3,1e-9); c.R(k3,0,39e3); triode(c,g3,p3,k3);                      // 39k 冷偏壓削波級
        int h=c.node(),g4=c.node(),p4=c.node(),k4=c.node(); c.C(p3,h,20e-9); c.R(h,0,330e3); c.R(h,g4,220e3);
        c.R(f,p4,220e3); c.R(k4,0,1.8e3); c.C(k4,0,1e-6); triode(c,g4,p4,k4);
        int k5=c.node(); c.R(k5,0,100e3); follower(c,p4,f,k5); tone(c,k5,tt,tb,bs,mt,mb,pr,nullptr); c.out(k5);
    }
    template<class N> static void tone(N&c,int in,int&tt,int&tb,int&bs,int&mt,int&mb,int&pr,int*wiper){
        int s=c.node(),t=c.node(),w=c.node(),b=c.node(),m=c.node(),mw=c.node(),r=c.node(),r2=c.node();
        c.C(in,t,680e-12); c.R(in,s,47e3); tt=c.R(t,w,110e3); tb=c.R(w,b,110e3); c.C(s,b,20e-9); bs=c.R(b,m,5e5); mt=c.R(m,mw,12e3); mb=c.R(mw,0,12e3); c.C(s,mw,20e-9);
        c.R(w,r,22e3); c.C(r,r2,3e-9); pr=c.R(r2,0,12e3);                                        // Presence 25k（前級衰減式）
        if(wiper) *wiper=w; else c.R(w,0,1e6); }
    template<class N> static void setTone(N&c,const Knobs&k,int tt,int tb,int bs,int mt,int mb,int pr){ const double t=lim(k.treble),m=lim(k.mid);
        c.Rs[tt].r=220e3*(1-t); c.Rs[tb].r=220e3*t; c.Rs[bs].r=1e6*lim(logPot(k.bass)); c.Rs[mt].r=25e3*(1-m); c.Rs[mb].r=25e3*m; c.Rs[pr].r=25e3*lim(k.presence); }
    void set(const Knobs&k){ const double g=lim(logPot(k.gain)); c.Rs[gT].r=1e6*(1-g); c.Rs[gB].r=1e6*g; setTone(c,k,tt,tb,bs,mt,mb,pr); }
    static inline void dev(const double* p,double* i,double* gg,double* gpg,double* gpp) noexcept { tube::triodes<5>(p,i,gg,gpg,gpp); }
    void supplies(double*u,const double*r) const { u[1]=r[2]; u[2]=r[1]; u[3]=r[0]; }
    void loads(double*i) const { i[0]+=c.cur[7]+c.cur[8]+c.cur[9]; i[1]+=c.cur[3]+c.cur[5]; i[2]+=c.cur[1]; }
    int step(const double*u,double&y) noexcept { return c.step(u,&y,dev,16,tolV); }
};
struct PowRecto {
    using Tube=tube::V6L6; static constexpr int perSide=2, NS=25; static constexpr bool piAT7=false;
    static constexpr double Zpp=1900,Zspk=16,Cc=47e-9,Rleak=220e3,Rstop=1.5e3,Rscr=1000,Rfb=0,tap=0;
    static constexpr double Bias=-51,Rk=0,Ck=0; static constexpr Speaker spk=closed4x12_16;
    int tt,tb,bs,mt,mb,pr,r1,r2;
    template<class N> void front(N&c,int in,int bi,int&p1,int&p2,int&fb){
        int w; PreRecto::tone(c,in,tt,tb,bs,mt,mb,pr,&w); int mw=c.node(),g1=c.node(); r1=c.R(w,mw,5e5); r2=c.R(mw,0,5e5); c.R(mw,0,1e6); c.C(mw,g1,20e-9);
        longTail(c,g1,bi,82e3,90e3,470,10e3,.1e-6,p1,p2,fb); c.R(fb,0,4.7e3); c.C(p1,bi,120e-12); c.C(p2,bi,120e-12); c.C(p1,p2,75e-12); }
    template<class N> void grids(N&,int,int){}
    template<class N> void set(N&c,const Knobs&k){ PreRecto::setTone(c,k,tt,tb,bs,mt,mb,pr); const double m=lim(logPot(k.master)); c.Rs[r1].r=1e6*(1-m); c.Rs[r2].r=1e6*m; }
};

// ---- 電源：整流內阻 + 主濾波，再依序（或並聯）降壓到各級 ----
struct Rail { int parent; double R,C,idle,v0; };      // parent=-1：接主電源；idle：未模擬的其他管子耗電
struct Supply { double Voc,Rsrc,Cmain,B0; int n; Rail r[3]; };
constexpr Supply sup2203 {483,70,100e-6,470, 2,{{-1,10e3,50e-6,0,400},{0,10e3,50e-6,0,388}}};
constexpr Supply supDeluxe{437,210,32e-6,420, 2,{{-1,10e3,16e-6,1.0e-3,325},{0,10e3,16e-6,1.3e-3,280}}};   // GZ34
constexpr Supply supAC30 {349,125,32e-6,320, 3,{{-1,22e3,8e-6,.25e-3,288},{-1,22e3,8e-6,1.3e-3,280},{-1,10e3,32e-6,0,290}}}; // GZ34
constexpr Supply supRecto{473,75,110e-6,460, 3,{{-1,3.9e3,30e-6,0,422},{0,6.8e3,30e-6,0,406},{1,4.7e3,30e-6,0,402}}};        // 矽整流

class IAmp {
public:
    virtual ~IAmp()=default;
    virtual bool prepare(double fs,const Knobs&)=0;
    virtual void set(const Knobs&)=0;
    virtual double process(double volts) noexcept=0;   // 吉他電壓(V) → 喇叭端電壓(V)
    virtual void recover() noexcept=0;
    int maxIters=0;
};
template <class Pre,class PowSpec,const Supply& Su>
class AmpT final : public IAmp {
public:
    Pre pre; Power<PowSpec> pow;
    double T=1/192000., bMain=0, v[3]{}, drv=0;
    bool prepare(double fs,const Knobs&k) override {
        T=1/fs; maxIters=0; bMain=Su.B0; for(int i=0;i<3;i++) v[i]=i<Su.n?Su.r[i].v0:0; pow.vs[0]=pow.vs[1]=bMain-5; pow.vk=PowSpec::Rk>0?10:0;
        cur=k; pre.set(k); pow.set(k);
        const double Tb=10; if(!pre.c.sizesOk()||!pow.c.sizesOk()||!pre.c.build(Tb,true)||!pow.c.build(Tb,true)) return false;
        clear(pre.c); clear(pow.c); double y;
        for(int i=0;i<300;i++){
            runPre(0); if(i>60) { runPow(y); const double g=.1;
                for(int s=0;s<2;s++) pow.vs[s]+=.3*(bMain-PowSpec::Rscr/PowSpec::perSide*pow.screenCurrent(s)-pow.vs[s]);
                if(PowSpec::Rk>0) pow.vk+=g*(PowSpec::Rk*total()-pow.vk);
                bMain+=g*(Su.Voc-Su.Rsrc*(total()+railDraw())-bMain); }
            rails(.03); }
        pre.c.dcToTrap(T,Tb); pow.c.dcToTrap(T,Tb); pre.c.build(T); pow.c.build(T);
        for(int i=0;i<(int)(fs*.05);i++) process(0);
        const bool ok=std::isfinite(process(0)); snapshot(); maxIters=0; return ok;
    }
    void set(const Knobs&k) override { cur=k; pre.set(k); pre.c.build(T); pow.set(k); pow.c.build(T); }
    double process(double vin) noexcept override {
        double y; const int a=runPre(vin), b=runPow(y); maxIters=std::max(maxIters,std::max(a,b));
        for(int s=0;s<2;s++){ pow.vs[s]+=T/Cscr*((bMain-pow.vs[s])*(PowSpec::perSide/PowSpec::Rscr)*scrK-scrK*pow.screenCurrent(s)); if(pow.vs[s]<pow.vk+20) pow.vs[s]=pow.vk+20; }
        if constexpr(PowSpec::Rk>0) pow.vk+=T/PowSpec::Ck*(total()-pow.vk/PowSpec::Rk);
        bMain+=T/Su.Cmain*((Su.Voc-bMain)/Su.Rsrc-total()-railDraw());
        rails(T); return y;
    }
    void recover() noexcept override { copy(pre.c,sPre); copy(pow.c,sPow); bMain=sv[0]; for(int i=0;i<3;i++)v[i]=sv[1+i]; drv=sv[4]; pow.vs[0]=sv[5]; pow.vs[1]=sv[6]; pow.vk=sv[7]; }
    double total() const { return pow.plateCurrent()+pow.screenCurrent(0)+pow.screenCurrent(1)+(PowSpec::Rk>0?0:0); }
private:
    // 螢幕柵小電容（數值上的低通，時間常數固定約 10 us，與電阻無關）
    static constexpr double Cscr=20e-9, scrK=(PowSpec::Rscr/PowSpec::perSide)/500.0;
    Knobs cur; 
    int runPre(double x) noexcept { double u[4]={x,0,0,0}; pre.supplies(u,v); return pre.step(u,drv); }
    int runPow(double&y) noexcept { const double u[5]={drv,bMain-pow.vk,v[0],PowSpec::Bias,pow.vk}; return pow.step(u,y); }
    double railDraw() const { double i=0; for(int k=0;k<Su.n;k++) if(Su.r[k].parent<0) i+=(bMain-v[k])/Su.r[k].R; return i; }
    void rails(double dt) noexcept { double i[3]={pow.c.cur[1]+pow.c.cur[3],0,0}; pre.loads(i); double d[3]{};
        for(int k=0;k<Su.n;k++){ const auto&r=Su.r[k]; const double f=((r.parent<0?bMain:v[r.parent])-v[k])/r.R; d[k]+=f-i[k]-r.idle; if(r.parent>=0) d[r.parent]-=f; }
        for(int k=0;k<Su.n;k++) v[k]+=dt/Su.r[k].C*d[k]; }
    template<class N> struct Snap { decltype(N::h) h; decltype(N::p) p; decltype(N::cur) cur; };
    Snap<decltype(Pre::c)> sPre; Snap<decltype(Power<PowSpec>::c)> sPow; double sv[8]{};
    template<class N,class S> static void copy(N&c,const S&s) noexcept { std::memcpy(c.h,s.h,sizeof c.h); std::memcpy(c.p,s.p,sizeof c.p); std::memcpy(c.pOld,s.p,sizeof c.p); std::memcpy(c.cur,s.cur,sizeof c.cur); }
    template<class N,class S> static void save(const N&c,S&s) noexcept { std::memcpy(s.h,c.h,sizeof c.h); std::memcpy(s.p,c.p,sizeof c.p); std::memcpy(s.cur,c.cur,sizeof c.cur); }
    void snapshot() noexcept { save(pre.c,sPre); save(pow.c,sPow); const double a[8]={bMain,v[0],v[1],v[2],drv,pow.vs[0],pow.vs[1],pow.vk}; std::memcpy(sv,a,sizeof a); }
    template<class N> static void clear(N&c){ for(auto&x:c.h)x=0; for(auto&x:c.p)x=0; for(auto&x:c.cur)x=0; for(auto&x:c.pOld)x=0; }
};
using Jcm800=AmpT<Pre2203,Pow2203,sup2203>;
using Deluxe=AmpT<PreDeluxe,PowDeluxe,supDeluxe>;
using AC30=AmpT<PreAC30,PowAC30,supAC30>;
using Recto=AmpT<PreRecto,PowRecto,supRecto>;
}
