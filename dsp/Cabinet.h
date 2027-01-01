#pragma once
// 箱體模擬：時域直接卷積（零延遲）。內建響應以最小相位合成，也可載入 WAV IR。
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>
namespace cab {
using cd=std::complex<double>;
inline void fft(std::vector<cd>&a,bool inv){ const size_t n=a.size(); for(size_t i=1,j=0;i<n;i++){ size_t b=n>>1; for(;j&b;b>>=1)j^=b; j^=b; if(i<j)std::swap(a[i],a[j]); }
    for(size_t l=2;l<=n;l<<=1){ const double an=2*M_PI/(double)l*(inv?1:-1); for(size_t k=0;k<l/2;k++){ const cd w=std::polar(1.0,an*(double)k); for(size_t i=k;i<n;i+=l){ cd u=a[i],v=a[i+l/2]*w; a[i]=u+v; a[i+l/2]=u-v; } } }
    if(inv) for(auto&x:a)x/=(double)n; }
struct Pt{ double f,dB; };
// 由振幅曲線（dB）產生最小相位脈衝響應
inline std::vector<float> minPhase(const std::vector<Pt>&c,double fs,int len){
    const size_t N=32768; std::vector<cd> H(N);
    for(size_t i=0;i<=N/2;i++){ const double f=std::max(5.0,fs*(double)i/N), lf=std::log(f); double d;
        if(f<=c.front().f) d=c.front().dB-18*std::log2(c.front().f/f); else if(f>=c.back().f) d=c.back().dB-36*std::log2(f/c.back().f);
        else { size_t j=1; while(c[j].f<f)j++; // Catmull-Rom 於對數頻率
            auto L=[&](size_t k){return std::log(c[k].f);}; const double h=L(j)-L(j-1), t=(lf-L(j-1))/h;
            auto sl=[&](size_t k){ if(k==0||k+1==c.size())return 0.0; return (c[k+1].dB-c[k-1].dB)/(L(k+1)-L(k-1)); };
            const double m0=sl(j-1)*h,m1=sl(j)*h,t2=t*t,t3=t2*t; d=(2*t3-3*t2+1)*c[j-1].dB+(t3-2*t2+t)*m0+(-2*t3+3*t2)*c[j].dB+(t3-t2)*m1; }
        H[i]=std::max(d,-90.0)*0.11512925464970229; if(i&&i<N/2)H[N-i]=H[i]; }
    fft(H,true); for(size_t i=1;i<N/2;i++){H[i]*=2;H[i+N/2]=0;} fft(H,false); for(auto&x:H)x=std::exp(x); fft(H,true);
    std::vector<float> o((size_t)len); for(int i=0;i<len;i++){ const double w=i<len*3/4?1:.5+.5*std::cos(M_PI*(i-len*.75)/(len*.25)); o[(size_t)i]=(float)(H[(size_t)i].real()*w); } return o; }
// 參考公開的 4x12 G12T-75 近距離收音量測趨勢，自行整理的三種麥克風位置；後三條為其他箱體的公開趨勢（開背 1x12、開背 2x12 Blue、密閉 4x12 V30），皆非特定箱體的量測
constexpr int kCabs=6;
inline const std::vector<Pt>& curve(int k){
    static const std::vector<Pt> c[kCabs]={
     {{50,-14},{63,-8},{80,0},{100,8},{120,9.3},{150,7.5},{200,5.3},{250,2.8},{300,1.3},{400,-.6},{500,-3.5},{630,1},{800,.5},{1000,1.7},{1250,1},{1600,-.3},{2000,1},{2500,5.5},{3150,5.5},{3700,3},{4200,1.2},{5000,3},{6000,2.5},{7000,-2.5},{8000,-8},{10000,-11},{12000,-17},{16000,-27},{20000,-40}},
     {{50,-14},{63,-7.5},{80,.3},{100,8.6},{120,9.8},{150,7.8},{200,5.6},{250,2.8},{300,1.3},{400,-.6},{500,-3.8},{630,1.3},{800,.4},{1000,1.6},{1250,.5},{1600,-.4},{2000,.5},{2500,4.6},{3150,4.6},{3700,1.5},{4200,-1},{5000,-2.5},{6000,-.5},{7000,-6},{8000,-10},{10000,-15},{12000,-19},{16000,-29},{20000,-42}},
     {{50,-13},{63,-6.5},{80,1.2},{100,9.6},{120,10.8},{150,8.4},{200,6},{250,3},{300,1.5},{400,-.6},{500,-4},{630,1.5},{800,.2},{1000,1.2},{1250,-.8},{1600,-1},{2000,-.8},{2500,2.6},{3150,2},{3700,-1},{4200,-4},{5000,-7.5},{6000,-4.5},{7000,-9.5},{8000,-14},{10000,-19},{12000,-23},{16000,-33},{20000,-45}},
     {{50,-17},{63,-11},{80,-4.5},{100,1.5},{120,4},{150,4},{200,2.6},{250,1.6},{300,.8},{400,-.8},{500,-1.8},{630,-.4},{800,.8},{1000,1},{1250,.4},{1600,1.2},{2000,3},{2500,4.6},{3150,5},{3700,3.8},{4200,2.6},{5000,1},{6000,-3.5},{7000,-8},{8000,-12},{10000,-17},{12000,-22},{16000,-32},{20000,-44}},
     {{50,-16},{63,-9.5},{80,-2},{100,4},{120,5.2},{150,4.4},{200,3},{250,1.6},{300,.6},{400,-1.2},{500,-2.2},{630,-.6},{800,.8},{1000,1.2},{1250,1.6},{1600,2.6},{2000,4.6},{2500,6.4},{3150,7},{3700,5.4},{4200,4},{5000,3.4},{6000,.5},{7000,-5},{8000,-10},{10000,-15},{12000,-20},{16000,-30},{20000,-42}},
     {{50,-12},{60,-7},{80,1.5},{100,9},{120,10},{150,7.3},{200,4.7},{250,3.2},{300,1.9},{400,-.6},{500,-2.6},{630,-.6},{800,1},{1000,1.1},{1250,.5},{1600,-1.4},{2000,.8},{2500,1.6},{3150,3},{3700,3.1},{4200,2.6},{5000,1.8},{6000,1},{7000,-4.5},{8000,-14},{10000,-21},{12000,-25},{16000,-34},{20000,-46}}};
    
    return c[std::min(kCabs-1,std::max(0,k))]; }
inline std::vector<float> builtin(int k,double fs){ return minPhase(curve(k),fs,(int)(fs*.0427)&~7); }
// 外部 IR：重新取樣、切掉前端空白（避免額外延遲）、以 300–1000 Hz 能量正規化
inline std::vector<float> fromWav(const std::vector<float>&x,double fsIn,double fs){
    if(x.empty()) return {};
    float pk=0; for(float v:x)pk=std::max(pk,std::fabs(v)); if(pk<1e-6f) return {};
    size_t st=0; while(st<x.size()&&std::fabs(x[st])<pk*.02f)st++; st=st>4?st-4:0;
    const double r=fsIn/fs, bw=std::min(1.0,1.0/r); const int len=std::max(8,(int)std::min((double)(x.size()-st)/r,fs*.085)&~7);
    std::vector<float> o((size_t)len);
    for(int i=0;i<len;i++){ const double p=(double)st+i*r; double s=0; const int c=(int)std::floor(p),W=(int)(24/bw);
        for(int k=c-W;k<=c+W;k++) if(k>=(int)st&&k<(int)x.size()){ const double t=(p-k)*bw, w=std::cos(.5*M_PI*(p-k)/(W+1)); s+=x[(size_t)k]*(std::fabs(t)<1e-9?1:std::sin(M_PI*t)/(M_PI*t))*w*w*bw; }
        const double f=i<len*.8?1:.5+.5*std::cos(M_PI*(i-len*.8)/(len*.2)); o[(size_t)i]=(float)(s*f); }
    double e=0;int n=0; for(double f=300;f<=1000;f*=1.06,n++){ cd a=0; for(int i=0;i<len;i++)a+=(double)o[(size_t)i]*std::polar(1.0,-2*M_PI*f*i/fs); e+=std::norm(a);} const double g=1/std::sqrt(e/n+1e-20); for(auto&v:o)v=(float)(v*g); return o; }
class Fir {
public:
    void set(const std::vector<float>&h){ n=(int)((h.size()+7)&~(size_t)7); c.assign((size_t)n,0.f); for(size_t i=0;i<h.size();i++)c[(size_t)n-1-i]=h[i]; z.assign((size_t)(2*n),0.f); w=0; }
    void reset() noexcept { std::fill(z.begin(),z.end(),0.f); w=0; }
    void swap(Fir&o) noexcept { c.swap(o.c); z.swap(o.z); std::swap(n,o.n); std::swap(w,o.w); }
    inline float process(float x) noexcept { if(!n)return x; z[(size_t)w]=z[(size_t)(w+n)]=x; if(++w==n)w=0;
        const float*a=z.data()+w,*b=c.data(); float s[16]={}; int i=0; for(;i+16<=n;i+=16) for(int k=0;k<16;k++) s[k]+=a[i+k]*b[i+k];
        float t=0; for(;i<n;i++)t+=a[i]*b[i]; for(float v:s)t+=v; return t; }
private: std::vector<float> c,z; int n=0,w=0;
};
}
