#pragma once
#include <cstdint>

namespace cube {
enum class KeyAction { None, Back, Home, DefaultFace, Quick, Power };

// Feed logical button levels from the UI timer. Require an idle level before
// accepting the first press, including when the board boots with PWR held.
class Buttons {
    static constexpr int debounceMs=30, doubleMs=300, longMs=700;
    struct Input {
        bool raw=false,down=false,ready=false;
        int64_t changed=-1,pressed=0;
        bool update(bool level,int64_t now){
            if(changed<0||level!=raw){raw=level;changed=now;}
            if(now-changed<debounceMs)return false;
            if(!ready){ready=!raw;return false;}
            if(raw==down)return false;
            down=raw;
            if(down)pressed=changed;
            return true;
        }
    } io,pwr;
    bool held=false;
    int taps=0;
    int64_t released=-1;
public:
    void cancelNavigation(){
        released=-1;taps=0;held=true;
    }
    KeyAction poll(int64_t now,bool ioPressed,bool powerPressed){
        const bool edge=io.update(ioPressed,now);
        const bool powerEdge=pwr.update(powerPressed,now);
        if(pwr.down||powerEdge){
            cancelNavigation();
            if(!pwr.down&&pwr.changed-pwr.pressed<longMs)return KeyAction::Power;
            return KeyAction::None;
        }
        if(edge&&io.down){
            held=false;
            bool expired=released>=0&&io.pressed-released>doubleMs;
            bool previous=expired&&taps==1;
            if(expired)taps=0;
            released=-1;
            if(previous)return KeyAction::Back;
        }
        if(io.down&&io.raw&&!held&&now-io.pressed>=longMs){
            cancelNavigation();
            return KeyAction::Quick;
        }
        if(edge&&!io.down&&!held){
            if(io.changed-io.pressed>=longMs){cancelNavigation();return KeyAction::Quick;}
            released=io.changed;
            // Keep double-click immediate, but accept one more tap for recovery.
            if(++taps==2)return KeyAction::Home;
            if(taps==3){cancelNavigation();return KeyAction::DefaultFace;}
        }
        if(released>=0&&now-released>=doubleMs&&(!io.raw||io.changed-released>doubleMs)){
            const bool single=taps==1;
            cancelNavigation();
            if(single)return KeyAction::Back;
        }
        return KeyAction::None;
    }
};
}
