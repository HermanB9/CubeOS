#include "model.hpp"
#include "glass.hpp"
#include <iterator>
namespace cube {
void OS::title(const char *s,int a){
    chevron(39,32,true,White);
    hit(4,0,74,60,a);txt(240,32,White,24,"%s",s);
}
void OS::pairButtons(const char *s,int a,const char *t,int b){
    btn(22,386,208,62,s,a,accent);btn(250,386,208,62,t,b);
}
void OS::bar(int y,int done,int total){
    rect(34,y,412,7,Rule,3);
    if(total>0)rect(34,y,int(412LL*std::clamp(done,0,total)/total),7,accent,3);
}
void OS::card(int row,const char *name,int cmd,const char *value){
    int y=69+row*62;
    int count=0;
    for(auto it=name;*it;it++)if((*it&0xc0)!=0x80)count++;
    if(row)rect(34,y-4,412,1,Rule);
    txt(36+count*10,y+27,White,20,"%s",name);
    if(value[0])txt(337,y+27,strcmp(value,"当前")==0?accent:Soft,20,"%s",value);
    chevron(434,y+27,false,Muted);
    hit(18,y-3,444,60,cmd);
}
void OS::icons(int index,int x,int y,bool highlight){
    int pos=p.slot(pg*9+index);if(pos<0)return;
    Page id=Page(p.order[pos]);
    constexpr glyph::Id icons[]={
        glyph::Focus,glyph::Weather,glyph::Calendar,glyph::Park,glyph::Tank,glyph::Pet,
        glyph::Computer,glyph::Busy,glyph::Preferences,glyph::Dates,glyph::Alarm,glyph::Calculator,
        glyph::Sound,glyph::Album,glyph::Video,glyph::Music,glyph::Record,glyph::Reader,
        glyph::Market,glyph::News,glyph::Chat,glyph::Draw,glyph::Spectrum,glyph::Motion,glyph::Files,
        glyph::CardReader,glyph::Themes};
    static_assert(std::size(layout)==std::size(icons));
    int k=0;while(k<27&&layout[k]!=id)k++;
    if(k==27)return;
    bool chosen=selected==pos;
    int cy=y-4;
    if(material){
        if(highlight)frost(x-40,cy-40,80,80,p.iconStyle?40:27,12);
        if(chosen)frost(x-41,cy-41,82,82,p.iconStyle?41:27,29,resolve(accent));
    }else rect(x-40,cy-40,80,80,chosen?accent:Card,p.iconStyle?40:26);
    symbol(x,cy,icons[k],chosen?Ink:White);
    if(!chosen){
        switch(id){
        case Focus:dot(x,cy+2,3,accent);break;
        case Calendar:dot(x,cy+2,3,accent);break;
        case Park:dot(x,cy,3,accent);break;
        case Pet:dot(x,cy+7,3,accent);break;
        case Busy:rect(x-9,cy-2,19,5,accent,2);break;
        case Record:case Motion:dot(x,cy-(id==Record?8:0),4,accent);break;
        case Chat:dot(x,cy-1,3,accent);break;
        case Computer:dot(x+7,cy-3,3,accent);break;
        case Weather:dot(x+5,cy-7,4,accent);break;
        case Tank:dot(x-11,cy-1,3,accent);break;
        case Preferences:dot(x+7,cy,3,accent);break;
        default:break;
        }
    }
    if(!highlight){
        txt(x,y+56,chosen?accent:White,20,"%s",names[id]);hit(x-72,y-51,144,133,Cell+index);
    }
}
bool OS::pressLens(int x,int y,int u,int v,int &cx,int &cy){
    if(!material||!p.motion||page!=Menu||lock||asleep||alert||selected>=0||message[0])return false;
    int i=find(x,y)-Cell;
    if(i<0||i>8||y<30||y>440)return false;
    cx=80+i%3*160;cy=60+i/3*144;
    int dx=std::clamp((u-cx)/11,-4,4),dy=std::clamp((v-cy)/11,-4,4);
    restoreGlass(cx-48,cy-48,96,96);
    icons(i,cx+dx,cy+dy+4,true);
    return true;
}
void OS::meadow(bool day){
    for(int i=0;i<120;i++){
        int y=312+23*std::sin(i*.09f);
        rect(i*4,y,4,230,day?0x375953:0x1d3841);
        rect(i*4,367+14*std::sin(i*.13f),4,140,day?0x162b26:0x0e1720);
    }
}

void OS::cloudAt(int j,int tick){
    int x=(tick*(j+1)+j*129)%650-100,y=206+19*j;
    rect(x,y,98,10,0x708391);rect(x+24,y-8,46,10,0x91a4b1);
}

void OS::minimalTime(){
    int h=clock.tm_hour,m=clock.tm_min,off=(m%5-2)*2;
    digits(h,m,(script?169:122)+off,12,White);
    int y=310+off;
    for(int i=0;i<60;i++){
        int x=33+i*7;
        int ht=i==m?18:i%5?4:9;
        rect(x,y-ht/2,i==m?4:2,ht,i==m?accent:i%5?Soft:Muted,1);
    }
}
void OS::home(int theme){
    int h=clock.tm_hour,m=clock.tm_min;
    int ticks=p.motion?int((now/170)%50000):0;

    bool day=h>=6&&h<18;
    slim=p.themeFont==1;
    switch(theme){
    case 0:{
        // Reserve the clock face for swipes. Only explicit controls are tappable.
        if(script)glyphRun(114,99,glyph::Day0+std::clamp(clock.tm_wday,0,6),White);
        minimalTime();
        break;
    }
    case 1:
        rect(0,0,480,480,h>=5&&h<8?0x543944:h>=17&&h<20?0x693934:day?0x253a4e:0x101625);
        dot(398,267,33,day?Gold:White);
        meadow(day);
        // The landscape has no glass. Reuse the same PSRAM layer for the static sky
        // and hillside behind the four clouds and the cat.
        if(layer){
            cachedMaterial=nullptr;
            std::copy_n(buf+198*480,182*480,layer+198*480);
        }
        for(int j=0;j<4;j++)cloudAt(j,ticks);
        cat(190,275,7,ticks%4,p.asleep);digits(h,m,78,10,White);hit(180,260,120,111,Pet);break;
    case 2:
        for(int i=0;i<24;i++){
            float a=i*.261799f-1.571f;
            int x=240+188*std::cos(a),y=225+153*std::sin(a);
            dot(x,y,11,Card);
            if(i<=h)flower(x,y,10,i==h?accent:White);
        }
        digits(h,m,173,9,White);break;
    case 3:
        if(p.seconds)for(int i=0;i<60;i++)rect(30+7*i,310,4,i%5?10:22,i<=clock.tm_sec?accent:Card);
        btn(180,338,120,46,p.seconds?"关闭秒刻":"显示秒刻",Seconds);
        digits(h,m,126,13,accent);break;
    case 4:digits(h,m,74,9,White);cat(160,202,11,ticks%4,p.asleep);hit(155,201,178,175,Pet);break;
    }
    slim=false;
    if(!validTime()){rect(36,95,408,225,Ink,36);txt(240,200,Gold,30,"点击校时");}
    shown.infoTexts=texts;shown.infoButtons=buttons;
    homeInfo(theme);
    if(p.boot&&now<1000){begin();rect(185,148,110,110,accent,26);rect(207,170,66,66,Ink,14);txt(240,312,White,42,"CubeOS");}
}
void OS::homeInfo(int theme){
    if(theme==0){
        txt(108,48,White,20,"%d月%d日  %s",month(),clock.tm_mday,days[clock.tm_wday]);
        if(p.alarm)txt(248,48,Soft,20,"%02d:%02d",p.alarmMinute/60,p.alarmMinute%60);
        int sx=hw.battery>=0?322:410;
        if(hw.online){
            for(int i=0;i<3;i++)rect(sx-9+i*7,55-i*6,4,5+i*6,Soft,2);
        }else txt(sx,48,Soft,20,"离线");
        if(hw.battery>=0)txt(402,48,hw.charging?accent:White,20,"%d%%",hw.battery);
        if(focus.active())txt(118,403,accent,20,"%s %d:%02d",resting?"休息":"专注",focus.seconds(now)/60,focus.seconds(now)%60);
        else if(countdown.active())txt(118,403,accent,20,"倒计时 %d:%02d",countdown.seconds(now)/60,countdown.seconds(now)%60);
        else{
            int x=62;
            dot(x,403,13,Soft);dot(x,403,11,Card);
            line(x,403,x,396,Soft);line(x,403,x+5,405,Soft);
            txt(119,403,White,20,"专注");
        }
        if(hw.feed.weather[0][0])txt(345,403,White,20,"%.24s",hw.feed.weather[0]);
        else{
            dot(348,403,6,Soft);dot(348,403,4,Card);
            for(int j=0;j<8;j++)dot(348+int(12*std::cos(.7854f*j)),403+int(12*std::sin(.7854f*j)),1,Soft);
            txt(403,403,White,20,"天气");
        }
        hit(0,0,210,74,Calendar);
        if(!validTime())hit(36,95,408,225,SetTime);
        hit(24,374,193,64,countdown.active()&&!focus.active()?Alarm:Focus);
        hit(233,370,247,80,Weather);
    }else{
        if(now-idleSince<20000||!p.motion){
            txt(74,35,Soft,20,"%s",hw.online?"Wi-Fi":"离线");
            if(p.alarm)txt(240,35,White,20,"%02d:%02d",p.alarmMinute/60,p.alarmMinute%60);
            if(hw.battery>=0)txt(410,35,hw.charging?accent:White,20,"%d%%",hw.battery);
        }
        txt(126,409,White,20,"%d月%d日  %s",month(),clock.tm_mday,days[clock.tm_wday]);
        if(focus.active())txt(348,409,accent,20,"%s %d:%02d",resting?"休息":"专注",focus.seconds(now)/60,focus.seconds(now)%60);
        else if(countdown.active())txt(348,409,accent,20,"%d:%02d",countdown.seconds(now)/60,countdown.seconds(now)%60);
        else if(hw.feed.weather[0][0])txt(348,409,White,20,"%.24s",hw.feed.weather[0]);
        else txt(348,409,Soft,20,"天气");
        if(!validTime())hit(36,95,408,225,SetTime);
        hit(0,386,230,62,Calendar);
        hit(234,386,246,62,focus.active()?Focus:countdown.active()?Alarm:Weather);
    }
}
void OS::rememberFrame(){
    shown.minute=clock.tm_min;shown.second=clock.tm_sec;
    shown.online=hw.online;shown.charging=hw.charging;shown.battery=hw.battery;
    shown.header=now-idleSince<20000||!p.motion;
}

// Restore the pixels behind a sprite, without touching the rest of the canvas.
void OS::restoreFace(int x,int y,int w,int h){
    const uint16_t *base=page==Home&&p.theme==1?layer:
        page==Home&&p.wall==Wallpaper?hw.wallpaper:nullptr;
    if(!base){restoreGlass(x,y,w,h);return;}
    for(int row=y;row<y+h;row++){
        int at=480*row+x;
        std::copy_n(base+at,w,buf+at);
    }
}

// Keep this path free of allocations, glass composition and LVGL layout work.
// Only clean, unobscured pages can be patched. Navigation always renders afresh.
bool OS::patchFrame(Damage &d){
    if(dirty||asleep||touch.down||alert||message[0]||turn||now<=lastFrame)return false;
    if(page!=Home&&page!=Focus&&page!=Pet)return false;
    auto phaseChanged=[&](int period){
        if(!p.motion)return false;
        // Phases 1 and 2 have identical tail and eye positions.
        auto pose=[&](int64_t t){int k=int(t/period%4);return k==2?1:k;};
        return pose(now)!=pose(lastFrame);
    };
    auto clear=[&](int x,int y,int w,int h){
        restoreFace(x,y,w,h);d.add(x,y,w,h);
    };
    if(page==Focus){
        if(phaseChanged(250)){
            clear(187,207,120,120);focusCat();
        }
        int sec=focus.seconds(now);
        if(focus.active()&&sec!=focus.seconds(lastFrame)){
            clear(84,76,312,124);
            digits(sec/60,sec%60,78,9,White);
            bar(350,int(focus.total)-sec*1000,int(focus.total));d.add(34,350,412,7);
        }
    }else if(page==Pet){
        if(phaseChanged(180)||(now-feedAt<900)!=(lastFrame-feedAt<900)){
            clear(163,108,165,180);petCat();
        }
    }else{
        if(p.boot&&now<1000)return false;
        int theme=p.theme;
        if(validTime()&&theme==1&&p.motion&&now/170!=lastFrame/170){
            int ticks=int(now/170%50000),old=int(lastFrame/170%50000);
            if(layer){
                for(int j=0;j<4;j++){
                    auto left=[&](int t){return (t*(j+1)+j*129)%650-100;};
                    int a=left(old),b=left(ticks),y=198+19*j;
                    int lo=std::max(0,std::min(a,b)),hi=std::min(480,std::max(a,b)+98);
                    if(hi>lo)clear(lo,y,hi-lo,18);
                }
                clear(190,275,105,105);
            }else{
                // Fallback for memory pressure: redraw just the moving band.
                int h=clock.tm_hour;bool day=h>=6&&h<18;
                rect(0,198,480,182,h>=5&&h<8?0x543944:h>=17&&h<20?0x693934:day?0x253a4e:0x101625);
                dot(398,267,33,day?Gold:White);meadow(day);
                rect(208,462,64,4,lock?Coral:Muted,2);
                d.add(0,198,480,182);
            }
            for(int j=0;j<4;j++)cloudAt(j,ticks);
            cat(190,275,7,ticks%4,p.asleep);
        }else if(validTime()&&theme==4&&phaseChanged(170)){
            clear(160,202,165,165);
            cat(160,202,11,int(now/170%4),p.asleep);
        }
        if(validTime()&&shown.minute!=clock.tm_min){
            slim=p.themeFont==1;
            if(theme==0){
                if(script){
                    clear(24,96,432,232);
                    glyphRun(114,99,glyph::Day0+std::clamp(clock.tm_wday,0,6),White);
                }
                else clear(24,116,432,212);
                minimalTime();
            }else if(theme==3){
                clear(22,125,436,164);digits(clock.tm_hour,clock.tm_min,126,13,accent);
            }else if(theme==4){
                clear(84,73,312,120);digits(clock.tm_hour,clock.tm_min,74,9,White);
            }
            slim=false;
        }
        if(validTime()&&theme==3&&p.seconds&&shown.second!=clock.tm_sec){
            int first=std::min(clock.tm_sec,shown.second)+1,last=std::max(clock.tm_sec,shown.second);
            for(int i=first;i<=last;i++)rect(30+7*i,310,4,i%5?10:22,i<=clock.tm_sec?accent:Card);
            d.add(30+7*first,310,7*(last-first)+4,22);
        }
        bool header=now-idleSince<20000||!p.motion;
        bool status=shown.online!=hw.online||shown.charging!=hw.charging||shown.battery!=hw.battery;
        const Timer &timer=focus.active()?focus:countdown;
        if((status&&(theme==0||header))||(theme!=0&&shown.header!=header)||
           (timer.active()&&timer.seconds(lastFrame)!=timer.seconds(now))){
            if(theme==0&&(shown.online!=hw.online||(shown.battery<0)!=(hw.battery<0)))clear(300,32,136,32);
            texts=shown.infoTexts;buttons=shown.infoButtons;
            homeInfo(theme);d.labels=true;
        }
    }
    if(!d.count&&!d.labels)return false;
    rememberFrame();lastFrame=now;
    return true;
}

void OS::gameScreen(bool skipMarble){
    if(page==Park){
        title("体感乐园");
        for(int j=0;j<3;j++){
            int y=82+j*123;
            if(j)rect(34,y-8,412,1,Rule);
            txt(j==2?176:166,y+36,White,24,"%s",j==0?"摇骰子":j==1?"抛硬币":"重力迷宫");
            txt(j==0?206:186,y+74,Soft,20,"%s",j==0?"轻摇后保持平稳":j==1?"抬腕或上划":"倾斜或触控");
            if(!j){symbol(72,y+52,glyph::Park,White);dot(72,y+52,3,accent);}
            if(j==1){dot(72,y+53,20,White);dot(72,y+53,17,Ink);txt(72,y+52,accent,20,"C");}
            if(j==2){rect(52,y+33,40,40,White,8);rect(55,y+36,34,34,Ink,5);rect(71,y+36,3,21,White);dot(81,y+61,4,accent);}
            chevron(434,y+53,false,Muted);
            hit(20,y,440,107,!j?Dice:j==1?Coin:Levels);
        }
        return;
    }
    if(page==Dice){
        title("摇骰子");btn(370,8,96,48,"记录",History);
        int n=chance.dice.count,cols=std::min(n,3),size=n>3?82:n==3?109:137;
        for(int i=0;i<n;i++){
            int row=i/cols,k=std::min(cols,n-row*cols);
            int x=240+(2*(i%cols)+1-k)*(size+27)/2;
            int y=(n>3?114+row*102:166)+(chance.rolling?int(8*std::sin(now*.03+i)):0);
            int val=chance.rolling&&chance.end-now>(n-1-i)*65?1+(int(now/65)+i*5)%6:chance.dice.faces[i];
            die(x,y,size,val,i%2?White:accent);
        }
        if(chance.rolling)txt(240,289,Gold,24,"摇动中");
        else txt(240,289,White,24,"共 %d 点",chance.dice.sum());
        for(int i=0;i<6;i++){char t[4]={'1',0};t[0]+=i;btn(28+72*i,315,62,50,t,SetCount+i,i+1==n?accent:Card);}
        btn(86,384,308,62,hw.imu?"轻摇或点击掷骰":"点击掷骰",Go,accent);
        hit(0,71,480,224,Go);
    }else if(page==History){
        title("最近十局");btn(375,8,92,48,"清空",Reset);
        if(!chance.used)txt(240,245,Soft,24,"还没掷过骰子");
        for(int i=0;i<chance.used;i++){
            auto &r=chance.history[i];char t[20]={};for(int j=0;j<r.count;j++){t[2*j]='0'+r.faces[j];t[2*j+1]=' ';}
            txt(61,i*38+87,Soft,20,"%02d",i+1);txt(231,i*38+87,White,24,"%s",t);txt(409,i*38+87,accent,24,"%d",r.sum());
        }
    }else if(page==Coin){
        title("抛硬币");btn(370,8,96,48,"清零",Reset);
        int w=chance.rolling?8+int(97*std::abs(std::cos(now*.023f))):105;
        bool front=chance.rolling?((now/80)%2):chance.coin;
        Color c=front?0x76e0bd:Fur;
        rect(240-w,76,w*2,201,c,w);rect(242-w,83,2*w-4,184,front?0x13725b:0xbf6e1b,w);
        if(w>67){if(front)rect(201,136,78,78,c,14);else for(int j=0;j<5;j++)line(240+53*std::sin(j*1.25664),174-53*std::cos(j*1.25664),240+53*std::sin((j+2)*1.25664),174-53*std::cos((j+2)*1.25664),c,5);}
        txt(240,309,front?Mint:Gold,30,"%s",chance.rolling?"...":!chance.tossed?"上划或轻抬手腕":front?(coinStyle?"是":"正面"):(coinStyle?"否":"反面"));
        txt(240,352,Soft,20,"%s %d   /   %s %d",coinStyle?"是":"正面",chance.heads,coinStyle?"否":"反面",chance.tails);
        pairButtons("抛一次",Go,"切换文案",Mode);hit(40,66,400,230,Go);
    }else if(page==Levels){
        title("重力迷宫");
        for(int i=0;i<12;i++){
            int x=24+i%4*111,y=84+i/4*94;bool ok=i<=p.level;
            rect(x,y,99,82,ok?Card:paper?Rule:0x0f1721,18);
            txt(x+49,y+27,ok?White:Soft,24,"%02d",i+1);
            int best=p.best[assist][i];if(best)txt(x+49,y+58,Gold,20,"%d.%ds",best/1000,best/100%10);
            else txt(x+49,y+58,ok?accent:Soft,20,"%s",!ok?"锁定":i<4?"入门":i<8?"进阶":"挑战");
            hit(x,y,99,82,LevelID+i);
        }
        pairButtons(assist?"操作  触控":"操作  倾斜",Mode,p.sensitivity==0?"灵敏度  低":p.sensitivity==1?"灵敏度  中":"灵敏度  高",Speed);
    }else if(page==Pause){
        title("已暂停");card(0,"继续游戏",Resume);
        if(!maze.touch)card(1,"重校姿势",Rezero);
        card(2,"重新开始",NewGame);card(3,"切换并重来",Mode,maze.touch?"改为体感":"改为触控");card(4,"关卡列表",Levels);
    }else{
        txt(85,29,White,20,"第 %02d 关",maze.level+1);txt(229,29,White,24,"%02d:%02d",maze.elapsed/60000,maze.elapsed/1000%60);
        if(maze.level>=4)txt(335,29,Gold,20,"%d/3",__builtin_popcount(unsigned(maze.collected)));
        btn(384,4,84,50,"暂停",Stop);
        int size=maze.cell,n=maze.n,L=Maze::left,T=Maze::top;
        rect(L,T,n*size,n*size,paper?Card:0x102333);
        for(int i=0;i<n*n;i++){
            int x=L+(i%n)*size,y=T+(i/n)*size,w=maze.walls[i];
            if(w&1)rect(x-2,y-2,size+4,5,0x537991);
            if(w&8)rect(x-2,y-2,5,size+4,0x537991);
        }
        rect(L+n*size-2,T-2,5,n*size+5,0x537991);rect(L-2,T+n*size-2,n*size+5,5,0x537991);
        auto mark=[&](int i,int r,Color c){if(i>=0)dot(L+maze.cx(i),T+maze.cy(i),r,c);};
        for(int i=0;i<3;i++)if(maze.star[i]>=0&&!(maze.collected&(1<<i))){
            int x=L+maze.cx(maze.star[i]),y=T+maze.cy(maze.star[i]);
            for(int j=0;j<5;j++)line(x,y,x+9*std::sin(j*1.25664),y-9*std::cos(j*1.25664),Gold,1);
            dot(x,y,4,Gold);
        }
        for(int i:maze.trap){mark(i,11,Coral);mark(i,8,Ink);}
        mark(maze.check,9,maze.respawn?accent:Blue);mark(n*n-1,13,Gold);mark(n*n-1,8,Ink);mark(n*n-1,4,Gold);
        if(!skipMarble){dot(L+maze.x,T+maze.y,maze.r,accent);dot(L+maze.x-3,T+maze.y-3,3,Milk);}
        if(maze.state!=Maze::Playing){
            rect(54,154,372,190,Ink,27);
            if(maze.state==Maze::Won){
                txt(240,194,Gold,30,"通关  %d.%d 秒",maze.elapsed/1000,maze.elapsed/100%10);
                btn(83,248,146,62,"重来",NewGame);btn(246,248,153,62,maze.level==11?"选关":"下一关",maze.level==11?int(Levels):int(LevelID)+maze.level+1,accent);
            }else{
                txt(240,199,White,24,"%s",maze.touch?"拖动屏幕控制方向":"接近平放，稳住 1 秒");
                if(maze.state==Maze::Calibrating)txt(240,277,accent,24,"校准中  %d%%",maze.samples);
                else btn(125,247,230,62,maze.touch?"开始":"校准并开始",Go,accent);
            }
        }
    }
}
void OS::render(bool skipMarble){
    bool landscape=(page==Home&&p.theme==1)||(page==Preview&&previewTheme==1);
    setPaper(landscape||page==Tank?Black:p.wall==Wallpaper&&!hw.wallpaper?Ivory:p.wall);
    accent=palette[p.tint];script=p.themeFont==0;slim=p.themeFont==1;lastFrame=now;dirty=false;
    const bool clockFace=(page==Home&&p.theme==0)||(page==Preview&&previewTheme==0);
    const char *mat=page==Menu?(p.iconStyle?matCircles:matGrid):clockFace?matClock:
                    page==Computer?matDashboard:matPlain;
    if(landscape){
        material=nullptr;finish=nullptr;texts=buttons=0;
    }else if((page==Home||page==Preview)&&p.wall==Wallpaper&&hw.wallpaper){
        material=nullptr;finish=nullptr;texts=buttons=0;
        std::copy_n(hw.wallpaper,480*480,buf);
    }else startGlass(paper?mat:nullptr,paper?finishes[paper-papers]:nullptr);
    if(material&&(page==Preferences||page==Themes||page==Frame||page==Services||
       page==Park||page==Sound||page==Recent||page==Pause||page==History))
        frost(17,64,446,379,38,14);
    rememberFrame();
    if(page==Home)home(p.theme);
    else if(page==Preview){
        home(previewTheme);buttons=0;
        int n=0;for(int i=0;i<texts;i++)if(captions[i].y<377)captions[n++]=captions[i];
        texts=n;pairButtons("使用表盘",Save,"返回",Back);
    }
    else if(page==Menu){
        for(int i=0;i<9;i++)icons(i,80+160*(i%3),64+144*(i/3));
        for(int i=0;i<3;i++)rect(218+19*i-(pg==i?3:0),447,pg==i?12:6,6,pg==i?accent:Muted,3);
    }else if(page==Recent){
        title("最近使用");if(!recent[0])txt(240,238,Soft,24,"还没有记录");
        for(int i=0;i<6&&recent[i];i++)card(i,names[recent[i]],recent[i]);
    }else if(page>=Park&&page<=Pause)gameScreen(skipMarble);
    else if(page==Focus||page==Calendar||page==Dates||page==Alarm||page==Edit||page==SetTime)timePage();
    else if(page==Computer)workScreen();
    else if(page==Weather||page==Market||page==News||page==Files||page==CardReader||page==Sound||page==Record)media();
    else widgets();
    if(page!=Menu||lock)rect(208,462,64,4,lock?Coral:Muted,2);
    if(message[0]){
        int y=alert?192:322;
        rect(20,y,440,62,Gold,20);
        int n=0;for(int i=0;i<texts;i++)if(std::abs(captions[i].y-y-31)>43)captions[n++]=captions[i];
        texts=n;txt(240,y+31,Ink,20,"%s",message);
    }
}
}
