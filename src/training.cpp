#include "training.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace joy {
Vec2 linearStick(Vec2 raw, float deadzone) {
    if (!std::isfinite(raw.x) || !std::isfinite(raw.y)) return {};
    deadzone=std::clamp(deadzone, 0.0f, 0.95f);
    const float magnitude=std::hypot(raw.x,raw.y);
    if (magnitude<=deadzone || magnitude==0) return {};
    const float output=(std::min(magnitude,1.0f)-deadzone)/(1-deadzone);
    return {raw.x/magnitude*output,raw.y/magnitude*output};
}
const char* curveName(ResponseCurve curve) {
    switch(curve) {
    case ResponseCurve::SlowStart:return "Slow start";
    case ResponseCurve::QuickStart:return "Quick start";
    case ResponseCurve::S:return "S";
    case ResponseCurve::ReverseS:return "Reverse S";
    default:return "Linear";
    }
}
float curveValue(float magnitude,ResponseCurve curve,float strength) {
    const float x=std::isfinite(magnitude)?std::clamp(magnitude,0.0f,1.0f):0;
    const float s=std::isfinite(strength)?std::clamp(strength,0.0f,1.0f):0.5f;
    if(x==0 || x==1 || s==0) return x;
    const float p=1+3*s;
    switch(curve) {
    case ResponseCurve::SlowStart:
    case ResponseCurve::QuickStart: {
        // Circle angle grows from 0 to pi/2. t=tan(angle/2) avoids constructing
        // enormous circle centers near zero strength. Rationalized roots also
        // retain tiny slow-start outputs without subtracting nearly equal terms.
        const double t=std::tan(static_cast<double>(s)*0.78539816339744830962),u=1-t,xd=x;
        if(curve==ResponseCurve::SlowStart) {
            const double a=xd*(u+t*xd);
            const double root=std::sqrt(u*u+4*t*(1-xd)*(1+t*xd));
            return static_cast<float>(2*a/(1+t+root));
        }
        const double a=xd*(1+t*(1-xd));
        return static_cast<float>(2*a/(u+std::sqrt(u*u+4*t*a)));
    }
    case ResponseCurve::S:
    case ResponseCurve::ReverseS: {
        // Normalized powers give a broad shape range; reciprocal exponents
        // make the two families inverses, while keeping endpoints and midpoint.
        const float exponent=curve==ResponseCurve::S?p:1/p;
        const float a=std::pow(x,exponent),b=std::pow(1-x,exponent);
        return a/(a+b);
    }
    default:return x;
    }
}
Vec2 responseStick(Vec2 raw,float deadzone,ResponseCurve curve,float strength) {
    const auto linear=linearStick(raw,deadzone);
    if(curve==ResponseCurve::Linear) return linear;
    const float magnitude=std::hypot(linear.x,linear.y);
    if(magnitude==0) return {};
    const float scale=curveValue(magnitude,curve,strength)/magnitude;
    return {linear.x*scale,linear.y*scale};
}
Vec3 Camera::forward() const { return {std::sin(yaw)*std::cos(pitch), std::sin(pitch), std::cos(yaw)*std::cos(pitch)}; }
Vec3 Camera::right() const { return {std::cos(yaw),0,-std::sin(yaw)}; }
Vec3 Camera::up() const { return {-std::sin(yaw)*std::sin(pitch),std::cos(pitch),-std::cos(yaw)*std::sin(pitch)}; }
Vec2 angularVelocity(Vec2 appliedDegrees,double seconds) {
    if(!std::isfinite(seconds) || seconds<=0 || !std::isfinite(appliedDegrees.x) || !std::isfinite(appliedDegrees.y)) return {};
    return {static_cast<float>(appliedDegrees.x/seconds),static_cast<float>(appliedDegrees.y/seconds)};
}
Vec2 Camera::rotateDegrees(Vec2 degrees) {
    if(!std::isfinite(degrees.x) || !std::isfinite(degrees.y)) return {};
    const float unwrappedYaw=yaw+radians(degrees.x);
    const float nextPitch=std::clamp(pitch+radians(degrees.y),radians(-85),radians(85));
    const Vec2 applied={(unwrappedYaw-yaw)/radians(1),(nextPitch-pitch)/radians(1)};
    yaw=std::remainder(unwrappedYaw,2*pi);pitch=nextPitch;
    return applied;
}
Vec2 Camera::turn(Vec2 input,float horizontal,float vertical,float seconds,bool invertY) {
    if(!std::isfinite(seconds) || seconds<=0) return {};
    return rotateDegrees({input.x*horizontal*seconds,input.y*vertical*seconds*(invertY?1.0f:-1.0f)});
}
void Config::sanitize() {
    auto bound=[](float& value,float fallback,float low,float high) { value=std::isfinite(value)?std::clamp(value,low,high):fallback; };
    bound(horizontalSpeed,360,30,900); bound(verticalSpeed,240,30,900);
    bound(deadzone,0.1f,0,0.4f); bound(fov,100,60,120);
    bound(targetScale,1,0.5f,1.5f); bound(volume,0.35f,0,1);
    duration=std::clamp(duration,15,300);
    if(static_cast<int>(curve)<0 || curve>=ResponseCurve::Count) curve=ResponseCurve::Linear;
    bound(curveStrength,0.5f,0,1);
    if(!((resolutionWidth==1920 && resolutionHeight==1080) || (resolutionWidth==2560 && resolutionHeight==1440))) {
        resolutionWidth=1920;resolutionHeight=1080;
    }
}
Config loadConfig(const std::filesystem::path& path) {
    Config c; std::ifstream file(path); std::string line;
    while (std::getline(file,line)) {
        const auto equals=line.find('='); if (equals==std::string::npos) continue;
        const auto key=line.substr(0,equals); std::istringstream value(line.substr(equals+1));
        if (key=="horizontal_speed") value>>c.horizontalSpeed;
        else if (key=="vertical_speed") value>>c.verticalSpeed;
        else if (key=="deadzone") value>>c.deadzone;
        else if (key=="horizontal_fov") value>>c.fov;
        else if (key=="target_scale") value>>c.targetScale;
        else if (key=="volume") value>>c.volume;
        else if (key=="duration") value>>c.duration;
        else if (key=="invert_y") { int v=0; if(value>>v) c.invertY=v!=0; }
        else if (key=="vsync") { int v=1; if(value>>v) c.vsync=v!=0; }
        else if (key=="response_curve") { int v=0; if(value>>v) c.curve=static_cast<ResponseCurve>(v); }
        else if (key=="curve_strength") value>>c.curveStrength;
        else if (key=="resolution_width") value>>c.resolutionWidth;
        else if (key=="resolution_height") value>>c.resolutionHeight;
        else if (key=="fullscreen") { int v=0;if(value>>v) c.fullscreen=v!=0; }
    }
    c.sanitize(); return c;
}
bool saveConfig(const std::filesystem::path& path,const Config& config) {
    Config c=config; c.sanitize(); std::ofstream f(path);
    f<<std::setprecision(8)<<"horizontal_speed="<<c.horizontalSpeed<<"\nvertical_speed="<<c.verticalSpeed
     <<"\ndeadzone="<<c.deadzone<<"\nhorizontal_fov="<<c.fov<<"\ntarget_scale="<<c.targetScale
     <<"\nvolume="<<c.volume<<"\nduration="<<c.duration<<"\ninvert_y="<<c.invertY<<"\nvsync="<<c.vsync
     <<"\nresponse_curve="<<static_cast<int>(c.curve)<<"\ncurve_strength="<<c.curveStrength
     <<"\nresolution_width="<<c.resolutionWidth<<"\nresolution_height="<<c.resolutionHeight<<"\nfullscreen="<<c.fullscreen<<'\n';
    return bool(f);
}
const char* modeName(Mode mode) { return mode==Mode::Gridshot?"GRIDSHOT":"SIXSHOT"; }
bool rayHitsSphere(Vec3 origin,Vec3 direction,Vec3 center,float radius) {
    direction=normalized(direction); if (dot(direction,direction)==0) return false;
    const Vec3 offset=center-origin; const float along=dot(offset,direction);
    const float distance2=dot(offset,offset);
    if(distance2<=radius*radius) return true;
    return along>0 && distance2-along*along<=radius*radius;
}
void Session::reset(Mode mode,const Config& config) {
    Config c=config; c.sanitize(); mode_=mode; duration_=c.duration; scale_=c.targetScale;
    stats_={}; phase_=Phase::Ready; targets_.clear();
    for(int i=0;i<(mode==Mode::Gridshot?3:6);++i) targets_.push_back(spawn());
}
Target Session::spawn(int previous) {
    const int cols=mode_==Mode::Gridshot?5:9,rows=5;
    std::vector<int> free;
    for(int cell=0;cell<cols*rows;++cell) {
        if(cell==previous) continue;
        bool occupied=false; for(const auto& t:targets_) if(t.cell==cell) occupied=true;
        if(!occupied) free.push_back(cell);
    }
    const int cell=free[std::uniform_int_distribution<int>(0,static_cast<int>(free.size())-1)(random_)];
    const float stepX=mode_==Mode::Gridshot?1.8f:1.0f, stepY=mode_==Mode::Gridshot?1.55f:1.15f;
    return {{(cell%cols-(cols-1)*0.5f)*stepX,(cell/cols-(rows-1)*0.5f)*stepY,12},(mode_==Mode::Gridshot?0.48f:0.17f)*scale_,cell};
}
void Session::start() { if(phase_==Phase::Ready) phase_=Phase::Running; }
void Session::tick(double seconds) {
    if(phase_!=Phase::Running || !std::isfinite(seconds) || seconds<=0) return;
    stats_.elapsed=std::min(duration_,stats_.elapsed+seconds);
    if(stats_.elapsed>=duration_) phase_=Phase::Finished;
}
void Session::pause() { if(phase_==Phase::Running) phase_=Phase::Paused; }
void Session::resume() { if(phase_==Phase::Paused) phase_=Phase::Running; }
bool Session::shoot(Vec3 direction) {
    if(phase_!=Phase::Running) return false;
    ++stats_.shots;
    for(auto& target:targets_) {
        if(rayHitsSphere({},direction,target.position,target.radius)) {
            ++stats_.hits; target=spawn(target.cell); return true;
        }
    }
    return false;
}
bool appendRecord(const std::filesystem::path& path,const Record& r) {
    std::ofstream f(path,std::ios::app);
    f<<modeName(r.mode)<<','<<r.hits<<','<<r.shots<<','<<std::setprecision(12)<<r.seconds<<'\n'; return bool(f);
}
std::vector<Record> loadRecords(const std::filesystem::path& path) {
    std::vector<Record> result; std::ifstream f(path); std::string line;
    while(std::getline(f,line)) {
        std::replace(line.begin(),line.end(),',',' '); std::istringstream s(line); std::string mode; Record r{};
        if(!(s>>mode>>r.hits>>r.shots>>r.seconds)) continue;
        if((mode!="GRIDSHOT" && mode!="SIXSHOT") || r.hits<0 || r.shots<r.hits || !std::isfinite(r.seconds) || r.seconds<=0) continue;
        r.mode=mode=="GRIDSHOT"?Mode::Gridshot:Mode::Sixshot; result.push_back(r);
    }
    return result;
}
}
