// 用合成吉他（Karplus-Strong）跑整條訊號鏈，輸出 WAV 供試聽：demo 輸出資料夾
#include "../dsp/Engine.h"
#include <cstdio>
#include <memory>
#include <random>
#include <string>
static void wav(const std::string&p,const std::vector<float>&x,int fs,int ch=1){ FILE*f=fopen(p.c_str(),"wb"); if(!f)return; auto w=[&](uint32_t v,int n){fwrite(&v,1,(size_t)n,f);}; uint32_t b=(uint32_t)x.size()*2; fwrite("RIFF",1,4,f);w(36+b,4);fwrite("WAVEfmt ",1,8,f);w(16,4);w(1,2);w((uint32_t)ch,2);w((uint32_t)fs,4);w((uint32_t)(fs*2*ch),4);w((uint32_t)(2*ch),2);w(16,2);fwrite("data",1,4,f);w(b,4); for(float v:x){int16_t s=(int16_t)std::lrint(std::max(-1.f,std::min(1.f,v))*32767);fwrite(&s,2,1,f);} fclose(f); }
struct Str{ std::vector<double> d; size_t i=0; double lp=0,al=0,ap=0,g=.996; 
 void pluck(double f,double fs,double v,double dec,std::mt19937&r){ const double per=fs/f-.5; size_t n=(size_t)(per-.3); al=(1-(per-n))/(1+(per-n)); d.assign(n,0); std::uniform_real_distribution<double>U(-1,1); double s=0; for(auto&x:d){ s+=.45*(U(r)-s); x=s*v; } const size_t c=(size_t)(n*.14); auto e=d; for(size_t k=0;k<n;k++) d[k]=e[k]-.9*e[(k+n-c)%n]; i=0; g=std::pow(.001,1/(f*dec)); }
 double tick(){ if(d.empty())return 0; double x=d[i]; double y=.5*(x+lp)*g; lp=x; double z=al*(y-ap)+x1; x1=y; ap=z; d[i]=z; i=(i+1)%d.size(); return x; } double x1=0; };
int main(int c,char**v){ const double fs=48000; const std::string dir=c>1?v[1]:"."; std::mt19937 r(3); std::vector<float> di; Str s[6];
 struct Ev{double t; std::vector<int> m; double dec,vel;}; std::vector<Ev> ev; double t=.1; auto pw=[](int n){return std::vector<int>{n,n+7,n+12};};
 // 原創示範：悶音節奏 + 強力和弦 + 單音
 for(int bar=0;bar<2;bar++){ for(int k=0;k<3;k++){ev.push_back({t,pw(45),.12,.8});t+=.16;} ev.push_back({t,pw(48),1.2,1});t+=.48; ev.push_back({t,pw(50),1.2,1});t+=.48; for(int k=0;k<2;k++){ev.push_back({t,pw(45),.12,.8});t+=.16;} ev.push_back({t,pw(43),1.5,1});t+=.8; }
 ev.push_back({t,{45,52,57,61,64},4,.9}); t+=2.0; for(int n:{69,72,74,76,79,76,74,72,69}){ ev.push_back({t,{n},2.5,1}); t+=.24; } t+=1.2;
 size_t e=0; double lp=0,lp2=0; for(int i=0;i<(int)(t*fs);i++){ while(e<ev.size()&&ev[e].t*fs<=i){ for(auto&q:s)q.g*=.9; for(size_t k=0;k<6;k++){ if(k<ev[e].m.size()) s[k].pluck(440*std::pow(2.,(ev[e].m[k]-69)/12.),fs,ev[e].vel,ev[e].dec,r); else s[k].d.clear(); } e++; }
  double x=0; for(auto&q:s)x+=q.tick(); lp+=.42*(x-lp); lp2+=.42*(lp-lp2); di.push_back((float)(.11*lp2)); }
 wav(dir+"/0-DI.wav",di,(int)fs); auto E=std::make_unique<Engine>();
 struct P{const char*n;int a;float k[6],o;}; // gain,bass,mid,treble,master,presence
 const P ps[]={{"1-brit-crunch",kBrit,{.35f,.5f,.6f,.6f,.45f,.5f},-6},{"2-brit-classic-rock",kBrit,{.6f,.5f,.6f,.6f,.35f,.5f},-6},{"3-brit-lead",kBrit,{.9f,.45f,.7f,.6f,.4f,.55f},-7},
  {"4-deluxe-clean",kDeluxe,{.3f,.5f,.5f,.6f,1,.5f},-3},{"5-deluxe-edge",kDeluxe,{.5f,.45f,.5f,.6f,1,.5f},-6},{"5b-deluxe-full",kDeluxe,{.8f,.3f,.5f,.65f,1,.5f},-8},
  {"6-ac30-chime",kAC30,{.3f,.45f,.5f,.6f,1,.3f},-5},{"7-ac30-breakup",kAC30,{.55f,.45f,.5f,.6f,1,.4f},-6},{"7b-ac30-full",kAC30,{.9f,.3f,.5f,.6f,1,.5f},-7},
  {"8-recto-rhythm",kRecto,{.6f,.5f,.4f,.6f,.3f,.5f},-6},{"9-recto-lead",kRecto,{.75f,.45f,.65f,.55f,.3f,.45f},-6},{"9b-recto-crunch",kRecto,{.35f,.5f,.55f,.6f,.35f,.5f},-8}};
 for(const auto&p:ps){ auto&q=E->prm; E->select(p.a); for(int i=0;i<6;i++) q.knob[p.a][i]=p.k[i]; q.outputDb=p.o; E->prepare(fs,1); E->setCab(p.a,cab::builtin(kCabFor[p.a],fs)); std::vector<float> y(di.size()); E->process(di.data(),y.data(),(int)di.size());
  float pk=0;double e2=0;for(float z:y){pk=std::max(pk,std::fabs(z));e2+=z*z;} float ip=0;for(float z:di)ip=std::max(ip,std::fabs(z)); printf("%-20s DI峰值 %.2f 輸出峰值 %.2f rms %.1f dB\n",p.n,ip,pk,10*log10(e2/y.size())); wav(dir+"/"+p.n+".wav",y,(int)fs); } 
 const struct { const char*n; int a,t; float mix,dec,k[6],o; } rs[]={{"r1-deluxe-spring",kDeluxe,rev::kSpring,.35f,.5f,{.35f,.5f,.5f,.6f,1,.5f},-5},{"r2-ac30-plate",kAC30,rev::kPlate,.35f,.5f,{.45f,.45f,.5f,.6f,1,.35f},-6},{"r3-brit-lead-hall",kBrit,rev::kHall,.35f,.5f,{.9f,.45f,.7f,.6f,.4f,.55f},-8}};
 di.resize(di.size()+(size_t)(2.5*fs),0.f);
 for(const auto&p:rs){ auto&q=E->prm; E->select(p.a); for(int i=0;i<6;i++) q.knob[p.a][i]=p.k[i]; q.outputDb=p.o; q.revType=p.t; q.revMix[p.t]=p.mix; q.revDecay[p.t]=p.dec; E->prepare(fs,1); E->setCab(p.a,cab::builtin(kCabFor[p.a],fs)); std::vector<float> l(di.size()),r2(di.size()),y; E->process(di.data(),l.data(),(int)di.size(),r2.data()); for(size_t i=0;i<l.size();i++){ y.push_back(l[i]); y.push_back(r2[i]); } wav(dir+"/"+p.n+".wav",y,(int)fs,2); }
}
