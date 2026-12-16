#pragma once
#include "gate.hpp"
namespace yap {
enum class Trigger { Empty, Start, End, Pressed, Preview };
enum class Effect { None, Tap, Begin, Send, Cancel, ClosePreview, Latch, Late };
struct Press {
    Trigger state;
    Token token;
};
constexpr unsigned tapTime=300;
inline Effect optionStep(Press p, Gate g, bool valid, bool release, unsigned elapsed, bool demo){
    if(p.state==Trigger::Empty||p.token!=g.token)return Effect::None;
    if(p.state==Trigger::Pressed){
        if(g.phase!=Live||demo)return Effect::None;
        if(!valid)return Effect::Cancel;
        if(!release)return Effect::None;
        return elapsed>=tapTime?Effect::Send:Effect::Latch;
    }
    if(!valid)return Effect::None;
    if(p.state==Trigger::Preview)return demo&&release?Effect::ClosePreview:Effect::None;
    if(demo)return Effect::None;
    if(p.state==Trigger::End)return g.phase==Live&&release?Effect::Send:Effect::None;
    if(p.state!=Trigger::Start||(g.phase!=Idle&&g.phase!=Aborted&&g.phase!=Issued))return Effect::None;
    if(release)return elapsed<tapTime?Effect::Tap:Effect::Late;
    return elapsed>=tapTime?Effect::Begin:Effect::None;
}
}
