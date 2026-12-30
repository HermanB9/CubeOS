#pragma once
#include <ctime>
#include "paint.hpp"
#include "buttons.hpp"
#include "lunar.hpp"
namespace cube {
enum Page {
 Home, Menu, Quick, Recent, Park, Dice, History, Coin, Levels, Labyrinth, Pause,
 Focus, Weather, Calendar, Tank, Pet, Computer, Busy, Preferences, Dates, Alarm,
 Sound, Record, Market, News, Files, CardReader, Themes, Edit, SetTime, Break,
 Frame, Preview, Services, Music, Album, Video, Reader, Motion, Spectrum, Draw, Pomodoro, Calculator, Keys, Chat, Settings,
 PageCount
};
constexpr const char *names[]={
 "表盘","应用","快捷面板","最近使用","体感乐园","摇骰子","最近十局","抛硬币","重力迷宫","重力迷宫","已暂停",
 "专注","天气","日历","鱼缸","桌宠","电脑","忙碌","设置","倒计时","闹钟",
 "环境音","录音","行情","科技新闻","文件","读卡器","主题","编辑日期","设置时间","休息",
 "电子相框","预览","在线入口","音乐","相册","视频","阅读","传感器","频谱","画板","番茄钟","计算器","按键","小智","系统设置"
};
static_assert(sizeof(names)/sizeof(*names)==PageCount);
constexpr Page layout[27]={Focus,Weather,Calendar,Park,Tank,Pet,Computer,Busy,Preferences,
 Dates,Alarm,Calculator,Sound,Album,Video,Music,Record,Reader,
 Market,News,Chat,Draw,Spectrum,Motion,Files,CardReader,Themes};
constexpr const char *days[]={"周日","周一","周二","周三","周四","周五","周六"};
constexpr Page services[]={Weather,Computer,Market,News,Chat};
constexpr const char *themes[]={"极简时刻","像素田园","四季花环","秒刻","桌宠时钟"};
constexpr const char *states[]={"空闲","忙碌","勿扰","摸鱼"};
constexpr const char *eventNames[]={"生日","考试","毕业","纪念日","自定义"};
constexpr const char *sounds[]={"白噪声","雨声","海浪","森林"};
constexpr Color palette[]={Orange,Blue,Mint,Lilac,Gold};
inline int monthDays(int y,int m){
    constexpr int len[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return len[m-1]+(m==2&&y%4==0&&(y%100!=0||y%400==0));
}
inline int dayNum(int y,int m,int d){
    int v=(y-1)*365+(y-1)/4-(y-1)/100+(y-1)/400+d;
    for(int i=1;i<m;i++)v+=monthDays(y,i);
    return v;
}
inline void lunar(char *dst,size_t len,int year,int month,int day){
    int d=dayNum(year,month,day);
    if(year>=2000&&year<=2099&&d-dayNum(year,1,1)<lunarYears[year-2000].offset)--year;
    if(year<2000||year>2099){*dst=0;return;}
    auto cfg=lunarYears[year-2000];int i=1;
    d-=dayNum(year,1,1)+cfg.offset;
    while(i<=13){int n=29+((cfg.lengths>>(i-1))&1);if(d<n)break;d-=n;i++;}
    snprintf(dst,len,"农历 %s%d 月 %d 日",cfg.leap==i?"闰":"",i-(cfg.leap&&i>=cfg.leap),d+1);
}

struct Date {
    int year=2027,month=1,day=1;
    bool annual=false,on=false;
    int distance(int y,int m,int d)const{
        int now=dayNum(y,m,d);
        if(!annual)return dayNum(year,month,day)-now;
        for(int a=y;a<=y+8;a++)if(day<=monthDays(a,month)&&dayNum(a,month,day)>=now)return dayNum(a,month,day)-now;
        return -1;
    }
};
struct Work {
    int from=540,to=1080,lunch=720,rest=60,mask=62;
    struct Progress {int done,total,remain,next;bool working;};
    // Positive dates are extra work days, negative dates are holidays.
    int exceptions[32]{};
    bool works(int weekday,int day)const{
        if(day>0)for(int d:exceptions)if(std::abs(d)==day)return d>0;
        return (mask&(1<<weekday))!=0;
    }
    bool toggle(int day){
        int slot=-1;
        for(int i=0;i<32;i++){
            if(std::abs(exceptions[i])==day){exceptions[i]=exceptions[i]>0?-day:0;return true;}
            if(exceptions[i]==0)slot=i;
        }
        if(slot<0)return false;
        exceptions[slot]=day;return true;
    }
    Progress status(int weekday,int min,int today=0)const{
        int duration=(to-from+1440)%1440;if(!duration)duration=1440;
        int passed=(min-from+1440)%1440;
        int startDay=(weekday+7-(min<from))%7;
        int gap=(lunch-from+1440)%1440;
        int pause=std::min(rest,std::max(0,duration-gap-1));
        bool active=works(startDay,today-(min<from))&&passed<duration;
        int next=0;
        for(int i=0;i<=231;i++)if(i*1440+from>min&&works((weekday+i)%7,today+i)){next=i*1440+from-min;break;}
        return {passed-std::clamp(passed-gap,0,pause),duration-pause,duration-passed,next,active};
    }
};
struct Prefs {
    int theme=0,tint=0,bright=65,volume=40,sensitivity=1,idle=1;
    bool silent=false,night=true,motion=true,locked=false;
    int minutes=25,rest=5,alarmMinute=420,busy=0;
    bool alarm=false;
    int level=0,best[2][12]{},stars[12]{},fed=0,plays=0,focusDay=0,focusCount=0;
    bool asleep=false;
    Date dates[5];
    Work job;
    int order[27]={};
    int idleShow=0,plugIdle=0,autoHome=1,themeFont=0,iconStyle=0,boot=1,wall=0;
    int pinned=-1,slide=0,folder=0;
    int hidden=0;
    bool visible(int id)const{
        for(int i=0;i<5;i++)if(services[i]==id)return !(hidden&(1<<i));
        return true;
    }
    int slot(int n)const{
        for(int i=0;i<27;i++)if(visible(order[i])&&n--==0)return i;
        return -1;
    }
    bool shuffle=false,overlay=true,fill=false,tankClock=true,tankStill=false,seconds=true;
    Prefs(){for(int i=0;i<27;i++)order[i]=layout[i];}
    bool valid()const{
        if(wall<0||wall>=BackgroundCount)return false;
        if(theme<0||theme>=5||tint<0||tint>=5||level<0||level>11||busy<0||busy>3||!job.mask||idle<0||idle>3||plugIdle<0||plugIdle>3)return false;
        if(slide<0||slide>3||folder<0||folder>2||pinned< -1||pinned>=5||sensitivity<0||sensitivity>2)return false;
        bool seen[PageCount]{};
        for(int i:order){
            if(std::find(layout,layout+27,i)==layout+27||seen[i])return false;
            seen[i]=true;
        }
        for(auto d:dates)if(d.month<1||d.month>12||d.day<1||d.day>monthDays(d.year,d.month))return false;
        return true;
    }
};
struct Timer {
    int64_t end=0,left=0,total=0;
    void start(int64_t now,int seconds){total=seconds*1000LL;end=now+total;left=0;}
    void stop(){*this={};}
    int seconds(int64_t now)const{return int((std::max<int64_t>(0,end?end-now:left)+999)/1000);}
    void toggle(int64_t now){if(end){left=std::max<int64_t>(1,end-now);end=0;}else if(left){end=now+left;left=0;}}
    bool active()const{return end||left;}
    bool done(int64_t now)const{return end&&now>=end;}
};

struct Telemetry {
    int vram=-1,total=-1,watts=-1,fan=-1,rx=-1,tx=-1,readKB=-1,writeKB=-1;
    int fps=-1,low=-1,minutes=-1,rtt=-1;
    int state=0,remote=0,jobGpu=-1,jobTemp=-1,jobMem=-1,jobTotal=-1;
    int keys[9]{};
    unsigned seq=0;
};
struct Feed : Telemetry {
    int cpu=-1,gpu=-1,mem=-1,tcpu=-1,tgpu=-1;
    int64_t stamp=0;
    int chart[30]{};
    char weather[4][76]{},air[60]{},updated[32]{},news[6][192]{},stock[3][76]{};
    float bars[3][16][4]{};
    int barCount[3]{};
    char weatherTime[32]{};
    int64_t dataStamp=0,weatherStamp=0;
};
struct Device {
    int battery=-1,volume=-1,audio=0; // 0 idle, 1..4 sound, 5 recording, 6 preview, 7 alarm
    bool online=false,wifiOn=false,charging=false,imu=false,sd=false,paired=false,configured=false;
    int source=0,sourceMask=0,cloudStatus=0;
    int64_t audioStart=0,freeMB=0,cardMB=0;
    char files[8][80]{},path[128]="/sdcard",notice[80]{};
    int entries=0;
    Feed feed;
    const uint16_t *wallpaper=nullptr;
};
struct Port {
    virtual uint32_t random32()=0;
    virtual void save(const Prefs&)=0;
    virtual void startApp(int)=0;
    virtual void light(int)=0;
    virtual void volume(int)=0;
    virtual void wifi(bool)=0;
    virtual void setClock(std::tm)=0;
    virtual void audio(int)=0;
    virtual void files(int)=0;
    virtual void reader()=0;
    virtual void unpair()=0;
    virtual bool shortcut(int,unsigned){return false;}
    virtual ~Port()=default;
};
enum Command {
 Back=100,Main,Prev,Next,Go,Alt,Extra,Less,More,Reset,Mode,Rezero,Resume,NewGame,
 Lock,Dark,Quiet,Brightness,Volume,Internet,Sleep,Cycle,Accent,Save,DateMinus,DatePlus,Hide,
 Speed,RecordToggle,Stop,Clock,Wave,USB,Change,Swap,Scroll,Standby,Alert,PetFeed,PetPlay,PetSleep,
 SoundTimer,TimerMode,QuickBusy,WorkWeek,PauseSound,DayMode,AlarmTime,ThemeFont,ThemeIcon,ThemeBoot,ThemeWall,
 PlugIdle,WorkPause,GoEdit,WorkTime,AlarmOn,StartTimer,SmallTime,TimeLeft,Pair,GoTimer,Watch,CancelTimer,
 ToggleDay,Pin,FrameInterval,FrameShuffle,FrameFill,FrameFolder,FrameClock,FrameStart,TankClock,TankMotion,Seconds,
 LevelID=200,SetCount=220,SetMode=230,SetDate=240,SetTune=250,Cell=270,Entry=290,Choice=310,
 WorkTab=330,DeckKey=340,Orientation=350,NextSource
};
struct Damage {
    struct Area { int x,y,w,h; } areas[12];
    int count=0;
    bool labels=false;
    void add(int x,int y,int w,int h){
        if(count<12)areas[count++]={x,y,w,h};
        else areas[0]={0,0,480,480};
    }
};
struct OS:Paint {
    // State of the last frame on the display, kept separate from the current input.
    struct {
        int second=0,minute=0,battery=-1,infoTexts=0,infoButtons=0;
        bool header=false;
        bool online=false,charging=false;
    } shown;
    bool patchFrame(Damage &changes);
    void rememberFrame();
    void restoreFace(int x,int y,int w,int h);
    void homeInfo(int theme);
    void minimalTime();
    void focusCat();
    void meadow(bool day);
    void cloudAt(int j,int tick);
    void petCat();

    Port &port;
    Prefs p{};
    Device hw{};
    Maze maze; Gesture motion; Chance chance;
    Page page=Home,prior=Home,beforeQuick=Home,recent[6]{};
    Page afterRecording=PageCount;
    int pg=0,selected=-1,duration=0,calY=0,calM=0,calD=0,field=0,tab=0,
        editId=0,busyBefore=-1,alarmDay=-1,remindDay=-1,subTimer=0,
        fileOffset=0,scene=0,coinStyle=0,foodX=200,foodY=180,oldLight=-1;
    int64_t now=0,entered=0,idleSince=0,lastFrame=-1000,notifyEnd=0,lastSave=-5000,
        feedAt=-10000,busyEnd=0,soundEnd=0,stopwatchAt=0,stopwatchAccum=0,holdAt=0;
    bool dirty=true,modified=false,asleep=false,assist=false,resting=false,lock=false,alert=false,slideshow=false;
    int previewTheme=0;
    int orientation=-1,candidate=-1;
    int64_t orientationAt=0;
    bool autoTurn=true;
    bool wantsOrientation()const{return autoTurn&&!alert&&!lock&&!asleep&&(page==Home||page==Computer);}
    void orient(Sample s,int64_t time);
    struct Touch {
        int x=0,y=0,travel=0;
        bool down=false,consumed=false;
        int64_t blockTapUntil=0;
    } touch;
    void beginTouch(int x,int y,int64_t at);
    bool moveTouch(int x,int y,int64_t at);
    bool endTouch(int x,int y,int64_t at);
    void cancelTouch();
    bool fastSwipe(int x,int y,int u,int v,int ms);
    void workScreen();
    void jobCat();
    void jobReadings();
    void gpuReadings(bool job,int y);
    int readingsAt=0;
    bool live()const{return hw.feed.stamp>0&&now-hw.feed.stamp<10000;}
    char message[96]{};
    Timer focus, countdown;
    Date edit;std::tm clock{},clockEdit{};
    int year()const{return clock.tm_year+1900;}
    int month()const{return clock.tm_mon+1;}
    int minute()const{return clock.tm_hour*60+clock.tm_min;}
    bool validTime()const{return year()>=2020&&year()<=2099;}
    bool game()const{return page==Dice||page==Coin||page==Labyrinth;}
    bool wantsImu()const{return game()&&!asleep&&!lock&&!(page==Labyrinth&&(maze.touch||maze.state==Maze::Won));}
    OS(Port &backend):port(backend){}
    void change(){modified=dirty=true;}
    void notify(const char *s,int forMs=2200){snprintf(message,sizeof(message),"%s",s);notifyEnd=now+forMs;dirty=true;}
    void go(Page next);
    void key(KeyAction action);
    void sleepDisplay();
    void openQuick();
    void command(int id,int x=0,int y=0);
    void swipe(int x,int y,int u,int v,int ms);
    void drag(int x,int y,int u,int v);
    void input(Sample s,float dt);
    void advance(int64_t millis,std::tm t);
    void render(bool skipMarble=false);
    void home(int theme);
    void gameScreen(bool skipMarble);
    void widgets();
    void timePage();
    void media();
    void title(const char *s,int action=Back);
    void bar(int y,int done,int total);
    void pairButtons(const char *s,int a,const char *t,int b);
    void card(int row,const char *name,int cmd,const char *value="");
    void icons(int index,int x,int y,bool highlight=false);
    bool pressLens(int x,int y,int u,int v,int &cx,int &cy);
    void roll();
    void wake(){idleSince=now;asleep=false;dirty=true;}
    void pauseMaze(){if(page==Labyrinth && maze.state!=Maze::Won)go(Pause);}
};
}
