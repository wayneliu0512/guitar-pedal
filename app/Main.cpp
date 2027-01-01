// Brit 800：即時吉他音箱模擬（獨立程式）
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/Engine.h"
using namespace juce;
static String U(const char* s) { return String::fromUTF8(s); }
namespace col {
const Colour tolex(0xff17171a), panel(0xff232327), gold(0xffc9a24a), goldDk(0xff8f6d28), ink(0xff1b1609), text(0xffececec), dim(0xffa2a2a8), ok(0xff5fd08a), warn(0xffffb454), bad(0xffff6b6b);
}

// ---------------------------------------------------------------- 音訊
class Audio : public AudioIODeviceCallback {
public:
    Engine engine;
    AudioDeviceManager dm;
    std::atomic<int> inputCh{0}, quality{1};
    std::atomic<bool> muted{true};
    std::atomic<float> inPk[2]{}, outPk{0};
    std::function<void()> onDevice;
    std::vector<float> cabIR; double cabRate=0;      // 使用者 IR（原始）
    int cabOf[kAmps]={kCabFor[0],kCabFor[1],kCabFor[2],kCabFor[3]}; double rate=48000;
    Audio(){ dm.initialise(2,2,nullptr,false); }
    ~Audio() override { stop(); }
    void start(){ dm.addAudioCallback(this); }
    void stop(){ dm.removeAudioCallback(this); dm.closeAudioDevice(); }
    void restart(){ dm.removeAudioCallback(this); dm.addAudioCallback(this); }
    void updateCab(int a){ engine.setCab(a,cabOf[a]==cab::kCabs&&!cabIR.empty()? cab::fromWav(cabIR,cabRate,rate) : cab::builtin(cabOf[a],rate)); }

    void audioDeviceAboutToStart(AudioIODevice* d) override {
        rate=d->getCurrentSampleRate(); tmp.assign((size_t)jmax(4096,d->getCurrentBufferSizeSamples()*2),0.f); tmpR=tmp;
        rec.assign((size_t)(rate*.6),0.f); makePing(); meas=0;
        engine.prepare(rate,quality); for(int a=0;a<kAmps;a++) updateCab(a);
        MessageManager::callAsync([this]{ if(onDevice) onDevice(); });
    }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext(const float* const* in,int ni,float* const* out,int no,int n,const AudioIODeviceCallbackContext&) override {
        ScopedNoDenormals nd;
        for(int c=0;c<jmin(ni,2);c++) if(in[c]) bump(inPk[c],peak(in[c],n));
        const int ch=jmin(inputCh.load(),ni-1); const float* src=ch>=0?in[ch]:nullptr;
        if(meas.load()==1){ measure(src,out,no,n); return; }
        for(int c=0;c<no;c++) if(out[c]) FloatVectorOperations::clear(out[c],n);
        if(!src||n>(int)tmp.size()) return;
        engine.process(src,tmp.data(),n,no>1?tmpR.data():nullptr);
        bump(outPk,peak(tmp.data(),n)); if(no>1) bump(outPk,peak(tmpR.data(),n));
        const float g1=muted?0.f:1.f;
        for(int i=0;i<n;i++){ mg+=(g1-mg)*.002f; tmp[(size_t)i]*=mg; tmpR[(size_t)i]*=mg; }
        for(int c=0;c<jmin(no,2);c++) if(out[c]) FloatVectorOperations::copy(out[c],c?tmpR.data():tmp.data(),n);
    }
    // 以回接線（輸出→輸入）測真實往返延遲
    void beginMeasure(){ pos=0; std::fill(rec.begin(),rec.end(),0.f); meas=1; }
    int measureState() const { return meas; }
    double finishMeasure(float& quality_){ // 回傳取樣點數，<0 代表失敗
        meas=0; const int L=(int)ping.size(), M=(int)rec.size()-L; double best=0,sum=0; int at=-1;
        for(int k=0;k<M;k++){ double s=0; for(int i=0;i<L;i++) s+=(double)rec[(size_t)(k+i)]*ping[(size_t)i]; s=std::fabs(s); sum+=s; if(s>best){best=s;at=k;} }
        quality_=(float)(best/(sum/M+1e-12)); return quality_>12?at:-1; }
private:
    std::vector<float> tmp,tmpR,rec,ping; std::atomic<int> meas{0}; int pos=0; float mg=0;
    static float peak(const float*x,int n){ const auto r=FloatVectorOperations::findMinAndMax(x,n); return jmax(-r.getStart(),r.getEnd()); }
    static void bump(std::atomic<float>&a,float v){ if(v>a.load(std::memory_order_relaxed)) a.store(v,std::memory_order_relaxed); }
    void makePing(){ ping.resize(512); uint32_t s=12345; for(size_t i=0;i<512;i++){ s=s*1664525u+1013904223u; ping[i]=(s>>31)?.15f:-.15f; } }
    void measure(const float*in,float*const*out,int no,int n){ for(int i=0;i<n;i++){ const float v=pos+i<(int)ping.size()?ping[(size_t)(pos+i)]:0.f; for(int c=0;c<no;c++) if(out[c]) out[c][i]=c<2?v:0.f; if(in&&pos+i<(int)rec.size()) rec[(size_t)(pos+i)]=in[i]; } pos+=n; if(pos>=(int)rec.size()) meas=2; }
};

