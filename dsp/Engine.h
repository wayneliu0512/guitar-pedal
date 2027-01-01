#pragma once
// 完整訊號鏈：輸入校準 → 噪音閘 → (超取樣整機電路，可切換款式) → 箱體 → 殘響（立體聲，並聯）→ 輸出
#include <atomic>
#include <memory>
#include <mutex>
#include "Amps.h"
#include "Oversampler.h"
#include "Cabinet.h"
#include "Reverb.h"
enum AmpId { kBrit, kDeluxe, kAC30, kRecto, kAmps };
constexpr int kCabFor[]={1,3,4,5};   // 各款預設箱體
enum Slot { sGain, sBass, sMid, sTreble, sMaster, sPresence, kSlots };
constexpr float kDefault[kAmps][kSlots]={{.6f,.5f,.6f,.6f,.35f,.5f},{.45f,.5f,.5f,.6f,1,.5f},{.5f,.5f,.5f,.55f,1,.4f},{.6f,.5f,.45f,.6f,.3f,.5f}};
struct Params { // UI 執行緒寫、音訊執行緒讀
    std::atomic<float> knob[kAmps][kSlots]; 
    Params(){ for(int i=0;i<rev::kTypes;i++){ revMix[i]=.4f; revDecay[i]=.5f; } for(int a=0;a<kAmps;a++) for(int i=0;i<kSlots;i++) knob[a][i]=kDefault[a][i]; }
    std::atomic<float> inputDb{0},gateDb{-62},outputDb{-6};
    std::atomic<int> revType{0}; std::atomic<float> revMix[rev::kTypes],revDecay[rev::kTypes];  // 混合量與長度依種類各自記住
    std::atomic<bool> cabOff[kAmps]{}, cabOn{true},bypass{false},gateOn{true};
};
class Engine {
public:
    static constexpr double voltsAtFS=4.363;   // iD4 MK2：12 dBu = 0 dBFS → 4.36 V 峰值
    static constexpr int sub=32;
    Params prm; std::atomic<int> recoveries{0};
    bool prepare(double rate,int quality){     // quality 0/1/2 → 約 192k / 384k / 768k 內部取樣率
        fs=rate; int st=(rate<64000?2:(rate<128000?1:0))+quality; st=std::min(4,st);
        os.prepare(fs,st); rv.prepare(fs); lastRev=1; std::lock_guard<std::mutex> g(ui); rate2=fs*(1<<st);
        cur=sel; k=target(cur); head=make(cur); const bool ok=head->prepare(rate2,k); next.reset(); pending=false; for(auto&f:fir) f.reset(); wait=0; env=0; gg=1; hold=0; count=0; fade=0;
        out=std::pow(10.,prm.outputDb/20.); return ok;
    }
    // 切換款式（UI 執行緒）：先在這裡算好新音箱的靜態工作點，音訊執行緒淡出後直接換上，所以不會有爆音也不會卡住
    bool select(int a){ std::lock_guard<std::mutex> g(ui); sel=a; if(rate2<=0) return true;
        auto h=make(a); const auto kn=target(a); if(!h->prepare(rate2,kn)) return false;
        while(swapLock.test_and_set()){} std::swap(next,h); nextAmp=a; nextK=kn; pending=true; swapLock.clear(); return true; } // h 內的舊音箱在此釋放
    int selected() const noexcept { return sel; }
    void setCab(int a,const std::vector<float>&ir){ cab::Fir f; f.set(ir); while(lock.test_and_set()){} fir[a].swap(f); lock.clear(); } // 非音訊執行緒
    // oR 可省略；省略時殘響混成單聲道
    void process(const float*in,float*o,int n,float*oR=nullptr) noexcept {
        const bool haveCab=!lock.test_and_set();
        const bool byp=prm.bypass, co=prm.cabOn, go=prm.gateOn;
        const double ig=std::pow(10.,prm.inputDb/20.)*voltsAtFS, og=std::pow(10.,prm.outputDb/20.);
        const double th=std::pow(10.,prm.gateDb/20.), aE=1-std::exp(-1/(fs*.0005)),rE=1-std::exp(-1/(fs*.02)),aG=1-std::exp(-1/(fs*.0008)),rG=1-std::exp(-1/(fs*.06)), sO=1-std::exp(-1/(fs*.01)), sF=1/(fs*.05), sD=1/(fs*.012);
        for(int i=0;i<n;i++){
            if(count--<=0){ count=sub-1; if(pending&&fade<=0) change(haveCab); updateKnobs(); const int t=prm.revType; if(t) lastRev=t; rv.params(t,prm.revMix[lastRev],prm.revDecay[lastRev]); }
            double x=in[i]; if(!std::isfinite(x))x=0;
            const double a=std::fabs(x); env+=(a-env)*(a>env?aE:rE);
            if(env>th) hold=(int)(fs*.04); else if(env<th*.5&&hold>0) hold--;
            const double gt=(!go||hold>0)?1:0; gg+=(gt-gg)*(gt>gg?aG:rG);
            const double v=x*ig*gg;
            double y=os.process(v,[this](double s) noexcept { return head->process(s); });
            if(!std::isfinite(y)){ head->recover(); os.reset(); y=0; fade=0; recoveries++; }
            float f=(float)(y*level[cur]); if(haveCab){ const float c=fir[cur].process(f); if(co&&!prm.cabOff[cur]) f=c; }
            out+=(og-out)*sO; if(pending) fade=std::max(0.0,fade-sD); else if(wait>0) wait--; else fade=std::min(1.0,fade+sF);
            f*=(float)fade; float wl,wr; rv.run(f,wl,wr); // 乾音直接通過，殘響另外加上；切換音箱時尾音會自然延續
            if(oR){ o[i]=(float)guard(byp?x:(f+wl)*out); oR[i]=(float)guard(byp?x:(f+wr)*out); } else o[i]=(float)guard(byp?x:(f+.5*(wl+wr))*out);
        }
        if(haveCab) lock.clear();
    }
    int currentAmp() const noexcept { return cur; }
    // 喇叭電壓 → 數位滿刻度；依各款預設旋鈕的實測響度對齊
    static constexpr double level[kAmps]={1/220.,1/62.,1/131.,1/125.};
private:
    static double guard(double z) noexcept { const double m=std::fabs(z); return m>.8?std::copysign(.8+.2*std::tanh((m-.8)/.2),z):z; } // 最後保護：超過 -2 dBFS 才平滑壓住
    rev::Reverb rv; int lastRev=1;
    static std::unique_ptr<amp::IAmp> make(int a){ switch(a){ case kDeluxe:return std::make_unique<amp::Deluxe>(); case kAC30:return std::make_unique<amp::AC30>(); case kRecto:return std::make_unique<amp::Recto>(); default:return std::make_unique<amp::Jcm800>(); } }
    void change(bool haveCab) noexcept { if(swapLock.test_and_set()) return; std::swap(head,next); cur=nextAmp; k=nextK; pending=false; swapLock.clear(); os.reset(); if(haveCab) fir[cur].reset(); wait=(int)(fs*.01); }
    std::unique_ptr<amp::IAmp> head,next; std::mutex ui; std::atomic_flag swapLock=ATOMIC_FLAG_INIT; std::atomic<bool> pending{false}; int sel=0,nextAmp=0; amp::Knobs nextK; double rate2=0;
    double fs=48000,env=0,gg=1,out=.5,fade=0; int hold=0,count=0,cur=0,wait=0; amp::Knobs k; Oversampler os; cab::Fir fir[kAmps]; std::atomic_flag lock=ATOMIC_FLAG_INIT;
    amp::Knobs target(int a) const { const auto&q=prm.knob[a]; return {q[0],q[1],q[2],q[3],q[4],q[5]}; }
    void updateKnobs() noexcept { const amp::Knobs t=target(cur); amp::Knobs q=k; bool ch=false;
        const double s=1-std::exp(-sub/(fs*.015)); // 15 ms 平滑
        double*a[]={&q.gain,&q.bass,&q.mid,&q.treble,&q.master,&q.presence}; const double b[]={t.gain,t.bass,t.mid,t.treble,t.master,t.presence};
        for(int i=0;i<6;i++){ const double d=b[i]-*a[i]; if(d==0)continue; *a[i]=std::fabs(d)<5e-4?b[i]:*a[i]+d*s; ch=true; }
        if(ch){ k=q; head->set(k); } }
};
