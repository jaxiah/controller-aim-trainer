#include "renderer.h"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace joy {
namespace {
std::ofstream logFile;
int validationErrors=0;
void SDLCALL logOutput(void*,int category,SDL_LogPriority priority,const char* message) {
    if(priority>=SDL_LOG_PRIORITY_ERROR) ++validationErrors;
    logFile<<category<<" "<<static_cast<int>(priority)<<" "<<message<<'\n'; logFile.flush();
}
std::string number(double value,int precision=0) { std::ostringstream s; s<<std::fixed<<std::setprecision(precision)<<value; return s.str(); }
std::string speedNumber(float value) { if(std::abs(value)<0.05f) value=0;return (value>0?"+":"")+number(value,1); }
float axis(Sint16 value) { return value<0?value/32768.0f:value/32767.0f; }
std::filesystem::path utf8Path(const char* value) { return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value))); }
enum class Screen { Home, Settings, Countdown, Playing, Paused, Results };
constexpr int settingCount=11;
constexpr float settingTop=160,settingStep=38;
struct Input {
    bool up{},down{},left{},right{},confirm{},back{},restart{},fire{},click{};
    float mouseX{},mouseY{},deltaX{},deltaY{};
};
class App {
public:
    App(const std::filesystem::path& data,bool smoke) : data_(data),smoke_(smoke) {}
    ~App() {
        if(pad_) SDL_CloseGamepad(pad_);
        if(audio_) SDL_DestroyAudioStream(audio_);
        renderer_.reset();
        if(window_) SDL_DestroyWindow(window_);
    }
    void init();
    int run();
private:
    void scanPads();
    Input input();
    void update(Input& input,double seconds);
    void draw();
    void drawHome();
    void drawSettings();
    void drawCurve();
    void drawHUD();
    void drawPause();
    void drawResults();
    void beginRound(Mode mode);
    void pause(const std::string& reason);
    void resume();
    void finish();
    void setCapture();
    void shot();
    void sound(bool hit);
    void saveSettings();
    void adjust(int direction);
    void backdrop(float opacity=0.94f);
    void header(const char* section);
    void button(int id,float x,float y,float w,const std::string& label,bool selected);
    void handleClick(Input& input);
    void smokeStep();
    void verifyInput();
    bool inside(float x,float y,float w,float h) const { return mouse_.x>=x && mouse_.x<x+w && mouse_.y>=y && mouse_.y<y+h; }
    std::filesystem::path data_;
    bool smoke_{},running_=true,pausedCountdown_=false,focused_=true;
    TriggerLatch trigger_;
    SDL_Window* window_{};
    SDL_Gamepad* pad_{};
    SDL_AudioStream* audio_{};
    std::unique_ptr<Renderer> renderer_;
    Config config_;
    Session session_;
    Camera camera_;
    Vec2 angularVelocity_{};
    std::vector<Record> records_;
    Screen screen_=Screen::Home;
    Screen settingsReturn_=Screen::Home;
    int selection_=0,frame_=0,smokeShots_=0;
    double countdown_=3,hitFlash_=0,missFlash_=0,navCooldown_=0;
    Vec2 rawStick_{},mouse_{};
    std::string padName_="No controller connected",pauseReason_,notice_;
    std::filesystem::path screenshot_;
};
void App::init() {
    config_=loadConfig(data_/"settings.ini"); records_=loadRecords(data_/"history.csv");
    window_=SDL_CreateWindow("Joystick | Controller aim training",1280,720,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(!window_) throw std::runtime_error(SDL_GetError());
    SDL_SetWindowMinimumSize(window_,960,540);
    renderer_=std::make_unique<Renderer>(); renderer_->init(window_,smoke_); renderer_->vsync(config_.vsync);
    SDL_AudioSpec spec{}; spec.format=SDL_AUDIO_F32;spec.channels=1;spec.freq=48000;
    audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
    if(audio_) SDL_ResumeAudioStreamDevice(audio_); else SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO,"Audio unavailable: %s",SDL_GetError());
    scanPads(); session_.reset(Mode::Gridshot,config_);
    if(smoke_) verifyInput();
    SDL_Log("App initialized; settings: %s",data_.string().c_str());
}
void App::scanPads() {
    if(pad_ && !SDL_GamepadConnected(pad_)) { SDL_CloseGamepad(pad_);pad_=nullptr; }
    if(!pad_) {
        int count=0; auto* ids=SDL_GetGamepads(&count);
        for(int i=0;i<count && !pad_;++i) pad_=SDL_OpenGamepad(ids[i]);
        SDL_free(ids);
        if(pad_) {
            padName_=SDL_GetGamepadName(pad_);
            SDL_Log("Controller connected: %s; rightX=%d rightY=%d rightTrigger=%d",padName_.c_str(),SDL_GamepadHasAxis(pad_,SDL_GAMEPAD_AXIS_RIGHTX),SDL_GamepadHasAxis(pad_,SDL_GAMEPAD_AXIS_RIGHTY),SDL_GamepadHasAxis(pad_,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
        } else padName_="No controller connected";
    }
}
void App::setCapture() {
    const bool active=focused_ && (screen_==Screen::Playing || screen_==Screen::Countdown);
    SDL_SetWindowRelativeMouseMode(window_,active);
    if(active) SDL_HideCursor(); else SDL_ShowCursor();
}
void App::pause(const std::string& reason) {
    if(screen_!=Screen::Playing && screen_!=Screen::Countdown) return;
    pausedCountdown_=screen_==Screen::Countdown; session_.pause(); screen_=Screen::Paused;angularVelocity_={};
    pauseReason_=reason;selection_=0;setCapture();
}
void App::resume() {
    session_.resume(); screen_=pausedCountdown_?Screen::Countdown:Screen::Playing; setCapture();
}
Input App::input() {
    Input in; SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type==SDL_EVENT_QUIT) running_=false;
        else if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST || e.type==SDL_EVENT_WINDOW_MINIMIZED) { focused_=false; pause("Window inactive"); setCapture(); }
        else if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED) { focused_=true;setCapture(); }
        else if(e.type==SDL_EVENT_GAMEPAD_ADDED) scanPads();
        else if(e.type==SDL_EVENT_GAMEPAD_REMOVED && pad_ && e.gdevice.which==SDL_GetGamepadID(pad_)) {
            SDL_CloseGamepad(pad_);pad_=nullptr;padName_="No controller connected";
            SDL_Log("Controller disconnected"); pause("Controller disconnected - reconnect, then resume");scanPads();
        }
        else if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
            switch(e.key.key) {
            case SDLK_UP: case SDLK_W: in.up=true;break;
            case SDLK_DOWN: case SDLK_S: in.down=true;break;
            case SDLK_LEFT: in.left=true;break;
            case SDLK_RIGHT: in.right=true;break;
            case SDLK_RETURN: case SDLK_SPACE: in.confirm=true;break;
            case SDLK_ESCAPE: in.back=true;break;
            case SDLK_R: in.restart=true;break;
            case SDLK_F11: SDL_SetWindowFullscreen(window_,!(SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN));break;
            case SDLK_F12: screenshot_=data_/"screenshot.bmp";break;
            default: break;
            }
        }
        else if(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN && pad_ && e.gbutton.which==SDL_GetGamepadID(pad_)) {
            switch(e.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_DPAD_UP: in.up=true;break;
            case SDL_GAMEPAD_BUTTON_DPAD_DOWN: in.down=true;break;
            case SDL_GAMEPAD_BUTTON_DPAD_LEFT: in.left=true;break;
            case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: in.right=true;break;
            case SDL_GAMEPAD_BUTTON_SOUTH: in.confirm=true;break;
            case SDL_GAMEPAD_BUTTON_EAST: in.back=true;break;
            case SDL_GAMEPAD_BUTTON_WEST: in.restart=true;break;
            case SDL_GAMEPAD_BUTTON_START: if(screen_==Screen::Paused) in.confirm=true;else in.back=true;break;
            default:break;
            }
        }
        else if(e.type==SDL_EVENT_MOUSE_MOTION) { in.deltaX+=e.motion.xrel;in.deltaY+=e.motion.yrel; }
        else if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) { in.click=true;in.fire=true; }
    }
    SDL_GetMouseState(&in.mouseX,&in.mouseY);mouse_=renderer_->canvasPoint(in.mouseX,in.mouseY);
    if(pad_) {
        rawStick_={axis(SDL_GetGamepadAxis(pad_,SDL_GAMEPAD_AXIS_RIGHTX)),axis(SDL_GetGamepadAxis(pad_,SDL_GAMEPAD_AXIS_RIGHTY))};
        const float trigger=axis(SDL_GetGamepadAxis(pad_,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
        if(trigger_.update(trigger)) in.fire=true;
        const Vec2 left={axis(SDL_GetGamepadAxis(pad_,SDL_GAMEPAD_AXIS_LEFTX)),axis(SDL_GetGamepadAxis(pad_,SDL_GAMEPAD_AXIS_LEFTY))};
        if(navCooldown_<=0 && screen_!=Screen::Playing && screen_!=Screen::Countdown) {
            if(left.y<-0.6f) in.up=true; if(left.y>0.6f) in.down=true;
            if(left.x<-0.6f) in.left=true; if(left.x>0.6f) in.right=true;
            if(in.up||in.down||in.left||in.right) navCooldown_=0.22;
        }
    } else rawStick_={};
    return in;
}
void App::beginRound(Mode mode) {
    session_.reset(mode,config_);camera_={};angularVelocity_={};countdown_=3;hitFlash_=missFlash_=0;screen_=Screen::Countdown;
    selection_=0;setCapture();SDL_Log("Round start: %s; duration=%d",modeName(mode),config_.duration);
}
void App::saveSettings() {
    config_.sanitize();
    if(!saveConfig(data_/"settings.ini",config_)) { notice_="Could not save settings";SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Cannot save settings"); }
}
void App::finish() {
    screen_=Screen::Results;angularVelocity_={};selection_=0;setCapture();
    const auto& s=session_.stats(); Record record{session_.mode(),s.hits,s.shots,s.elapsed};
    if(!appendRecord(data_/"history.csv",record)) notice_="Could not save result";
    else records_.push_back(record);
    SDL_Log("Round finished: %s; hits=%d; shots=%d; activeSeconds=%.3f",modeName(session_.mode()),s.hits,s.shots,s.elapsed);
}
void App::sound(bool hit) {
    if(!audio_ || config_.volume<=0) return;
    if(SDL_GetAudioStreamQueued(audio_)>48000*4/5) SDL_ClearAudioStream(audio_);
    std::array<float,2400> samples{};
    const float frequency=hit?1000.0f:190.0f;
    for(size_t i=0;i<samples.size();++i) { const float t=static_cast<float>(i)/48000; samples[i]=std::sin(2*pi*frequency*t)*std::exp(-t*90)*config_.volume*0.2f; }
    SDL_PutAudioStreamData(audio_,samples.data(),static_cast<int>(sizeof(samples)));
}
void App::shot() {
    const bool hit=session_.shoot(camera_.forward()); if(hit) hitFlash_=0.12;else missFlash_=0.10;sound(hit);
}
void App::adjust(int direction) {
    switch(selection_) {
    case 0: config_.horizontalSpeed+=direction*15;break;
    case 1: config_.verticalSpeed+=direction*15;break;
    case 2: config_.deadzone+=direction*0.01f;break;
    case 3: {
        constexpr int count=static_cast<int>(ResponseCurve::Count);
        config_.curve=static_cast<ResponseCurve>((static_cast<int>(config_.curve)+direction+count)%count);break;
    }
    case 4: if(config_.curve!=ResponseCurve::Linear) config_.curveStrength+=direction*0.05f;break;
    case 5: config_.fov+=direction*5;break;
    case 6: config_.targetScale+=direction*0.05f;break;
    case 7: config_.duration+=direction*15;break;
    case 8: config_.volume+=direction*0.05f;break;
    case 9: config_.invertY=!config_.invertY;break;
    case 10: config_.vsync=!config_.vsync;renderer_->vsync(config_.vsync);break;
    default: break;
    }
    config_.sanitize();saveSettings();
}
void App::handleClick(Input& in) {
    if(!in.click) return;
    if(screen_==Screen::Home) {
        if(inside(72,260,550,236)) {selection_=0;in.confirm=true;}
        else if(inside(650,260,558,236)) {selection_=1;in.confirm=true;}
        else if(inside(72,548,240,56)) {selection_=2;in.confirm=true;}
        else if(inside(334,548,160,56)) {selection_=3;in.confirm=true;}
    } else if(screen_==Screen::Settings) {
        for(int i=0;i<settingCount;++i) if(inside(72,settingTop+i*settingStep,710,34)) { selection_=i;adjust(mouse_.x<625?-1:1); }
        if(inside(72,620,240,52)) in.back=true;
        if(inside(334,620,220,52)) {config_=Config{};renderer_->vsync(config_.vsync);saveSettings();}
    } else if(screen_==Screen::Paused) {
        for(int i=0;i<4;++i) if(inside(440,320+i*66.0f,400,52)) {selection_=i;in.confirm=true;}
    } else if(screen_==Screen::Results) {
        if(inside(72,568,270,56)) {selection_=0;in.confirm=true;}
        if(inside(366,568,240,56)) {selection_=1;in.confirm=true;}
    }
}
void App::update(Input& in,double seconds) {
    angularVelocity_={};
    navCooldown_-=seconds;hitFlash_=std::max(0.0,hitFlash_-seconds);missFlash_=std::max(0.0,missFlash_-seconds);
    handleClick(in);
    const int nav=(in.down?1:0)-(in.up?1:0);
    if(screen_==Screen::Home) {
        selection_=(selection_+nav+4)%4;
        if(in.left||in.right) selection_=selection_<2?1-selection_:5-selection_;
        if(in.back) running_=false;
        if(in.confirm) {
            if(selection_<2) beginRound(selection_==0?Mode::Gridshot:Mode::Sixshot);
            else if(selection_==2) {settingsReturn_=Screen::Home;screen_=Screen::Settings;selection_=0;}
            else running_=false;
        }
    } else if(screen_==Screen::Settings) {
        selection_=(selection_+nav+settingCount)%settingCount;
        if(in.left) adjust(-1);if(in.right) adjust(1);if(in.confirm && (selection_==3 || selection_>=9)) adjust(1);
        if(in.restart) {config_=Config{};renderer_->vsync(config_.vsync);saveSettings();}
        if(in.back) {screen_=settingsReturn_;selection_=0;saveSettings();}
    } else if(screen_==Screen::Playing || screen_==Screen::Countdown) {
        if(in.back) {pause("Take a breath. Pick up where you left off.");return;}
        if(in.restart) {beginRound(session_.mode());return;}
        const Vec2 stick=responseStick(rawStick_,config_.deadzone,config_.curve,config_.curveStrength);
        if(std::isfinite(seconds) && seconds>0) {
            const auto stickMotion=camera_.turn(stick,config_.horizontalSpeed,config_.verticalSpeed,static_cast<float>(seconds),config_.invertY);
            const auto mouseMotion=camera_.rotateDegrees({in.deltaX*0.08f,-in.deltaY*0.08f*(config_.invertY?-1.0f:1.0f)});
            angularVelocity_=angularVelocity({stickMotion.x+mouseMotion.x,stickMotion.y+mouseMotion.y},seconds);
        }
        if(screen_==Screen::Countdown) {countdown_-=seconds;if(countdown_<=0) {session_.start();screen_=Screen::Playing;}}
        else {
            session_.tick(seconds);
            if(session_.phase()==Phase::Finished) {finish();return;}
            if(in.fire) shot();
        }
    } else if(screen_==Screen::Paused) {
        selection_=(selection_+nav+4)%4;
        if(in.back) resume();
        else if(in.restart) beginRound(session_.mode());
        else if(in.confirm) {
            if(selection_==0) resume();
            else if(selection_==1) beginRound(session_.mode());
            else if(selection_==2) {settingsReturn_=Screen::Paused;screen_=Screen::Settings;selection_=0;}
            else {screen_=Screen::Home;selection_=0;setCapture();}
        }
    } else if(screen_==Screen::Results) {
        if(in.left||in.right||nav) selection_=1-selection_;
        if(in.restart || (in.confirm && selection_==0)) beginRound(session_.mode());
        else if(in.back || (in.confirm && selection_==1)) {screen_=Screen::Home;selection_=0;}
    }
}
void App::backdrop(float opacity) { renderer_->rect(0,0,1280,720,{0.025f,0.043f,0.06f,opacity}); }
void App::header(const char* section) {
    auto& r=*renderer_;r.rect(72,48,4,22,teal);r.text(90,44,"JOYSTICK",21,white);r.text(225,48,section,14,muted);
    const std::string status=pad_?"CONTROLLER ONLINE":"MOUSE / KEYBOARD";
    r.rect(1005,56,6,6,pad_?teal:orange);r.text(1025,48,status,13,muted);
    r.rect(72,92,1136,1,{0.15f,0.20f,0.23f});
}
void App::button(int,float x,float y,float w,const std::string& label,bool selected) {
    auto& r=*renderer_;r.rect(x,y,w,54,selected?teal:Color{0.08f,0.12f,0.15f});
    r.centered(x+w*0.5f,y+12,label,20,selected?Color{0.025f,0.07f,0.065f}:white);
}
void App::drawHome() {
    auto& r=*renderer_;backdrop();header("AIM TRAINER / 0.1");
    r.text(72,119,"Make every shot count.",48);r.text(74,190,"Two drills. One focus. Build speed and precision with your controller.",20,muted);
    for(int i=0;i<2;++i) {
        const float x=i?650.0f:72.0f,w=i?558.0f:550.0f;const Color accent=i?orange:teal;
        const bool selected=selection_==i;
        r.rect(x,260,w,236,selected?Color{0.085f,0.145f,0.17f}:Color{0.05f,0.085f,0.11f});
        r.rect(x,260,w,3,selected?accent:Color{0.15f,0.21f,0.24f});
        r.text(x+28,282,i?"02 / PRECISION":"01 / SPEED",14,accent);
        r.text(x+28,318,i?"SIXSHOT":"GRIDSHOT",36);
        r.text(x+28,379,i?"Small targets. Deliberate aim.":"Find your rhythm. Keep moving.",18,muted);
        r.text(x+28,446,i?"6 TARGETS":"3 TARGETS",13,muted);
        r.text(x+w-118,446,selected?"A  START":"SELECT",13,selected?accent:muted);
        if(i==0) {
            r.ring(x+w-113,324,17,9,accent);r.ring(x+w-78,371,17,9,accent);r.ring(x+w-145,385,17,9,accent);
        } else for(int j=0;j<6;++j) r.ring(x+w-145+(j%3)*31.0f,333+(j/3)*37.0f,5,5,accent);
    }
    button(2,72,548,240,"Settings",selection_==2);button(3,334,548,160,"Quit",selection_==3);
    r.text(740,552,number(config_.duration)+" SEC ROUNDS",15,muted);r.text(740,578,std::string(curveName(config_.curve))+" INPUT / NO AIM ASSIST",13,teal);
    r.rect(72,644,1136,1,{0.15f,0.20f,0.23f});
    r.text(72,666,"D-PAD / LEFT STICK  Navigate     A / ENTER  Select",14,muted);
    const std::string name=pad_?padName_:"Connect a controller at any time";
    r.text(1208-r.textWidth(name,14),666,name,14,pad_?teal:muted);
}
void App::drawSettings() {
    auto& r=*renderer_;backdrop();header("SETTINGS");
    r.text(72,110,"Find your feel.",34);r.text(810,124,"INPUT MONITOR",15,teal);
    const std::array<std::string,settingCount> labels={"Horizontal max speed","Vertical max speed","Radial deadzone","Response curve","Curve strength","Horizontal FOV","Target size","Round duration","Sound volume","Invert vertical aim","VSync"};
    const std::array<std::string,settingCount> values={number(config_.horizontalSpeed)+" deg/s",number(config_.verticalSpeed)+" deg/s",number(config_.deadzone*100)+" %",curveName(config_.curve),config_.curve==ResponseCurve::Linear?"N/A":number(config_.curveStrength*100)+" %",number(config_.fov)+" deg",number(config_.targetScale*100)+" %",number(config_.duration)+" sec",number(config_.volume*100)+" %",config_.invertY?"ON":"OFF",config_.vsync?"ON":"OFF"};
    for(int i=0;i<settingCount;++i) {
        const float y=settingTop+i*settingStep;const bool selected=selection_==i,disabled=i==4 && config_.curve==ResponseCurve::Linear;
        r.rect(72,y,710,34,selected?Color{0.09f,0.16f,0.18f}:Color{0.04f,0.07f,0.09f});
        if(selected) r.rect(72,y,3,34,teal);
        r.text(92,y+3,labels[i],18,selected && !disabled?white:muted);
        if(!disabled) r.text(559,y+3,"<",18,selected?teal:muted);
        r.centered(655,y+3,values[i],18,selected && !disabled?white:muted);
        if(!disabled) r.text(748,y+3,">",18,selected?teal:muted);
    }
    const float cx=1014,cy=234,radius=64;
    r.ring(cx,cy,radius,1,{0.22f,0.3f,0.34f});r.ring(cx,cy,radius*config_.deadzone,1,orange);
    r.line(cx-radius,cy,cx+radius,cy,1,{0.14f,0.22f,0.25f});r.line(cx,cy-radius,cx,cy+radius,1,{0.14f,0.22f,0.25f});
    r.ring(cx+rawStick_.x*radius,cy+rawStick_.y*radius,5,4,orange);
    const auto effective=responseStick(rawStick_,config_.deadzone,config_.curve,config_.curveStrength);
    r.ring(cx+effective.x*radius,cy+effective.y*radius,3,3,teal);
    r.text(810,310,"RAW",13,orange);r.text(940,310,"AFTER CURVE",13,teal);
    r.text(810,334,"X "+number(rawStick_.x,3)+"    Y "+number(rawStick_.y,3),15);
    r.text(810,358,"EXPECTED H "+speedNumber(effective.x*config_.horizontalSpeed)+"   V "+speedNumber(effective.y*config_.verticalSpeed*(config_.invertY?1.0f:-1.0f)),14,teal);
    r.text(810,378,"deg/s / before camera limits",12,muted);
    drawCurve();
    r.text(72,586,"Size & duration apply next round. Other settings apply now.",14,muted);
    button(11,72,620,240,"B / ESC   Back",true);button(12,334,620,220,"Restore defaults",false);
    r.text(640,635,"D-PAD  Adjust    X  Defaults    Saved automatically",14,muted);
}
void App::drawCurve() {
    auto& r=*renderer_;
    constexpr float left=1000,top=438,width=154,height=154,bottom=top+height;
    r.text(810,407,"RESPONSE CURVE",13,teal);
    r.rect(left,top,width,height,{0.04f,0.07f,0.09f});
    for(int i=0;i<=4;++i) {
        const float t=i/4.0f;
        r.line(left,top+t*height,left+width,top+t*height,1,{0.14f,0.20f,0.23f});
        r.line(left+t*width,top,left+t*width,bottom,1,{0.14f,0.20f,0.23f});
    }
    r.text(left-42,425,"OUT %",10,muted);r.text(left-31,top,"100",10,muted);r.text(left-19,bottom-10,"0",10,muted);
    for(int i=0;i<=2;++i) r.centered(left+i*width/2,bottom+6,number(i*50),10,muted);
    r.centered(left+width/2,bottom+24,"AFTER DEADZONE (%)",11,muted);
    // Equal-scale effective-input axes preserve the geometry of circular curves.
    // curveValue is the same scalar mapping used inside responseStick.
    for(int i=1;i<=160;++i) {
        const float a=(i-1)/160.0f,b=i/160.0f;
        const float outA=curveValue(a,config_.curve,config_.curveStrength),outB=curveValue(b,config_.curve,config_.curveStrength);
        if(i%6<3) r.line(left+a*width,bottom-a*height,left+b*width,bottom-b*height,1.5f,muted);
        r.line(left+a*width,bottom-outA*height,left+b*width,bottom-outB*height,2,teal);
    }
    const float raw=std::clamp(std::hypot(rawStick_.x,rawStick_.y),0.0f,1.0f);
    const auto afterDeadzone=linearStick(rawStick_,config_.deadzone);
    const float effective=std::clamp(std::hypot(afterDeadzone.x,afterDeadzone.y),0.0f,1.0f);
    const float output=curveValue(effective,config_.curve,config_.curveStrength);
    const float px=left+effective*width,py=bottom-output*height;
    r.line(px,top,px,bottom,1,{0.75f,0.48f,0.22f,0.6f});r.ring(px,py,4,3,orange);
    r.ring(815,447,4,1,orange);r.text(828,438,"DEADZONE "+number(config_.deadzone*100)+"%",11,orange);
    r.line(810,474,821,474,1.5f,muted);r.text(828,465,"LINEAR REF",11,muted);
    r.line(810,501,821,501,2,teal);r.text(828,492,"CURVE",11,teal);
    r.text(810,528,"RAW "+number(raw*100)+" %",12,orange);
    r.text(810,551,"IN  "+number(effective*100)+" %",12,muted);
    r.text(810,574,"OUT "+number(output*100)+" %",12,teal);
    r.text(810,604,"EQUAL AXIS SCALE",10,muted);
}
void App::drawHUD() {
    auto& r=*renderer_;const auto& stats=session_.stats();
    r.rect(0,0,1280,112,{0.018f,0.03f,0.04f,0.88f});
    r.text(42,24,modeName(session_.mode()),15,teal);r.text(42,53,number(stats.hits)+" HITS",26);
    const int remaining=static_cast<int>(std::ceil(session_.remaining()));
    const std::string time=number(remaining/60)+":"+(remaining%60<10?"0":"")+number(remaining%60);
    r.centered(640,17,time,43,remaining<=10?orange:white);
    r.centered(640,75,"TIME REMAINING",11,muted);
    const std::string accuracy=number(stats.accuracy(),1)+" %";
    r.text(1238-r.textWidth(accuracy,26),28,accuracy,26);r.text(1128,72,"ACCURACY",12,muted);
    r.rect(0,110,1280,2,{0.14f,0.20f,0.23f});r.rect(0,110,static_cast<float>(1280*session_.remaining()/(stats.elapsed+session_.remaining())),2,teal);
    // Actual camera ray goes through the physical window center.
    const Color cross=hitFlash_>0?teal:(missFlash_>0?orange:white);
    r.line(626,360,634,360,4,{0,0,0,0.9f});r.line(646,360,654,360,4,{0,0,0,0.9f});
    r.line(640,346,640,354,4,{0,0,0,0.9f});r.line(640,366,640,374,4,{0,0,0,0.9f});
    r.line(627,360,634,360,1.5f,cross);r.line(646,360,653,360,1.5f,cross);
    r.line(640,347,640,354,1.5f,cross);r.line(640,366,640,373,1.5f,cross);r.rect(639,359,2,2,cross);
    if(hitFlash_>0) {r.line(630,350,635,355,2,teal);r.line(645,365,650,370,2,teal);r.line(645,355,650,350,2,teal);r.line(630,370,635,365,2,teal);}
    r.rect(32,574,352,74,{0.018f,0.03f,0.04f,0.88f});
    r.text(48,582,"CAMERA SPEED / deg/s",12,muted);
    r.text(48,608,"H "+speedNumber(angularVelocity_.x)+"    V "+speedNumber(angularVelocity_.y),20,teal);
    r.text(32,669,"RT / CLICK  Shoot     MENU / ESC  Pause     X / R  Restart",14,muted);
    r.text(1090,669,number(stats.hitsPerSecond(),2)+" HITS / SEC",13,teal);
}
void App::drawPause() {
    auto& r=*renderer_;backdrop(0.92f);r.centered(640,170,"PAUSED",46);
    r.centered(640,240,pauseReason_,18,muted);
    const std::array<std::string,4> labels={"Resume","Restart round","Settings","Return to menu"};
    for(int i=0;i<4;++i) button(i,440,320+i*66.0f,400,labels[i],selection_==i);
    r.centered(640,640,"D-PAD  Navigate     A  Select     B  Resume",14,muted);
}
void App::drawResults() {
    auto& r=*renderer_;backdrop();header("ROUND COMPLETE");
    r.text(72,125,"Good work. Go again?",46);r.text(74,195,std::string(modeName(session_.mode()))+" / "+number(session_.stats().elapsed)+" SECONDS",18,teal);
    const auto& s=session_.stats();
    const std::array<std::string,4> values={number(s.hits),number(s.accuracy(),1)+"%",number(s.hitsPerSecond(),2),number(s.shots)};
    const std::array<std::string,4> labels={"TARGETS HIT","ACCURACY","HITS / SECOND","SHOTS FIRED"};
    for(int i=0;i<4;++i) {const float x=72+i*288.0f;r.rect(x,270,266,142,{0.055f,0.09f,0.115f});r.text(x+24,286,values[i],45,i==0?teal:white);r.text(x+24,369,labels[i],13,muted);}
    r.text(72,452,"RECENT ROUNDS",13,muted);
    int shown=0;for(auto it=records_.rbegin();it!=records_.rend() && shown<3;++it,++shown) {
        r.text(72+shown*385.0f,485,std::string(modeName(it->mode))+"   "+number(it->hits)+" / "+number(it->shots)+"   "+number(it->seconds)+"s",18,muted);
    }
    button(0,72,568,270,"A / R   Train again",selection_==0);button(1,366,568,240,"B   Main menu",selection_==1);
    r.text(72,662,notice_.empty()?"Saved locally. Focus on clean hits before chasing speed.":notice_,15,muted);
}
void App::draw() {
    auto& r=*renderer_;r.begin();r.room();
    for(const auto& t:session_.targets()) r.sphere(t.position,t.radius,session_.mode()==Mode::Gridshot?teal:Color{0.35f,0.83f,1});
    switch(screen_) {
    case Screen::Home:drawHome();break;
    case Screen::Settings:drawSettings();break;
    case Screen::Playing:drawHUD();break;
    case Screen::Countdown:
        drawHUD();r.rect(0,112,1280,520,{0.02f,0.03f,0.04f,0.35f});
        r.centered(640,258,number(std::ceil(countdown_)),94,white);r.centered(640,399,"GET READY",17,teal);break;
    case Screen::Paused:drawPause();break;
    case Screen::Results:drawResults();break;
    }
    const bool rendered=r.render(camera_,config_.fov,screenshot_);if(rendered) screenshot_.clear();
}
void App::verifyInput() {
    auto ensure=[](bool condition,const char* description) {if(!condition) throw std::runtime_error(std::string("Input check: ")+description);};
    auto key=[&](SDL_Keycode code,double dt=0.016) {
        SDL_Event event{};event.type=SDL_EVENT_KEY_DOWN;event.key.key=code;event.key.repeat=false;SDL_PushEvent(&event);
        auto in=input();update(in,dt);
    };
    const Config original=config_;
    key(SDLK_DOWN);key(SDLK_RETURN);
    ensure(screen_==Screen::Countdown && session_.mode()==Mode::Sixshot,"menu selects Sixshot");
    Input fire{};fire.fire=true;update(fire,1);
    ensure(session_.stats().shots==0,"countdown blocks shooting");
    key(SDLK_ESCAPE);const double countdown=countdown_;Input none{};update(none,10);
    ensure(screen_==Screen::Paused && countdown_==countdown,"countdown pauses");
    key(SDLK_RETURN);update(none,3);
    ensure(screen_==Screen::Playing,"resume countdown enters round");
    const auto target=session_.targets()[0].position;
    camera_.yaw=std::atan2(target.x,target.z);camera_.pitch=std::atan2(target.y,std::hypot(target.x,target.z));
    SDL_Event click{};click.type=SDL_EVENT_MOUSE_BUTTON_DOWN;click.button.button=SDL_BUTTON_LEFT;SDL_PushEvent(&click);
    auto clicked=input();update(clicked,0.016);
    ensure(session_.stats().hits==1 && session_.stats().shots==1,"mouse event reaches shot and target replacement");
    key(SDLK_ESCAPE);const double elapsed=session_.stats().elapsed;update(none,10);update(fire,1);
    ensure(session_.stats().elapsed==elapsed && session_.stats().shots==1,"paused loop ignores time and fire");
    key(SDLK_ESCAPE);
    SDL_Event focus{};focus.type=SDL_EVENT_WINDOW_FOCUS_LOST;SDL_PushEvent(&focus);auto lost=input();update(lost,1);
    ensure(screen_==Screen::Paused,"focus loss pauses round");
    focus.type=SDL_EVENT_WINDOW_FOCUS_GAINED;SDL_PushEvent(&focus);auto gained=input();update(gained,0.016);
    ensure(screen_==Screen::Paused,"focus gain requires manual resume");
    key(SDLK_RETURN);key(SDLK_R);
    ensure(screen_==Screen::Countdown && session_.stats().shots==0,"restart clears shots and starts countdown");
    update(none,4);update(none,config_.duration+1.0);
    ensure(screen_==Screen::Results,"timer completes into results");
    ensure(angularVelocity_.x==0 && angularVelocity_.y==0,"results clear current angular velocity");
    key(SDLK_ESCAPE);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RETURN);
    ensure(screen_==Screen::Settings,"menu reaches settings");
    key(SDLK_RIGHT);
    ensure(nearbyint(loadConfig(data_/"settings.ini").horizontalSpeed)==nearbyint(std::min(original.horizontalSpeed+15,900.0f)),"settings input persists to disk");
    config_.curve=ResponseCurve::Linear;config_.curveStrength=0.5f;
    key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_DOWN);key(SDLK_RIGHT);
    ensure(selection_==3 && config_.curve==ResponseCurve::SlowStart,"keyboard selects next response curve");
    key(SDLK_DOWN);key(SDLK_RIGHT);
    auto savedCurve=loadConfig(data_/"settings.ini");
    ensure(savedCurve.curve==ResponseCurve::SlowStart && std::abs(savedCurve.curveStrength-0.55f)<0.001f,"curve selection and strength save through settings UI");
    key(SDLK_UP);key(SDLK_LEFT);key(SDLK_DOWN);key(SDLK_RIGHT);
    ensure(config_.curve==ResponseCurve::Linear && std::abs(config_.curveStrength-0.55f)<0.001f,"Linear ignores strength adjustments and retains value");
    mouse_={700,settingTop+3*settingStep+10};Input settingClick{};settingClick.click=true;update(settingClick,0.016);
    ensure(selection_==3 && config_.curve==ResponseCurve::SlowStart,"mouse curve row selects next curve");
    mouse_={700,settingTop+4*settingStep+10};update(settingClick,0.016);
    ensure(selection_==4 && std::abs(config_.curveStrength-0.60f)<0.001f,"mouse strength row changes curve strength");
    key(SDLK_R);ensure(config_.curve==ResponseCurve::Linear && config_.curveStrength==0.5f,"restore defaults resets curve and strength");
    selection_=0;key(SDLK_UP);ensure(selection_==10,"settings navigation includes the final VSync row");
    key(SDLK_DOWN);ensure(selection_==0,"settings navigation wraps to first row");
    key(SDLK_ESCAPE);ensure(screen_==Screen::Home,"back exits settings");
    config_=original;saveSettings();session_.reset(Mode::Gridshot,config_);camera_={};selection_=0;focused_=true;setCapture();
    SDL_Log("INPUT PASS: menu, countdown, shoot, pause, focus, restart, results, settings persistence");
    // SDL's in-process virtual device exercises the real gamepad event/axis path.
    // It neither installs a driver nor modifies the user's physical controller.
    SDL_VirtualJoystickDesc desc;SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;desc.naxes=SDL_GAMEPAD_AXIS_COUNT;desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.axis_mask=(1u<<SDL_GAMEPAD_AXIS_COUNT)-1;desc.button_mask=(1u<<SDL_GAMEPAD_BUTTON_COUNT)-1;desc.name="Joystick input verification";
    const auto virtualId=SDL_AttachVirtualJoystick(&desc);ensure(virtualId!=0,"attach virtual gamepad");
    SDL_UpdateJoysticks();
    auto* virtualJoystick=SDL_OpenJoystick(virtualId);ensure(virtualJoystick!=nullptr,"open virtual joystick");
    auto* physicalPad=pad_;pad_=SDL_OpenGamepad(virtualId);ensure(pad_!=nullptr,"open virtual gamepad");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768);
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768);
    config_.horizontalSpeed=360;config_.verticalSpeed=240;config_.deadzone=0.1f;config_.invertY=false;config_.curve=ResponseCurve::Linear;
    beginRound(Mode::Gridshot);session_.start();screen_=Screen::Playing;trigger_=TriggerLatch{};
    auto pump=[&](double dt=0.016) {SDL_UpdateJoysticks();auto in=input();update(in,dt);};
    pump();camera_={};
    struct CurveCheck {ResponseCurve curve;float expectedSpeed;const char* screenshot;};
    const std::array<CurveCheck,5> curveChecks={{{ResponseCurve::Linear,90,"10-curve-linear.bmp"},
        {ResponseCurve::SlowStart,11.431499f,"11-curve-slow-start.bmp"},
        {ResponseCurve::QuickStart,238.117618f,"12-curve-quick-start.bmp"},
        {ResponseCurve::S,4.390244f,"13-curve-s.bmp"},
        {ResponseCurve::ReverseS,155.43545f,"14-curve-reverse-s.bmp"}}};
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTX,10649); // raw ~= .325; after deadzone ~= .25
    for(const auto& test:curveChecks) {
        config_.curve=test.curve;config_.curveStrength=1;camera_={};pump(0.1);
        ensure(std::abs(angularVelocity_.x-test.expectedSpeed)<0.05f && angularVelocity_.y==0,"selected curve changes actual camera velocity through virtual stick");
        screen_=Screen::Settings;selection_=3;setCapture();screenshot_=data_/test.screenshot;draw();
        screen_=Screen::Playing;setCapture();
    }
    config_.curve=ResponseCurve::SlowStart;config_.curveStrength=1;camera_={};
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTX,10813);
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTY,14417);pump(0.1);
    ensure(std::abs(angularVelocity_.x-28.938513f)<0.03f && std::abs(angularVelocity_.y+25.723122f)<0.03f,"circular radial mapping preserves diagonal direction in actual gamepad path");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTY,0);
    // Real gamepad D-pad events also drive curve selection and strength controls.
    screen_=Screen::Settings;selection_=3;setCapture();
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,true);pump();
    ensure(config_.curve==ResponseCurve::QuickStart,"gamepad D-pad selects curve");
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,false);pump();
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_DOWN,true);pump();
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_DOWN,false);pump();
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_LEFT,true);pump();
    ensure(selection_==4 && std::abs(config_.curveStrength-0.95f)<0.001f,"gamepad D-pad adjusts strength");
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_DPAD_LEFT,false);pump();
    config_.curve=ResponseCurve::Linear;screen_=Screen::Playing;camera_={};setCapture();
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTX,18022);pump(0.1);
    ensure(std::abs(camera_.yaw-radians(18))<radians(0.1f),"virtual half-stick gives expected angular velocity");
    ensure(std::abs(angularVelocity_.x-180)<0.1f && angularVelocity_.y==0,"HUD receives measured half-stick velocity");
    screenshot_=data_/"09-angular-velocity.bmp";draw();
    Input mouseMotion{};mouseMotion.deltaX=25;mouseMotion.deltaY=-10;update(mouseMotion,0.02);
    ensure(std::abs(angularVelocity_.x-280)<0.1f && std::abs(angularVelocity_.y-40)<0.01f,"measured velocity combines actual mouse and stick rotation");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTX,0);
    pump();ensure(angularVelocity_.x==0 && angularVelocity_.y==0,"releasing stick clears velocity next frame");
    camera_={0,radians(84)};
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTY,-32768);pump(0.1);
    ensure(std::abs(angularVelocity_.y-10)<0.01f,"HUD measures partial movement into pitch limit");
    pump(0.1);ensure(angularVelocity_.y==0,"held stick at pitch limit displays zero");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTY,0);pump();
    const auto aim=session_.targets()[0].position;camera_.yaw=std::atan2(aim.x,aim.z);camera_.pitch=std::atan2(aim.y,std::hypot(aim.x,aim.z));
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767);pump();
    ensure(session_.stats().shots==1 && session_.stats().hits==1,"virtual trigger press fires and hits");
    for(int i=0;i<10;++i) pump();
    ensure(session_.stats().shots==1,"holding virtual trigger does not repeat");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768);pump();
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767);pump();
    ensure(session_.stats().shots==2,"release and repress fires again");
    SDL_SetJoystickVirtualAxis(virtualJoystick,SDL_GAMEPAD_AXIS_RIGHTX,32767);pump();
    ensure(std::abs(angularVelocity_.x-360)<0.01f,"full-stick measured speed matches configured maximum");
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_START,true);pump();
    ensure(screen_==Screen::Paused,"controller Menu pauses");
    ensure(angularVelocity_.x==0 && angularVelocity_.y==0,"pause clears velocity despite held stick");
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_START,false);pump();
    SDL_SetJoystickVirtualButton(virtualJoystick,SDL_GAMEPAD_BUTTON_SOUTH,true);pump();
    ensure(screen_==Screen::Playing,"controller A resumes");
    ensure(angularVelocity_.x==0,"resume does not reuse old velocity");
    pump(0.1);ensure(std::abs(angularVelocity_.x-360)<0.01f,"resume measures only current frame motion");
    Input restart{};restart.restart=true;update(restart,0.016);
    ensure(screen_==Screen::Countdown && angularVelocity_.x==0 && angularVelocity_.y==0,"restart excludes camera reset from measurement");
    SDL_CloseJoystick(virtualJoystick);ensure(SDL_DetachVirtualJoystick(virtualId),"detach virtual gamepad");pump();
    ensure(screen_==Screen::Paused,"controller removal pauses round");
    if(pad_) SDL_CloseGamepad(pad_);
    pad_=physicalPad;scanPads();
    config_=original;session_.reset(Mode::Gridshot,config_);camera_={};screen_=Screen::Home;selection_=0;setCapture();
    SDL_Log("GAMEPAD PASS: linear axis, trigger press/hold/release, Menu/A buttons, disconnect pause");
    SDL_Log("VELOCITY PASS: measured axes, mouse + stick, release, pitch clamp, pause, resume, restart, results");
    SDL_Log("CURVE PASS: five actual gamepad velocities, radial diagonal, keyboard/mouse/gamepad settings, strength, defaults, persistence");
}
void App::smokeStep() {
    if(frame_==3) screenshot_=data_/"01-home.bmp";
    if(frame_==5) {screen_=Screen::Settings;selection_=2;screenshot_=data_/"02-settings.bmp";}
    if(frame_==7) {beginRound(Mode::Gridshot);screenshot_=data_/"03-countdown.bmp";}
    if(frame_==9) {session_.start();screen_=Screen::Playing;countdown_=0;screenshot_=data_/"04-gridshot.bmp";}
    if(frame_==11) {pause("Smoke check: pause excludes elapsed time");screenshot_=data_/"05-paused.bmp";}
    if(frame_==13) {beginRound(Mode::Sixshot);session_.start();screen_=Screen::Playing;screenshot_=data_/"06-sixshot.bmp";}
    if(frame_==15) {
        for(int i=0;i<12;++i) session_.shoot(session_.targets()[0].position);
        session_.shoot({0,0,-1});session_.tick(config_.duration);finish();smokeShots_=session_.stats().shots;screenshot_=data_/"07-results.bmp";
    }
    if(frame_==17) {screen_=Screen::Home;setCapture();SDL_SetWindowSize(window_,1000,700);}
    if(frame_==20) screenshot_=data_/"08-resized.bmp";
    if(frame_==23) {screen_=Screen::Settings;selection_=4;config_.curve=ResponseCurve::ReverseS;config_.curveStrength=0.75f;rawStick_={0.55f,0};screenshot_=data_/"15-resized-settings.bmp";}
    if(frame_==26) running_=false;
}
int App::run() {
    Uint64 last=SDL_GetPerformanceCounter();
    while(running_) {
        const Uint64 now=SDL_GetPerformanceCounter();const double seconds=static_cast<double>(now-last)/SDL_GetPerformanceFrequency();last=now;
        auto in=input();
        if(smoke_) {smokeStep();in={};} else update(in,seconds);
        if(!running_) break;
        draw();++frame_;
        if(!focused_ || (SDL_GetWindowFlags(window_)&SDL_WINDOW_MINIMIZED)) SDL_Delay(15);
    }
    if(smoke_) {
        SDL_Log("SMOKE %s: frames=%d; shots=%d; hits=%d; GPU_errors=%d",validationErrors==0 && smokeShots_==13?"PASS":"FAIL",frame_,smokeShots_,session_.stats().hits,validationErrors);
        return validationErrors==0 && smokeShots_==13?0:1;
    }
    saveSettings();return 0;
}
} // namespace
} // namespace joy

int main(int argc,char** argv) {
    bool smoke=false;std::filesystem::path data;
    for(int i=1;i<argc;++i) {
        if(std::strcmp(argv[i],"--smoke")==0) smoke=true;
        else if(std::strcmp(argv[i],"--data-dir")==0 && i+1<argc) data=joy::utf8Path(argv[++i]);
    }
    try {
        if(data.empty()) {
            char* path=SDL_GetPrefPath("Joystick","Joystick");if(!path) throw std::runtime_error(SDL_GetError());
            data=joy::utf8Path(path);SDL_free(path);
        }
        std::filesystem::create_directories(data);
        joy::logFile.open(data/"joystick.log",std::ios::trunc);
        SDL_SetLogOutputFunction(joy::logOutput,nullptr);
        if(smoke) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO)) throw std::runtime_error(SDL_GetError());
        int result;
        {joy::App app(data,smoke);app.init();result=app.run();}
        SDL_Quit();return smoke && joy::validationErrors>0?1:result;
    } catch(const std::exception& e) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"Fatal: %s",e.what());
        if(!smoke) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Joystick",e.what(),nullptr);
        SDL_Quit();return 1;
    }
}
