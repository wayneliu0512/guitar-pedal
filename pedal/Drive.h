#pragma once
// Omni Drive：接在真實音箱前面的破音 + 殘響。輸入/輸出都以「實際電壓」為準，不含音箱與箱體模擬。
// 破音：Xotic SL Drive，依 Aion FX 逆向線路圖 v1.1（2023-11-27）逐件建立，元件編號照該圖。
#include <atomic>
#include "Circuit.h"
#include "../dsp/Oversampler.h"
#include "../dsp/Reverb.h"
namespace drv {
// 內部 DIP 開關的四種原廠設定（+6dB 開關都在 ON＝不加增益）
enum Mode{kSuperBass,kLeadBass,kSuperLead,kSuperLeadPlus,kModes};
struct Dip{ bool f1,f2,cut; }; constexpr Dip kDip[kModes]={{false,false,true},{false,true,false},{true,false,false},{true,true,true}};
enum Knob{kDrive,kTone,kLevel,kKnobs};
inline double logPot(double x){ return (std::pow(81.,x)-1)/80; }
class Pedal {
public:
    Circuit c; int rD,rT,rCut,r1,r2;
    Pedal(){
        const int in=1; auto N=[&]{ return c.node(); };
        const int a=N(),p=N(),m=N(),l=N(); c.addC(in,a,15e-9); c.addR(a,p,10e3); c.addR(p,0,470e3);                // C1 R1 R2
        const int o=c.addOp(p,m); c.addC(m,l,150e-9); c.addR(l,0,3.3e3); r1=c.addR(l,0,1.5e3); r2=c.addR(l,0,4.7e3); // C3 R6 R13 R12（DIP 1、2）
        rD=c.addR(m,o,250e3); c.addC(m,o,390e-12);                                                                 // DRIVE 500kB + R16、C4
        const int k=N(),q=N(),n=N(),g=N(); c.addR(o,k,15e3); c.addC(k,0,3.3e-9); c.addDiodes(k,0); c.addR(k,q,10e3); // R7 C5 D2 D3 R8
        const int o2=c.addOp(q,n); c.addC(n,g,100e-9); c.addR(g,0,47e3); c.addC(n,o2,47e-12); c.addR(n,o2,180e3*82e3/(180e3+82e3)); // C6 R9 C7 R10||R11
        const int w=N(),t=N(),e=N(),f=N(); c.addC(o2,w,10e-6); rT=c.addR(w,t,25e3); c.addC(t,e,10e-9); c.addR(e,0,4.7e3); c.addC(t,f,10e-9); rCut=c.addR(f,0,1e9); // C10 R17+TONE C12 R18 C11（DIP 3）
        c.addR(t,0,100e3); c.finish(t);                                                                            // VOLUME 100kA 的負載；JFET 隨耦視為增益 1
        set(kSuperLead,.4,.6);
    }
    void set(int mode,double drive,double tone){ auto r=[&](int i)->double&{ return c.R[(size_t)i].r; }; const Dip&q=kDip[mode];
        r(rD)=4.7e3+500e3*std::clamp(drive,.0002,1.); r(rT)=390+50e3*logPot(1-tone); r(r1)=q.f1?1.5e3:1e9; r(r2)=q.f2?4.7e3:1e9; r(rCut)=q.cut?1.:1e9; }
};
struct Params{ std::atomic<float> knob[kKnobs]; std::atomic<int> mode{kSuperLead},revType{rev::kOff}; std::atomic<bool> bypass{false},gate{false};
    std::atomic<float> inTrimDb{0},outCalDb{0},gateDb{-66},ceilingV{2.5f},revMix[rev::kTypes],revDecay[rev::kTypes];   // 殘響的混合量與長度依種類各自記住
    Params(){ knob[kDrive]=.4f; knob[kTone]=.6f; knob[kLevel]=.5f; for(int i=0;i<rev::kTypes;i++){ revMix[i]=.35f; revDecay[i]=.4f; } } };
inline double levelDb(double x){ return x<.5?40*(x-.5)*(1+(.5-x)*2):40*(x-.5); }      // 5 = 約等於原音，10 = +20 dB，0 = 靜音（另外歸零）
class Engine {
public:
    static constexpr double voltsAtFS=4.363;            // iD4 MK2 D.I. 增益最小、輸出旋鈕最大：12 dBu = 0 dBFS
    static constexpr double makeup=.1167;               // 預設旋鈕下與原音等響
    static constexpr float revMono[rev::kTypes]={0,1,1.41f,1.41f};   // AC4 只有單聲道；Plate、Hall 左右不相關，相加會少 3 dB，在此補回
    Params prm; Pedal ped; std::atomic<int> recoveries{0};
    bool prepare(double rate){ fs=rate; const int st=rate<64000?3:(rate<128000?2:1); os.prepare(fs,st); rv.prepare(fs); lastRev=rev::kSpring; T=1/(fs*(1<<st)); mode=prm.mode; for(int k=0;k<kKnobs;k++) s[k]=prm.knob[k];
        ped.set(mode,s[kDrive],s[kTone]); const bool ok=ped.c.sizesOk()&&ped.c.build(T); ped.c.reset(); count=0; fade=0; bp=prm.bypass?1:0; env=0; gg=1; hold=0; lv=level(); cal=std::pow(10.,prm.outCalDb/20.); return ok; }
    void process(const float*in,float*out,int n) noexcept {
        const double ig=voltsAtFS*std::pow(10.,prm.inTrimDb/20.), calT=std::pow(10.,prm.outCalDb/20.), ceil_=std::min((double)prm.ceilingV,.99*ig/calT);
        const double a5=1-std::exp(-1/(fs*.005)), sF=1/(fs*.01), aE=1-std::exp(-1/(fs*.0005)), rE=1-std::exp(-1/(fs*.02)), rG=1-std::exp(-1/(fs*.08)), th=std::pow(10.,prm.gateDb/20.);
        for(int i=0;i<n;i++){
            if(count--<=0){ count=15; knobs(); const int t=prm.revType; if(t) lastRev=t; rv.params(t,prm.revMix[lastRev],prm.revDecay[lastRev]); }
            double x=in[i]; if(!std::isfinite(x)) x=0;
            const double e=std::fabs(x); env+=(e-env)*(e>env?aE:rE); if(env>th) hold=(int)(fs*.05); else if(env<th*.5&&hold>0) hold--;
            const double gt=(!prm.gate||hold>0)?1:0; gg+=(gt-gg)*(gt>gg?a5*4:rG);
            x*=ig; double y=os.process(x*gg,[this](double u) noexcept { return ped.c.step(u); });
            if(!std::isfinite(y)){ ped.c.reset(); os.reset(); y=0; fade=0; recoveries++; }
            if(prm.mode!=mode){ fade-=sF; if(fade<=0){ fade=0; mode=prm.mode; knobs(true); } } else fade=std::min(1.,fade+sF);   // 切換 DIP 設定時淡出再換，避免爆音
            lv+=(level()-lv)*a5; cal+=(calT-cal)*a5; bp+=((prm.bypass?1:0)-bp)*a5;
            double v=(1-bp)*y*makeup*lv*fade+bp*x;                           // 破音後的電壓（V）；旁通只關破音，殘響仍可用
            float wl,wr; rv.run((float)v,wl,wr); v+=.5*(wl+wr)*revMono[lastRev]; // 殘響並聯在破音之後，原音不延遲
            if(const double m=std::fabs(v), k=.7*ceil_; m>k) v=std::copysign(k+(ceil_-k)*std::tanh((m-k)/(ceil_-k)),v);
            out[i]=(float)std::clamp(v/ig*cal,-1.,1.); }
    }
private:
    double level() const noexcept { const double x=s[kLevel]; return x<=.001?0:std::pow(10.,levelDb(x)/20)*std::min(1.,x*10); }
    void knobs(bool force=false) noexcept { bool ch=force; const double a=1-std::exp(-16/(fs*.015)); for(int k=0;k<kKnobs;k++){ const double t=prm.knob[k], d=t-s[k]; if(d==0) continue; s[k]=std::fabs(d)<5e-4?t:s[k]+d*a; if(k!=kLevel) ch=true; }
        if(ch){ ped.set(mode,s[kDrive],s[kTone]); ped.c.build(T); } }
    Oversampler os; rev::Reverb rv; double fs=48000,T=1,fade=0,bp=0,env=0,gg=1,lv=1,cal=1,s[kKnobs]{}; int count=0,mode=kSuperLead,hold=0,lastRev=rev::kSpring;
};
}
