// Omni Drive：接在真實音箱前面的破音與殘響（獨立程式）
#include <juce_audio_utils/juce_audio_utils.h>
#include "pedal/Drive.h"
#include "app/PedalArt.h"
#include <map>
using namespace juce; using namespace drv;
static String U(const char* s) { return String::fromUTF8(s); }
namespace col {
const Colour base(0xff17110d), panel(0xff1d1713), line(0xff4b3d31), gold(0xffe0a050), text(0xfff1e9da), dim(0xffb9ab98), ink(0xff1b1209), ok(0xff5fd08a), warn(0xffffb454), bad(0xffff6b6b);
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
static float pixels(Graphics&g){ return jlimit(1.f,3.5f,g.getInternalContext().getPhysicalPixelScaleFactor()); }   // 目前每個設計單位對應的實際像素
static void put(Graphics&g,const Image&im,float S,Point<float> c){ g.drawImageTransformed(im,AffineTransform::scale(1/S).translated(c.x-(float)im.getWidth()/S/2,c.y-(float)im.getHeight()/S/2)); }
struct Look : LookAndFeel_V4 {
    struct Shot{ float a=99,S=0; Image im; }; std::map<Component*,Shot> shots;
    Look(){ for(int id:{(int)ComboBox::backgroundColourId,(int)TextButton::buttonColourId}) setColour(id,Colour(0xe0251c16)); setColour(TextButton::buttonOnColourId,Colour(0xff4a3826)); setColour(ComboBox::outlineColourId,col::line); setColour(ComboBox::textColourId,col::text); setColour(ComboBox::arrowColourId,col::dim); setColour(TextButton::textColourOffId,col::text); setColour(TextButton::textColourOnId,col::text);
        setColour(Slider::textBoxTextColourId,col::text); setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack); setColour(Slider::trackColourId,col::gold); setColour(Slider::backgroundColourId,col::line); setColour(Slider::thumbColourId,col::text); setColour(PopupMenu::backgroundColourId,Colour(0xff251c16)); setColour(PopupMenu::textColourId,col::text); setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff6b4a25)); setColour(ResizableWindow::backgroundColourId,col::base); setColour(DocumentWindow::textColourId,col::text);
        setColour(AlertWindow::backgroundColourId,col::panel); setColour(TooltipWindow::backgroundColourId,Colour(0xf0201813)); setColour(TooltipWindow::textColourId,col::text); setColour(TooltipWindow::outlineColourId,col::line); setColour(BubbleComponent::backgroundColourId,Colour(0xf0201813)); setColour(BubbleComponent::outlineColourId,col::gold);
    }
    void drawRotarySlider(Graphics&g,int x,int y,int w,int h,float p,float a0,float a1,Slider&s) override { const auto c=Rectangle<int>(x,y,w,h).toFloat().getCentre(); const float a=a0+(a1-a0)*p,S=pixels(g); auto&q=shots[&s]; if(q.a!=a||q.S!=S) q={a,S,art::knob(art::KR,a,S)}; put(g,q.im,S,c);
        if(s.hasKeyboardFocus(true)){ g.setColour(art::cream.withAlpha(.55f)); g.drawEllipse(Rectangle<float>(2*art::KR+5,2*art::KR+5).withCentre(c),1.2f); } }
    void drawButtonBackground(Graphics&g,Button&b,const Colour&c,bool over,bool down) override { if(b.getProperties().contains("silk")) return; auto r=b.getLocalBounds().toFloat().reduced(1); const bool hot=b.getProperties().contains("hot")&&!b.getToggleState(); g.setColour((hot?col::gold:c).brighter(down?.3f:over?.12f:0.f)); g.fillRoundedRectangle(r,6); g.setColour(hot?col::gold.brighter(.4f):col::line); g.drawRoundedRectangle(r,6,1); }
    void drawButtonText(Graphics&g,TextButton&b,bool over,bool) override { if(!b.getProperties().contains("silk")){ const bool hot=b.getProperties().contains("hot")&&!b.getToggleState(); g.setColour(hot?col::ink:col::text); g.setFont(FontOptions(14,hot?Font::bold:Font::plain)); g.drawText(b.getButtonText(),b.getLocalBounds().reduced(4,0),Justification::centred); return; }
        const float j=b.getProperties()["silk"]; const bool on=b.getToggleState(); art::silk(g,art::lettering(art::kSilk,b.getButtonText(),4+j*((float)b.getWidth()-8),(float)b.getHeight()/2+4.6f,13,j,.03f),on?Colour(0xffffc06a):art::cream,on?1.f:over?.9f:.58f); }
};
// 腳踏開關：亮燈（toggle 為開）表示效果啟用
struct Stomp : Button { Image im[2]; float S=0; Stomp():Button("stomp"){ setClickingTogglesState(true); setWantsKeyboardFocus(false); }
    void paintButton(Graphics&g,bool,bool down) override { const float s=pixels(g); if(s!=S){ S=s; for(int i=0;i<2;i++) im[i]=art::stomp(30,i==1,S); } put(g,im[down],S,getLocalBounds().toFloat().getCentre()); }
    bool hitTest(int x,int y) override { return std::hypot((float)x-(float)getWidth()/2,(float)y-(float)getHeight()/2)<38; } };
