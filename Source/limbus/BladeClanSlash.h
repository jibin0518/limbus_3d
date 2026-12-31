#pragma once
// C++17. Use one Ultimate per owner and R activation. Keep it through the
// whole flight, even if the character has already returned to idle.
// These tags describe data to map to the host game's existing combat tags.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace BladeClanSlash {
using Id = std::uint64_t;
enum class Role { Salsu, Chief };
enum class Move { Basic, EThrust, EWithdraw, RGuard, RReady, SalsuR,
                  Instant, Counter1, Counter2, Counter3, Counter4, Wave };
enum class Sin { None, Pride };
enum class Keyword { None, Poise };
enum class Physical { None, Slash, Pierce };
struct Tags { Sin sin; Keyword keyword; Physical physical; };
constexpr Tags Describe(Role who, Move move) {
    constexpr Tags none{Sin::None,Keyword::None,Physical::None};
    constexpr Tags cut{Sin::Pride,Keyword::Poise,Physical::Slash};
    constexpr Tags stab{Sin::Pride,Keyword::Poise,Physical::Pierce};
    switch(move) {
        case Move::Basic: case Move::Wave: return cut;
        case Move::EThrust: return stab;
        case Move::EWithdraw: return who==Role::Chief ? stab : none;
        case Move::SalsuR: return who==Role::Salsu ? cut : none;
        case Move::Instant: case Move::Counter1: case Move::Counter2:
        case Move::Counter3: case Move::Counter4: return who==Role::Chief ? cut : none;
        default: return none;
    }
}
enum class Route { None, Salsu, Single, Chain };
constexpr Route Branch(Move m) {
    switch(m) {
        case Move::SalsuR: return Route::Salsu;
        case Move::Instant: return Route::Single;
        case Move::Counter1: case Move::Counter2:
        case Move::Counter3: case Move::Counter4: return Route::Chain;
        default: return Route::None;
    }
}
constexpr int Slot(Move m) {
    switch(m) {
        case Move::Counter2: return 1;
        case Move::Counter3: return 2;
        case Move::Counter4: return 3;
        default: return 0; // only after checking the selected route
    }
}
struct Release { Move move; double localFrame; double sourceFps; };
constexpr Release SalsuV34{Move::SalsuR,31.53,30};
constexpr Release ChiefInstantV19{Move::Instant,18.50,30};
// This project plays individual clips only.
constexpr std::array<Release,4> ChiefIndividualV19{{
    {Move::Counter1,9.35,30}, {Move::Counter2,11.76,30},
    {Move::Counter3,10.42,30}, {Move::Counter4,10.11,30}
}};
struct Point { double x=0,y=0,z=0; };
// World-space pivot in cm. Capture at the cut, once for EACH wave.
// Signed direction in the frontal plane: +Y = right, +Z = up.
// Each pair is (right, up) in cm, measured across the release +/-1.5 frames.
struct Cut { double right=0, up=0; };
inline Cut Reference(Move m) {
    switch(m) {
        case Move::Counter1:return {-98.95,136.37};
        case Move::Counter2:return {17.93,-113.01};
        case Move::Counter3:return {-180.32,27.94};
        case Move::Counter4:return {191.87,-57.86};
        case Move::Instant:return {-171.52,72.18};
        case Move::SalsuR:return {260.49,-149.07};
        default:return {1,0};
    }
}
struct Pose {
    Point pivot;
    double yawRadians=0;
    Cut cut{}; // optional live delta projected onto the attacker's right/up
    double Angle() const {return std::atan2(cut.up,cut.right);}
    Point Along(double forward,double side) const {
        const double a=Angle(), y=side*std::cos(a);
        const double c=std::cos(yawRadians),s=std::sin(yawRadians);
        return {pivot.x+forward*c-y*s,pivot.y+forward*s+y*c,pivot.z+side*std::sin(a)};
    }
};
struct Params {
    double startRadiusCm=100;
    double travelCm=480;
    double speedCmSec=1200;
    double maxStepCm=20;
    double normalToleranceCm=15;
    double halfAngle=0.7853981633974483;
    double echoNear=80, echoFar=183;
};
struct Contact {
    Id target;               // entity ID, not an individual collision component
    double fraction;         // [0,1] along this radial step
    bool wall;
};
// A moving 90-degree rim, not a constantly active filled cone.
// Coordinates use +X forward, +Y right, +Z up in pivot-local space.
struct Sweep {
    Move strike;
    Pose pose;
    double fromRadiusCm, toRadiusCm, normalToleranceCm;
    Point At(double radius,double angleRadians) const {
        return pose.Along(radius*std::cos(angleRadians),radius*std::sin(angleRadians));
    }
    // UE performs the broad and narrow phase against the actual collision geometry.
};
struct Visual {
    Pose pose;
    double radiusCm=0,widthCm=0,meshScale=0,opacity=0;
    double echoScale1=0,echoScale2=0; // cosmetic only
};
class Ultimate {
    struct Wave {
        Move move=Move::RGuard;
        Pose pose{};
        double distance=0, startDelay=0;
        bool fired=false, live=false;
        std::vector<Id> hit;
    };
    Id cast;
    Role owner;
    Params cfg;
    Route route=Route::None;
    bool cancelled=false, closed=false;
    std::array<Wave,4> waves{};
    bool eligible(Id activation, Move m) const {
        return activation==cast && !cancelled && route!=Route::None && route==Branch(m);
    }
    static bool take(Wave& w,Id target) {
        if(!target || std::find(w.hit.begin(),w.hit.end(),target)!=w.hit.end())return false;
        w.hit.push_back(target);
        return true;
    }
public:
    explicit Ultimate(Id activation,Role role,Params params={})
        : cast(activation),owner(role),cfg(params) {
        if(role==Role::Salsu)route=Route::Salsu;
        if(!(cfg.travelCm>0 && cfg.startRadiusCm>0 && cfg.speedCmSec>0 &&
             cfg.maxStepCm>0 && cfg.normalToleranceCm>=0) ||
           !std::isfinite(cfg.travelCm+cfg.startRadiusCm+cfg.speedCmSec+
                          cfg.maxStepCm+cfg.normalToleranceCm))cancelled=true;
    }
    bool ResolveChief(Id activation,Route choice) {
        if(activation!=cast || cancelled || closed || owner!=Role::Chief ||
           route!=Route::None || (choice!=Route::Single && choice!=Route::Chain))return false;
        route=choice;
        return true;
    }
    // Call only for a strike that the existing attack state machine started.
    // This does not trigger attacks, advance a combo, or simulate clicks.
    bool Notify(Id activation, Move current, const Release& marker, Pose launch){
        if(closed || marker.move!=current || !eligible(activation,current) ||
           !std::isfinite(launch.pivot.x+launch.pivot.y+launch.pivot.z+launch.yawRadians))
            return false;
        auto& w=waves[Slot(current)];
        if(w.fired)return false;
        if(!std::isfinite(launch.cut.right) || !std::isfinite(launch.cut.up))return false;
        if(std::hypot(launch.cut.right,launch.cut.up)<1.e-5)launch.cut=Reference(current);
        w.move=current; w.pose=launch; w.fired=w.live=true;
        return true;
    }
    bool Cross(Id activation,Move current,const Release& marker,
               double previousSeconds,double nowSeconds,Pose launch) {
        if(!(marker.sourceFps>0))return false;
        const double at=marker.localFrame/marker.sourceFps;
        return previousSeconds<at && at<=nowSeconds && Notify(activation,current,marker,launch);
    }
    // Call before resolving a valid MELEE impact for the given R strike.
    // The outgoing wave shares only that strike's ledger, even before release.
    bool Claim(Id activation, Move strike, Id target) {
        return !closed && eligible(activation,strike) && take(waves[Slot(strike)],target);
    }
    // Do not spend the part of the launch tick preceding the release marker.
    void DelayFirstStep(Move m,double seconds) {
        if(IsFlying(m)) waves[Slot(m)].startDelay=std::max(seconds,0.0);
    }
    bool HasFired(Move m) const {
        return Branch(m)!=Route::None && route==Branch(m) && waves[Slot(m)].fired;
    }
    bool IsFlying(Move m) const { return HasFired(m) && waves[Slot(m)].live; }
    bool IsFlying() const {
        for(const auto& w:waves)if(w.live)return true;
        return false;
    }
    // Use only at a normal end or when all remaining swings are abandoned.
    // Do not close while waiting for another counter input.
    void FinishInputs(Id activation) { if(activation==cast)closed=true; }
    void Cancel(Id activation) {
        if(activation==cast) {
            cancelled=closed=true;
            for(auto& w:waves)w.live=false;
        }
    }
    Visual View(Move strike) const {
        if(!HasFired(strike))return {};
        const auto& w=waves[Slot(strike)];
        const double r=cfg.startRadiusCm+w.distance;
        const double fade=std::clamp((w.distance/cfg.travelCm-9.5/12.0)*4.8,0.,1.);
        const double a=w.live ? 1-fade*fade*(3-2*fade) : 0;
        return {w.pose,r,2*r*std::sin(cfg.halfAngle),r/100.0,a,
                w.distance>=cfg.echoNear?(r-cfg.echoNear)/100.0:0,w.distance>=cfg.echoFar?(r-cfg.echoFar)/100.0:0};
    }
    // query(const Sweep&) returns valid targets and blockers. Use a world
    // sweep for geometry, plus line of sight, including the spawn radius.
    // apply(Move,Id,Tags) feeds the existing damage and poise pipeline once.
    // Advance all waves once after animation sampling, each with its own release offset.
    template<class Query,class Apply>
    void Advance(double dt,Query&& query,Apply&& apply) {
        if(cancelled || !(dt>0) || !std::isfinite(dt))return;
        for(auto& w:waves) {
            if(!w.live)continue;
            const double advance=std::max(0.0,dt-w.startDelay);
            w.startDelay=0;
            const double goal=std::min(cfg.travelCm,w.distance+cfg.speedCmSec*advance);
            while(w.live && w.distance<goal){
                const double next=std::min(goal,w.distance+cfg.maxStepCm);
                if(!(next>w.distance)){w.live=false;break;}
                Sweep segment{w.move,w.pose,cfg.startRadiusCm+w.distance,
                              cfg.startRadiusCm+next,cfg.normalToleranceCm};
                auto contacts=query(segment);
                double stop=2;
                for(const auto& h:contacts)
                    if(h.wall && h.fraction>=0 && h.fraction<=1)
                        stop=std::min(stop,static_cast<double>(h.fraction));
                for(const auto& h:contacts){
                    if(!w.live)break;
                    if(!h.wall && h.fraction>=0 && h.fraction<=1 && h.fraction<stop &&
                       take(w,h.target))apply(w.move,h.target,Describe(owner,Move::Wave));
                }
                if(!w.live)break;
                if(stop<=1){
                    w.distance+=(next-w.distance)*stop;
                    w.live=false;
                    break;  // A wall stops only this wave.
                }
                w.distance=next;
                if(w.distance>=cfg.travelCm)w.live=false;
            }
        }
    }
};
} // namespace BladeClanSlash
