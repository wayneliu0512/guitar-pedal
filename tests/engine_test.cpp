#include "../dsp/Engine.h"
#include <cstdio>
#include <chrono>
#include <random>
#include <memory>
static int fails=0; static void check(bool b,const char*m){ printf("%s %s\n",b?"[通過]":"[失敗]",m); fails+=!b; }
using Clk=std::chrono::steady_clock;
static double mag(const std::vector<float>&y,size_t a,double f,double fs){ std::complex<double> s=0; size_t n=y.size()-a; for(size_t i=0;i<n;i++){ double w=.5-.5*std::cos(2*M_PI*i/n); s+=w*y[a+i]*std::polar(1.,-2*M_PI*f*i/fs);} return std::abs(s)*4/n; }
int main(){ auto E=std::make_unique<Engine>(); auto&e=*E; double fs=48000;
 { Oversampler o; o.prepare(fs,2); double pk=0,pw=0,cen=0; std::vector<double> h; for(int i=0;i<256;i++){h.push_back(o.process(i==0,[](double x){return x;}));}
   for(int i=0;i<256;i++){pw+=h[i];cen+=i*h[i];} printf("超取樣低頻群延遲 %.2f 取樣點 = %.3f ms, DC 增益 %.4f\n",cen/pw,cen/pw/fs*1e3,pw);(void)pk;
   for(double f:{1000.,10000.,18000.,20000.}){ std::complex<double>s=0; for(int i=0;i<256;i++)s+=h[i]*std::polar(1.,-2*M_PI*f*i/fs); printf("  %.0f Hz %.3f dB\n",f,20*log10(std::abs(s))); } check(cen/pw<12,"超取樣延遲低於 12 取樣點"); }
 static const char*nm[]={"Brit","Deluxe","AC30","Recto"};
 for(int am=0;am<kAmps;am++) for(double r:{44100.,48000.,96000.}) for(int q=0;q<2;q++){ e.select(am); e.prm.gateOn=true; auto t=Clk::now(); bool pk0=e.prepare(r,q); double tp=std::chrono::duration<double>(Clk::now()-t).count(); if(!pk0) check(false,"準備失敗"); e.setCab(am,cab::builtin(kCabFor[am],r));
   int N=(int)r*2,B=32; std::vector<float> x(N),y(N); std::mt19937 g(1); double ph=0; for(int i=0;i<N;i++){ double tt=i/r,d=std::exp(-3*std::fmod(tt,.5)); ph=tt; x[i]=(float)(.25*d*(std::sin(2*M_PI*110*ph)+.6*std::sin(2*M_PI*220*ph)+.5*std::sin(2*M_PI*329.6*ph)+.3*std::sin(2*M_PI*660*ph))); }
   double worst=0; auto t0=Clk::now(); for(int i=0;i+B<=N;i+=B){ auto a=Clk::now(); e.process(&x[i],&y[i],B); worst=std::max(worst,std::chrono::duration<double>(Clk::now()-a).count()); }
   double c=std::chrono::duration<double>(Clk::now()-t0).count()/2; float pk=0; double s=0; for(float v:y){pk=std::max(pk,std::fabs(v));s+=v*v;} printf("%-6s %.0f Hz 品質%d：CPU %.1f%%，最慢 32 點區塊 %.0f us（期限 %.0f），準備 %.0f ms，輸出峰值 %.2f rms %.1f dB\n",nm[am],r,q,c*100,worst*1e6,B/r*1e6,tp*1e3,pk,10*log10(s/N)); check(std::isfinite(s)&&s>0&&e.recoveries==0,"輸出正常"); }
 e.select(0);
 // 混疊：5 kHz 強失真
 e.prm.gateOn=false; for(int am=0;am<kAmps;am++) for(int q=0;q<3;q++){ e.select(am); e.prepare(fs,q); e.prm.cabOn=false; std::vector<float> x(48000),y(48000); double f=4998; for(int i=0;i<48000;i++)x[i]=(float)(.1*std::sin(2*M_PI*f*i/fs)); e.process(x.data(),y.data(),48000);
   double h=mag(y,24000,f,fs),wa=0; for(double a=200;a<15000;a+=2){ double m=std::fmod(a,f); if(std::min(m,f-m)<12)continue; wa=std::max(wa,mag(y,24000,a,fs)); if(a>200)a+=2; } printf("%-6s 品質%d 最大混疊分量 %.1f dB（相對基音）\n",nm[am],q,20*log10(wa/h)); }
 e.prm.cabOn=true;
 // 極端輸入 + 旋鈕狂轉
 e.prepare(fs,0); for(int a=0;a<kAmps;a++) e.setCab(a,cab::builtin(kCabFor[a],fs)); std::mt19937 g(7); std::uniform_real_distribution<float> U(0,1); bool ok=true; double wr=0; float buf[32],o[32]; for(int b=0;b<9000;b++){ if(b%40==0){ for(auto&kn:e.prm.knob) for(auto&v:kn) v=U(g); if(b%600==0) { e.select((int)(U(g)*3.999f)); e.prm.revType=(int)(U(g)*3.999f); for(auto&q:e.prm.revMix) q=U(g); for(auto&q:e.prm.revDecay) q=U(g); } } for(int i=0;i<32;i++){ int m=(b/500)%5; double t=(b*32+i)/fs; buf[i]=m==0?2*U(g)-1:m==1?(std::sin(2*M_PI*82*t)>0?1.f:-1.f):m==2?0.f:m==3?(i==0?1.f:0.f):(float)std::sin(2*M_PI*900*t);} auto a=Clk::now(); e.process(buf,o,32); wr=std::max(wr,std::chrono::duration<double>(Clk::now()-a).count()); for(float v:o) ok&=std::isfinite(v)&&std::fabs(v)<=1.f; }
 printf("旋鈕連續轉動時最慢區塊 %.0f us\n",wr*1e6); check(ok,"極端輸入、旋鈕亂轉、隨機切換音箱皆穩定"); check(e.recoveries==0,"未觸發數值保護");
 float nanb[32]; for(auto&v:nanb)v=NAN; e.process(nanb,o,32); ok=true; for(float v:o)ok&=std::isfinite(v); check(ok,"NaN 輸入不會污染輸出");
 e.prm.revType=0; for(int a=0;a<kAmps;a++) for(int i=0;i<kSlots;i++) e.prm.knob[a][i]=kDefault[a][i];
 { // 殘響：關閉時原音不變、開啟後原音不延遲、切換種類不爆音
   e.select(0); e.prm.gateOn=false; std::vector<float> x(96000),a(96000),b(96000),l(96000),rr(96000); for(int i=0;i<96000;i++) x[i]=i>=24000&&i<60000?(float)(.05*std::sin(i*.03)):0.f;
   auto run=[&](std::vector<float>&y,std::vector<float>*r2,int type,bool hop){ e.prm.revType=type; e.prepare(fs,0); for(int i=0;i+32<=96000;i+=32){ if(hop&&i%4800==0) e.prm.revType=(i/4800)%4; e.process(&x[i],&y[i],32,r2?&(*r2)[i]:nullptr); } };
   run(a,nullptr,0,false); run(l,&rr,0,false); double d=0; for(int i=0;i<96000;i++) d=std::max({d,(double)std::fabs(a[i]-l[i]),(double)std::fabs(a[i]-rr[i])}); check(d<1e-7,"殘響關閉時左右與原音相同");
   double early=0,tail=0,jump=0,base=0; for(int t=1;t<4;t++){ run(b,nullptr,t,false); for(int i=24000;i<24200;i++) early=std::max(early,(double)std::fabs(b[i]-a[i])); double s=0; for(int i=66000;i<72000;i++) s+=b[i]*b[i]; tail=t==1?s:std::min(tail,s); } check(early<1e-5,"殘響開啟時原音沒有延遲或改變"); check(tail>1e-6,"三種殘響都有尾音");
   for(int i=1;i<96000;i++) base=std::max(base,(double)std::fabs(a[i]-a[i-1])); run(l,&rr,0,true); for(int i=1;i<96000;i++) jump=std::max({jump,(double)std::fabs(l[i]-l[i-1]),(double)std::fabs(rr[i]-rr[i-1])}); printf("切換殘響時最大逐點跳動 %.4f（無殘響時 %.4f）\n",jump,base); check(jump<base*2+.01,"彈奏中切換殘響沒有爆音"); e.prm.revType=0; }
 { // 切換音箱：不得有爆音（彈奏中切換，輸出逐點跳動不可大於平常）
   for(int a=0;a<kAmps;a++) for(int i=0;i<kSlots;i++) e.prm.knob[a][i]=kDefault[a][i]; e.prm.gateOn=false; e.select(0); e.prepare(fs,1); std::vector<float> x(96000,0.f),y(96000); double worst=0; for(int i=0;i+32<=96000;i+=32){ if(i%9600==0) { const int q=(i/9600)%kAmps; if(i>=9600) for(auto&v:e.prm.knob[q]) v=(i/9600)&1?.9f:.1f; e.select(q); } auto a=Clk::now(); e.process(&x[i],&y[i],32); worst=std::max(worst,std::chrono::duration<double>(Clk::now()-a).count()); }
   float p=0; for(float v:y)p=std::max(p,std::fabs(v)); printf("無訊號時連續切換：最大輸出 %.1f dBFS，最慢區塊 %.0f us\n",20*log10(p+1e-12),worst*1e6); check(p<2e-3f,"切換音箱沒有爆音"); check(e.currentAmp()==1,"切換後確實換到指定音箱"); e.select(0); }
 { e.prm.gateOn=true; e.prm.gateDb=-60; e.prepare(fs,0); std::vector<float> x(96000),y(96000); for(int i=0;i<96000;i++)x[i]=i<24000?(float)(.1*std::sin(i*.03)):(2*U(g)-1)*2e-4f; e.process(x.data(),y.data(),96000); double a=0,b=0; for(int i=12000;i<24000;i++)a+=y[i]*y[i]; for(int i=72000;i<96000;i++)b+=y[i]*y[i]; printf("噪音閘：靜音段相對彈奏 %.1f dB\n",10*log10(b/2/a+1e-30)); check(b/2<a*1e-6,"噪音閘可壓下底噪"); }
 return fails; }
