// Omni Drive：接在真實音箱前面的萬用破音（獨立程式）
#include <juce_audio_utils/juce_audio_utils.h>
#include "pedal/Drive.h"
using namespace juce; using namespace drv;
static String U(const char* s) { return String::fromUTF8(s); }
namespace col {
const Colour tolex(0xff17171a), panel(0xff232327), gold(0xffc9a24a), goldDk(0xff8f6d28), ink(0xff1b1609), text(0xffececec), dim(0xffa2a2a8), ok(0xff5fd08a), warn(0xffffb454), bad(0xffff6b6b);
}

// ---------------------------------------------------------------- 音訊
class Audio : public AudioIODeviceCallback {
public:
    drv::Engine engine; AudioDeviceManager dm; std::atomic<int> inputCh{1}; std::atomic<bool> muted{true}; std::atomic<float> inPk{0},outPk{0}; double rate=96000;
    std::function<void()> onDevice;
    ~Audio() override { stop(); }
    void start(){ dm.addAudioCallback(this); } void stop(){ dm.removeAudioCallback(this); dm.closeAudioDevice(); }
    void audioDeviceAboutToStart(AudioIODevice*d) override { rate=d->getCurrentSampleRate(); tmp.assign((size_t)jmax(8192,d->getCurrentBufferSizeSamples()*2),0.f); rec.assign((size_t)(rate*.6),0.f); makePing(); meas=0; engine.prepare(rate); MessageManager::callAsync([this]{ if(onDevice) onDevice(); }); }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext(const float*const*in,int ni,float*const*out,int no,int n,const AudioIODeviceCallbackContext&) override {
        ScopedNoDenormals nd; const int ch=jmin(inputCh.load(),ni-1); const float*src=ch>=0?in[ch]:nullptr; if(src) bump(inPk,peak(src,n));
        if(meas==1){ measure(src,out,no,n); return; }
        for(int c=0;c<no;c++) if(out[c]) FloatVectorOperations::clear(out[c],n);
        if(!src||n>(int)tmp.size()) return;
        engine.process(src,tmp.data(),n); const float g=muted?0.f:1.f; for(int i=0;i<n;i++){ mg+=(g-mg)*.001f; tmp[(size_t)i]*=mg; } bump(outPk,peak(tmp.data(),n));
        for(int c=0;c<jmin(no,2);c++) if(out[c]) FloatVectorOperations::copy(out[c],tmp.data(),n); }
    // 回接線（Line Out 1 → D.I.）：同時量出真實往返延遲與整個迴路的增益
    void begin(){ pos=0; std::fill(rec.begin(),rec.end(),0.f); meas=1; }
    int state() const { return meas; }
    bool finish(double&samples,double&gainDb){ meas=0; const int L=(int)ping.size(), M=(int)rec.size()-L-64; double best=0,sum=0; int at=-1; for(int k=0;k<M;k++){ double s=0; for(int i=0;i<L;i++) s+=(double)rec[(size_t)(k+i)]*ping[(size_t)i]; s=std::fabs(s); sum+=s; if(s>best){best=s;at=k;} }
        if(at<0||best/(sum/M+1e-12)<12) return false; double e=0,p=0; for(int i=jmax(0,at-16);i<at+L+64;i++) e+=(double)rec[(size_t)i]*rec[(size_t)i]; for(float v:ping) p+=(double)v*v; samples=at; gainDb=10*std::log10(e/p); float pk=0; for(float v:rec) pk=jmax(pk,std::fabs(v)); return pk<.98f; }
private:
    std::vector<float> tmp,rec,ping; std::atomic<int> meas{0}; int pos=0; float mg=0;
    static float peak(const float*x,int n){ const auto r=FloatVectorOperations::findMinAndMax(x,n); return jmax(-r.getStart(),r.getEnd()); }
    static void bump(std::atomic<float>&a,float v){ if(v>a.load(std::memory_order_relaxed)) a.store(v,std::memory_order_relaxed); }
    void makePing(){ const int hold=jmax(2,(int)(rate/20000)); ping.resize((size_t)(512*hold)); uint32_t s=12345; for(int i=0;i<512;i++){ s=s*1664525u+1013904223u; for(int k=0;k<hold;k++) ping[(size_t)(i*hold+k)]=(s>>31)?.15f:-.15f; } }
    void measure(const float*in,float*const*out,int no,int n){ for(int i=0;i<n;i++){ const float v=pos+i<(int)ping.size()?ping[(size_t)(pos+i)]:0.f; for(int c=0;c<no;c++) if(out[c]) out[c][i]=c<2?v:0.f; if(in&&pos+i<(int)rec.size()) rec[(size_t)(pos+i)]=in[i]; } pos+=n; if(pos>=(int)rec.size()) meas=2; }
};
// ---------------------------------------------------------------- 外觀
struct Look : LookAndFeel_V4 {
    Colour ink{col::ink};
    Look(){ setColour(ComboBox::backgroundColourId,Colour(0xff2e2e33)); setColour(ComboBox::outlineColourId,Colour(0xff4a4a50)); setColour(TextButton::buttonColourId,Colour(0xff34343a)); setColour(TextButton::buttonOnColourId,col::goldDk);
        setColour(Slider::textBoxTextColourId,col::text); setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack); setColour(Slider::trackColourId,col::gold); setColour(Slider::backgroundColourId,Colour(0xff3a3a40)); setColour(Slider::thumbColourId,col::text); setColour(PopupMenu::backgroundColourId,Colour(0xff2a2a2f)); setColour(ResizableWindow::backgroundColourId,col::tolex); setColour(DocumentWindow::textColourId,col::text);
       #if JUCE_MAC
        setDefaultSansSerifTypefaceName("PingFang TC");
       #endif
    }
    void drawRotarySlider(Graphics&g,int x,int y,int w,int h,float p,float a0,float a1,Slider&s) override {
        auto r=Rectangle<int>(x,y,w,h).toFloat().reduced(4); const float d=jmin(r.getWidth(),r.getHeight()), R=d/2; const auto c=r.getCentre();
        g.setColour(ink); g.setFont(FontOptions(11.f,Font::bold));
        for(int i=0;i<=10;i++){ const float a=a0+(a1-a0)*i/10.f; const Point<float> q(std::sin(a),-std::cos(a)); g.drawLine({c+q*(R*.74f),c+q*(R*.82f)},1.5f); const auto t=c+q*(R*.93f); g.drawText(String(i),Rectangle<float>(20,12).withCentre(t),Justification::centred); }
        const float k=R*.66f; g.setGradientFill(ColourGradient(Colour(0xff3c3c40),c.x-k,c.y-k,Colour(0xff0c0c0e),c.x+k,c.y+k,false)); g.fillEllipse(Rectangle<float>(2*k,2*k).withCentre(c));
        g.setGradientFill(ColourGradient(Colour(0xffe9cf86),c.x-k,c.y-k,col::goldDk,c.x+k,c.y+k,false)); g.fillEllipse(Rectangle<float>(1.25f*k,1.25f*k).withCentre(c));
        const float a=a0+(a1-a0)*p; const Point<float> q(std::sin(a),-std::cos(a)); g.setColour(Colours::white); g.drawLine({c+q*(k*.62f),c+q*(k*.97f)},3.f);
        if(s.hasKeyboardFocus(true)){ g.setColour(Colours::white.withAlpha(.6f)); g.drawEllipse(Rectangle<float>(2*k+4,2*k+4).withCentre(c),1.5f); }
    }
};
struct Meter : Component { float v=0,hold=0; String name; void set(float pk){ v=jmax(pk,v*.82f); hold=jmax(pk,hold*.985f); repaint(); }
    void paint(Graphics&g) override { auto r=getLocalBounds().toFloat(); g.setColour(col::dim); g.setFont(FontOptions(13)); r.removeFromLeft(5); g.drawText(name,r.removeFromLeft(99),Justification::centredLeft); auto t=r.removeFromRight(64); auto f=[](float x){return jlimit(0.f,1.f,(Decibels::gainToDecibels(x,-60.f)+60.f)/60.f);}; r=r.withSizeKeepingCentre(r.getWidth(),8); g.setColour(Colour(0xff3a3a40)); g.fillRoundedRectangle(r,4); g.setColour(hold>.97f?col::bad:hold>.7f?col::warn:col::ok); g.fillRoundedRectangle(r.withWidth(r.getWidth()*f(v)),4); g.setColour(col::text); g.drawText(hold<.001f?String("--"):String(Decibels::gainToDecibels(hold),1)+" dB",t,Justification::centredRight); } };


