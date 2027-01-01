// 列出各款靜態工作點，供與線路圖標示電壓比對；並量測輸出功率與運算量
#include "../dsp/Amps.h"
#include <cstdio>
#include <chrono>
template<class A> void run(const char*n,const char*ref,double Z,amp::Knobs k){ auto a=std::make_unique<A>(); const double fs=192000; bool ok=a->prepare(fs,k);
 printf("== %s prepare=%d sizes pre C%zu/%d pow %zu/%d\n",n,ok,a->pre.c.Cs.size()+a->pre.c.Ls.size(),(int)a->pre.c.sizesOk(),a->pow.c.Cs.size()+a->pow.c.Ls.size(),(int)a->pow.c.sizesOk()); if(!ok)return;
 auto&p=a->pre.c.p; int N=(int)a->pre.c.Ps.size()/2; for(int t=0;t<N;t++) printf("  前級%d Vgk %.2f Vpk %.0f Ip %.2fmA\n",t+1,p[2*t],p[2*t+1],a->pre.c.cur[2*t+1]*1e3); auto&q=a->pow.c; printf("  倒相 Vpk %.0f/%.0f Ip %.2f/%.2f mA；功率管每邊 %.0f mA、螢幕 %.0f V、Vk %.1f；B+ %.0f 分壓 %.0f %.0f %.0f；驅動 %.0f\n  圖面：%s\n",q.p[1],q.p[3],q.cur[1]*1e3,q.cur[3]*1e3,q.cur[5]*1e3,a->pow.vs[0],a->pow.vk,a->bMain,a->v[0],a->v[1],a->v[2],a->drv,ref);
 for(double in:{.001,.01,.05,.2,1.0}){ double s=0; int M=(int)fs/2; a->prepare(fs,k); auto t0=std::chrono::steady_clock::now(); for(int i=0;i<M;i++){ double y=a->process(in*std::sin(2*M_PI*330*i/fs)); if(i>M/2)s+=y*y; } double dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count(); printf("  輸入 %.3fV → %.1f W  迭代上限 %d  CPU %.0f%%  B+ %.0f\n",in,s/(M/2)/Z,a->maxIters,dt*200,a->bMain); } }
int main(){ run<amp::Jcm800>("JCM800","V1 屏 280 / 陰極隨耦 190",16,{.6,.5,.6,.6,.6,.5}); run<amp::Deluxe>("Deluxe Reverb","各級屏 170-180、陰極 1.3；倒相屏 170/180 陰極 77；B+ 420 325 280",8,{.6,.5,.5,.6,1,.5}); run<amp::AC30>("AC30 TB","V1 屏 170 陰極 1.6；TB 屏 180 陰極 1.65；倒相屏 230 陰極 56.5；Vk 10；B+ 320 290 280",16,{.6,.5,.5,.5,1,.5}); run<amp::Recto>("Dual Rectifier","V1A 200/1.6 V2A 280/2 V2B 384/5 V3A 213/1.6 隨耦 216 倒相屏 280；每支 34 mA",16,{.6,.5,.5,.5,.4,.5}); }
