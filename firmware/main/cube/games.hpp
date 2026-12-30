#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace cube {

struct Sample { float x,y,z,gx,gy,gz; };
enum class Move { Shake, Toss };

// One action per excursion from rest. Times are monotonic milliseconds.
struct Gesture {
    uint64_t quiet=0, start=0, last=0;
    int swings=0, direction=0;
    bool armed=false, lifted=false;
    bool update(Move kind, Sample s, uint64_t now) {
        float g=std::sqrt(s.x*s.x+s.y*s.y+s.z*s.z);
        float rate=std::max({std::abs(s.gx),std::abs(s.gy),std::abs(s.gz)});
        bool still=std::abs(g-1)<.14f && rate<38;
        if(!still) quiet=0;
        else if(!quiet) quiet=now;
        if(!armed){
            if(quiet && now-quiet>=260) armed=true;
            return false;
        }
        if(start && now-start>1250 && (kind==Move::Toss||swings<3)){*this={};return false;}
        if(kind==Move::Shake){
            float peak=std::abs(s.x)>std::abs(s.y)?s.x:s.y;
            int dir=std::abs(peak)>1.12f?(peak>0?1:-1):(g>1.7f?2:g<.45f?-2:0);
            if(dir && (!direction || dir*direction<0) && now-last>=45){
                if(!start) start=now;
                direction=dir; ++swings; last=now;
            }
        }else if(rate>110 && g>1.22f){
            if(!start) start=now;
            lifted=true;
        }
        if(quiet && now-quiet>=100 && (kind==Move::Shake?swings>=3:lifted)){
            *this={};return true;
        }
        return false;
    }
};

struct Round {
    uint8_t faces[6]={5,3,1,2,4,6}, count=2;
    int sum()const{int v=0;for(int i=0;i<count;i++)v+=faces[i];return v;}
};

struct Chance {
    Round dice, history[10]{};
    int used=0, heads=0, tails=0;
    bool coin=false, tossed=false, rolling=false;
    int64_t end=0;
    template<class Random> bool play(bool flip,int64_t now,Random random){
        if(rolling)return false;
        rolling=true;end=now+(flip?880:680);
        if(flip){
            coin=bool(random()&1u);tossed=true;
            coin?++heads:++tails;
        }else{
            for(int i=0;i<dice.count;++i){
                uint32_t x;
                do{x=random();}while(x>=4294967292u);
                dice.faces[i]=1+x%6;
            }
            used=std::min(used+1,10);
            for(int i=used-1;i>0;--i)history[i]=history[i-1];
            history[0]=dice;
        }
        return true;
    }
};

