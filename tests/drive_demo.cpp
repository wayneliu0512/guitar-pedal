// Omni Drive → AC30 模型（暫代真實 Vox 音箱）的試聽檔：drive_demo 輸入DI.wav（48k 16-bit 單聲道，由 demo 產生） 輸出資料夾
#include "../pedal/Drive.h"
#include "../dsp/Engine.h"
#include <cstdio>
#include <memory>
#include <string>
int main(int c,char**v){ if(c<3) return 1; FILE*f=fopen(v[1],"rb"); if(!f) return 1; unsigned char h[44]; if(fread(h,1,44,f)!=44) return 1; std::vector<float> x; int16_t s; while(fread(&s,2,1,f)==1) x.push_back(s/32767.f); fclose(f); const int N=(int)x.size(); auto D=std::make_unique<drv::Engine>(); auto A=std::make_unique<::Engine>();
  x.resize(x.size()+96000,0.f); const int M=(int)x.size(); *(uint32_t*)(h+40)=(uint32_t)M*2; *(uint32_t*)(h+4)=36+(uint32_t)M*2; (void)N;
  struct P{const char*n;int mode;float k[3];int rev;float mix,dec;}; const P ps[]={{"sl-super-lead-dry",drv::kSuperLead,{.45f,.6f,.5f},0,0,0},{"sl-super-lead-spring",drv::kSuperLead,{.3f,.6f,.5f},rev::kSpring,.4f,.4f},{"sl-super-lead-plate",drv::kSuperLead,{.45f,.6f,.5f},rev::kPlate,.35f,.4f},{"sl-super-bass-hall",drv::kSuperBass,{.6f,.6f,.5f},rev::kHall,.35f,.4f},{"clean-spring",-1,{.4f,.6f,.5f},rev::kSpring,.4f,.4f}};
  for(auto&p:ps){ std::vector<float> y(x),z(x.size()); auto&q=D->prm; q.bypass=p.mode<0; if(p.mode>=0) q.mode=p.mode; for(int i=0;i<3;i++) q.knob[i]=p.k[i]; q.revType=p.rev; q.revMix[p.rev]=p.mix; q.revDecay[p.rev]=p.dec; D->prepare(48000); D->process(x.data(),y.data(),M);
    A->select(kAC30); A->prm.gateOn=false; A->prm.knob[kAC30][sGain]=.32f; A->prm.outputDb=-4; A->prepare(48000,1); A->setCab(kAC30,cab::builtin(kCabFor[kAC30],48000)); A->process(y.data(),z.data(),M);
    double e=0,pk=0,pv=0; for(float q:z){ e+=q*q; pk=std::max(pk,(double)std::fabs(q)); } for(float q:y) pv=std::max(pv,(double)std::fabs(q)*4.363); const double g=std::min(.9/pk,.1/std::sqrt(e/M)); for(float&q:z) q*=(float)g; printf("%-22s 送進音箱峰值 %.2f V  輸出 rms %.1f dB\n",p.n,pv,10*log10(e/M));
    FILE*o=fopen((std::string(v[2])+"/"+p.n+".wav").c_str(),"wb"); fwrite(h,1,44,o); for(float q:z){ s=(int16_t)std::lrint(q*32767); fwrite(&s,2,1,o); } fclose(o); } }