// 段數選擇鈕：點一下或滾動切換
struct Selector : Component, SettableTooltipClient { std::vector<float> ang; int at=0; std::function<void(int)> pick; float S=0,drawn=99; Image im; double acc=0;
    void set(int i){ at=i; repaint(); }
    void paint(Graphics&g) override { const float s=pixels(g); if(s!=S||drawn!=ang[(size_t)at]){ S=s; drawn=ang[(size_t)at]; im=art::knob(21,drawn,S,true); } put(g,im,S,getLocalBounds().toFloat().getCentre()); }
    void mouseDown(const MouseEvent&e) override { const int n=(int)ang.size(); pick((at+(e.mods.isPopupMenu()?n-1:1))%n); }
    void mouseWheelMove(const MouseEvent&,const MouseWheelDetails&w) override { acc+=w.deltaY; if(std::fabs(acc)<.15) return; const int i=jlimit(0,(int)ang.size()-1,at+(acc>0?1:-1)); acc=0; if(i!=at) pick(i); } };
// 電源撥桿：開＝發聲，關＝靜音
struct Power : Button { Image im[2]; float S=0; Power():Button("power"){ setClickingTogglesState(true); setWantsKeyboardFocus(false); }
    void paintButton(Graphics&g,bool,bool) override { const float s=pixels(g); if(s!=S){ S=s; for(int i=0;i<2;i++) im[i]=art::lever(i==1,S); } put(g,im[getToggleState()],S,getLocalBounds().toFloat().getCentre()); } };
// 底部的小把手：滑鼠有動時才浮現
struct Handle : Button { Handle():Button("tray"){ setWantsKeyboardFocus(false); } void paintButton(Graphics&g,bool over,bool) override { const auto c=getLocalBounds().toFloat().getCentre(); g.setColour(Colours::black.withAlpha(.55f)); g.fillRoundedRectangle(Rectangle<float>(54,16).withCentre(c),8); Path p; p.startNewSubPath(c.x-8,c.y+3); p.lineTo(c.x,c.y-3); p.lineTo(c.x+8,c.y+3); g.setColour(art::cream.withAlpha(over?1.f:.7f)); g.strokePath(p,PathStrokeType(2,PathStrokeType::curved,PathStrokeType::rounded)); } };
struct Tray : Component { void paint(Graphics&g) override { auto x=getLocalBounds().toFloat().reduced(.5f); g.setColour(Colour(0xfa15100c)); g.fillRoundedRectangle(x,9); g.setColour(col::line); g.drawRoundedRectangle(x,9,1); } };
struct Drawer : Component { void paint(Graphics&g) override { auto r=getLocalBounds().toFloat().reduced(8); DropShadow(Colours::black.withAlpha(.7f),18,{0,6}).drawForRectangle(g,r.toNearestInt()); g.setColour(Colour(0xf51d1713)); g.fillRoundedRectangle(r,10); g.setColour(col::line); g.drawRoundedRectangle(r,10,1); } };
struct Meter : Component { float v=0,hold=0; String name; void set(float pk){ v=jmax(pk,v*.82f); hold=jmax(pk,hold*.985f); repaint(); }
    void paint(Graphics&g) override { auto r=getLocalBounds().toFloat(); g.setColour(col::dim); g.setFont(FontOptions(13)); r.removeFromLeft(5); g.drawText(name,r.removeFromLeft(34),Justification::centredLeft); auto t=r.removeFromRight(56); auto f=[](float x){return jlimit(0.f,1.f,(Decibels::gainToDecibels(x,-60.f)+60.f)/60.f);}; r=r.withSizeKeepingCentre(r.getWidth(),8); g.setColour(col::line); g.fillRoundedRectangle(r,4); g.setColour(hold>.97f?col::bad:hold>.7f?col::warn:col::ok); g.fillRoundedRectangle(r.withWidth(r.getWidth()*f(v)),4); g.setColour(col::text); g.drawText(hold<.001f?String("--"):String(Decibels::gainToDecibels(hold),1)+" dB",t,Justification::centredRight); } };