// Perfect maze on a 390px board. All walls are stored from both sides.
struct Maze {
    enum State { Waiting, Calibrating, Playing, Paused, Won };
    static constexpr int left=45,top=62,span=390;
    static constexpr int dx[4]={0,1,0,-1},dy[4]={-1,0,1,0};
    uint8_t walls[121]{};
    int level=0,n=5,cell=78,star[3]{},trap[2]{},check=-1,respawn=0,collected=0;
    float x=0,y=0,vx=0,vy=0,r=10,ax=0,ay=0,zeroX=0,zeroY=0;
    int samples=0, elapsed=0, dwell=0;
    float calX=0,calY=0,acc=0;
    bool touch=false;
    State state=Waiting;
    float cx(int i)const{return (i%n+.5f)*cell;}
    float cy(int i)const{return (i/n+.5f)*cell;}
    void center(){x=cx(respawn);y=cy(respawn);vx=vy=0;}
    bool near(int i) const {return i>=0 && std::hypot(x-cx(i),y-cy(i))<cell*.31f;}
    void load(int id,bool assisted=false){
        *this=Maze{};
        touch=assisted;level=std::clamp(id,0,11);
        n=5+level/2; cell=span/n;r=std::min(13.f,cell*.205f);
        int total=n*n,stack[121]={},depth=1;
        uint32_t seed=0x544335u+level*9311u;
        auto pick=[&](int m){seed=1664525u*seed+1013904223u;return (seed>>10)%m;};
        std::memset(walls,15,sizeof(walls));
        while(depth){
            int a=stack[depth-1],choices[4],count=0;
            for(int d=0;d<4;d++){
                int u=a%n+dx[d],v=a/n+dy[d];
                if(u>=0&&u<n&&v>=0&&v<n&&walls[v*n+u]==15)choices[count++]=d;
            }
            if(!count){--depth;continue;}
            int dir=choices[pick(count)],b=a+dx[dir]+dy[dir]*n;
            walls[a]&=~(1<<dir);walls[b]&=~(1<<((dir+2)%4));
            stack[depth++]=b;
        }
        for(int i=0;i<3;i++)star[i]=level>=4?(i+1)*total/4:-1;
        // Place holes only in side branches. No mandatory path crosses a trap.
        trap[0]=trap[1]=-1;
        if(level>=8){
            int parent[121]={},q[121]={},end=1;
            parent[0]=-1;
            for(int i=0;i<end;i++){
                int a=q[i];
                for(int d=0;d<4;d++)if(!(walls[a]&(1<<d))){
                    int b=a+dx[d]+dy[d]*n;
                    if(b!=parent[a]){parent[b]=a;q[end++]=b;}
                }
            }
            int len=0;
            for(int i=total-1;i>=0;i=parent[i])q[len++]=i;
            check=q[len/2];
            int k=0;
            for(int i=1;i<total-1&&k<2;i++){
                if(__builtin_popcount(unsigned(walls[i]))==3 && i!=star[0]&&i!=star[1]&&i!=star[2])trap[k++]=i;
            }
            for(int &i:star)if(i==check)i=q[len/2+1];
        }
        center();
    }
    void calibrate(){
        state=Calibrating; samples=0;calX=calY=0;vx=vy=ax=ay=0;
    }
    void sensor(Sample s,float dt,int speed){
        if(touch)return;
        if(state==Calibrating){
            if(std::abs(s.gx)+std::abs(s.gy)+std::abs(s.gz)>45 || std::abs(s.z)<.42f){
                samples=0;calX=calY=0;return;
            }
            calX+=s.x;calY+=s.y;
            if(++samples>=100){zeroX=calX/samples;zeroY=calY/samples;state=Playing;}
        }
        if(state!=Playing)return;
        float k=std::clamp(dt*12,0.f,1.f);
        float rad=dt*.017453293f;
        ax=(1-k)*(ax+rad*s.gy)+k*(zeroX-s.x);
        ay=(1-k)*(ay+rad*s.gx)+k*(s.y-zeroY);
        (void)speed;
    }
    bool clear(float u,float v)const{
        float limit=cell*n;
        if(u<r||u>limit-r||v<r||v>limit-r)return false;
        int a=int(u/cell),b=int(v/cell);
        for(int j=std::max(0,b-1);j<=std::min(n-1,b+1);++j)
        for(int i=std::max(0,a-1);i<=std::min(n-1,a+1);++i){
            float px=i*cell,py=j*cell;
            int w=walls[j*n+i];
            float du=u-std::clamp(u,px,px+cell);
            float dv=v-std::clamp(v,py,py+cell);
            if((w&1)&&du*du+(v-py)*(v-py)<r*r)return false;
            if((w&8)&&dv*dv+(u-px)*(u-px)<r*r)return false;
        }
        return true;
    }
    void step(int ms,int speed){
        if(state!=Playing)return;
        elapsed+=ms; acc+=std::min(ms,100)*.001f;
        const float gain=touch?1.f:(.72f+.35f*speed);
        auto force=[gain](float f){return std::abs(f)<.038f?0.f:std::clamp(f*gain,-.72f,.72f);};
        while(acc>=1.f/60){
            acc-=1.f/60;
            vx=std::clamp((vx+force(ax)*36)*.92f,-220.f,220.f);
            vy=std::clamp((vy+force(ay)*36)*.92f,-220.f,220.f);
            for(int k=0;k<2;k++){
                if(clear(x+vx/120,y))x+=vx/120;else vx=0;
                if(clear(x,y+vy/120))y+=vy/120;else vy=0;
            }
            for(int i=0;i<3;i++)if(near(star[i]))collected|=1<<i;
            if(near(check))respawn=check;
            if(near(trap[0])||near(trap[1]))center();
            if(near(n*n-1)){if(++dwell>=9){state=Won;break;}}
            else dwell=0;
        }
    }
};
}
