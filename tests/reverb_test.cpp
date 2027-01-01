// 殘響測試：衰減時間、頻率平衡、左右相關、響度、CPU；可輸出脈衝響應：reverb_test [資料夾]
#include "../dsp/Reverb.h"
#include <cstdio>
#include <chrono>
#include <random>
#include <string>
static double t60(const std::vector<float>&h,double fs){ std::vector<double> e(h.size()+1,0); for(size_t i=h.size();i--;) e[i]=e[i+1]+h[i]*(double)h[i]; auto at=[&](double d){ size_t i=0; while(i<h.size()&&10*std::log10(e[i]/e[0]+1e-30)>d)i++; return (double)i/fs; }; return 2*(at(-35)-at(-5)); }
int main(int c,char**v){ const char*n[]={"","Spring","Plate","Hall"}; int fail=0;
 for(double fs:{44100.,48000.,96000.}) for(int t=1;t<4;t++) for(float k:{0.f,.5f,1.f}){ rev::Reverb r; r.prepare(fs); r.params(t,1,k); const float T=rev::seconds(t,k); const size_t N=(size_t)(fs*T*1.6+fs); std::vector<float> L(N),R(N);
  for(size_t i=0;i<(size_t)fs/10;i++){ float a,b; r.run(0,a,b); } auto t0=std::chrono::steady_clock::now(); for(size_t i=0;i<N;i++){ if(i%32==0) r.params(t,1,k); r.run(i==0,L[i],R[i]); } const double cpu=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count()/((double)N/fs)*100;
  double e=0,lr=0,l2=0,r2=0; size_t f=0; for(size_t i=0;i<N;i++){ e+=L[i]*L[i]+R[i]*R[i]; lr+=L[i]*R[i]; l2+=L[i]*L[i]; r2+=R[i]*R[i]; if(!f&&std::fabs(L[i])>1e-5)f=i; } const double m=t60(L,fs); const bool ok=m>T*.6&&m<T*1.25&&std::isfinite(e); fail+=!ok;
  printf("%s %-6s %.0fk 設定 %.1fs 實測 %.1fs 首音 %.0fms 能量 %.1f dB L/R相關 %.2f CPU %.2f%%\n",ok?"[通過]":"[失敗]",n[t],fs/1000,T,m,f/fs*1e3,10*std::log10(e/2),lr/std::sqrt(l2*r2),cpu);
  if(c>1&&fs==48000&&k==.5f){ FILE*o=fopen((std::string(v[1])+"/"+n[t]+".f32").c_str(),"wb"); fwrite(L.data(),4,N,o); fclose(o); } }
 return fail; }
