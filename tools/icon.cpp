// 產生 App 圖示 assets/icon.png（1024×1024，macOS 圓角方形版面）。用法：make_icon 輸出.png
#include "app/PedalArt.h"
using namespace juce; using namespace art;
int main(int argc,char**argv){ if(argc<2) return 1; ScopedJuceInitialiser_GUI init; constexpr int N=1024; constexpr float M=100,B=824,R=186;
    Image im=shade(N,N,[](float X,float Y){ const float x=X-M,y=Y-M; const float d=box(x,y,B,B,R); const float sh=.34f*smooth(-26,16,box(x,y-12,B,B,R)); if(d<-1) return px({0,0,0},sh);
        const float b=46,t=sat(d/b),e=1.5f,gx=(box(x+e,y,B,B,R)-box(x-e,y,B,B,R))/(2*e),gy=(box(x,y+e,B,B,R)-box(x,y-e,B,B,R))/(2*e),sl=t<1?std::sqrt(std::max(0.f,1-t*t))*1.0f:0; const V n=norm({-gx*sl,-gy*sl,std::max(.2f,1-.75f*sl)});
        const V fn=norm({(hash((int)X,(int)Y,51)-.5f)*1.5f,(hash((int)X,(int)Y,52)-.5f)*1.5f,1}); const float spark=std::pow(sat(dot(fn,Hv)),50.f)*(hash((int)X,(int)Y,50)>.8f?1.f:.1f); const float pool=.62f+1.0f*std::exp(-(std::pow((x-250)/520,2.f)+std::pow((y-130)/480,2.f)));
        V c=mix(hex(0x12606b),hex(0x07303d),y/B)*(sat(dot(n,L))/L.z*pool*1.45f+.14f)+hex(0x7fd4d8)*(spark*.16f*pool)+hex(0xfff0d8)*(std::pow(sat(dot(n,Hv)),60.f)*.18f*pool); const float a=smooth(-1,.6f,d); return px(c*a,std::max(a,sh)); });
    Graphics g(im); const Point<float> c(512,428); const float K=206;
    for(int i=0;i<=10;i++){ const float a=kA0+(kA1-kA0)*(float)i/10; const Point<float> q(std::sin(a),-std::cos(a)); g.setColour(cream); g.drawLine({c+q*(K+26),c+q*(K+(i%5?46.f:54.f))},i%5?9.f:12.f); }
    const float S=K/KR; const Image k=knob(KR,.78f,S); g.drawImageAt(k,(int)(c.x-(float)k.getWidth()/2),(int)(c.y-(float)k.getHeight()/2));
    Path w; for(float x=196;x<=828;x+=1){ const float t=(x-196)/632,ph=t*MathConstants<float>::twoPi*3.5f,dr=mix(6,.4f,smooth(.34f,.60f,t)); const float y=772-58*(t<.45f?1.f:std::exp(-(t-.45f)*2.3f))*std::tanh(dr*std::sin(ph))/std::tanh(dr); x==196?w.startNewSubPath(x,y):w.lineTo(x,y); }
    ColourGradient q(amber.brighter(.25f),196,0,mint,828,0,false); q.addColour(.40,amber.brighter(.25f)); q.addColour(.62,mint); g.setGradientFill(q); for(float u=92;u>=22;u-=3){ g.setOpacity(.006f+.030f*std::pow(1-(u-22)/70,2.f)); g.strokePath(w,PathStrokeType(u,PathStrokeType::curved,PathStrokeType::rounded)); } g.setOpacity(1); g.strokePath(w,PathStrokeType(20,PathStrokeType::curved,PathStrokeType::rounded));
    File f=File::getCurrentWorkingDirectory().getChildFile(String(argv[1])); f.deleteFile(); FileOutputStream s(f); return PNGImageFormat().writeImageToStream(im,s)?0:1; }