// ---------------------------------------------------------------- 各款音箱
struct KnobDef { int slot; const char*name; const char*tip; };
struct AmpDef { const char*title; const char*button; const char*tip; uint32 hi,lo,ink; std::vector<KnobDef> knobs; };
static const std::vector<AmpDef>& ampDefs(){ static const std::vector<AmpDef> d={
 {"BRIT 800","Brit 800","Marshall JCM800 2203：經典英式搖滾",0xffe2c36f,0xffb58a35,0xff1b1609,{{sPresence,"PRESENCE","後級負回授高頻（亮度）"},{sBass,"BASS","低頻"},{sMid,"MIDDLE","中頻"},{sTreble,"TREBLE","高頻"},{sMaster,"MASTER","後級音量（推大會有後級飽和）"},{sGain,"PRE-AMP","前級增益（失真量）"}}},
 {"DELUXE 22","Deluxe 22","Fender Deluxe Reverb：乾淨、圓潤",0xff3b3d42,0xff222327,0xffe6e8ea,{{sGain,"VOLUME","音量；約 5 以上開始破音（這款沒有主音量，響度請用下方「輸出音量」）"},{sTreble,"TREBLE","高頻"},{sBass,"BASS","低頻；音量開大時建議轉小"}}},
 {"TOP BOOST 30","Top Boost 30","Vox AC30 Top Boost：清亮、鈴聲般的高頻",0xff8c3a30,0xff5f221c,0xfff3e6cf,{{sGain,"VOLUME","音量；約 4 以上開始破音（這款沒有主音量，響度請用下方「輸出音量」）"},{sTreble,"TREBLE","高頻"},{sBass,"BASS","低頻"},{sPresence,"CUT","削減高頻，轉越大越暗"}}},
 {"DUAL RECTO","Dual Recto","Mesa/Boogie Dual Rectifier 紅色聲道：厚重高增益",0xffc9ced4,0xff7f868e,0xff121316,{{sMaster,"MASTER","後級音量"},{sPresence,"PRESENCE","高頻亮度"},{sBass,"BASS","低頻；增益高時轉小會更緊實"},{sMid,"MID","中頻"},{sTreble,"TREBLE","高頻"},{sGain,"GAIN","前級增益（失真量）"}}}}; return d; }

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
class MainView : public Component, Timer {
public:
    MainView(PropertiesFile& p):props(p){
        setLookAndFeel(&look);
        for(int a=0;a<kAmps;a++){ for(int i=0;i<kSlots;i++) A.engine.prm.knob[a][i]=(float)props.getDoubleValue(key("k",a,i),legacy(a,i)); outDb[a]=props.getDoubleValue(key("out",a),a?-6:props.getDoubleValue("outDb",-6)); }
        for(int i=0;i<kSlots;i++){ auto&s=knob[i]; s.setSliderStyle(Slider::RotaryVerticalDrag); s.setTextBoxStyle(Slider::NoTextBox,true,0,0); s.setRange(0,10,.05); s.setWantsKeyboardFocus(true); s.onValueChange=[this,i]{ const float v=(float)knob[i].getValue()/10; A.engine.prm.knob[amp][i]=v; props.setValue(key("k",amp,i),v); }; addChildComponent(s); label(kl[i],"",13,col::ink,Justification::centred,true); }
        for(int a=0;a<kAmps;a++){ auto&b=ampBtn[a]; btn(b,U(ampDefs()[(size_t)a].button)); b.setTooltip(U(ampDefs()[(size_t)a].tip)); b.setClickingTogglesState(true); b.setRadioGroupId(77); b.setConnectedEdges((a?Button::ConnectedOnLeft:0)|(a<kAmps-1?Button::ConnectedOnRight:0)); b.onClick=[this,a]{ if(ampBtn[a].getToggleState()&&a!=amp) selectAmp(a); }; }
        lin(inTrim,"inDb",-12,24,0," dB",A.engine.prm.inputDb); lin(gate,"gateDb",-90,-30,-62," dB",A.engine.prm.gateDb); lin(outLv,"",-40,18,-6," dB",A.engine.prm.outputDb); outLv.onValueChange=[this]{ A.engine.prm.outputDb=(float)outLv.getValue(); outDb[amp]=outLv.getValue(); props.setValue(key("out",amp),outDb[amp]); };
        static const char*rn[]={"關閉","Spring","Plate","Hall"}; static const char*rt[]={"關閉殘響","彈簧殘響：復古音箱味，有彈跳感","金屬板殘響：密而明亮，適合主奏","音樂廳殘響：空間大、尾音長"};
        for(int i=0;i<rev::kTypes;i++){ auto&b=revBtn[i]; btn(b,U(rn[i])); b.setTooltip(U(rt[i])); b.setClickingTogglesState(true); b.setRadioGroupId(78); b.setConnectedEdges((i?Button::ConnectedOnLeft:0)|(i<rev::kTypes-1?Button::ConnectedOnRight:0)); b.onClick=[this,i]{ if(revBtn[i].getToggleState()&&i!=revT) selectRev(i); };
            A.engine.prm.revMix[i]=(float)props.getDoubleValue(String("revMix")+String(i),.4); A.engine.prm.revDecay[i]=(float)props.getDoubleValue(String("revDec")+String(i),.5); }
        for(auto*s:{&revMix,&revDec}){ s->setSliderStyle(Slider::LinearHorizontal); s->setTextBoxStyle(Slider::TextBoxRight,false,64,24); addAndMakeVisible(*s); }
        revMix.setRange(0,100,1); revMix.setTextValueSuffix(" %"); revMix.setDoubleClickReturnValue(true,40); revMix.setValue(40,dontSendNotification); revMix.onValueChange=[this]{ if(!revT)return; const float v=(float)revMix.getValue()/100; A.engine.prm.revMix[revT]=v; props.setValue(String("revMix")+String(revT),v); };
        revDec.setRange(0,1,.01); revDec.setValue(.5,dontSendNotification); revDec.setDoubleClickReturnValue(true,.5); revDec.textFromValueFunction=[this](double v){ return String(rev::seconds(jmax(1,revT),(float)v),1)+" s"; }; revDec.valueFromTextFunction=[this](const String&t){ const int k=jmax(1,revT); return jlimit(0.,1.,std::log(jmax(.01,t.getDoubleValue())/rev::kMinT[k])/std::log(rev::kMaxT[k]/rev::kMinT[k])); }; revDec.onValueChange=[this]{ if(!revT)return; A.engine.prm.revDecay[revT]=(float)revDec.getValue(); props.setValue(String("revDec")+String(revT),revDec.getValue()); };
        label(l8,"REVERB",14,col::gold,Justification::centredLeft,true); label(l9,U("混合"),14,col::dim); label(l10,U("長度"),14,col::dim); selectRev(jlimit(0,rev::kTypes-1,props.getIntValue("revType",0)));
        label(l1,U("輸入微調"),14,col::dim); label(l2,U("噪音閘門檻"),14,col::dim); label(l3,U("輸出音量"),14,col::dim); label(l4,U("吉他輸入"),14,col::dim); label(l5,U("箱體 / 麥克風"),14,col::dim); label(l6,U("超取樣"),14,col::dim); label(l7,U("音色範本"),14,col::dim);
        label(status,"",14,col::text); label(hint,"",14,col::warn); label(title,"",24,col::gold,Justification::centredLeft,true);
        inSel.addItem(U("輸入 1（麥克風／線路）"),1); inSel.addItem(U("輸入 2（iD4 的 D.I. 樂器孔）"),2); inSel.setSelectedId(props.getIntValue("inCh",2),dontSendNotification); A.inputCh=inSel.getSelectedId()-1; inSel.onChange=[this]{ A.inputCh=inSel.getSelectedId()-1; props.setValue("inCh",inSel.getSelectedId()); }; addAndMakeVisible(inSel);
        static const char*cn[]={"4x12 G12T-75 音圈中心（亮）","4x12 G12T-75 標準","4x12 G12T-75 紙盆邊緣（暗）","1x12 開背","2x12 開背 Blue","4x12 V30"}; for(int i=0;i<cab::kCabs;i++) cabSel.addItem(U(cn[i]),i+1); cabSel.addItem(U("載入 IR 檔…"),idIR); cabSel.addItem(U("關閉（外接真實箱體）"),idOff);
        irPath=props.getValue("ir"); const bool haveIR=loadIR(File(irPath)); int old=props.getIntValue("cab",2); old=old==4?idIR:old==5?idOff:old; for(int a=0;a<kAmps;a++){ int c=props.getIntValue(key("cab",a),a?kCabFor[a]+1:old); if(c<1||c>idOff||(c==idIR&&!haveIR)) c=kCabFor[a]+1; cabId[a]=c; A.cabOf[a]=c==idOff?kCabFor[a]:c-1; A.engine.prm.cabOff[a]=c==idOff; } cabSel.onChange=[this]{ cabChanged(); }; addAndMakeVisible(cabSel);
        q.addItem(U("標準（省 CPU）"),1); q.addItem(U("高（建議）"),2); q.addItem(U("最高"),3); q.setSelectedId(props.getIntValue("os",2),dontSendNotification); A.quality=q.getSelectedId()-1; q.onChange=[this]{ A.quality=q.getSelectedId()-1; props.setValue("os",q.getSelectedId()); A.restart(); }; addAndMakeVisible(q);
        preset.setTextWhenNothingSelected(U("選擇…")); preset.onChange=[this]{ const int k=preset.getSelectedId()-1; if(k<0)return; auto&P=presets(amp)[(size_t)k]; for(int i=0;i<kSlots;i++) knob[i].setValue(P.v[i],sendNotificationSync); outLv.setValue(P.out,sendNotificationSync); }; addAndMakeVisible(preset);
        btn(mute,U("開始發聲")); mute.setClickingTogglesState(true); mute.onClick=[this]{ A.muted=!mute.getToggleState(); mute.setButtonText(mute.getToggleState()?U("靜音"):U("開始發聲")); };
        btn(byp,U("旁通")); byp.setClickingTogglesState(true); byp.onClick=[this]{ A.engine.prm.bypass=byp.getToggleState(); };
        btn(setup,U("音訊設定")); setup.onClick=[this]{ openSetup(); }; btn(meas,U("測量延遲")); meas.onClick=[this]{ measure(); };
        mi.name=U("輸入"); mo.name=U("輸出"); addAndMakeVisible(mi); addAndMakeVisible(mo);
        A.onDevice=[this]{ refresh(); };
        selectAmp(jlimit(0,kAmps-1,props.getIntValue("amp",0))); setSize(960,664); RuntimePermissions::request(RuntimePermissions::recordAudio,[this](bool ok){ allowed=ok; initDevice(); }); startTimerHz(30);
    }
    ~MainView() override { stopTimer(); A.onDevice=nullptr; A.stop(); setLookAndFeel(nullptr); }
    void paint(Graphics&g) override {
        g.fillAll(col::tolex); auto r=Rectangle<float>(16,108,(float)getWidth()-32,216);
        g.setGradientFill(ColourGradient(Colour(ampDefs()[(size_t)amp].hi),0,r.getY(),Colour(ampDefs()[(size_t)amp].lo),0,r.getBottom(),false)); g.fillRoundedRectangle(r,6); g.setColour(Colours::black.withAlpha(.5f)); g.drawRoundedRectangle(r,6,1.5f);
        g.setColour(col::panel); g.fillRoundedRectangle(16,338,(float)getWidth()-32,50,6); g.fillRoundedRectangle(16,398,(float)getWidth()-32,186,6);
    }
    void resized() override {
        title.setBounds(16,14,176,38); for(int a=0;a<kAmps;a++){ const int bw=(getWidth()-32)/kAmps; ampBtn[a].setBounds(16+a*bw,62,bw,36); } setup.setBounds(getWidth()-116,18,100,30); meas.setBounds(getWidth()-224,18,100,30); byp.setBounds(getWidth()-302,18,70,30); mute.setBounds(getWidth()-420,18,110,30); l7.setBounds(196,18,70,30); preset.setBounds(266,18,164,30);
        const auto&kd=ampDefs()[(size_t)amp].knobs; const int w=(getWidth()-48)/6, x0=(getWidth()-w*(int)kd.size())/2; for(int i=0;i<(int)kd.size();i++){ knob[kd[(size_t)i].slot].setBounds(x0+i*w,118,w,166); kl[kd[(size_t)i].slot].setBounds(x0+i*w,288,w,24); }
        auto row=[&](int x,int y,Label&l,Component&c){ l.setBounds(x,y,104,30); c.setBounds(x+106,y,322,30); };
        l8.setBounds(32,348,78,30); for(int i=0;i<rev::kTypes;i++) revBtn[i].setBounds(112+i*74,348,74,30); l9.setBounds(430,348,40,30); revMix.setBounds(470,348,210,30); l10.setBounds(690,348,40,30); revDec.setBounds(730,348,194,30);
        row(32,408,l4,inSel); row(32,450,l1,inTrim); row(32,492,l2,gate); row(496,408,l5,cabSel); row(496,450,l6,q); row(496,492,l3,outLv); mi.setBounds(32,540,428,30); mo.setBounds(496,540,428,30);
        status.setBounds(18,592,getWidth()-36,26); hint.setBounds(18,620,getWidth()-36,34);
    }
private:
    static constexpr int idIR=cab::kCabs+1, idOff=cab::kCabs+2;
    struct Preset{ const char*name; double v[kSlots]; double out; }; // gain,bass,mid,treble,master,presence
    static const std::vector<Preset>& presets(int a){ static const std::vector<Preset> p[kAmps]={
        {{"微破音 Crunch",{3.5,5,6,6,4.5,5},-6},{"經典搖滾",{6,5,6,6,3.5,5},-6},{"推爆後級",{4.5,4,6.5,6,9,5},-9},{"主奏 Lead",{9,4.5,7,6,4,5.5},-7},{"緊實金屬節奏",{8,4,5.5,6.5,3.5,6.5},-6}},
        {{"清澈 Clean",{3,5,5,6,10,5},-3},{"藍調邊緣破音",{5,4.5,5,6,10,5},-6},{"音量全開",{8,3,5,6.5,10,5},-8}},
        {{"鈴聲清音 Chime",{3,4.5,5,6,10,3},-5},{"英倫微破音",{5.5,4.5,5,6,10,4},-6},{"音量全開",{9,3,5,6,10,5},-7}},
        {{"厚重節奏",{6,5,4,6,3,5},-6},{"緊實下沉調弦",{5.5,3.5,5,6.5,3,6},-6},{"主奏 Lead",{7.5,4.5,6.5,5.5,3,4.5},-6},{"低增益 Crunch",{3.5,5,5.5,6,3.5,5},-8}}}; return p[a]; }
    static String key(const char*n,int a,int i=-1){ return String("amp")+String(a)+"."+n+(i<0?String():String(i)); }
    double legacy(int a,int i){ static const int old[kSlots]={5,1,2,3,4,0}; return a?kDefault[a][i]:props.getDoubleValue("k"+String(old[i]),kDefault[a][i]*10)/10; } // 沿用舊版存下的 Brit 800 旋鈕
    void selectRev(int t){ revT=t; props.setValue("revType",t); A.engine.prm.revType=t; revBtn[t].setToggleState(true,dontSendNotification); const bool on=t>0; for(auto*c:{&revMix,&revDec}) c->setEnabled(on); for(auto*c:{&revMix,&revDec}) c->setAlpha(on?1.f:.4f);
        if(on){ revMix.setValue(A.engine.prm.revMix[t]*100,dontSendNotification); revDec.setValue(A.engine.prm.revDecay[t],dontSendNotification); } revDec.updateText(); }
    void selectAmp(int a){
        amp=a; props.setValue("amp",a); const auto&D=ampDefs()[(size_t)a]; look.ink=Colour(D.ink); title.setText(D.title,dontSendNotification); ampBtn[a].setToggleState(true,dontSendNotification);
        for(int i=0;i<kSlots;i++){ knob[i].setVisible(false); kl[i].setVisible(false); knob[i].setDoubleClickReturnValue(true,kDefault[a][i]*10); knob[i].setValue(A.engine.prm.knob[a][i]*10,dontSendNotification); }
        for(auto&k:D.knobs){ auto&s=knob[k.slot]; s.setVisible(true); s.setTooltip(U(k.tip)); s.setTitle(k.name); auto&l=kl[k.slot]; l.setText(k.name,dontSendNotification); l.setColour(Label::textColourId,Colour(D.ink)); l.setVisible(true); }
        preset.clear(dontSendNotification); int id=1; for(auto&p:presets(a)) preset.addItem(U(p.name),id++);
        cabSel.setSelectedId(cabId[a],dontSendNotification); outLv.setValue(outDb[a],dontSendNotification); A.engine.prm.outputDb=(float)outDb[a];
        if(!A.engine.select(a)) say(U("這款音箱啟動失敗，請把狀況告訴我。")); resized(); repaint();
    }
    PropertiesFile& props; Look look; Audio A; Slider knob[6],inTrim,gate,outLv; Label kl[6],l1,l2,l3,l4,l5,l6,l7,l8,l9,l10,status,hint,title; ComboBox inSel,cabSel,q,preset; TextButton mute,byp,setup,meas; Meter mi,mo; TooltipWindow tips{this,500};
    String irPath,measured,message; int tick=0,amp=0,cabId[kAmps]{}; double outDb[kAmps]{}; TextButton ampBtn[kAmps],revBtn[rev::kTypes]; Slider revMix,revDec; int revT=0; bool allowed=true; std::unique_ptr<FileChooser> fc; uint32 msgUntil=0;
    void label(Label&l,const String&t,float h,Colour c,Justification j=Justification::centredLeft,bool b=false){ l.setText(t,dontSendNotification); l.setFont(FontOptions(h,b?Font::bold:Font::plain)); l.setColour(Label::textColourId,c); l.setJustificationType(j); l.setMinimumHorizontalScale(.7f); addAndMakeVisible(l); }
    void btn(TextButton&b,const String&t){ b.setButtonText(t); addAndMakeVisible(b); }
    void lin(Slider&s,const char*key,double a,double b,double d,const char*suf,std::atomic<float>&p){ s.setSliderStyle(Slider::LinearHorizontal); s.setTextBoxStyle(Slider::TextBoxRight,false,76,24); s.setRange(a,b,.5); s.setTextValueSuffix(suf); s.setDoubleClickReturnValue(true,d); s.setValue(props.getDoubleValue(key,d),dontSendNotification); p=(float)s.getValue(); String k(key); s.onValueChange=[this,&s,&p,k]{ p=(float)s.getValue(); props.setValue(k,s.getValue()); }; addAndMakeVisible(s); }
    void say(const String&m,int ms=8000){ message=m; msgUntil=Time::getMillisecondCounter()+(uint32)ms; }
    void initDevice(){
        std::unique_ptr<XmlElement> xml(props.getXmlValue("audio")); String e;
        if(xml) e=A.dm.initialise(2,2,xml.get(),false); else e=A.dm.initialiseWithDefaultDevices(2,2);
        if(!usingInterface()) pickID4();
        A.start(); refresh();
    }
    bool usingInterface(){ auto s=A.dm.getAudioDeviceSetup(); return s.inputDeviceName.containsIgnoreCase("iD4")&&s.outputDeviceName.containsIgnoreCase("iD4"); }
    bool pickID4(){ if(auto*t=A.dm.getCurrentDeviceTypeObject()){ t->scanForDevices(); String in,out; for(auto&n:t->getDeviceNames(true)) if(n.containsIgnoreCase("iD4")) in=n; for(auto&n:t->getDeviceNames(false)) if(n.containsIgnoreCase("iD4")) out=n; if(in.isEmpty()||out.isEmpty()) return false;
            auto s=A.dm.getAudioDeviceSetup(); s.inputDeviceName=in; s.outputDeviceName=out; s.sampleRate=48000; s.bufferSize=32; s.useDefaultInputChannels=s.useDefaultOutputChannels=false; s.inputChannels.clear(); s.inputChannels.setRange(0,2,true); s.outputChannels.clear(); s.outputChannels.setRange(0,2,true); const String e=A.dm.setAudioDeviceSetup(s,true); if(e.isNotEmpty()){ say(e); return false; } return true; } return false; }
    void refresh(){ measured.clear(); if(auto x=A.dm.createStateXml()) props.setValue("audio",x.get()); }
    void timerCallback() override {
        mi.set(A.inPk[jlimit(0,1,A.inputCh.load())].exchange(0)); mo.set(A.outPk.exchange(0)); A.inPk[1-jlimit(0,1,A.inputCh.load())]=0;
        if(A.measureState()==2){ float ql=0; const double s=A.finishMeasure(ql); if(s<0) say(U("沒有收到測試訊號。請用線把 iD4 的 Line Out 1 接到 D.I. 孔，並調整增益後再試。"),12000); else { measured=U("實測往返 ")+String((s+6)/A.rate*1000,2)+" ms"; say(measured+U("（介面 ")+String(s/A.rate*1000,2)+U(" ms + 音色運算 0.12 ms）"),15000); } }
        if(++tick%10) return; auto*d=A.dm.getCurrentAudioDevice();
        if(!d){ status.setText(U("沒有開啟音訊裝置"),dontSendNotification); } else { const double r=d->getCurrentSampleRate(); const int b=d->getCurrentBufferSizeSamples(); const double lat=(d->getInputLatencyInSamples()+d->getOutputLatencyInSamples()+6)/r*1000; const int x=d->getXRunCount();
            status.setText(d->getName()+"   "+String(r/1000,1)+" kHz   "+U("緩衝 ")+String(b)+U(" 點（")+String(b/r*1000,2)+" ms）   "+(measured.isNotEmpty()?measured:U("系統回報往返約 ")+String(lat,1)+" ms")+"   CPU "+String(A.dm.getCpuUsage()*100,0)+"%"+(x>0?U("   斷音 ")+String(x)+U(" 次"):String()),dontSendNotification); }
        String h; if(Time::getMillisecondCounter()<msgUntil) h=message; else if(!allowed) h=U("macOS 沒有允許麥克風權限：請到「系統設定 > 隱私權與安全性 > 麥克風」開啟 Brit 800。"); else if(!usingInterface()) h=U("沒有找到 iD4。用內建麥克風和喇叭發聲會造成回授嘯叫，請先接上 iD4，再按「音訊設定」選擇。"); else if(A.muted) h=U("已就緒。先把 iD4 監聽音量轉小，再按「開始發聲」。記得在 iD4 上把監聽混音轉到電腦（DAW）側，避免聽到未處理的原音。");
        hint.setText(h,dontSendNotification);
    }
    bool loadIR(const File&f){ if(!f.existsAsFile())return false; AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r(m.createReaderFor(f)); if(!r||r->lengthInSamples<8)return false; const int n=(int)jmin<int64>(r->lengthInSamples,(int64)r->sampleRate); AudioBuffer<float> b((int)r->numChannels,n); r->read(&b,0,n,0,true,true); A.cabIR.assign(b.getReadPointer(0),b.getReadPointer(0)+n); A.cabRate=r->sampleRate; irPath=f.getFullPathName(); cabSel.changeItemText(idIR,"IR: "+f.getFileNameWithoutExtension()); return true; }
    void applyCab(int id){ cabId[amp]=id; A.engine.prm.cabOff[amp]=id==idOff; if(id!=idOff){ A.cabOf[amp]=id-1; A.updateCab(amp); } if(id==idIR) for(int a=0;a<kAmps;a++) if(a!=amp&&cabId[a]==idIR) A.updateCab(a); props.setValue(key("cab",amp),id); props.setValue("ir",irPath); }
    void cabChanged(){ const int id=cabSel.getSelectedId(); if(id!=idIR){ applyCab(id); return; }
        cabSel.setSelectedId(cabId[amp],dontSendNotification); fc=std::make_unique<FileChooser>(U("選擇箱體 IR"),File(irPath),"*.wav;*.aif;*.aiff"); fc->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[this](const FileChooser&c){ const File f=c.getResult(); if(f==File())return; if(loadIR(f)){ cabSel.setSelectedId(idIR,dontSendNotification); applyCab(idIR); } else say(U("無法讀取這個 IR 檔。")); }); }
    void openSetup(){ auto*s=new AudioDeviceSelectorComponent(A.dm,1,2,2,2,false,false,false,false); s->setSize(520,360); DialogWindow::LaunchOptions o; o.content.setOwned(s); o.dialogTitle=U("音訊設定（緩衝越小延遲越低；有爆音就調大）"); o.dialogBackgroundColour=col::tolex; o.useNativeTitleBar=true; o.resizable=false; o.componentToCentreAround=this; o.launchAsync(); }
    void measure(){ if(!A.dm.getCurrentAudioDevice())return; AlertWindow::showAsync(MessageBoxOptions().withTitle(U("測量真實往返延遲")).withMessage(U("請先拔掉吉他並把喇叭／耳機音量關小，再用一條 6.3 mm 線，把 iD4 的 Line Out 1 接到 D.I. 輸入孔。\n程式會送出一段極短的噪音，並計算回來的時間。")).withButton(U("開始測量"),1).withButton(U("取消"),0),[this](int r){ if(r==1) A.beginMeasure(); }); }
};
class App : public JUCEApplication {
public:
    const String getApplicationName() override { return "Brit 800"; } const String getApplicationVersion() override { return "0.3.0"; } bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const String&) override { PropertiesFile::Options o; o.applicationName="Brit800"; o.filenameSuffix="settings"; o.osxLibrarySubFolder="Application Support"; o.folderName="Brit800"; o.millisecondsBeforeSaving=1000; props=std::make_unique<PropertiesFile>(o); win=std::make_unique<Win>(*props); }
    void shutdown() override { win.reset(); props.reset(); } void systemRequestedQuit() override { quit(); }
private:
    struct Win : DocumentWindow { Win(PropertiesFile&p):DocumentWindow("Brit 800",col::tolex,minimiseButton|closeButton){ setUsingNativeTitleBar(true); setContentOwned(new MainView(p),true); centreWithSize(getWidth(),getHeight()); setVisible(true); } void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); } };
    std::unique_ptr<PropertiesFile> props; std::unique_ptr<Win> win;
};
START_JUCE_APPLICATION(App)
