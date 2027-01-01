#pragma once
// Omni Drive：接在真實音箱前面的萬用破音。輸入/輸出都以「實際電壓」為準，不含音箱與箱體模擬。
//   Smooth：運放回授軟削波（Tube Screamer 808 的接法與數值，另加 BODY 支路）
//   Open  ：低增益、兩級、軟削波串電阻（Bluesbreaker 類結構，數值自訂）
//   SL    ：Xotic SL Drive，依 Aion FX 逆向線路圖 v1.1（2023-11-27）逐件建立；BODY 旋鈕改為內部 DIP 開關的四種原廠設定
//   Stack ：高增益、不對稱硬削波（RAT / 盒裝 Marshall 類結構，數值自訂）
#include <atomic>
#include "Circuit.h"
#include "../dsp/Oversampler.h"
namespace drv {
enum Voice{kSmooth,kOpen,kStack,kSL,kVoices};
struct Dip{ bool f1,f2,cut; }; constexpr Dip kDip[4]={{false,false,true},{false,true,false},{true,false,false},{true,true,true}}; // Super Bass、Lead/Bass、Super Lead、Super Lead+（+6dB 開關都在 ON＝不加增益）
inline int slMode(double b){ return std::clamp((int)(b*3+.5),0,3); }
enum Knob{kDrive,kBody,kTone,kLevel,kKnobs};
inline double logPot(double x){ return (std::pow(81.,x)-1)/80; }
inline double lim(double x){ return std::clamp(x,.0002,1.); }
inline double geo(double a,double b,double x){ return a*std::pow(b/a,x); }
class Pedal {
public:
    Circuit c; int v; int rD=0,rB=0,rT1=0,rT2=0,rS1=0,rS2=0;
    explicit Pedal(int voice):v(voice){
        const int in=1; auto N=[&]{ return c.node(); };
        if(v==kSmooth){
            const int p=N(),m=N(),l1=N(),l2=N(); c.addC(in,p,1e-6); c.addR(p,0,10e3);
            const int o=c.addOp(p,m); c.addR(m,l1,4.7e3); c.addC(l1,0,47e-9); rB=c.addR(m,l2,20e3); c.addC(l2,0,470e-9);
            rD=c.addR(m,o,51e3); c.addC(m,o,51e-12); c.addDiodes(m,o);
            const int a=N(),m2=N(),w=N(),s=N(); c.addR(o,a,1e3); c.addC(a,0,.22e-6); c.addR(a,0,10e3);
            const int o2=c.addOp(a,m2); c.addR(m2,o2,1e3); rT1=c.addR(a,w,10e3); rT2=c.addR(w,m2,10e3); c.addR(w,s,220); c.addC(s,0,.22e-6); c.finish(o2);
        } else if(v==kOpen){
            const int p=N(),m=N(),l1=N(),l2=N(); c.addC(in,p,10e-9); c.addR(p,0,1e6);
            const int o=c.addOp(p,m); c.addR(m,l1,3.3e3); c.addC(l1,0,33e-9); rB=c.addR(m,l2,12e3); c.addC(l2,0,1e-6); rD=c.addR(m,o,10e3); c.addC(m,o,47e-12);
            const int a=N(),m2=N(),d=N(),t=N(); c.addC(o,a,100e-9); c.addR(a,m2,22e3); const int o2=c.addOp(0,m2);
            c.addR(m2,o2,220e3); c.addC(m2,o2,47e-12); c.addR(m2,d,6.8e3); c.addDiodes(d,o2,2,2);
            rT1=c.addR(o2,t,10e3); c.addC(t,0,10e-9); c.finish(t);
        } else if(v==kSL){
            const int a=N(),p=N(),m=N(),l=N(); c.addC(in,a,15e-9); c.addR(a,p,10e3); c.addR(p,0,470e3);                 // C1 R1 R2
            const int o=c.addOp(p,m); c.addC(m,l,150e-9); c.addR(l,0,3.3e3); rS1=c.addR(l,0,1.5e3); rS2=c.addR(l,0,4.7e3); // C3 R6 R13 R12（DIP 1、2）
            rD=c.addR(m,o,250e3); c.addC(m,o,390e-12);                                                                  // DRIVE 500kB + R16、C4
            const int k=N(),q=N(),n=N(),g=N(); c.addR(o,k,15e3); c.addC(k,0,3.3e-9); c.addDiodes(k,0); c.addR(k,q,10e3);  // R7 C5 D2 D3 R8
            const int o2=c.addOp(q,n); c.addC(n,g,100e-9); c.addR(g,0,47e3); c.addC(n,o2,47e-12); c.addR(n,o2,180e3*82e3/(180e3+82e3)); // C6 R9 C7 R10||R11
            const int w=N(),t=N(),e=N(),f=N(); c.addC(o2,w,10e-6); rT1=c.addR(w,t,25e3); c.addC(t,e,10e-9); c.addR(e,0,4.7e3); c.addC(t,f,10e-9); rT2=c.addR(f,0,1e9); // C10 R17+TONE C12 R18 C11（DIP 3）
            c.addR(t,0,100e3); c.finish(t);                                                                              // VOLUME 100kA 的負載；JFET 隨耦視為增益 1
        } else {
            const int p=N(),m=N(),l1=N(),l2=N(); c.addC(in,p,22e-9); c.addR(p,0,1e6);
            const int o=c.addOp(p,m); c.addR(m,l1,1.5e3); c.addC(l1,0,150e-9); rB=c.addR(m,l2,6e3); c.addC(l2,0,2.2e-6); rD=c.addR(m,o,10e3); c.addC(m,o,47e-12);
            const int a=N(),k=N(),t=N(); c.addC(o,a,1e-6); c.addR(a,k,4.7e3); c.addDiodes(k,0,1,2); c.addC(k,0,3.3e-9);
            rT1=c.addR(k,t,20e3); c.addC(t,0,3.3e-9); c.addR(t,0,1e6); c.finish(t);
        }
        set(.5,.5,.5);
    }
    void set(double d,double b,double t){ auto&R=c.R; const double D=logPot(d); auto r=[&](int i)->double&{ return R[(size_t)i].r; };
        if(v==kSmooth){ r(rD)=51e3+500e3*D; r(rB)=geo(150e3,3.3e3,b); r(rT1)=20+20e3*t; r(rT2)=20+20e3*(1-t); }
        else if(v==kOpen){ r(rD)=4.7e3+150e3*D; r(rB)=geo(68e3,3.3e3,b); r(rT1)=geo(27e3,1e3,t); }
        else if(v==kSL){ const Dip&q=kDip[slMode(b)]; r(rD)=4.7e3+500e3*lim(d); r(rS1)=q.f1?1.5e3:1e9; r(rS2)=q.f2?4.7e3:1e9; r(rT2)=q.cut?1.:1e9; r(rT1)=390+50e3*logPot(1-t); }
        else { r(rD)=6.8e3+500e3*D; r(rB)=geo(47e3,1.2e3,b); r(rT1)=geo(56e3,2.2e3,t); } }
};
struct Params{ std::atomic<float> knob[kVoices][kKnobs]; std::atomic<int> voice{0}; std::atomic<bool> bypass{false},gate{false};
    std::atomic<float> inTrimDb{0},outCalDb{0},gateDb{-66},ceilingV{2.5f};
    Params(){ const float d[kVoices][kKnobs]={{.45f,.35f,.5f,.5f},{.5f,.5f,.6f,.5f},{.4f,.45f,.55f,.5f},{.4f,.667f,.6f,.5f}}; for(int v=0;v<kVoices;v++) for(int k=0;k<kKnobs;k++) knob[v][k]=d[v][k]; } };
inline double levelDb(double x){ return x<.5?40*(x-.5)*(1+(.5-x)*2):40*(x-.5); }      // 5 = 約等於原音，10 = +20 dB，0 = 靜音（另外歸零）
class Engine {
public:
    static constexpr double voltsAtFS=4.363;            // iD4 MK2 D.I. 增益最小、輸出旋鈕最大：12 dBu = 0 dBFS
    static constexpr double makeup[kVoices]={.383,.165,.185,.1167}; // 各音色在預設旋鈕下與原音等響
    Params prm; std::atomic<int> recoveries{0};
    bool prepare(double rate){ fs=rate; const int st=rate<64000?3:(rate<128000?2:1); os.prepare(fs,st); T=1/(fs*(1<<st)); cur=prm.voice; for(int i=0;i<kVoices;i++) for(int k=0;k<kKnobs;k++) s[i][k]=prm.knob[i][k];
        bool ok=true; for(int i=0;i<kVoices;i++){ auto&q=ped[i]; q.set(s[i][0],s[i][1],s[i][2]); ok&=q.c.sizesOk()&&q.c.build(T); q.c.reset(); } count=0; fade=0; bp=prm.bypass?1:0; env=0; gg=1; hold=0; lv=level(); cal=std::pow(10.,prm.outCalDb/20.); return ok; }
    void process(const float*in,float*out,int n) noexcept {
        const double ig=voltsAtFS*std::pow(10.,prm.inTrimDb/20.), calT=std::pow(10.,prm.outCalDb/20.), ceil_=std::min((double)prm.ceilingV,.99*ig/calT);
        const double a5=1-std::exp(-1/(fs*.005)), sF=1/(fs*.01), aE=1-std::exp(-1/(fs*.0005)), rE=1-std::exp(-1/(fs*.02)), rG=1-std::exp(-1/(fs*.08)), th=std::pow(10.,prm.gateDb/20.);
        for(int i=0;i<n;i++){
            if(count--<=0){ count=15; knobs(); }
            double x=in[i]; if(!std::isfinite(x)) x=0;
            const double e=std::fabs(x); env+=(e-env)*(e>env?aE:rE); if(env>th) hold=(int)(fs*.05); else if(env<th*.5&&hold>0) hold--;
            const double gt=(!prm.gate||hold>0)?1:0; gg+=(gt-gg)*(gt>gg?a5*4:rG);
            x*=ig; double y=os.process(x*gg,[this](double u) noexcept { return ped[cur].c.step(u); });
            if(!std::isfinite(y)){ for(auto&q:ped) q.c.reset(); os.reset(); y=0; fade=0; recoveries++; }
            if(prm.voice!=cur){ fade-=sF; if(fade<=0){ fade=0; cur=prm.voice; ped[cur].c.reset(); os.reset(); knobs(true); lv=level(); } } else fade=std::min(1.,fade+sF);
            lv+=(level()-lv)*a5; cal+=(calT-cal)*a5; bp+=((prm.bypass?1:0)-bp)*a5;
            double v=(1-bp)*y*makeup[cur]*lv*fade+bp*x;                      // 送進音箱的電壓（V）
            if(const double m=std::fabs(v), k=.7*ceil_; m>k) v=std::copysign(k+(ceil_-k)*std::tanh((m-k)/(ceil_-k)),v);
            out[i]=(float)std::clamp(v/ig*cal,-1.,1.); }
    }
    Pedal ped[kVoices]{Pedal(0),Pedal(1),Pedal(2),Pedal(3)};
private:
    double level() const noexcept { const double x=s[cur][kLevel]; return x<=.001?0:std::pow(10.,levelDb(x)/20)*std::min(1.,x*10); }
    void knobs(bool force=false) noexcept { bool ch=force; const double a=1-std::exp(-16/(fs*.015)); for(int k=0;k<kKnobs;k++){ const double t=prm.knob[cur][k], d=t-s[cur][k]; if(d==0) continue; s[cur][k]=std::fabs(d)<5e-4?t:s[cur][k]+d*a; if(k!=kLevel) ch=true; }
        if(ch){ ped[cur].set(s[cur][0],s[cur][1],s[cur][2]); ped[cur].c.build(T); } }
    Oversampler os; double fs=48000,T=1,fade=0,bp=0,env=0,gg=1,lv=1,cal=1,s[kVoices][kKnobs]{}; int count=0,cur=0,hold=0;
};
}
