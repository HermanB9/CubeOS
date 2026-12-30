#include "model.hpp"
namespace cube {
void OS::go(Page next){
    if(next<0||next>=PageCount)return;
    if(next==Quick){
        if(page==Quick)return;
        beforeQuick=page;page=Quick;motion={};wake();return;
    }
    if(next!=Computer&&next!=Quick)turn=0;
    if(hw.audio==5&&next!=Record){
        afterRecording=next;port.audio(0);notify("正在保存录音");return;
    }
    if(next==Home||next==Menu)selected=-1;
    if(next==Menu&&page==Home)pg=0;
    if(next==Pause&&page==Labyrinth&&maze.state==Maze::Playing)maze.state=Maze::Paused;
    if(next==Calendar){calY=std::clamp(year(),2000,2099);calM=month();calD=clock.tm_mday;}
    if(next==SetTime){clockEdit=clock;if(!validTime()){clockEdit.tm_year=126;clockEdit.tm_mon=0;clockEdit.tm_mday=1;}}
    if(next==Files){fileOffset=0;port.files(-1);}
    if(next==Levels)assist=maze.touch;
    if(next==Labyrinth){if(page!=Pause)maze.load(maze.level,assist);}
    if(next==Busy && busyBefore<0)busyEnd=0;
    if(next==Coin&&page!=Quick){chance.heads=chance.tails=0;chance.tossed=false;}
    if(next==Dice||next==Coin)chance.rolling=false;
    for(Page item:layout)if(next==item){
        int at=0;while(at<5&&recent[at]!=next)at++;
        for(;at>0;at--)recent[at]=recent[at-1];
        recent[0]=next;break;
    }
    if(next>=Music){
        if(hw.audio){slideshow=false;port.audio(0);notify("音频已停止，请再点一次");return;}
        page=Menu;port.startApp(next-Music);
    }else{
        prior=page;page=next;
    }
    motion={};tab=field=0;entered=now;wake();
}

void OS::sleepDisplay(){
    pauseMaze();
    motion={};asleep=true;dirty=true;
}

void OS::openQuick(){
    if(page==Labyrinth){if(maze.state==Maze::Won)go(Levels);else pauseMaze();}
    go(Quick);
}

void OS::key(KeyAction action){
    if(action==KeyAction::None)return;
    cancelTouch();
    if(action==KeyAction::Power){
        if(asleep)wake();else sleepDisplay();
        return;
    }
    if(asleep)return;
    wake();
    if(alert){
        alert=false;message[0]=0;
        if(hw.audio==7)port.audio(0);
        if(action==KeyAction::Back)return;
    }
    if(action==KeyAction::DefaultFace){
        p.theme=0;change();go(Home);
        // A tilted board should not immediately navigate away from recovery.
        candidate=-1;orientation=0;
    }else if(action==KeyAction::Home)go(Home);
    else if(action==KeyAction::Quick)openQuick();
    else if(action==KeyAction::Back)command(Back);
}

void OS::orient(Sample s,int64_t time){
    float x=s.x,y=s.y;
    if(touch.down||!wantsOrientation()||std::max(std::abs(x),std::abs(y))<.70f||
       std::abs(std::abs(x)-std::abs(y))<.28f||std::abs(s.z)>.68f){
        candidate=-1;return;
    }
    int side=std::abs(y)>std::abs(x)?(y>0?0:2):(x>0?3:1);
    if(side!=candidate){candidate=side;orientationAt=time;return;}
    if(side==orientation||time-orientationAt<450)return;
    orientation=side;
    if(!side){if(page!=Home)go(Home);return;}
    if(page!=Computer)go(Computer);
    turn=(4-side)%4;tab=side==3?3:side-1;wake();
}

// A contact owns exactly one navigation action, even if it reverses direction.
void OS::beginTouch(int x,int y,int64_t at){
    touch.x=x;touch.y=y;touch.travel=0;touch.down=true;touch.consumed=false;
    holdAt=at;idleSince=at;candidate=-1;
}
void OS::cancelTouch(){
    touch.down=false;touch.consumed=true;
    if(maze.touch)maze.ax=maze.ay=0;
}
bool OS::moveTouch(int x,int y,int64_t at){
    if(!touch.down||touch.consumed)return false;
    touch.travel=std::max({touch.travel,std::abs(x-touch.x),std::abs(y-touch.y)});
    if(fastSwipe(touch.x,touch.y,x,y,int(at-holdAt))){
        touch.consumed=true;
        return true;
    }
    drag(touch.x,touch.y,x,y);
    return false;
}
bool OS::endTouch(int x,int y,int64_t at){
    if(!touch.down)return false;
    touch.down=false;
    if(touch.consumed){touch.blockTapUntil=at+120;return false;}
    int dx=std::abs(x-touch.x),dy=std::abs(y-touch.y);
    bool tap=std::max(dx,dy)<=14;
    if(tap&&(touch.travel>14||holdAt<touch.blockTapUntil)){
        cancelTouch();
        if(page==Menu)dirty=true;
        return false;
    }
    int ms=int(at-holdAt);
    Page before=page;int theme=p.theme;
    swipe(touch.x,touch.y,x,y,ms);
    bool navigated=page!=before||p.theme!=theme;
    if(navigated)touch.blockTapUntil=at+120;
    return navigated;
}
static bool horizontal(Page page,int dx,int dy,int ms){
    int distance=std::abs(dx),vertical=std::abs(dy);
    if(page!=Home)return distance>50&&distance>vertical;
    // Short flicks need a clear horizontal direction. Slower drags still work.
    return distance>=(ms<600?30:42)&&distance*2>=vertical*3;
}

// Release is consumed by the caller after an early page change.
bool OS::fastSwipe(int x,int y,int u,int v,int ms){
    if(asleep||lock||alert||ms>=600||y>=445)return false;
    if(y<=32){
        if(v-y<56||page==Quick)return false;
        swipe(x,y,u,v,ms);return true;
    }
    if(page!=Menu&&page!=Home&&page!=Computer)return false;
    if(!horizontal(page,u-x,v-y,ms))return false;
    if(page!=Home&&(std::abs(u-x)<54||std::abs(u-x)<2*std::abs(v-y)))return false;
    swipe(x,y,u,v,ms);return true;
}
void OS::roll(){
    if(chance.play(page==Coin,now,[this](){return port.random32();})){
        wake();motion={};
    }
}
void OS::input(Sample s,float dt){
    if(!wantsImu())return;
    if(page==Labyrinth){maze.sensor(s,dt,p.sensitivity);return;}
    if(!chance.rolling&&motion.update(page==Dice?Move::Shake:Move::Toss,s,now))roll();
}
void OS::advance(int64_t millis,std::tm t){
    if(page==Home&&((clock.tm_min!=t.tm_min&&(!validTime()||p.theme==1||p.theme==2))||clock.tm_hour!=t.tm_hour||clock.tm_mday!=t.tm_mday||
                    clock.tm_mon!=t.tm_mon||clock.tm_year!=t.tm_year))dirty=true;
    int ms=int(std::clamp<int64_t>(millis-now,0,200));now=millis;clock=t;
    if(modified&&((now-lastSave>=1800&&now-idleSince>=500)||asleep)){
        modified=false;lastSave=now;
        Prefs saved=p;if(busyBefore>=0)saved.busy=busyBefore;port.save(saved);
    }
    if(afterRecording!=PageCount&&hw.audio!=5){
        Page dest=afterRecording;afterRecording=PageCount;go(dest);
    }
    if(hw.notice[0]){notify(hw.notice);hw.notice[0]=0;}
    if(message[0]&&now>=notifyEnd){message[0]=0;dirty=true;alert=false;}
    if(chance.rolling&&now>=chance.end){chance.rolling=false;dirty=true;}
    if(page==Labyrinth&&!lock&&!asleep){
        if(!hw.imu&&!maze.touch&&(maze.state==Maze::Playing||maze.state==Maze::Calibrating)){
            pauseMaze();notify("传感器离线，可换触控");
        }else if(maze.state==Maze::Playing){
            maze.step(ms,p.sensitivity);
            if(maze.state==Maze::Won){
                int &best=p.best[maze.touch][maze.level];
                if(!best||maze.elapsed<best)best=maze.elapsed;
                p.stars[maze.level]|=maze.collected;
                p.level=std::max(p.level,std::min(11,maze.level+1));change();
            }
        }
    }
    auto ring=[&](const char *s){
        pauseMaze();wake();notify(s,10000);alert=true;
        if(!p.silent && !hw.audio)port.audio(7);
    };
    if(validTime()){
        int today=dayNum(year(),month(),clock.tm_mday);
        if(p.focusDay!=today){p.focusDay=today;p.focusCount=0;change();}
        if(p.alarm&&alarmDay!=today&&minute()==p.alarmMinute){alarmDay=today;ring("闹钟时间到了");}
        if(remindDay!=today&&minute()>=480){
            remindDay=today;
            for(int i=0;i<5;i++)if(p.dates[i].on&&p.dates[i].distance(year(),month(),clock.tm_mday)==0){
                char str[64];snprintf(str,sizeof(str),"今天是%s日",eventNames[i]);ring(str);break;
            }
        }
    }
    if(focus.done(now)){
        focus.stop();
        if(busyBefore>=0&&!busyEnd){p.busy=busyBefore;busyBefore=-1;}
        if(!resting){
            p.focusCount++;change();resting=true;focus.start(now,p.rest*60);ring("专注完成，休息一下");
        }else{resting=false;ring("休息完成");}
    }
    if(countdown.done(now)){countdown.stop();ring("倒计时结束");}
    if(busyEnd&&now>=busyEnd){p.busy=busyBefore<0?0:busyBefore;busyBefore=-1;busyEnd=0;change();}
    if(soundEnd&&now>=soundEnd){if(hw.audio>=1&&hw.audio<=4)port.audio(-1);soundEnd=0;subTimer=0;}
    bool demo=page==Tank||page==Pet||page==Busy||page==Computer||page==Focus||page==Labyrinth||page==Pause||page==Record||page==Sound;
    if(!touch.down&&!demo&&p.autoHome&&page!=Home&&now-idleSince>60000&&!lock&&!asleep)go(Home);
    const int delays[]={0,60,180,300};
    int seconds=delays[hw.charging?p.plugIdle:p.idle];
    if(!touch.down&&seconds&&now-idleSince>=seconds*1000LL&&!asleep&&page!=Labyrinth&&page!=Busy&&page!=Record&&page!=Computer&&page!=Focus)sleepDisplay();
    if(!touch.down&&page==Home&&p.idleShow&&now-idleSince>60000&&!asleep&&!lock&&!hw.audio){
        slideshow=p.idleShow==2;go(slideshow?Album:Tank);
    }
    int level=asleep?0:(p.night&&validTime()&&(clock.tm_hour>=22||clock.tm_hour<7)?std::min(p.bright,15):p.bright);
    if(level!=oldLight){oldLight=level;port.light(level);}
    // Dashboard animations and clocks update independently of navigation.
    if(page==Home||page==Focus||page==Pet){
        if(page==Home&&p.boot&&lastFrame<1000&&now>=1000)dirty=true;
        return;
    }
    if(touch.down&&page!=Labyrinth&&!chance.rolling)return;
    int interval=(page==Labyrinth||chance.rolling)?33:(page==Tank&&p.motion?125:1000);
    if(page==Alarm&&stopwatchAt)interval=120;
    if(page==Tank&&(p.tankStill||(hw.battery>=0&&hw.battery<20&&!hw.charging)))interval=500;
    if(page==Computer){
        if(tab==1&&live()&&p.motion&&hw.feed.state<=2&&now-lastFrame>=150)dirty=true;
        if(hw.feed.stamp&&lastFrame-hw.feed.stamp<10000&&!live())dirty=true;
        return;
    }
    if(page==Quick||page==CardReader||page==Edit||page==SetTime||page==Files||
       (page==Busy&&busyBefore<0)||(page==Record&&hw.audio!=5&&hw.audio!=6)||
       (page==Sound&&!soundEnd))return;
    if(page==Menu||page==Park||page==Preferences||page==Levels||page==History||
       page==Frame||page==Themes||page==Services||page==Calendar||page==Pause||
       (page==Coin&&!chance.rolling)||(page==Dice&&!chance.rolling))return;
    if(now-lastFrame>=interval)dirty=true;
}
void OS::drag(int x,int y,int u,int v){
    if(page==Labyrinth&&maze.touch&&maze.state==Maze::Playing){
        maze.ax=std::clamp((u-x)/85.f,-1.f,1.f);
        maze.ay=std::clamp((v-y)/85.f,-1.f,1.f);
    }
}
void OS::swipe(int x,int y,int u,int v,int ms){
    bool dark=asleep;idleSince=now;
    if(dark){wake();return;}
    if(page!=Home)dirty=true;
    if(alert){dirty=true;alert=false;message[0]=0;if(hw.audio==7)port.audio(0);return;}
    if(lock){dirty=true;if(ms>=1000)lock=false;else notify("长按一秒解锁");return;}
    int dx=u-x,dy=v-y;
    if(maze.touch)maze.ax=maze.ay=0;
    if(y>=445&&dy<-43){
        if(page==Labyrinth){command(Back);return;}
        if(ms>680){go(Recent);return;}
        if(page==Home)go(Menu);else command(Back);return;
    }
    if(y<=32&&dy>50&&page!=Quick){
        openQuick();
        return;
    }
    if(page==Coin&&dy<-55){roll();return;}
    if(horizontal(page,dx,dy,ms)){
        int step=dx<0?1:-1;
        if(page==Menu)pg=(pg+step+3)%3;
        else if(page==Computer)tab=(tab+step+4)%4;
        else if(page==Home){p.theme=(p.theme+step+5)%5;change();}
        else command(step==1?Next:Prev);
        return;
    }
    if(std::abs(dy)>14||std::abs(dx)>14)return;
    int act=find(x,y);
    if(ms>=600&&page==Home){go(Themes);return;}
    if(ms>=600&&page==Menu&&act>=Cell&&act<Cell+9){
        selected=p.slot(pg*9+act-Cell);notify("点另一项交换位置");return;
    }
    if(page==Home&&(!act||ms>350||act!=find(u,v)))return;
    if(page==Tank&&act==0&&now-feedAt>900){feedAt=now;foodX=u;foodY=v;return;}
    command(act,x,y);
}

void OS::command(int id,int x,int){
    dirty=true;idleSince=now;
    if(!id)return;
    if(id<PageCount){go(Page(id));return;}
    if(id>=WorkTab&&id<WorkTab+4){tab=id-WorkTab;return;}
    if(id==NextSource){
        for(int n=1;n<=5;n++){
            int i=(hw.source+n)%5;
            if(!(hw.sourceMask&(1<<i)))continue;
            if(i!=hw.source){
                hw.source=i;hw.feed.stamp=0;hw.feed.seq=0;
                std::fill_n(hw.feed.chart,30,-1);
            }
            break;
        }
        return;
    }
    if(id==Orientation){autoTurn=!autoTurn;candidate=-1;notify(autoTurn?"四面切换已开启":"方向已锁定");return;}
    if(id>=DeckKey&&id<DeckKey+9){
        int slot=id-DeckKey;
        if(hw.source)notify("快捷键仅限局域网");
        else if(!live()||!hw.feed.keys[slot])notify("请在 Studio 启用快捷键");
        else if(!port.shortcut(slot,hw.feed.seq))notify("请稍后重试");
        else notify("已发送",650);
        return;
    }
    if(id>=Cell&&id<Cell+9){
        int at=p.slot(pg*9+id-Cell);if(at<0)return;
        if(selected>=0){std::swap(p.order[at],p.order[selected]);selected=-1;change();}
        else go(Page(p.order[at]));
        return;
    }
    if(id>=LevelID&&id<LevelID+12){
        if(id-LevelID>p.level){notify("请先完成上一关");return;}
        maze.level=id-LevelID;go(Labyrinth);return;
    }
    if(id>=SetCount&&id<SetCount+6){
        if(!chance.rolling)chance.dice.count=id-SetCount+1;
        return;
    }
    if(id>=SetMode&&id<SetMode+4){
        p.busy=id-SetMode;busyEnd=0;busyBefore=-1;change();go(Busy);return;
    }
    if(id>=SetTune&&id<SetTune+4){
        int a=id-SetTune+1;port.audio(hw.audio==a?0:a);return;
    }
    if(id>=SetDate&&id<SetDate+5){
        editId=id-SetDate;edit=p.dates[editId];go(Edit);return;
    }
    if(id>=Entry&&id<Entry+8){port.files(id-Entry);return;}
    if(id>=Choice&&id<Choice+7){
        if(page==Services&&id<Choice+5){p.hidden^=1<<(id-Choice);change();}
        else if(page==Themes&&id<Choice+5){previewTheme=id-Choice;go(Preview);}
        else if(page==Dates){p.job.mask^=1<<(id-Choice);if(!p.job.mask)p.job.mask=1<<(id-Choice);change();}
        return;
    }
    int add=id==Prev||id==Less||id==DateMinus?-1:1;
    auto cycle=[](int v,int d,int max){return ((v+d)%max+max)%max;};
    switch(id){
    case Back:
        if(page==Preview){go(Themes);break;}
        if(page==Frame||page==Services){go(Preferences);break;}
        if(page==Quick){
            if(beforeQuick>=Music)go(beforeQuick);
            else{page=beforeQuick;motion={};wake();}
            break;
        }
        if(page==Menu||page==Recent||page==Home){go(Home);break;}
        if(page==Pause){go(Levels);break;}
        if(page==Labyrinth){if(maze.state==Maze::Won||maze.state==Maze::Waiting)go(Levels);else pauseMaze();break;}
        if(page==Edit){go(Dates);tab=1;break;}
        if(page==SetTime){go(Preferences);break;}
        if(page==History){go(Dice);break;}
        if(page==Levels||page==Coin||page==Dice){go(Park);break;}
        go(Menu);break;
    case Go:
        if(page==Dice||page==Coin)roll();
        else if(page==Labyrinth){
            if(!maze.touch&&!hw.imu){notify("请选择触控模式");break;}
            if(maze.touch)maze.state=Maze::Playing;else maze.calibrate();
        }else if(page==Focus){
            if(!focus.active()){resting=false;focus.start(now,p.minutes*60);}
            else focus.toggle(now);
        }else if(page==Alarm){
            if(tab==0){p.alarm=!p.alarm;change();}
            if(tab==1){if(countdown.active())countdown.toggle(now);else countdown.start(now,duration?duration:300);}
            if(tab==2){if(stopwatchAt){stopwatchAccum+=now-stopwatchAt;stopwatchAt=0;}else stopwatchAt=now;}
        }else if(page==Busy){
            if(busyBefore<0)busyBefore=p.busy;
            p.busy=1;busyEnd=focus.active()?0:now+1800000;
        }
        break;
    case Reset:
        if(page==Coin&&!chance.rolling){chance.heads=chance.tails=0;chance.tossed=false;}
        else if(page==History)chance.used=0;
        else if(page==Focus){
            focus.stop();resting=false;
            if(busyBefore>=0&&!busyEnd){p.busy=busyBefore;busyBefore=-1;}
        }else if(page==Alarm){
            if(tab==2)stopwatchAt=stopwatchAccum=0;
            else if(tab==1)countdown.stop();
        }else if(page==Themes){p.theme=p.tint=p.wall=p.iconStyle=p.themeFont=0;p.motion=true;p.boot=1;change();}
        else if(page==Computer){port.unpair();}
        break;
    case Mode:
        if(page==Coin)coinStyle^=1;
        if(page==Levels)assist=!assist;
        if(page==Pause){assist=!maze.touch;maze.load(maze.level,assist);go(Labyrinth);}
        if(page==Edit)edit.annual=!edit.annual;
        if(page==Alarm||page==Dates||page==Market)tab=(tab+1)%3;
        if(page==Preferences||page==Themes)tab^=1;
        break;
    case Prev:case Next:case Less:case More:
        if(page==Calendar){
            calM+=add;if(calM==13){calY++;calM=1;}else if(!calM){calY--;calM=12;}
            calY=std::clamp(calY,2000,2099);calD=std::min(calD,monthDays(calY,calM));
        }else if(page==Focus&&!focus.active()){
            if(field)p.rest=std::clamp(p.rest+add,1,30);
            else p.minutes=std::clamp(p.minutes+add,1,99);
            change();
        }else if(page==Alarm){
            if(tab==0){p.alarmMinute=cycle(p.alarmMinute,add*(field?1:60),1440);change();}
            if(tab==1&&!countdown.active())duration=std::clamp((duration?duration:300)+add*(field?10:60),10,5940);
        }else if(page==News)tab=cycle(tab,add,6);
        else if(page==Market)tab=cycle(tab,add,3);
        else if(page==Files)port.files(add>0?-3:-4);
        else if(page==Dates){tab=cycle(tab,add,3);field=0;}
        else if(page==SetTime||page==Edit){
            int yy=page==Edit?edit.year:clockEdit.tm_year+1900;
            int mm=page==Edit?edit.month:clockEdit.tm_mon+1;
            int dd=page==Edit?edit.day:clockEdit.tm_mday;
            if(field==0)yy=std::clamp(yy+add,2000,2099);
            if(field==1)mm=cycle(mm-1,add,12)+1;
            if(field==2)dd=cycle(dd-1,add,monthDays(yy,mm))+1;
            dd=std::min(dd,monthDays(yy,mm));
            if(page==Edit){edit.year=yy;edit.month=mm;edit.day=dd;}
            else{
                clockEdit.tm_year=yy-1900;clockEdit.tm_mon=mm-1;clockEdit.tm_mday=dd;
                if(field==3)clockEdit.tm_hour=cycle(clockEdit.tm_hour,add,24);
                if(field==4)clockEdit.tm_min=cycle(clockEdit.tm_min,add,60);
            }
        }
        break;
    case Save:
        if(page==Preview){p.theme=previewTheme;change();go(Home);break;}
        if(page==Edit){edit.on=true;p.dates[editId]=edit;change();go(Dates);tab=1;}
        else if(page==SetTime){clockEdit.tm_sec=0;port.setClock(clockEdit);go(Home);}
        break;
    case Hide:p.dates[editId].on=false;if(p.pinned==editId)p.pinned=-1;change();go(Dates);tab=1;break;
    case Pin:p.pinned=p.pinned==editId?-1:editId;edit.on=true;p.dates[editId]=edit;change();go(Dates);tab=1;break;
    case ToggleDay:if(p.job.toggle(dayNum(calY,calM,calD)))change();else notify("已设置 32 个调休日");break;
    case FrameInterval:p.slide=(p.slide+1)%4;change();break;
    case FrameShuffle:p.shuffle=!p.shuffle;change();break;
    case FrameFill:p.fill=!p.fill;change();break;
    case FrameFolder:p.folder=(p.folder+1)%3;change();break;
    case FrameClock:p.overlay=!p.overlay;change();break;
    case FrameStart:slideshow=true;go(Album);break;
    case TankClock:p.tankClock=!p.tankClock;change();break;
    case TankMotion:p.tankStill=!p.tankStill;change();break;
    case Seconds:p.seconds=!p.seconds;change();break;
    case Change:field=(field+1)%(page==SetTime?5:page==Edit?3:2);break;
    case WorkTime:p.job.from=cycle(p.job.from,30,1440);change();break;
    case WorkWeek:p.job.to=cycle(p.job.to,30,1440);change();break;
    case WorkPause:p.job.lunch=cycle(p.job.lunch,30,1440);change();break;
    case Wave:p.job.rest=cycle(p.job.rest,30,151);if(p.job.rest%30)p.job.rest=0;change();break;
    case Rezero:go(Labyrinth);maze.calibrate();break;
    case Resume:
        go(Labyrinth);
        if(maze.state==Maze::Paused)maze.state=Maze::Playing;
        else if(maze.state==Maze::Calibrating)maze.calibrate();
        maze.ax=maze.ay=0;break;
    case NewGame:maze.load(maze.level,maze.touch);go(Labyrinth);break;
    case Stop:pauseMaze();break;
    case Speed:p.sensitivity=(p.sensitivity+1)%3;change();break;
    case PetFeed:p.fed++;change();notify("吃饱了！");break;
    case PetPlay:p.plays++;p.asleep=false;change();feedAt=now;break;
    case PetSleep:p.asleep=!p.asleep;change();break;
    case RecordToggle:port.audio(hw.audio==5?0:5);break;
    case PauseSound:port.audio(hw.audio==6?0:6);break;
    case SoundTimer:
        subTimer=(subTimer+1)%4;soundEnd=subTimer?now+subTimer*900000:0;break;
    case USB:if(hw.audio)notify("请先停止录音或播放");else port.reader();break;
    case Main:port.files(-2);break;
    case Brightness:p.bright=std::clamp((x-35)*100/410,5,100);change();break;
    case Volume:p.volume=std::clamp((x-35)*100/410,0,100);port.volume(p.silent?0:p.volume);change();break;
    case Internet:port.wifi(!hw.wifiOn);break;
    case Quiet:p.silent=!p.silent;port.volume(p.silent?0:p.volume);change();break;
    case Lock:go(Home);lock=true;notify("长按一秒解锁");break;
    case Sleep:sleepDisplay();break;
    case Standby:p.idle=(p.idle+1)%4;change();break;
    case PlugIdle:p.plugIdle=(p.plugIdle+1)%4;change();break;
    case Dark:p.night=!p.night;change();break;
    case Cycle:p.motion=!p.motion;change();break;
    case Watch:p.idleShow=(p.idleShow+1)%3;change();break;
    case Accent:p.tint=(p.tint+1)%5;change();break;
    case ThemeIcon:p.iconStyle^=1;change();break;
    case ThemeFont:p.themeFont=(p.themeFont+1)%3;change();break;
    case ThemeWall:
        p.wall=nextBackground[p.wall];
        if(p.wall==Wallpaper&&!hw.wallpaper)p.wall=Ivory;
        change();break;
    case ThemeBoot:p.boot^=1;change();break;
    default:if(page==Calendar&&id>=400&&id<=431)calD=id-400;break;
    }
}
}