// ---------------------------------------------------------------- 主畫面
struct ModeDef{ const char*name; const char*tip; };
static const ModeDef kM[kModes]={{"SUPER BASS","Most low end, darker, lowest gain. Keeps humbuckers clear"},{"LEAD / BASS","Between Super Bass and Super Lead"},{"SUPER LEAD","Brighter, more gain. Classic Marshall rock"},{"SUPER LEAD+","Most gain, smoother highs. Good for leads"}};
static const char*kN[]={"DRIVE","TONE","LEVEL"}; static const char*kTip[]={"Amount of overdrive. Volume also jumps between 0 and 2, so set DRIVE first, then LEVEL","Brightness","Output volume. 5 is about the same as your dry guitar; higher pushes the AC4 into breakup"};
static const int kSlotKey[]={0,2,3};   // 沿用 0.2.0 存下的 SL Drive 旋鈕
struct Preset{ const char*name; int mode; double k[kKnobs]; };
static const Preset kP[]={{"Single-coil: blues edge",kSuperLead,{1.5,6,5.5}},{"Single-coil: lead",kSuperLeadPlus,{5,6,5}},{"Humbucker: rock rhythm",kSuperLead,{3.5,6,5}},{"Humbucker: thick rhythm",kSuperBass,{6,6,5}},{"Humbucker: high-gain lead",kSuperLeadPlus,{7.5,5,5}},{"Push the AC4 (low DRIVE)",kLeadBass,{0.5,7,8}}};
class MainView : public Component, Timer {
public:
    explicit MainView(PropertiesFile&p):props(p){ setLookAndFeel(&look); auto&q=A.engine.prm;
        for(int i=0;i<kKnobs;i++){ q.knob[i]=(float)props.getDoubleValue(key(i),q.knob[i]); auto&s=knob[i]; s.setSliderStyle(Slider::RotaryVerticalDrag); s.setTextBoxStyle(Slider::NoTextBox,true,0,0); s.setRange(0,10,.05); s.setValue(q.knob[i]*10,dontSendNotification); s.setWantsKeyboardFocus(true); s.setTitle(kN[i]); s.setRotaryParameters(art::kA0+MathConstants<float>::twoPi,art::kA1+MathConstants<float>::twoPi,true); s.setPopupDisplayEnabled(true,false,this); s.setMouseClickGrabsKeyboardFocus(false); s.setNumDecimalPlacesToDisplay(1); s.setTooltip(U(kTip[i])); s.onValueChange=[this,i]{ const float v=(float)knob[i].getValue()/10; A.engine.prm.knob[i]=v; props.setValue(key(i),v); }; addAndMakeVisible(s); }
        group(mb,kModes,7,[](int i){ return String(kM[i].name); },[this](int i){ userMode(i); }); for(int i=0;i<kModes;i++) mb[i].setTooltip(U(kM[i].tip));
        static const char*rn[]={"SPRING","PLATE","HALL"}; group(rb,3,8,[](int i){ return String(rn[i]); },[this](int i){ selectRev(i+1,revOn); });
        const float mj[]={1,1,0,0}, rj[]={1,.5f,0}; for(int i=0;i<kModes;i++) mb[i].getProperties().set("silk",mj[i]); for(int i=0;i<3;i++) rb[i].getProperties().set("silk",rj[i]);
        ms.ang={-1.25f,-.50f,.50f,1.25f}; ms.pick=[this](int i){ userMode(i); }; ms.setTooltip(U("Click for the next drive character")); rs.ang={-1.05f,0,1.05f}; rs.pick=[this](int i){ selectRev(i+1,revOn); }; rs.setTooltip(U("Click for the next reverb type")); addAndMakeVisible(ms); addAndMakeVisible(rs);
        for(int i=1;i<rev::kTypes;i++){ q.revMix[i]=(float)props.getDoubleValue("revMix"+String(i),q.revMix[i]); q.revDecay[i]=(float)props.getDoubleValue("revDec"+String(i),q.revDecay[i]); }
        for(auto*s:{&revMix,&revDec}){ s->setSliderStyle(Slider::RotaryVerticalDrag); s->setTextBoxStyle(Slider::NoTextBox,true,0,0); s->setRotaryParameters(art::kA0+MathConstants<float>::twoPi,art::kA1+MathConstants<float>::twoPi,true); s->setPopupDisplayEnabled(true,false,this); s->setMouseClickGrabsKeyboardFocus(false); s->setWantsKeyboardFocus(true); addAndMakeVisible(*s); } revMix.setTitle("MIX"); revDec.setTitle("LENGTH"); revMix.setTooltip(U("Reverb amount")); revDec.setTooltip(U("Reverb length"));
        revMix.setRange(0,100,1); revMix.setTextValueSuffix(" %"); revMix.setDoubleClickReturnValue(true,35); revMix.onValueChange=[this]{ const float v=(float)revMix.getValue()/100; A.engine.prm.revMix[revT]=v; props.setValue("revMix"+String(revT),v); };
        revDec.setRange(0,1,.01); revDec.setDoubleClickReturnValue(true,.4); revDec.textFromValueFunction=[this](double v){ return String(rev::seconds(jmax(1,revT),(float)v),1)+" s"; }; revDec.valueFromTextFunction=[this](const String&t){ const int k=jmax(1,revT); return jlimit(0.,1.,std::log(jmax(.01,t.getDoubleValue())/rev::kMinT[k])/std::log(rev::kMaxT[k]/rev::kMinT[k])); }; revDec.onValueChange=[this]{ A.engine.prm.revDecay[revT]=(float)revDec.getValue(); props.setValue("revDec"+String(revT),revDec.getValue()); };
        lin(trim,"inTrim",-40,20,0," dB",q.inTrimDb); lin(cal,"outCal",-24,24,0," dB",q.outCalDb); lin(gate,"gateDb",-90,-40,-66," dB",q.gateDb);
        trim.setTooltip(U("Keep at 0 with the iD4 D.I. gain at minimum. If you raise the interface gain by X dB, set this to -X dB.")); cal.setTooltip(U("Matches the level of a guitar plugged straight into the amp when the drive is off. Set automatically by Calibrate."));
        gateOn.setButtonText(U("Gate")); gateOn.setToggleState(props.getBoolValue("gateOn",false),dontSendNotification); q.gate=gateOn.getToggleState(); gateOn.onClick=[this]{ A.engine.prm.gate=gateOn.getToggleState(); props.setValue("gateOn",gateOn.getToggleState()); }; addAndMakeVisible(gateOn);
        label(l1,U("Guitar input"),14,col::dim); label(l2,U("Input trim"),14,col::dim); label(l3,U("Output cal"),14,col::dim); label(status,"",13,col::text); label(hint,"",13,col::warn); hint.setJustificationType(Justification::topLeft);
        inSel.addItem(U("Input 1 (mic / line)"),1); inSel.addItem(U("Input 2 (iD4 D.I. jack)"),2); inSel.setSelectedId(props.getIntValue("inCh",2),dontSendNotification); A.inputCh=inSel.getSelectedId()-1; inSel.onChange=[this]{ A.inputCh=inSel.getSelectedId()-1; props.setValue("inCh",inSel.getSelectedId()); }; addAndMakeVisible(inSel);
        int id=1; for(auto&x:kP) preset.addItem(U(x.name),id++); preset.setTextWhenNothingSelected(U("Presets...")); preset.onChange=[this]{ const int k=preset.getSelectedId()-1; if(k<0) return; userMode(kP[k].mode); for(int i=0;i<kKnobs;i++) knob[i].setValue(kP[k].k[i],sendNotificationSync); }; addAndMakeVisible(preset);
        addAndMakeVisible(mute); mute.setTitle(U("Power: sound on or muted")); mute.setTooltip(U("Power. Up = sound, down = mute (M). Turn the AC4 down before switching on")); mute.onClick=[this]{ A.muted=!mute.getToggleState(); alert=Time::getMillisecondCounter()+6000; refresh(); };
        for(auto*b:{&fx,&rv}) addAndMakeVisible(*b); fx.setTitle(U("Drive on/off")); rv.setTitle(U("Reverb on/off")); fx.setTooltip(U("Drive on/off (Space). Does not affect the reverb")); rv.setTooltip(U("Reverb on/off (R)"));
        fx.setToggleState(true,dontSendNotification); fx.onClick=[this]{ A.engine.prm.bypass=!fx.getToggleState(); }; rv.onClick=[this]{ selectRev(revT,rv.getToggleState()); };
        btn(more,U("Settings")); more.setClickingTogglesState(true); more.onClick=[this]{ drawer.setVisible(more.getToggleState()); if(drawer.isVisible()) drawer.toFront(false); }; btn(fold,U("Hide")); fold.onClick=[this]{ openTray(false); }; addChildComponent(handle); handle.setTitle(U("Show controls")); handle.setTooltip(U("Controls (H)")); handle.onClick=[this]{ openTray(true); }; btn(full,U("Full screen")); full.setTooltip(U("F to toggle, Esc to leave")); full.onClick=[this]{ fullScreen(!isFull()); };
        btn(setup,U("Audio setup")); setup.onClick=[this]{ openSetup(); }; btn(meas,U("Calibrate + latency")); meas.onClick=[this]{ measure(); };
        for(auto*b:{&fold,&more,&full,&setup,&meas}) b->setWantsKeyboardFocus(false);
        mi.name=U("In"); mo.name=U("Out"); addAndMakeVisible(mi); addAndMakeVisible(mo); setWantsKeyboardFocus(true); for(Component*c:std::initializer_list<Component*>{&l1,&l2,&l3,&inSel,&trim,&cal,&gate,&gateOn,&setup,&meas}) drawer.addAndMakeVisible(c); for(Component*c:std::initializer_list<Component*>{&preset,&mi,&mo,&more,&full,&fold,&status}) tray.addAndMakeVisible(c); addChildComponent(tray); addChildComponent(drawer); hint.setInterceptsMouseClicks(false,false); hint.setAlwaysOnTop(true); hint.setVisible(false);
        selectMode(jlimit(0,kModes-1,props.getIntValue("mode",jlimit(0,3,roundToInt(props.getDoubleValue("v3.k1",.667)*3))))); const int rt=jlimit(0,rev::kTypes-1,props.getIntValue("revType",0)); selectRev(rt?rt:jlimit(1,rev::kTypes-1,props.getIntValue("revLast",1)),rt>0);
        A.onDevice=[this]{ if(auto x=A.dm.createStateXml()) props.setValue("audio",x.get()); measured.clear(); };
        setSize(art::W,art::H); RuntimePermissions::request(RuntimePermissions::recordAudio,[this](bool ok){ allowed=ok; initDevice(); }); startTimerHz(30); }
    ~MainView() override { stopTimer(); A.onDevice=nullptr; A.stop(); setLookAndFeel(nullptr); }
    bool keyPressed(const KeyPress&k) override { const auto tc=k.getTextCharacter(); const auto c=CharacterFunctions::toLowerCase(tc>0&&tc<128?tc:(juce_wchar)k.getKeyCode());   // 注音輸入法時改看按鍵本身
        if(k==KeyPress::spaceKey) fx.triggerClick(); else if(k==KeyPress('f',ModifierKeys::commandModifier|ModifierKeys::ctrlModifier,0)) fullScreen(!isFull()); else if(k.getModifiers().isCommandDown()) return false; else if(c=='r') rv.triggerClick(); else if(c=='m'){ if(!A.muted||(allowed&&usingID4())) mute.triggerClick(); else alert=Time::getMillisecondCounter()+6000; }   // 沒接 iD4 時不從快速鍵發聲，以免內建麥克風和喇叭嘯叫
         else if(c=='h') openTray(!tray.isVisible()); else if(c=='f') fullScreen(!isFull()); else if(k==KeyPress::escapeKey){ if(drawer.isVisible()) more.triggerClick(); else if(tray.isVisible()) openTray(false); else if(isFull()) fullScreen(false); else return false; } else return false; return true; }
    void mouseDown(const MouseEvent&) override { if(drawer.isVisible()) more.triggerClick(); }
    void paint(Graphics&g) override { using namespace art; const float pw=.22f+.78f*lpow,d=ldrv*pw,r=lrev*pw,l=.30f+.70f*lev;
        if(d+r>.02f){ ColourGradient q(amber.withAlpha(d*l),140,0,mint.withAlpha(r*l),820,0,false); q.addColour(.36,amber.withAlpha(d*l)); q.addColour(.56,mint.withAlpha(r*l)); g.setGradientFill(q); const float w[]={2.6f,7,15},o[]={1,.28f,.12f}; for(int i=2;i>=0;i--){ g.setOpacity(o[i]); g.strokePath(line,PathStrokeType(w[i],PathStrokeType::curved,PathStrokeType::rounded)); } g.setOpacity(1); }
        glow(g,{TX[0],LY},amber,d,58); glow(g,{TX[1],LY},mint,r,58); lamp(g,{TX[0],LY},amber,d); lamp(g,{TX[1],LY},mint,r);
        if(hint.isVisible()&&!tray.isVisible()){ const auto x=hint.getBounds().toFloat().expanded(12,3); g.setColour(Colour(0xe015100c)); g.fillRoundedRectangle(x,8); } }
    void resized() override { using namespace art; auto at=[](Component&c,float x,float y,int w,int h){ c.setBounds(Rectangle<int>(w,h).withCentre({roundToInt(x),roundToInt(y)})); };
        tray.setBounds(100,513,760,80); preset.setBounds(8,6,196,28); mi.setBounds(212,8,158,24); mo.setBounds(374,8,158,24); more.setBounds(540,6,64,28); full.setBounds(610,6,72,28); fold.setBounds(688,6,64,28); handle.setBounds(440,572,80,22); at(mute,PWX,PWY,44,52);
        for(int i=0;i<kKnobs;i++) at(knob[i],kKX[i],KY,120,120); at(revMix,kKX[3],KY,120,120); at(revDec,kKX[4],KY,120,120);
        for(int i=0;i<2;i++){ at(i?(Component&)rs:(Component&)ms,SX[i],SY,64,64); at(i?rv:fx,TX[i],SY,96,96); }
        const float a=SX[0],b=SX[1]; const int y0=roundToInt(SY-12-11),y1=roundToInt(SY-37-11); mb[0].setBounds((int)a-32-92,y0,92,22); mb[1].setBounds((int)a-6-92,y1,92,22); mb[2].setBounds((int)a+6,y1,92,22); mb[3].setBounds((int)a+32,y0,92,22);
        rb[0].setBounds((int)b-28-66,y0-2,66,22); rb[1].setBounds((int)b-30,y1-2,60,22); rb[2].setBounds((int)b+28,y0-2,56,22);
        status.setBounds(12,35,736,17); hint.setBounds(112,562,736,30);
        drawer.setBounds(452,256,416,262); auto row=[](int y,Component&l,Component&c){ l.setBounds(24,y,88,28); c.setBounds(112,y,280,28); }; row(24,l1,inSel); row(62,l2,trim); row(100,l3,cal); row(138,gateOn,gate); setup.setBounds(24,200,178,34); meas.setBounds(214,200,178,34); }
private:
    PropertiesFile&props; Look look; Audio A; Drawer drawer; Slider knob[kKnobs],trim,cal,gate,revMix,revDec; Label l1,l2,l3,status,hint; ComboBox inSel,preset; TextButton mb[kModes],rb[3],more,full,fold,setup,meas; Power mute; Handle handle; Tray tray; Stomp fx,rv; Selector ms,rs; ToggleButton gateOn; const Path line=art::wave(140,820,art::WY,29,0); float ldrv=1,lrev=0,lpow=0,lev=0,shown[4]={-1,-1,-1,-1}; Meter mi,mo; TooltipWindow tips{this,1100}; String measured,message; uint32 msgUntil=0,alert=0,moved=0; bool quiet=false; String lastHint; Point<int> lastMouse; int revT=1,tick=0; bool allowed=true,revOn=false;
    bool isFull() const { auto*w=findParentComponentOfClass<ResizableWindow>(); return w&&w->isFullScreen(); } void fullScreen(bool on){ if(auto*w=findParentComponentOfClass<ResizableWindow>()) w->setFullScreen(on); }
    void userMode(int m){ selectMode(m); say(String(kM[m].name)+U(": ")+U(kM[m].tip),6000,true); }
    void openTray(bool on){ tray.setVisible(on); if(!on&&drawer.isVisible()) more.triggerClick(); if(on) tray.toFront(false); hint.toFront(false); refresh(); }
    // 收起時畫面只留踏板；需要使用者處理的訊息才短暫浮出
    void refresh(){ const uint32 t=Time::getMillisecondCounter(); const bool v=hint.getText().isNotEmpty()&&(tray.isVisible()||t<alert||(t<msgUntil&&!quiet)); if(v!=hint.isVisible()){ hint.setVisible(v); repaint(90,550,780,50); } const auto p=Desktop::getMousePosition(); if(p!=lastMouse){ lastMouse=p; if(isMouseOver(true)) moved=t; } handle.setVisible(!tray.isVisible()&&!v&&moved!=0&&t-moved<2500);
        if(!Component::getCurrentlyFocusedComponent()) if(auto*w=getTopLevelComponent(); w&&w->getPeer()&&w->getPeer()->isFocused()) grabKeyboardFocus(); }
    void animate(){ auto ease=[](float&v,float t){ v+=(t-v)*.4f; if(std::fabs(t-v)<.004f) v=t; }; ease(ldrv,fx.getToggleState()?1.f:0.f); ease(lrev,revOn?1.f:0.f); ease(lpow,A.muted?0.f:1.f); const float t=A.muted?0.f:jlimit(0.f,1.f,(Decibels::gainToDecibels(mo.v,-60.f)+48)/42); lev+=(t-lev)*(t>lev?.6f:.15f); if(lev<.004f) lev=0;
        const float now[]={ldrv,lrev,lev,lpow}; bool ch=false; for(int i=0;i<4;i++) if(std::fabs(now[i]-shown[i])>.012f||(now[i]!=shown[i]&&(now[i]==0||now[i]==1))){ ch=true; } if(!ch) return; for(int i=0;i<4;i++) shown[i]=now[i]; repaint(130,296,700,88); repaint(336,346,294,124); }
    static String key(int i){ return "v3.k"+String(kSlotKey[i]); }
    void group(TextButton*b,int n,int id,std::function<String(int)> name,std::function<void(int)> f){ for(int i=0;i<n;i++){ btn(b[i],name(i)); b[i].setRadioGroupId(id); b[i].setClickingTogglesState(true); b[i].setWantsKeyboardFocus(false); TextButton*t=&b[i]; b[i].onClick=[t,f,i]{ if(t->getToggleState()) f(i); }; } }
    void selectMode(int m){ mb[m].setToggleState(true,dontSendNotification); ms.set(m); props.setValue("mode",m); A.engine.prm.mode=m; }
    void selectRev(int t,bool on){ revT=t; revOn=on; rb[t-1].setToggleState(true,dontSendNotification); rs.set(t-1); rv.setToggleState(on,dontSendNotification); props.setValue("revType",on?t:0); props.setValue("revLast",t); A.engine.prm.revType=on?t:0; revMix.setValue(A.engine.prm.revMix[t]*100,dontSendNotification); revDec.setValue(A.engine.prm.revDecay[t],dontSendNotification); }
    void label(Label&l,const String&t,float h,Colour c,Justification j=Justification::centredLeft,bool b=false){ l.setText(t,dontSendNotification); l.setFont(FontOptions(h,b?Font::bold:Font::plain)); l.setColour(Label::textColourId,c); l.setJustificationType(j); l.setMinimumHorizontalScale(.7f); addAndMakeVisible(l); }
    void btn(TextButton&b,const String&t){ b.setButtonText(t); addAndMakeVisible(b); }
    void lin(Slider&s,const char*k0,double a,double b,double d,const char*suf,std::atomic<float>&p){ s.setSliderStyle(Slider::LinearHorizontal); s.setTextBoxStyle(Slider::TextBoxRight,false,72,24); s.setRange(a,b,.1); s.setTextValueSuffix(suf); s.setDoubleClickReturnValue(true,d); s.setValue(props.getDoubleValue(k0,d),dontSendNotification); p=(float)s.getValue(); String k(k0); s.onValueChange=[this,&s,&p,k]{ p=(float)s.getValue(); props.setValue(k,s.getValue()); }; addAndMakeVisible(s); }
    void say(const String&m,int ms=15000,bool q=false){ quiet=q; message=m; msgUntil=Time::getMillisecondCounter()+(uint32)ms; }
    void initDevice(){ std::unique_ptr<XmlElement> xml(props.getXmlValue("audio")); if(xml) A.dm.initialise(2,2,xml.get(),false); else A.dm.initialiseWithDefaultDevices(2,2); if(!usingID4()) pickID4(); A.start(); }
    bool usingID4(){ auto s=A.dm.getAudioDeviceSetup(); return s.inputDeviceName.containsIgnoreCase("iD4")&&s.outputDeviceName.containsIgnoreCase("iD4"); }
    void pickID4(){ auto*t=A.dm.getCurrentDeviceTypeObject(); if(!t) return; t->scanForDevices(); String in,out; for(auto&n:t->getDeviceNames(true)) if(n.containsIgnoreCase("iD4")) in=n; for(auto&n:t->getDeviceNames(false)) if(n.containsIgnoreCase("iD4")) out=n; if(in.isEmpty()||out.isEmpty()) return;
        auto s=A.dm.getAudioDeviceSetup(); s.inputDeviceName=in; s.outputDeviceName=out; s.sampleRate=96000; s.bufferSize=32; s.useDefaultInputChannels=s.useDefaultOutputChannels=false; s.inputChannels.clear(); s.inputChannels.setRange(0,2,true); s.outputChannels.clear(); s.outputChannels.setRange(0,2,true); const String e=A.dm.setAudioDeviceSetup(s,true); if(e.isNotEmpty()) say(e); }
    void timerCallback() override { mi.set(A.inPk.exchange(0)); mo.set(A.outPk.exchange(0)); animate(); refresh(); const double dsp=A.rate<64000?.13:.05;
        if(A.state()==2){ double n=0,g=0; if(!A.finish(n,g)) say(U("No clean test signal received. Check that Line Out 1 is connected to the D.I. jack, the D.I. gain is at minimum and the output knob is at its usual position, then try again.")); else { measured=U("Measured round trip ")+String(n/A.rate*1000+dsp,2)+" ms"; const bool low=g<-12; cal.setValue(jlimit(-24.,24.,-g),sendNotificationSync); say(measured+U(". Output cal set to ")+String(-g,1)+" dB"+(low?U("; that is a lot, so turn the iD4 output knob up and calibrate again."):U(". From now on, leave the iD4 output knob and D.I. gain where they are.")),25000); } }
        if(++tick%10) return; auto*d=A.dm.getCurrentAudioDevice(); if(!d) status.setText(U("No audio device open"),dontSendNotification); else { const double r=d->getCurrentSampleRate(); const int b=d->getCurrentBufferSizeSamples(), x=d->getXRunCount(); status.setText(d->getName()+"   "+String(r/1000,1)+" kHz   "+U("Buffer ")+String(b)+U(" samples   ")+(measured.isNotEmpty()?measured:U("Reported round trip about ")+String((d->getInputLatencyInSamples()+d->getOutputLatencyInSamples())/r*1000+dsp,1)+" ms")+"   CPU "+String(roundToInt(A.dm.getCpuUsage()*100))+"%"+(x>0?U("   Dropouts ")+String(x)+U(""):String()),dontSendNotification); }
        String h; if(Time::getMillisecondCounter()<msgUntil) h=message; else if(!allowed) h=U("macOS has not allowed microphone access. Turn on Omni Drive in System Settings > Privacy & Security > Microphone."); else if(!usingID4()) h=U("iD4 not found. Connect it, then choose it in Settings > Audio setup. The built-in mic and speakers will feed back."); else if(A.muted) h=U("Ready. Turn the AC4 down, then switch on POWER at the top right of the pedal. Keep the iD4 monitor mix fully on the computer (DAW) side."); if(h!=lastHint){ lastHint=h; if(h!=message) alert=Time::getMillisecondCounter()+8000; } hint.setText(h,dontSendNotification); refresh(); }
    void openSetup(){ auto*s=new AudioDeviceSelectorComponent(A.dm,1,2,2,2,false,false,false,false); s->setSize(520,360); DialogWindow::LaunchOptions o; o.content.setOwned(s); o.dialogTitle=U("Audio setup (smaller buffer = lower latency; raise it if you hear crackles)"); o.dialogBackgroundColour=col::base; o.useNativeTitleBar=true; o.resizable=false; o.componentToCentreAround=this; o.launchAsync(); }
    void measure(){ if(!A.dm.getCurrentAudioDevice()) return; AlertWindow::showAsync(MessageBoxOptions().withTitle(U("Calibrate level and measure latency")).withMessage(U("One cable from the iD4's output back into its own input lets the app measure the latency and the level difference. The guitar and the AC4 are not needed for this.\n\n1. Turn the AC4 volume to 0 and unplug the guitar from the iD4.\n2. Plug one end of a cable into Line Out 1 on the back of the iD4.\n3. Plug the other end of the same cable into the D.I. jack on the front.\n4. Set the D.I. gain to minimum, the monitor mix fully to the computer (DAW) side, and the big volume knob to maximum.\n\nWhen it is done, unplug the cable from the D.I. jack before you switch the sound on, or it will feed back. Then plug the guitar into the D.I. jack and connect Line Out 1 to the AC4 INPUT. Leave both knobs where they are from then on.")).withButton(U("Start"),1).withButton(U("Cancel"),0),[this](int r){ if(r!=1) return; if(mute.getToggleState()) mute.triggerClick(); A.begin(); }); }
};
// 視窗內容：桌面鋪滿整個視窗，踏板等比例放大置中。桌面與外殼在背景重新算圖，拉動視窗時先用舊圖頂著
class Stage : public Component, Timer {
public:
    explicit Stage(PropertiesFile&p):view(p){ setOpaque(true); addAndMakeVisible(view); setSize((int)art::VW,(int)art::VH); }
    ~Stage() override { if(job.joinable()) job.join(); }
    void resized() override { k=jmin((float)getWidth()/art::VW,(float)getHeight()/art::VH); o={((float)getWidth()-k*art::VW)/2-k*art::VX,((float)getHeight()-k*art::VH)/2-k*art::VY}; view.setTransform(AffineTransform::scale(k).translated(o.x,o.y)); }
    void paint(Graphics&g) override { float d=jmax(1.f,g.getInternalContext().getPhysicalPixelScaleFactor()); d*=jmin(1.f,std::sqrt(7.0e6f/((float)(getWidth()*getHeight())*d*d))); const Shot w{roundToInt((float)getWidth()*d),roundToInt((float)getHeight()*d),k*d,o.x*d,o.y*d,{}};
        if(!cur.im.isValid()){ cur=w; cur.im=art::stage(w.w,w.h,w.S,w.ox,w.oy,jmax(1,SystemStats::getNumPhysicalCpus()-2)); finish(cur); } else if(!same(w,cur)&&!(busy&&same(w,want))){ want=w; startTimer(90); }
        g.fillAll(Colour(0xff1a110b)); g.setImageResamplingQuality(Graphics::highResamplingQuality); g.drawImageTransformed(cur.im,same(w,cur)?AffineTransform::scale(1/d):AffineTransform::translation(-cur.ox,-cur.oy).scaled(k/cur.S).translated(o.x,o.y)); }
private:
    struct Shot{ int w=0,h=0; float S=1,ox=0,oy=0; Image im; }; MainView view; Shot cur,want; float k=1; Point<float> o; std::thread job; bool busy=false;
    static bool same(const Shot&a,const Shot&b){ return a.w==b.w&&a.h==b.h&&std::fabs(a.S-b.S)<1e-4f; }
    static void finish(Shot&s){ Graphics g(s.im); g.addTransform(AffineTransform::scale(s.S).translated(s.ox,s.oy)); art::print(g); }
    void timerCallback() override { if(busy) return; stopTimer(); if(job.joinable()) job.join(); busy=true; SafePointer<Stage> me(this); job=std::thread([me,s=want]() mutable { s.im=art::stage(s.w,s.h,s.S,s.ox,s.oy,jmax(1,SystemStats::getNumPhysicalCpus()/2-1)); MessageManager::callAsync([me,s]() mutable { if(!me) return; finish(s); me->cur=s; me->busy=false; me->repaint(); }); }); }
};
class App : public JUCEApplication {
public:
    const String getApplicationName() override { return "Omni Drive"; } const String getApplicationVersion() override { return "0.4.2"; } bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const String&) override { PropertiesFile::Options o; o.applicationName="OmniDrive"; o.filenameSuffix="settings"; o.osxLibrarySubFolder="Application Support"; o.folderName="OmniDrive"; o.millisecondsBeforeSaving=1000; props=std::make_unique<PropertiesFile>(o); win=std::make_unique<Win>(*props); }
    void shutdown() override { win.reset(); props.reset(); } void systemRequestedQuit() override { quit(); }
private:
    struct Win : DocumentWindow { PropertiesFile&props; explicit Win(PropertiesFile&p):DocumentWindow("Omni Drive",col::base,allButtons),props(p){ setUsingNativeTitleBar(true); setResizable(true,false); setResizeLimits(720,456,8192,8192); setContentOwned(new Stage(p),false);
            auto area=Rectangle<int>(1440,900); if(auto*d=Desktop::getInstance().getDisplays().getPrimaryDisplay()) area=d->userBounds.toNearestInt(); const float f=jlimit(.75f,1.45f,jmin((float)area.getWidth()*.86f/art::VW,(float)area.getHeight()*.86f/art::VH)); centreWithSize(roundToInt(art::VW*f),roundToInt(art::VH*f)); const String s=p.getValue("window"); if(s.isNotEmpty()) restoreWindowStateFromString(s); setVisible(true); }
        ~Win() override { if(!isFullScreen()) props.setValue("window",getWindowStateAsString()); } void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); } };
    std::unique_ptr<PropertiesFile> props; std::unique_ptr<Win> win;
};
START_JUCE_APPLICATION(App)
