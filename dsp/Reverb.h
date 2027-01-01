#pragma once
// 殘響：Spring（彈簧）、Plate（金屬板）、Hall（音樂廳）。只產生濕音，原音路徑不經過這裡，所以不增加延遲。
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace rev {
enum Type { kOff, kSpring, kPlate, kHall, kTypes };
struct Line { // 2 的次方環形緩衝
    std::vector<float> b; unsigned m=0,w=0;
    void size(int n){ unsigned s=16; while(s<(unsigned)n+4)s<<=1; b.assign(s,0.f); m=s-1; w=0; }
    void clear() noexcept { std::fill(b.begin(),b.end(),0.f); }
    inline void put(float x) noexcept { b[w]=x; w=(w+1)&m; }
    inline float at(int d) const noexcept { return b[(w-(unsigned)d)&m]; }            // d>=1：d 個取樣點前寫入的值
    inline float at(float d) const noexcept { const int i=(int)d; const float f=d-(float)i; return at(i)+(at(i+1)-at(i))*f; }
};
struct Allpass { Line l; int d=1; float g=.5f; void set(int n,float k){ d=std::max(1,n); g=k; l.size(d+32); }
    inline float run(float x,float mod=0) noexcept { const float z=mod==0?l.at(d):l.at((float)d+mod); const float v=x-g*z; l.put(v); return z+g*v; } };
struct LP1 { float a=1,z=0; void hz(double f,double fs){ a=(float)(1-std::exp(-2*M_PI*f/fs)); } inline float run(float x) noexcept { return z+=a*(x-z); } };
struct Biquad { float b0=1,b1=0,b2=0,a1=0,a2=0,x1=0,x2=0; inline float run(float x) noexcept { const float y=b0*x+x1; x1=b1*x-a1*y+x2; x2=b2*x-a2*y; return y; }
    void pass(bool high,double f,double q,double fs){ const double w=2*M_PI*f/fs,c=std::cos(w),al=std::sin(w)/(2*q),a0=1+al,k=high?(1+c)/2:(1-c)/2; b0=b2=(float)(k/a0); b1=(float)((high?-2:2)*k/a0); a1=(float)(-2*c/a0); a2=(float)((1-al)/a0); }
    void clear() noexcept { x1=x2=0; } };
inline float gainFor(double samples,double fs,double t60){ return (float)std::pow(10.,-3*samples/(fs*t60)); }
struct Lfo { float c=1,s=0,kc=1,ks=0; void hz(double f,double fs,double ph){ c=(float)std::cos(ph); s=(float)std::sin(ph); kc=(float)std::cos(2*M_PI*f/fs); ks=(float)std::sin(2*M_PI*f/fs); }
    inline float run() noexcept { const float n=c*kc-s*ks; s=s*kc+c*ks; c=n; const float k=1.5f-.5f*(c*c+s*s); c*=k; s*=k; return s; } };

// 彈簧：拉伸全通串接造成「低頻先到、高頻後到」的啾聲，在迴圈內來回反射（做法參考 Välimäki、Parker、Abel 2010 的參數式彈簧模型）
class Spring {
    static constexpr int N=3, M=72; // 三條彈簧
    struct One { std::vector<float> st; int K=5,pos=0; float a=.6f; Line d; int len=100; float fb=.7f,y=0; LP1 damp; Lfo lfo; } s[N];
    Biquad hp,lp[3]; double fs=48000;
public:
    void prepare(double r){ fs=r; const double ms[N]={33.1,37.7,41.3}, fc[N]={4700,4400,4900}, a[N]={.62,.6,.64}; // 單程約 33–41 ms（常見殘響槽規格）
        for(int i=0;i<N;i++){ auto&q=s[i]; q.K=std::max(1,(int)std::lround(fs/2/fc[i])); q.a=(float)a[i]; q.st.assign((size_t)(M*q.K),0.f); q.len=(int)(ms[i]*.001*fs); q.d.size(q.len+64); q.damp.hz(3800,fs); q.lfo.hz(.7+.23*i,fs,i*2.1); }
        hp.pass(true,140,.7,fs); const double Q[3]={.5176,.7071,1.9319}; for(int i=0;i<3;i++) lp[i].pass(false,4300,Q[i],fs); clear(); decay(2); }
    void clear() noexcept { for(auto&q:s){ std::fill(q.st.begin(),q.st.end(),0.f); q.d.clear(); q.y=0; q.damp.z=0; q.pos=0; } hp.clear(); for(auto&q:lp)q.clear(); }
    void decay(double t) noexcept { for(auto&q:s) q.fb=-gainFor(q.len+M*q.K*(1-q.a)/(1+q.a)+1,fs,t); }
    inline void run(float x,float&l,float&r) noexcept { float v=hp.run(x), sum=0;
        for(auto&q:s){ float z=v+q.fb*q.y; float*b=q.st.data()+q.pos*M; const float a=q.a; // 轉置二型：每級一個 K 點延遲
            for(int i=0;i<M;i++){ const float y=a*z+b[i]; b[i]=z-a*y; z=y; }
            if(++q.pos==q.K)q.pos=0;
            q.d.put(z); q.y=q.damp.run(q.d.at((float)q.len+4.f*q.lfo.run())); sum+=q.y; }
        for(auto&q:lp) sum=q.run(sum); l=r=sum; } // 真實彈簧是單聲道
};
// 金屬板：Dattorro（JAES 1997）的八字形殘響槽與公開係數
class Plate {
    Line pre,d[4]; Allpass in[4],ap[4]; LP1 bw,dm[2]; Lfo lfo[2]; Biquad hp; int dl[4]{},tap[14]{},preN=1; float g=.5f,fb[2]{},k=1; double fs=48000;
public:
    void prepare(double r){ fs=r; k=(float)(fs/29761); auto n=[&](double v){return (int)std::lround(v*k);}; const int i0[4]={142,107,379,277}, a0[4]={672,1800,908,2656}, d0[4]={4453,3720,4217,3163};
        for(int i=0;i<4;i++){ in[i].set(n(i0[i]),i<2?.75f:.625f); ap[i].set(n(a0[i]),i%2?.5f:-.7f); dl[i]=n(d0[i]); d[i].size(dl[i]+8); }
        const int t[14]={266,2974,1913,1996,1990,187,1066,353,3627,1228,2673,2111,335,121}; for(int i=0;i<14;i++) tap[i]=n(t[i]);
        preN=std::max(1,(int)(.006*fs)); pre.size(preN+4); bw.hz(9000,fs); dm[0].hz(5200,fs); dm[1].hz(5200,fs); lfo[0].hz(.93,fs,0); lfo[1].hz(1.17,fs,1.7); hp.pass(true,110,.7,fs); clear(); decay(2); }
    void clear() noexcept { pre.clear(); for(auto&q:d)q.clear(); for(auto&q:in)q.l.clear(); for(auto&q:ap)q.l.clear(); bw.z=dm[0].z=dm[1].z=fb[0]=fb[1]=0; hp.clear(); }
    void decay(double t) noexcept { g=std::min(.97f,gainFor(.7255*fs/4,fs,t)); ap[1].g=ap[3].g=std::max(.25f,std::min(.5f,g+.15f)); }
    inline void run(float x,float&l,float&r) noexcept { pre.put(hp.run(x)); float v=bw.run(pre.at(preN)); for(auto&a:in) v=a.run(v);
        const float f0=fb[1],f1=fb[0];
        for(int s=0;s<2;s++){ const int j=2*s; float z=ap[j].run(v+g*(s?f1:f0),8*k*lfo[s].run()); const float o=d[j].at(dl[j]); d[j].put(z); z=ap[j+1].run(dm[s].run(o)*g); fb[s]=d[j+1].at(dl[j+1]); d[j+1].put(z); }
        const Line&A=d[0],&B=ap[1].l,&C=d[1],&D=d[2],&E=ap[3].l,&F=d[3];
        l=D.at(tap[0])+D.at(tap[1])-E.at(tap[2])+F.at(tap[3])-A.at(tap[4])-B.at(tap[5])-C.at(tap[6]);
        r=A.at(tap[7])+A.at(tap[8])-B.at(tap[9])+C.at(tap[10])-D.at(tap[11])-E.at(tap[12])-F.at(tap[13]); }
};
// 音樂廳：預延遲 + 早期反射 + 16 線回授延遲網路（Hadamard 混合，高頻衰減較快）
class Hall {
    static constexpr int N=16; Line pre,d[N]; Allpass in[4]; int len[N]{},er[12]{},preN=1; float g[N]{}; LP1 dm[N],bw; Lfo lfo[4]; Biquad hp; double fs=48000;
public:
    void prepare(double r){ fs=r; static const double ms[N]={29.3,32.9,35.1,38.7,41.9,45.1,48.7,52.3,56.9,60.1,64.7,69.1,73.9,78.1,83.3,88.9}; // 互不成比例
        for(int i=0;i<N;i++){ len[i]=(int)(ms[i]*.001*fs)|1; d[i].size(len[i]+64); dm[i].hz(4200,fs); } const double a[4]={4.77,3.59,12.73,9.31}; for(int i=0;i<4;i++) in[i].set((int)(a[i]*.001*fs),.65f);
        static const double e[12]={3.1,9.7,16.9,23.3,34.1,47.9, 5.3,12.1,19.7,28.1,38.9,52.7}; preN=(int)(.022*fs); for(int i=0;i<12;i++) er[i]=preN+(int)(e[i]*.001*fs); pre.size(er[11]+8); bw.hz(7500,fs); hp.pass(true,120,.7,fs);
        for(int i=0;i<4;i++) lfo[i].hz(.31+.13*i,fs,i*1.3); clear(); decay(3); }
    void clear() noexcept { pre.clear(); for(auto&q:d)q.clear(); for(auto&q:in)q.l.clear(); for(auto&q:dm)q.z=0; bw.z=0; hp.clear(); }
    void decay(double t) noexcept { for(int i=0;i<N;i++) g[i]=gainFor(len[i],fs,t)*.25f; } // .25 = 1/sqrt(16)
    inline void run(float x,float&l,float&r) noexcept { pre.put(bw.run(hp.run(x))); float v=pre.at(preN); for(auto&a:in) v=a.run(v);
        alignas(32) float s[N]; float m[4]; for(int i=0;i<4;i++) m[i]=.00022f*(float)fs*(1+lfo[i].run());
        for(int i=0;i<N;i++) s[i]=dm[i].run(i%4==0?d[i].at((float)len[i]+m[i/4]):d[i].at(len[i]))*g[i];
        l=r=0; for(int i=0;i<N;i+=2){ const float sg=(i&4)?-1.f:1.f; l+=sg*s[i]; r+=sg*s[i+1]; } l*=4; r*=4;
        for(int h=1;h<N;h<<=1) for(int i=0;i<N;i+=2*h) for(int j=i;j<i+h;j++){ const float a=s[j],b=s[j+h]; s[j]=a+b; s[j+h]=a-b; }
        for(int i=0;i<N;i++) d[i].put(s[i]+((i&1)?-v:v));
        float a=0,b=0,k=.55f; for(int i=0;i<6;i++){ const float q=(i&1)?-k:k; a+=q*pre.at(er[i]); b+=q*pre.at(er[i+6]); k*=.84f; } l+=a; r+=b; }
};
constexpr float kMinT[kTypes]={1,.8f,.5f,1}, kMaxT[kTypes]={1,4.5f,5,8};
inline float seconds(int t,float knob){ return kMinT[t]*std::pow(kMaxT[t]/kMinT[t],knob); }
// 切換種類時先淡出濕音、清空、再淡入；關閉且淡出後完全不運算
class Reverb {
public:
    void prepare(double r){ fs=r; sp.prepare(r); pl.prepare(r); ha.prepare(r); cur=kOff; lev=wet=0; t=-1; }
    inline bool idle(int want) const noexcept { return cur==kOff&&want==kOff; }
    void params(int want,float mix,float dec) noexcept { target=want; wetT=std::pow(mix,1.5f); const float q=dec;
        if(target!=cur&&lev<=0){ cur=target; if(cur==kSpring)sp.clear(); else if(cur==kPlate)pl.clear(); else if(cur==kHall)ha.clear(); t=-1; wet=wetT; }
        if(cur==target&&q!=t){ t=q; const double s=seconds(cur,q); if(cur==kSpring)sp.decay(s); else if(cur==kPlate)pl.decay(s); else if(cur==kHall)ha.decay(s); comp=level[cur]*(float)std::pow(2/s,.3); } }
    inline void run(float x,float&l,float&r) noexcept { l=r=0; if(cur==kOff)return; const float in=x+1e-20f; // 避免次正規數
        if(cur==kSpring)sp.run(in,l,r); else if(cur==kPlate)pl.run(in,l,r); else ha.run(in,l,r);
        const float st=(float)(1/(fs*.02)); lev=cur==target?std::min(1.f,lev+st):std::max(0.f,lev-st); wet+=(wetT-wet)*(float)(60/fs); cmp+=(comp-cmp)*(float)(60/fs);
        const float k=lev*wet*cmp; l*=k; r*=k; if(!(std::fabs(l)+std::fabs(r)<1e6f)){ l=r=0; sp.clear(); pl.clear(); ha.clear(); } }
    static constexpr float level[kTypes]={0,.364f,.474f,.273f}; // 各種類響度對齊
private: Spring sp; Plate pl; Hall ha; double fs=48000; int cur=kOff,target=kOff; float lev=0,wet=0,wetT=0,t=-1,comp=1,cmp=1;
};
}
