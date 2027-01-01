// 與 Marshall 1981 年 2203 規格表比對（小訊號響應、靈敏度、輸出功率）
#include "../dsp/Amps.h"
#include <cstdio>
#include <complex>
#include <memory>
const double fs=192000;
static double mag(amp::Jcm800&h,amp::Knobs k,double f,double a=1e-5){ h.prepare(fs,k); std::complex<double> s=0; const int N=(int)(fs*.35); const double per=std::floor(.1*f)/f*fs; for(int n=0;n<N;n++){ double y=h.process(a*std::sin(2*M_PI*f*n/fs)); if(n>=N-per)s+=y*std::polar(1.,-2*M_PI*f*n/fs);} return 20*std::log10(std::abs(s)*2/per/a); }
int main(){ auto H=std::make_unique<amp::Jcm800>(); auto&h=*H; amp::Knobs f{1,1,1,1,1,1}; h.prepare(fs,f);
 auto&p=h.pre.c.p;auto&i=h.pre.c.cur; for(int t=0;t<4;t++)printf("V%d: Vgk %.2f Vpk %.1f Ip %.2f mA\n",t+1,p[2*t],p[2*t+1],i[2*t+1]*1e3); printf("B+ %.0f 分壓 %.0f %.0f 隨耦陰極 %.0f；EL34 每支 %.0f mA\n",h.bMain,h.v[0],h.v[1],h.drv,h.pow.c.cur[5]*500);
 struct T{const char*n;double amp::Knobs::*m;double f,ref;}; for(T t:{T{"Treble",&amp::Knobs::treble,10000,35},T{"Middle",&amp::Knobs::mid,600,9.5},T{"Bass",&amp::Knobs::bass,50,15},T{"Presence",&amp::Knobs::presence,3000,6}}){ for(double o:{0.,.5,1.}){ amp::Knobs k{.5,o,o,o,.5,o}; k.*(t.m)=1; double a=mag(h,k,t.f); k.*(t.m)=0; printf("%s %.0fHz 其餘旋鈕 %.0f：模型 %.1f dB／規格 %.1f dB\n",t.n,t.f,o*10,a-mag(h,k,t.f),t.ref);} }
 double g=mag(h,f,1000); const double v115=std::sqrt(115*16.); printf("全開 1kHz 增益 %.1f dB → 115W 所需輸入約 %.3f mV rms（規格 0.15 mV）\n",g,v115/std::pow(10,g/20)*1e3);
 amp::Knobs c{.3,.5,.5,.5,1,.5}; for(double a=.001;a<.2;a*=1.4){ h.prepare(fs,c); const int N=(int)fs/2; const double w=2*M_PI*1000/fs; std::complex<double> H1=0; double e=0; for(int n=0;n<N;n++){ double y=h.process(a*std::sin(w*n)); if(n>=N/2){e+=y*y;H1+=y*std::polar(1.,-w*n);} } double r2=e/(N/2), h1=2*std::norm(H1)/(double)(N/2)/(N/2); printf("  輸出 %.0f W THD %.1f%%\n",r2/16,100*std::sqrt(std::max(0.,r2-h1)/h1)); } }
