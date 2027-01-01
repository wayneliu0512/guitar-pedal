#pragma once
// 踏板外觀：桌面、外殼、旋鈕、腳踏開關與燈號都用程式逐像素打光，不使用圖片素材。光源固定在左上方。
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <memory>
#include <atomic>
#include <thread>
#include <vector>
#include "Lettering.h"
namespace art {
using namespace juce;
constexpr int W=960,H=664; constexpr float VX=30,VY=26,VW=900,VH=570;   // 可視範圍：踏板置中，其餘是桌面
 constexpr float PX=100,PY=66,PW=760,PH=490,PR=26;   // 視窗與外殼
struct V{ float x,y,z; }; inline V operator*(V a,float k){ return {a.x*k,a.y*k,a.z*k}; } inline V operator+(V a,V b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline float dot(V a,V b){ return a.x*b.x+a.y*b.y+a.z*b.z; } inline V norm(V a){ return a*(1/std::sqrt(dot(a,a)+1e-12f)); }
inline float sat(float x){ return x<0?0:x>1?1:x; } inline float smooth(float a,float b,float x){ x=sat((x-a)/(b-a)); return x*x*(3-2*x); } inline float mix(float a,float b,float t){ return a+(b-a)*t; } inline V mix(V a,V b,float t){ return a*(1-t)+b*t; }
inline V hex(uint32 c){ auto f=[](uint32 v){ return std::pow((float)v/255.f,2.2f); }; return {f((c>>16)&255),f((c>>8)&255),f(c&255)}; }
inline float hash(int x,int y,int s=0){ uint32 h=(uint32)x*374761393u+(uint32)y*668265263u+(uint32)s*2147483647u; h=(h^(h>>13))*1274126177u; return (float)((h^(h>>16))&0xffffff)/16777215.f; }
inline float noise(float x,float y,int s=0){ const int i=(int)std::floor(x),j=(int)std::floor(y); float u=x-(float)i,v=y-(float)j; u=u*u*(3-2*u); v=v*v*(3-2*v); return mix(mix(hash(i,j,s),hash(i+1,j,s),u),mix(hash(i,j+1,s),hash(i+1,j+1,s),u),v); }
inline float fbm(float x,float y,int s=0){ return .55f*noise(x,y,s)+.27f*noise(x*2.1f,y*2.1f,s+1)+.18f*noise(x*4.3f,y*4.3f,s+2); }
inline PixelARGB px(V c,float a=1){ auto g=[](float v){ v=v/(1+.18f*v); return std::pow(sat(v),1/2.2f); }; const float k=sat(a)*255.f; return PixelARGB((uint8)k,(uint8)(g(c.x)*k),(uint8)(g(c.y)*k),(uint8)(g(c.z)*k)); }
const V L=norm({-.45f,-.62f,.72f}), Hv=norm({-.45f*.5f,-.62f*.5f,(.72f+1)*.5f});
inline float box(float x,float y,float w,float h,float r){ const float qx=std::fabs(x-w/2)-w/2+r,qy=std::fabs(y-h/2)-h/2+r; return -(std::min(std::max(qx,qy),0.f)+std::hypot(std::max(qx,0.f),std::max(qy,0.f))-r); }   // 內側為正
inline V chrome(V n){ const float e=n.y*.8f+n.x*.45f; float v=.10f+.75f*smooth(.25f,-.55f,e)+.55f*smooth(.10f,.02f,std::fabs(e+.38f))+.35f*smooth(.5f,.85f,e); v-=.22f*smooth(.16f,.03f,std::fabs(e-.12f)); return V{.93f,.97f,1.f}*std::max(.02f,v)+V{1,1,1}*(std::pow(sat(dot(n,Hv)),60.f)*1.6f); }
template<class F> Image shade(int w,int h,F f,int threads=1){ Image im(Image::ARGB,w,h,true); { Image::BitmapData d(im,Image::BitmapData::writeOnly); std::atomic<int> row{0}; auto job=[&]{ for(int y;(y=row++)<h;){ auto*p=(PixelARGB*)d.getLinePointer(y); for(int x=0;x<w;x++) p[x]=f((float)x+.5f,(float)y+.5f); } }; std::vector<std::thread> t; for(int i=1;i<threads;i++) t.emplace_back(job); job(); for(auto&x:t) x.join(); } return im; }

// 桌面（深色木紋）＋外殼（石油藍金屬漆、邊角磨損）。S 為解析度倍率，(ox,oy) 為設計座標原點在圖上的像素位置；桌面會鋪滿整張圖
inline Image stage(int pw,int ph,float S,float ox,float oy,int threads){ return shade(pw,ph,[=](float X,float Y){ const float x=(X-ox)/S,y=(Y-oy)/S;
    const float pl=std::floor(y/166.f), py=y-pl*166.f, off=hash((int)pl,7)*900; const float wob=fbm((x+off)*.004f,y*.012f,9)*46; const float ring=.5f+.5f*std::sin((y+wob+pl*31)*.42f+6*fbm((x+off)*.006f,y*.05f,3)); const float gr=fbm((x+off)*.018f,y*1.1f,20);
    V c=mix(hex(0x2a1a11),hex(0x5d3c25),.25f*ring+.75f*gr*gr*1.5f); c=c*(.75f+.35f*hash((int)pl,3)); c=c*(1-.75f*smooth(2.4f,.3f,std::min(py,166-py)));
    const float li=.20f+1.15f*std::exp(-(std::pow((x-330)/470,2.f)+std::pow((y-170)/330,2.f))); c=c*li;
    const float dx=x-PX,dy=y-PY; const float s1=box(dx-16,dy-26,PW,PH,PR+14),s2=box(dx-4,dy-7,PW,PH,PR); c=c*(1-.80f*smooth(-44,22,s1))*(1-.75f*smooth(-9,5,s2));
    const float d=box(dx,dy,PW,PH,PR); if(d<=-1) return px(c);
    // 外殼：15px 圓弧倒角，面板有極淺的橘皮起伏
    const float b=17, t=sat(d/b), e=.6f; const float gx=(box(dx+e,dy,PW,PH,PR)-box(dx-e,dy,PW,PH,PR))/(2*e),gy=(box(dx,dy+e,PW,PH,PR)-box(dx,dy-e,PW,PH,PR))/(2*e); const float sl=t<1?std::sqrt(std::max(0.f,1-t*t))*1.05f:0;
    V n=norm({-gx*sl+(noise(x*.34f,y*.34f,40)-.5f)*.030f,-gy*sl+(noise(x*.34f,y*.34f,41)-.5f)*.030f,std::max(.18f,1-.75f*sl)});
    V base=mix(hex(0x0d4650),hex(0x082c38),sat(dy/PH*.9f+.1f*dx/PW)); const float fl=hash((int)X,(int)Y,50); const V fn=norm({(hash((int)X,(int)Y,51)-.5f)*1.5f,(hash((int)X,(int)Y,52)-.5f)*1.5f,1}); const float spark=std::pow(sat(dot(fn,Hv)),50.f)*(fl>.62f?1.f:.18f);
    const float pool=.42f+1.05f*std::exp(-(std::pow((dx-210)/430,2.f)+std::pow((dy-70)/330,2.f))); const float dif=sat(dot(n,L))/L.z;
    V r=base*(dif*pool*1.5f+.14f)+hex(0x7fd4d8)*(spark*.26f*pool)+hex(0xfff0d8)*(std::pow(sat(dot(n,Hv)),70.f)*.16f*pool);
    if(t<1){ const float rim=smooth(.0f,.35f,t)*smooth(1.f,.45f,t)*sat(-(-gx*-L.x+-gy*-L.y)); r=r+hex(0xcfeff0)*(rim*.20f); }
    const float corner=smooth(70,10,std::min(dx,PW-dx)+std::min(dy,PH-dy)-PR); const float wear=smooth(.80f-.27f*corner,.84f-.27f*corner,fbm(x*.16f,y*.16f,60))*smooth(8.5f,2.5f,d)*smooth(0,2.5f,d); r=mix(r,chrome(n)*.62f,wear*.85f);
    return px(mix(c,r,smooth(-1,.6f,d))); },threads); }

// 旋鈕：黑色電木、刻槽裙邊、車削鋁蓋。a 為指針角度（弧度，0 朝上）；回傳圖含陰影，中心在圖中央
inline Image knob(float R,float a,float S,bool small=false){ const float h=R*1.5f; return shade((int)(2*h*S),(int)(2*h*S),[=](float X,float Y){ const float x=X/S-h,y=Y/S-h,r=std::hypot(x,y),th=std::atan2(y,x);
    const float sr=std::hypot(x-R*.13f,y-R*.20f); float sh=.72f*smooth(R*1.30f,R*.82f,sr); sh=std::max(sh,.8f*smooth(R*1.07f,R*.97f,r));
    const int nf=small?10:18; const float fl=std::cos((th-a)*(float)nf), body=R*(small?.84f:.80f)+R*(small?.045f:.030f)*fl, cap=R*(small?.42f:.58f); const V u{std::cos(th),std::sin(th),0}, tn{-u.y,u.x,0}; V c{0,0,0}; V n{0,0,1};
    const V pd{std::sin(a),-std::cos(a),0}; const float al=x*pd.x+y*pd.y, ac=std::fabs(x*pd.y-y*pd.x);
    if(r>R) return px({0,0,0},sh);
    if(r>body){ const float k=sat((r-body)/(R-body)); n=norm(u*(.25f+1.1f*k*k)+V{0,0,1}); c=hex(0x17171a)*(.35f+1.3f*sat(dot(n,L)))+V{1,.97f,.92f}*(std::pow(sat(dot(n,Hv)),26.f)*.30f); c=c*(.35f+.65f*smooth(0,.35f,k)); }
    else if(r>cap){ const float k=(r-cap)/(body-cap); n=norm(u*(.06f+1.0f*std::pow(k,2.6f))+tn*(small?.35f:.45f)*(std::sin((th-a)*(float)nf)*smooth(.35f,1,k))+V{0,0,1}); c=hex(0x1d1d20)*(.30f+1.35f*sat(dot(n,L)))+V{1,.97f,.92f}*(std::pow(sat(dot(n,Hv)),34.f)*.42f); }
    else if(small){ n=norm(u*(-.35f*(r/cap))+V{0,0,1}); c=hex(0x222226)*(.4f+1.1f*sat(dot(n,L)))+V{1,1,1}*(std::pow(sat(dot(n,Hv)),30.f)*.22f); }
    else { const float k=r/cap; const float an=.5f+.5f*std::cos(2*(th+.95f)), an2=std::pow(an,3.f); const float ridge=.93f+.07f*std::sin(r*5.2f)+.05f*(hash((int)(r*S*1.3f),1,70)-.5f); c=hex(0xd6d0c2)*((.16f+.95f*an2+.12f*std::pow(1-an,5.f))*ridge); if(k>.90f){ n=norm(u*((k-.90f)*14)+V{0,0,1}); c=mix(c,chrome(n)*.8f,.8f); } }
    if(ac<(small?1.9f:2.1f)+.6f&&al>(small?R*.06f:cap*.34f)&&al<R*.93f){ const float w=small?1.9f:2.1f; const float m=smooth(w+.6f,w-.3f,ac)*smooth(R*.93f,R*.90f,al); const bool onCap=!small&&r<cap; c=mix(c,onCap?hex(0x15181a):hex(0xf3ead2)*(.55f+.6f*sat(dot(n,L))),m); }
    const float aa=smooth(R+.5f,R-.5f,r); return px(c*aa,std::max(aa,sh)); }); }

// 腳踏開關：六角螺帽＋拋光圓頂
inline Image stomp(float R,bool down,float S){ const float h=R*1.6f; return shade((int)(2*h*S),(int)(2*h*S),[=](float X,float Y){ const float x=X/S-h,y=Y/S-h,r=std::hypot(x,y),th=std::atan2(y,x); const float seg=(float)M_PI/3, q=std::fmod(th+(float)M_PI*2+.2f,seg)-seg/2, hx=r*std::cos(q), N=R*.98f;
    const float sr=std::hypot(x-R*.14f,y-R*.24f); float sh=.78f*smooth(R*1.5f,R*.8f,sr); V c{0,0,0}; const float D=R*(down?.69f:.72f); const float wash=R*1.20f;
    if(r>wash) return px({0,0,0},sh); const V u{std::cos(th),std::sin(th),0}; const float bound=smooth(wash+.4f,wash-.6f,r);
    { V n=norm(u*(r>wash-2?.9f:.02f)+V{0,0,1}); c=mix(chrome(n)*.55f,hex(0x9aa0a2)*(.25f+.5f*std::pow(.5f+.5f*std::cos(2*(th+.95f)),2.f)),.6f); c=c*(1-.55f*smooth(N*1.16f,N*.98f,std::hypot(x-2,y-3))); }
    if(hx<N){ const float f=std::atan2(0.f,1.f)+(std::floor((th+(float)M_PI*2+.2f)/seg)+.5f)*seg-.2f; V n=norm(V{std::cos(f),std::sin(f),0}*(hx>N-4?.95f:.03f)+V{0,0,1}); c=chrome(n)*.72f; c=c*(1-.75f*smooth(D*1.22f,D*1.0f,std::hypot(x-1.5f,y-2.5f))); }
    if(r<D){ const float k=r/D; V n=norm(u*(k<.93f?std::pow(k,1.7f)*.95f:1.9f)+V{0,0,1}); const float hz=n.y*.85f+n.x*.5f; float v=.16f+.62f*smooth(.15f,-.75f,hz)+.20f*smooth(.45f,.9f,hz)+.10f*smooth(.25f,-.2f,hz); c=(V{.95f,.98f,1.f}*v+V{1,1,1}*(1.1f*smooth(R*.20f,R*.06f,std::hypot(x+R*.22f,(y+R*.30f)*1.25f))))*(down?.78f:1.f)*smooth(1.03f,.90f,k); }
    return px(c*bound,std::max(bound,sh)); }); }

// 電源撥桿：六角螺帽＋球頭撥桿，往上為開
inline Image lever(bool on,float S){ const float h=30; return shade((int)(2*h*S),(int)(2*h*S),[=](float X,float Y){ const float x=X/S-h,y=Y/S-h,r=std::hypot(x,y),th=std::atan2(y,x),d=on?-1.f:1.f; const float seg=(float)M_PI/3,q=std::fmod(th+(float)M_PI*2,seg)-seg/2,hx=r*std::cos(q);
    auto cap=[&](float px0,float py0){ const float L0=17,t=sat((py0*d)/L0),w=mix(3.1f,5.4f,t*t); const float qx=px0,qy=py0-d*L0*t; return std::make_pair(w-std::hypot(qx,qy),w); };
    float sh=.7f*smooth(15.5f,9,std::hypot(x-2,y-3)); sh=std::max(sh,.55f*smooth(-3,2,cap(x-4,y-5).first)); V c{0,0,0}; float a=0;
    if(hx<10.6f){ const float f=(std::floor((th+(float)M_PI*2)/seg)+.5f)*seg; V n=norm(V{std::cos(f),std::sin(f),0}*(hx>8.6f?.95f:.03f)+V{0,0,1}); c=chrome(n)*.66f; if(r<6) c=hex(0x15181a); a=smooth(10.6f,9.9f,hx); c=c*(1-.6f*smooth(-2.5f,1.5f,cap(x-2,y-2.5f).first)); }
    const auto k=cap(x,y); if(k.first>-.5f){ const float t=sat((y*d)/17),e=1-sat(k.first/k.second); V u=norm({x,(y*d>17?y-d*17:0.f)+.001f,0}); V n=norm(u*(e*e*1.5f)+V{0,-d*.15f,1}); const float m=smooth(-.5f,.5f,k.first); c=mix(c*a,chrome(n)*(.75f+.35f*t)+V{1,1,1}*(.35f*std::pow(sat(dot(n,Hv)),24.f)),m); a=std::max(a,m); return px(c,std::max(a,sh)); }
    return px(c*a,std::max(a,sh)); }); }

// 寶石燈：暗的時候仍看得到鏡片
inline void lamp(Graphics&g,Point<float> c,Colour on,float v){ const float R=9; auto el=[&](float r,Point<float> o={}){ return Rectangle<float>(2*r,2*r).withCentre(c+o); };
    g.setColour(Colours::black.withAlpha(.5f)); g.fillEllipse(el(R+4.5f,{1.5f,2.5f})); g.setGradientFill(ColourGradient(Colour(0xfff2f4f4),c.x-8,c.y-9,Colour(0xff4b5154),c.x+8,c.y+9,false)); g.fillEllipse(el(R+3.5f)); g.setColour(Colour(0xff0a0c0d)); g.fillEllipse(el(R+.6f));
    const Colour off=on.withMultipliedSaturation(.8f).withMultipliedBrightness(.24f); ColourGradient q(off.interpolatedWith(Colours::white,.15f+.75f*v*.9f),c.x-1.5f*(1-v),c.y-2*(1-v),off.interpolatedWith(on,v).withMultipliedBrightness(.6f+.4f*v),c.x+R,c.y+R*.4f,true); q.addColour(.5,off.interpolatedWith(on.brighter(.4f),v)); g.setGradientFill(q); g.fillEllipse(el(R));
    g.setColour(Colours::white.withAlpha(.55f)); g.fillEllipse(Rectangle<float>(5,3).withCentre(c+Point<float>(-3,-4.2f))); }
inline void glow(Graphics&g,Point<float> c,Colour on,float v,float R){ if(v<=.003f) return; ColourGradient q(on.withAlpha(.50f*v),c.x,c.y,on.withAlpha(0.f),c.x+R,c.y,true); q.addColour(.18,on.withAlpha(.24f*v)); q.addColour(.5,on.withAlpha(.07f*v)); g.setGradientFill(q); g.fillEllipse(Rectangle<float>(2*R,2*R).withCentre(c)); }

// 面板主圖：左邊是被削平的破音波形，往右逐漸化成殘響的餘波
inline Path wave(float x0,float x1,float y,float amp,int k){ Path p; for(float x=x0;x<=x1;x+=1.f){ const float t=(x-x0)/(x1-x0); const float ph=(x-x0)*.0875f-(float)k*.34f; const float drive=mix(5.f,.35f,smooth(.30f,.58f,t)); float v=std::sin(ph); v=std::tanh(drive*v)/std::tanh(drive); const float env=(t<.42f?1.f:std::exp(-(t-.42f)*3.4f))*smooth(0,.03f,t); const float yy=y-amp*env*v*(1-.085f*(float)k); x==x0?p.startNewSubPath(x,yy):p.lineTo(x,yy); } return p; }

// 插頭與導線
inline void cable(Graphics&g,bool left,float y){ const float e=left?PX:PX+PW, s=left?-1.f:1.f; Path p; p.startNewSubPath(e+s*40,y); p.cubicTo(e+s*68,y,e+s*67,y+34,e+s*60,y+92); p.cubicTo(e+s*50,y+170,e+s*(left?44.f:50.f),y+215,e+s*(left?66.f:58.f),y+330); p.cubicTo(e+s*80,y+400,e+s*84,y+520,e+s*120,y+1400);
    { Graphics::ScopedSaveState ss(g); g.addTransform(AffineTransform::translation(9,13)); for(int i=0;i<4;i++){ g.setColour(Colours::black.withAlpha(.16f)); g.strokePath(p,PathStrokeType(20.f-4*(float)i)); } }
    const float w[]={12,10,7,3.5f,1.2f}; const uint32 cc[]={0xff070708,0xff131315,0xff1f1f22,0xff35353a,0x66a8a8b0}; for(int i=0;i<5;i++){ Graphics::ScopedSaveState ss(g); g.addTransform(AffineTransform::translation(-.45f*(float)i,-.3f*(float)i)); g.setColour(Colour(cc[i])); g.strokePath(p,PathStrokeType(w[i])); }
    auto cyl=[&](float a,float b,float r,uint32 hi,uint32 mid,uint32 lo){ const float x0=jmin(e+s*a,e+s*b); ColourGradient q(Colour(lo),0,y-r,Colour(lo),0,y+r,false); q.addColour(.16,Colour(mid)); q.addColour(.30,Colour(hi)); q.addColour(.46,Colour(mid)); q.addColour(.80,Colour(lo)); g.setGradientFill(q); g.fillRoundedRectangle(x0,y-r,std::fabs(b-a),2*r,2.5f); };
    g.setColour(Colours::black.withAlpha(.45f)); g.fillRoundedRectangle(jmin(e+s*2,e+s*46)+6,y-8,42,32,8); cyl(0,7,17,0xfff6f6f2,0xff8b9092,0xff26292b); cyl(7,34,13,0xfffbf8ee,0xff9a9c98,0xff2b2d2e); cyl(17,20,13.4f,0xff6a6a66,0xff3c3c3a,0xff111111); cyl(34,47,8.5f,0xff4a4a4e,0xff202023,0xff070707); }
// 面板字樣（外框繪製，不需安裝字型）。just：0 靠左、.5 置中、1 靠右
template<int N> Path lettering(const Glyph(&set)[N],const String&t,float x,float y,float size,float just=0,float track=0){ Path p; float w=0; for(auto c:t) for(auto&q:set) if((juce_wchar)q.c==c){ if(*q.d){ Path o=Drawable::parseSVGPath(q.d); p.addPath(o,AffineTransform::translation(w,0)); } w+=(float)q.w+track*1000; break; } w-=track*1000; p.setUsingNonZeroWinding(true); p.applyTransform(AffineTransform::scale(size/1000).translated(x-just*w*size/1000,y)); return p; }
const Colour cream(0xffeee2c4), amber(0xffffa53a), mint(0xff7df0d8);
inline void silk(Graphics&g,const Path&p,Colour c=cream,float a=.92f){ g.setColour(Colours::black.withAlpha(.35f*a)); g.fillPath(p,AffineTransform::translation(.5f,.8f)); g.setColour(c.withAlpha(a)); g.fillPath(p); }

// 各元件在設計座標上的位置
constexpr float PWX=792, PWY=112, KY=216, KR=38, kKX[]={177,304,431,646,772}, SY=476, SX[]={228,744}, TX[]={398,566}, LY=408, WY=340;
constexpr float kA0=-2.36f, kA1=2.36f;
inline void screw(Graphics&g,float x,float y,float a){ const Rectangle<float> r=Rectangle<float>(15,15).withCentre({x,y}); g.setColour(Colours::black.withAlpha(.45f)); g.fillEllipse(r.expanded(1.5f).translated(1,1.6f)); g.setGradientFill(ColourGradient(Colour(0xffe9ebea),x-5,y-6,Colour(0xff5a6062),x+5,y+6,false)); g.fillEllipse(r); g.setColour(Colour(0xff1c2022)); for(float q:{a,a+1.5708f}) g.drawLine({Point<float>(x-std::cos(q)*4.2f,y-std::sin(q)*4.2f),Point<float>(x+std::cos(q)*4.2f,y+std::sin(q)*4.2f)},1.7f); g.setColour(Colours::white.withAlpha(.5f)); g.drawEllipse(r.reduced(.6f),.6f); }
// 不會動的部分：導線、螺絲、印刷
inline void print(Graphics&g){
    cable(g,false,300); cable(g,true,300);
    screw(g,PX+24,PY+24,.5f); screw(g,PX+PW-24,PY+24,1.1f); screw(g,PX+24,PY+PH-24,.2f); screw(g,PX+PW-24,PY+PH-24,.8f);
    silk(g,lettering(kLogo,"Omni Drive",146,122,50)); silk(g,lettering(kSilk,"OVERDRIVE & REVERB",424,121,13,0,.12f),cream,.75f); silk(g,lettering(kSilk,"POWER",PWX-20,PWY+5,13,1,.10f),cream,.85f);
    const char*n[]={"DRIVE","TONE","LEVEL","MIX","LENGTH"};
    for(int i=0;i<5;i++){ for(int k=0;k<=10;k++){ const float a=kA0+(kA1-kA0)*(float)k/10; const Point<float> c(kKX[i],KY),q(std::sin(a),-std::cos(a)); g.setColour(cream.withAlpha(.9f)); g.drawLine({c+q*(KR+5),c+q*(KR+(k%5?9.f:11.f))},k%5?1.1f:1.8f); if(i<3||k%5==0){ const auto t=c+q*(KR+18.5f); silk(g,lettering(kSilk,String(k),t.x,t.y+3.6f,10.5f,.5f),cream,.8f); } } silk(g,lettering(kSilk,n[i],kKX[i],KY+KR+31,16,.5f,.06f)); }
    g.setColour(cream.withAlpha(.28f)); g.drawLine(539,160,539,286,1.2f);
    for(int i=0;i<3;i++){ g.setColour(cream.withAlpha(i==0?.95f:i==1?.42f:.20f)); g.strokePath(wave(140,820,WY,29,2*i),PathStrokeType(i==0?2.6f:1.5f,PathStrokeType::curved,PathStrokeType::rounded)); }
    silk(g,lettering(kSilk,"DRIVE",TX[0],SY+58,14,.5f,.08f)); silk(g,lettering(kSilk,"REVERB",TX[1],SY+58,14,.5f,.08f));
    silk(g,lettering(kSilk,"OUT",PX+21,304,10.5f,0,.1f),cream,.7f); silk(g,lettering(kSilk,"IN",PX+PW-21,304,10.5f,1,.1f),cream,.7f);
}
}
