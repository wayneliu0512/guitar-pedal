// Omni Drive → AC30 模型（暫代真實 Vox 音箱）的試聽檔：drive_demo 輸入DI.wav（48k 16-bit 單聲道，由 demo 產生） 輸出資料夾
#include "../pedal/Drive.h"
#include "../dsp/Engine.h"
#include <cstdio>
#include <memory>
#include <string>
int main(int c,char**v){ if(c<3) return 1; FILE*f=fopen(v[1],"rb"); if(!f) return 1; unsigned char h[44]; if(fread(h,1,44,f)!=44) return 1; std::vector<float> x; int16_t s; while(fread(&s,2,1,f)==1) x.push_back(s/32767.f); fclose(f); const int N=(int)x.size(); auto D=std::make_unique<drv::Engine>(); auto A=std::make_unique<::Engine>();
  struct P{const char*n;int voice;float k[4];}; const P ps[]={{"0-direct",-1,{}},{"1-open-blues",drv::kOpen,{.35f,.65f,.55f,.55f}},{"2-smooth-lead",drv::kSmooth,{.65f,.65f,.55f,.6f}},{"3-stack-rhythm",drv::kStack,{.35f,.4f,.55f,.55f}},{"4-stack-lead",drv::kStack,{.7f,.45f,.45f,.55f}},{"6-sl-super-lead",drv::kSL,{.45f,.667f,.6f,.55f}},{"7-sl-super-bass",drv::kSL,{.6f,0,.6f,.55f}},{"5-clean-boost",drv::kOpen,{0,.5f,.7f,.75f}}};
  for(auto&p:ps){ std::vector<float> y(x),z(x.size()); if(p.voice>=0){ D->prm.voice=p.voice; for(int i=0;i<4;i++) D->prm.knob[p.voice][i]=p.k[i]; D->prepare(48000); D->process(x.data(),y.data(),N); }
    A->select(kAC30); A->prm.gateOn=false; A->prm.knob[kAC30][sGain]=.32f; A->prm.outputDb=-4; A->prepare(48000,1); A->setCab(kAC30,cab::builtin(kCabFor[kAC30],48000)); A->process(y.data(),z.data(),N);
    double e=0,pk=0,pv=0; for(float q:z){ e+=q*q; pk=std::max(pk,(double)std::fabs(q)); } for(float q:y) pv=std::max(pv,(double)std::fabs(q)*4.363); const double g=std::min(.9/pk,.1/std::sqrt(e/N)); for(float&q:z) q*=(float)g; printf("%-16s 送進音箱峰值 %.2f V  輸出 rms %.1f dB\n",p.n,pv,10*log10(e/N));
    FILE*o=fopen((std::string(v[2])+"/"+p.n+".wav").c_str(),"wb"); fwrite(h,1,44,o); for(float q:z){ s=(int16_t)std::lrint(q*32767); fwrite(&s,2,1,o); } fclose(o); } }