// ---------------------------------------------------------------- 主畫面
struct VoiceDef{ const char*name; const char*tip; uint32 hi,lo; };
static const VoiceDef kV[]={{"SMOOTH","溫暖、中頻突出；推真空管音箱最自然",0xff6fae7c,0xff3f7a50},{"OPEN","低增益、保留撥弦動態與原本音色",0xff7fa9d6,0xff4a78ab},{"STACK","高增益、硬削波；接近推爆的英式音箱",0xffe2a45c,0xffb26f2c},{"SL DRIVE","Xotic SL Drive 原電路；Marshall Super Lead 風味",0xffd9d2c0,0xffa59b84}};
static const char*kMode[]={"SUPER BASS","LEAD / BASS","SUPER LEAD","SUPER LEAD+"}; static const char*kModeTip="SL Drive 內部 DIP 開關的四種原廠設定，越右邊增益越高";
static const char*kN[]={"DRIVE","BODY","TONE","LEVEL"}; static const char*kTip[]={"破音量","進入破音前的低頻量；雙線圈轉小較緊實，單線圈轉大較厚","亮度","輸出音量；5 約等於原音，再往上就是把 AC4 推進破音"};
struct Preset{ const char*name; int voice; double k[kKnobs]; };
static const Preset kP[]={{"單線圈：藍調邊緣破音",kOpen,{3.5,6.5,5.5,5.5}},{"單線圈：加厚主奏",kSmooth,{6.5,6.5,5.5,6}},{"雙線圈：搖滾節奏",kStack,{3.5,4,5.5,5.5}},{"雙線圈：高增益主奏",kStack,{7,4.5,4.5,5.5}},{"SL：Super Lead 搖滾",kSL,{4.5,6.67,6,5.5}},{"SL：Super Bass 厚實",kSL,{6,0,6,5.5}},{"雙線圈：緊實推進",kSmooth,{3.5,2,6,6.5}},{"乾淨增壓（推 AC4 破音）",kOpen,{0,5,7,7.5}}};
class MainView : public Component, Timer {
public:
    explicit MainView(PropertiesFile&p):props(p){ setLookAndFeel(&look); auto&q=A.engine.prm;
        for(int v=0;v<kVoices;v++) for(int i=0;i<kKnobs;i++) q.knob[v][i]=(float)props.getDoubleValue(key(v,i),q.knob[v][i]);
        for(int i=0;i<kKnobs;i++){ auto&s=knob[i]; s.setSliderStyle(Slider::RotaryVerticalDrag); s.setTextBoxStyle(Slider::NoTextBox,true,0,0); s.setRange(0,10,.05); s.setWantsKeyboardFocus(true); s.setTitle(kN[i]); s.setTooltip(U(kTip[i])); s.onValueChange=[this,i]{ const float v=(float)knob[i].getValue()/10; A.engine.prm.knob[voice][i]=v; props.setValue(key(voice,i),v); if(i==kBody) bodyLabel(); }; addAndMakeVisible(s); label(kl[i],kN[i],15,col::ink,Justification::centred,true); }
        for(int v=0;v<kVoices;v++){ auto&b=vb[v]; btn(b,kV[v].name); b.setRadioGroupId(7); b.setClickingTogglesState(true); b.setTooltip(U(kV[v].tip)); b.setConnectedEdges((v?Button::ConnectedOnLeft:0)|(v<kVoices-1?Button::ConnectedOnRight:0)); b.onClick=[this,v]{ if(vb[v].getToggleState()) select(v); }; }
        lin(trim,"inTrim",-40,20,0," dB",q.inTrimDb); lin(cal,"outCal",-24,24,0," dB",q.outCalDb); lin(gate,"gateDb",-90,-40,-66," dB",q.gateDb);
        trim.setTooltip(U("iD4 的 D.I. 增益轉到最小時保持 0。如果加大介面增益 X dB，這裡就設成 −X dB。")); cal.setTooltip(U("讓「旁通」時送進音箱的電壓和吉他直插相同。用「校正」自動設定。"));
        gateOn.setButtonText(U("噪音閘")); gateOn.setToggleState(props.getBoolValue("gateOn",false),dontSendNotification); q.gate=gateOn.getToggleState(); gateOn.onClick=[this]{ A.engine.prm.gate=gateOn.getToggleState(); props.setValue("gateOn",gateOn.getToggleState()); }; addAndMakeVisible(gateOn);
        label(l1,U("吉他輸入"),14,col::dim); label(l2,U("輸入微調"),14,col::dim); label(l3,U("輸出校正"),14,col::dim); label(title,"OMNI DRIVE",24,col::gold,Justification::centredLeft,true); label(desc,"",15,col::ink,Justification::centred); label(status,"",14,col::text); label(hint,"",14,col::warn); hint.setJustificationType(Justification::topLeft);
        inSel.addItem(U("輸入 1（麥克風／線路）"),1); inSel.addItem(U("輸入 2（iD4 的 D.I. 樂器孔）"),2); inSel.setSelectedId(props.getIntValue("inCh",2),dontSendNotification); A.inputCh=inSel.getSelectedId()-1; inSel.onChange=[this]{ A.inputCh=inSel.getSelectedId()-1; props.setValue("inCh",inSel.getSelectedId()); }; addAndMakeVisible(inSel);
        int id=1; for(auto&x:kP) preset.addItem(U(x.name),id++); preset.setTextWhenNothingSelected(U("音色範本…")); preset.onChange=[this]{ const int k=preset.getSelectedId()-1; if(k<0) return; vb[kP[k].voice].setToggleState(true,dontSendNotification); select(kP[k].voice); for(int i=0;i<kKnobs;i++) knob[i].setValue(kP[k].k[i],sendNotificationSync); }; addAndMakeVisible(preset);
        btn(mute,U("開始發聲")); mute.setClickingTogglesState(true); mute.onClick=[this]{ A.muted=!mute.getToggleState(); mute.setButtonText(mute.getToggleState()?U("靜音"):U("開始發聲")); };
        btn(byp,U("旁通（空白鍵）")); byp.setClickingTogglesState(true); byp.onClick=[this]{ A.engine.prm.bypass=byp.getToggleState(); repaint(); };
        btn(setup,U("音訊設定")); setup.onClick=[this]{ openSetup(); }; btn(meas,U("校正與測延遲")); meas.onClick=[this]{ measure(); };
        for(auto*b:{&mute,&byp,&setup,&meas}) b->setWantsKeyboardFocus(false); for(auto&b:vb) b.setWantsKeyboardFocus(false);
        mi.name=U("輸入"); mo.name=U("輸出"); addAndMakeVisible(mi); addAndMakeVisible(mo); setWantsKeyboardFocus(true);
        voice=jlimit(0,kVoices-1,props.getIntValue("voice",0)); vb[voice].setToggleState(true,dontSendNotification); select(voice); A.onDevice=[this]{ if(auto x=A.dm.createStateXml()) props.setValue("audio",x.get()); measured.clear(); };
        setSize(760,560); RuntimePermissions::request(RuntimePermissions::recordAudio,[this](bool ok){ allowed=ok; initDevice(); }); startTimerHz(30); }
    ~MainView() override { stopTimer(); A.onDevice=nullptr; A.stop(); setLookAndFeel(nullptr); }
    bool keyPressed(const KeyPress&k) override { if(k==KeyPress::spaceKey){ byp.triggerClick(); return true; } return false; }
    void paint(Graphics&g) override { g.fillAll(col::tolex); Rectangle<float> r(16,104,(float)getWidth()-32,250); g.setGradientFill(ColourGradient(Colour(kV[voice].hi),0,r.getY(),Colour(kV[voice].lo),0,r.getBottom(),false)); g.fillRoundedRectangle(r,8); g.setColour(Colours::black.withAlpha(.5f)); g.drawRoundedRectangle(r,8,1.5f);
        const Point<float> c((float)getWidth()-38,124); g.setColour(byp.getToggleState()?Colour(0xff4a1512):Colour(0xffff4a3a)); g.fillEllipse(Rectangle<float>(12,12).withCentre(c)); g.setColour(Colours::black); g.drawEllipse(Rectangle<float>(12,12).withCentre(c),1.5f); g.setColour(col::panel); g.fillRoundedRectangle(16,364,(float)getWidth()-32,126,6); }
    void resized() override { title.setBounds(16,14,170,34); preset.setBounds(190,16,210,30); setup.setBounds(652,16,92,30); meas.setBounds(524,16,120,30); mute.setBounds(408,16,108,30);
        for(int v=0;v<kVoices;v++) vb[v].setBounds(16+v*138,58,138,36); byp.setBounds(584,58,160,36); desc.setBounds(60,110,getWidth()-120,26);
        const int w=(getWidth()-48)/kKnobs; for(int i=0;i<kKnobs;i++){ knob[i].setBounds(24+i*w,138,w,182); kl[i].setBounds(24+i*w,322,w,24); }
        auto row=[](int x,int y,Component&l,Component&c){ l.setBounds(x,y,84,28); c.setBounds(x+84,y,258,28); }; row(28,374,l1,inSel); row(28,412,l2,trim); row(390,374,gateOn,gate); row(390,412,l3,cal); mi.setBounds(28,452,342,28); mo.setBounds(390,452,342,28); status.setBounds(18,496,getWidth()-36,22); hint.setBounds(18,518,getWidth()-36,38); }
private:
    PropertiesFile&props; Look look; Audio A; Slider knob[kKnobs],trim,cal,gate; Label kl[kKnobs],l1,l2,l3,title,desc,status,hint; ComboBox inSel,preset; TextButton vb[kVoices],mute,byp,setup,meas; ToggleButton gateOn; Meter mi,mo; TooltipWindow tips{this,500}; String measured,message; uint32 msgUntil=0; int voice=0,tick=0; bool allowed=true;
    static String key(int v,int i){ return "v"+String(v)+".k"+String(i); }
    void bodyLabel(){ const bool sl=voice==kSL; kl[kBody].setText(sl?kMode[slMode(knob[kBody].getValue()/10)]:kN[kBody],dontSendNotification); knob[kBody].setTooltip(U(sl?kModeTip:kTip[kBody])); }
    void select(int v){ voice=v; props.setValue("voice",v); A.engine.prm.voice=v; knob[kBody].setRange(0,10,v==kSL?10./3:.05); for(int i=0;i<kKnobs;i++) knob[i].setValue(A.engine.prm.knob[v][i]*10,dontSendNotification); bodyLabel(); desc.setText(U(kV[v].tip),dontSendNotification); repaint(); }
    void label(Label&l,const String&t,float h,Colour c,Justification j=Justification::centredLeft,bool b=false){ l.setText(t,dontSendNotification); l.setFont(FontOptions(h,b?Font::bold:Font::plain)); l.setColour(Label::textColourId,c); l.setJustificationType(j); l.setMinimumHorizontalScale(.7f); addAndMakeVisible(l); }
    void btn(TextButton&b,const String&t){ b.setButtonText(t); addAndMakeVisible(b); }
    void lin(Slider&s,const char*k0,double a,double b,double d,const char*suf,std::atomic<float>&p){ s.setSliderStyle(Slider::LinearHorizontal); s.setTextBoxStyle(Slider::TextBoxRight,false,72,24); s.setRange(a,b,.1); s.setTextValueSuffix(suf); s.setDoubleClickReturnValue(true,d); s.setValue(props.getDoubleValue(k0,d),dontSendNotification); p=(float)s.getValue(); String k(k0); s.onValueChange=[this,&s,&p,k]{ p=(float)s.getValue(); props.setValue(k,s.getValue()); }; addAndMakeVisible(s); }
    void say(const String&m,int ms=15000){ message=m; msgUntil=Time::getMillisecondCounter()+(uint32)ms; }
    void initDevice(){ std::unique_ptr<XmlElement> xml(props.getXmlValue("audio")); if(xml) A.dm.initialise(2,2,xml.get(),false); else A.dm.initialiseWithDefaultDevices(2,2); if(!usingID4()) pickID4(); A.start(); }
    bool usingID4(){ auto s=A.dm.getAudioDeviceSetup(); return s.inputDeviceName.containsIgnoreCase("iD4")&&s.outputDeviceName.containsIgnoreCase("iD4"); }
    void pickID4(){ auto*t=A.dm.getCurrentDeviceTypeObject(); if(!t) return; t->scanForDevices(); String in,out; for(auto&n:t->getDeviceNames(true)) if(n.containsIgnoreCase("iD4")) in=n; for(auto&n:t->getDeviceNames(false)) if(n.containsIgnoreCase("iD4")) out=n; if(in.isEmpty()||out.isEmpty()) return;
        auto s=A.dm.getAudioDeviceSetup(); s.inputDeviceName=in; s.outputDeviceName=out; s.sampleRate=96000; s.bufferSize=32; s.useDefaultInputChannels=s.useDefaultOutputChannels=false; s.inputChannels.clear(); s.inputChannels.setRange(0,2,true); s.outputChannels.clear(); s.outputChannels.setRange(0,2,true); const String e=A.dm.setAudioDeviceSetup(s,true); if(e.isNotEmpty()) say(e); }
    void timerCallback() override { mi.set(A.inPk.exchange(0)); mo.set(A.outPk.exchange(0)); const double dsp=A.rate<64000?.13:.05;
        if(A.state()==2){ double n=0,g=0; if(!A.finish(n,g)) say(U("沒有收到乾淨的測試訊號。請確認 Line Out 1 接到 D.I. 孔、D.I. 增益在最小、輸出旋鈕轉到平常的位置，再試一次。")); else { measured=U("實測往返 ")+String(n/A.rate*1000+dsp,2)+" ms"; const bool low=g<-12; cal.setValue(jlimit(-24.,24.,-g),sendNotificationSync); say(measured+U("。輸出校正已設為 ")+String(-g,1)+" dB"+(low?U("；數值偏大，請把 iD4 輸出旋鈕轉大後再校正一次。"):U("。之後請不要再動 iD4 的輸出旋鈕和 D.I. 增益。")),25000); } }
        if(++tick%10) return; auto*d=A.dm.getCurrentAudioDevice(); if(!d) status.setText(U("沒有開啟音訊裝置"),dontSendNotification); else { const double r=d->getCurrentSampleRate(); const int b=d->getCurrentBufferSizeSamples(), x=d->getXRunCount(); status.setText(d->getName()+"   "+String(r/1000,1)+" kHz   "+U("緩衝 ")+String(b)+U(" 點   ")+(measured.isNotEmpty()?measured:U("系統回報往返約 ")+String((d->getInputLatencyInSamples()+d->getOutputLatencyInSamples())/r*1000+dsp,1)+" ms")+"   CPU "+String(A.dm.getCpuUsage()*100,0)+"%"+(x>0?U("   斷音 ")+String(x)+U(" 次"):String()),dontSendNotification); }
        String h; if(Time::getMillisecondCounter()<msgUntil) h=message; else if(!allowed) h=U("macOS 沒有允許麥克風權限：請到「系統設定 > 隱私權與安全性 > 麥克風」開啟 Omni Drive。"); else if(!usingID4()) h=U("沒有找到 iD4。請先接上 iD4，再按「音訊設定」選擇；用內建麥克風和喇叭會嘯叫。"); else if(A.muted) h=U("已就緒。先把 AC4 音量轉小，再按「開始發聲」。iD4 的監聽混音要轉到電腦（DAW）側。"); hint.setText(h,dontSendNotification); }
    void openSetup(){ auto*s=new AudioDeviceSelectorComponent(A.dm,1,2,2,2,false,false,false,false); s->setSize(520,360); DialogWindow::LaunchOptions o; o.content.setOwned(s); o.dialogTitle=U("音訊設定（緩衝越小延遲越低；有爆音就調大）"); o.dialogBackgroundColour=col::tolex; o.useNativeTitleBar=true; o.resizable=false; o.componentToCentreAround=this; o.launchAsync(); }
    void measure(){ if(!A.dm.getCurrentAudioDevice()) return; AlertWindow::showAsync(MessageBoxOptions().withTitle(U("校正音量並測量延遲")).withMessage(U("用一條導線把 iD4 的輸出接回它自己的輸入，程式就能算出延遲和音量差。這時不需要接吉他和 AC4。\n\n1. AC4 音量關到 0，把吉他線從 iD4 拔掉。\n2. 導線一頭插 iD4 背面的 Line Out 1。\n3. 同一條線的另一頭插 iD4 正面的 D.I. 孔。\n4. D.I. 增益轉到最小，監聽混音轉到電腦（DAW）側，音量大旋鈕轉到最大。\n\n測完後先把線從 D.I. 孔拔掉再發聲，以免嘯叫。接著吉他插回 D.I. 孔，Line Out 1 接 AC4 的 INPUT。之後這兩個旋鈕不要再動。")).withButton(U("開始"),1).withButton(U("取消"),0),[this](int r){ if(r!=1) return; if(mute.getToggleState()) mute.triggerClick(); A.begin(); }); }
};
class App : public JUCEApplication {
public:
    const String getApplicationName() override { return "Omni Drive"; } const String getApplicationVersion() override { return "0.2.0"; } bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const String&) override { PropertiesFile::Options o; o.applicationName="OmniDrive"; o.filenameSuffix="settings"; o.osxLibrarySubFolder="Application Support"; o.folderName="OmniDrive"; o.millisecondsBeforeSaving=1000; props=std::make_unique<PropertiesFile>(o); win=std::make_unique<Win>(*props); }
    void shutdown() override { win.reset(); props.reset(); } void systemRequestedQuit() override { quit(); }
private:
    struct Win : DocumentWindow { explicit Win(PropertiesFile&p):DocumentWindow("Omni Drive",col::tolex,minimiseButton|closeButton){ setUsingNativeTitleBar(true); setContentOwned(new MainView(p),true); centreWithSize(getWidth(),getHeight()); setVisible(true); } void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); } };
    std::unique_ptr<PropertiesFile> props; std::unique_ptr<Win> win;
};
START_JUCE_APPLICATION(App)
