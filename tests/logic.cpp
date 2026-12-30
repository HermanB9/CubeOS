#include "model.hpp"
#include "cloud_frame.hpp"
#include <cassert>
#include <chrono>
#include <vector>
#include <random>
#include <array>
using namespace cube;
struct Fake:Port {
    std::mt19937 rng{17};
    int saves=0,app=-1,sound=0;
    uint32_t random32() override {return rng();}
    void save(const Prefs&) override {saves++;}
    void startApp(int id) override {app=id;}
    void light(int) override {}
    void volume(int) override {}
    void wifi(bool) override {}
    void setClock(std::tm) override {}
    void audio(int s) override {sound=s;}
    void files(int) override {}
    void reader() override {}
    void unpair() override {}
};
void test_maze(){
    for(int i=0;i<12;i++){
        Maze m;m.load(i);
        const int size=m.n*m.n;
        assert(m.clear(m.x,m.y));
        std::vector<int> cells{0};
        int from[121]={};from[0]=-1;
        for(size_t j=0;j<cells.size();j++){
            int a=cells[j];
            for(int d=0;d<4;d++)if(!(m.walls[a]&(1<<d))){
                int b=a+m.dx[d]+m.dy[d]*m.n;
                assert(b>=0&&b<size);
                assert(!(m.walls[b]&(1<<((d+2)%4))));
                for(int n=0;n<=m.cell;n++)assert(m.clear(m.cx(a)+n*m.dx[d],m.cy(a)+n*m.dy[d]));
                if(b!=from[a]){from[b]=a;cells.push_back(b);}
            }
        }
        assert(int(cells.size())==size);
        for(int k=size-1;k>=0;k=from[k])assert(k!=m.trap[0]&&k!=m.trap[1]);
        if(i>=8)assert(m.check>=1&&m.trap[0]>=0);
        m.calibrate();
        for(int n=0;n<100;n++)m.sensor({0,0,1,0,0,0},.01,1);
        assert(m.state==Maze::Playing);
        float old=m.x;
        for(int n=0;n<1000;n++)m.step(10,1);
        assert(m.x==old);
        for(int n=0;n<10000;n++){
            m.ax=std::cos(n*.013f);m.ay=std::sin(n*.025f);m.step(33,2);
            assert(m.clear(m.x,m.y));
        }
        m.state=Maze::Paused;int elapsed=m.elapsed;m.step(50,1);assert(m.elapsed==elapsed);
        m.x=m.cx(size-1);m.y=m.cy(size-1);m.vx=m.vy=m.ax=m.ay=0;m.dwell=0;m.state=Maze::Playing;
        m.step(20,0);assert(m.state==Maze::Playing);
        m.step(100,0);m.step(100,0);assert(m.state==Maze::Won);
    }
}
static void test_keys(){
    Buttons keys;
    std::vector<KeyAction> events;
    int64_t ms=0;
    auto sample=[&](int duration,bool io=false,bool power=false){
        for(int i=0;i<duration;i+=10,ms+=10){
            auto e=keys.poll(ms,io,power);
            if(e!=KeyAction::None)events.push_back(e);
        }
    };
    auto expect=[&](KeyAction e){
        assert(events.size()==1&&events.front()==e);
        events.clear();
    };
    sample(1000,true,true);sample(500);assert(events.empty());
    sample(20,true);sample(400);sample(20,false,true);sample(400);assert(events.empty());
    sample(90,true);sample(10);sample(10,true);sample(280);assert(events.empty());
    sample(60);expect(KeyAction::Back);
    sample(90,true);sample(290);sample(90,true);sample(500);expect(KeyAction::Home);
    sample(60,true);sample(70);sample(90,true);sample(80);sample(70,true);sample(400);
    assert((events==std::vector<KeyAction>{KeyAction::Home,KeyAction::DefaultFace}));events.clear();
    sample(90,true);sample(350);sample(90,true);sample(350);
    assert((events==std::vector<KeyAction>{KeyAction::Back,KeyAction::Back}));events.clear();
    sample(690,true);assert(events.empty());sample(60,true);expect(KeyAction::Quick);
    sample(1300,true);sample(500);assert(events.empty());
    sample(90,true);sample(80);sample(1000,true);sample(500);expect(KeyAction::Quick);
    sample(120,false,true);sample(60);expect(KeyAction::Power);
    sample(1200,false,true);sample(500);assert(events.empty());
    sample(70,true);sample(70);sample(110,false,true);sample(500);expect(KeyAction::Power);
    sample(70,true);sample(70);keys.cancelNavigation();sample(500);assert(events.empty());

    Fake fake;OS os(fake);std::vector<uint16_t> work(480*480);os.buf=work.data();
    std::tm tm{};tm.tm_year=126;tm.tm_mon=11;tm.tm_mday=27;
    os.advance(3000,tm);
    os.go(Focus);os.p.theme=4;os.p.wall=Sky;os.p.themeFont=2;
    os.key(KeyAction::Home);assert(os.page==Home&&os.p.theme==4);
    os.key(KeyAction::DefaultFace);
    assert(os.page==Home&&os.p.theme==0&&os.modified&&os.p.wall==Sky&&os.p.themeFont==2);
    os.p.wall=Ivory;os.p.themeFont=0;
    os.go(Dice);os.key(KeyAction::Back);assert(os.page==Park);
    os.key(KeyAction::Home);assert(os.page==Home);
    os.go(Alarm);os.tab=1;os.field=1;
    os.key(KeyAction::Quick);os.key(KeyAction::Quick);assert(os.page==Quick);
    os.key(KeyAction::Back);assert(os.page==Alarm&&os.tab==1&&os.field==1);
    os.key(KeyAction::Quick);os.beforeQuick=Settings;os.key(KeyAction::Back);
    assert(fake.app==Settings-Music);
    os.go(Levels);os.assist=true;os.command(LevelID);os.command(Go);
    os.key(KeyAction::Power);assert(os.asleep&&os.page==Pause);
    os.advance(5000,tm);assert(os.maze.elapsed==0&&!os.wantsImu());
    os.key(KeyAction::Home);assert(os.asleep&&os.page==Pause);
    os.key(KeyAction::Power);assert(!os.asleep&&os.page==Pause);
    os.command(Resume);os.key(KeyAction::Quick);assert(os.page==Quick&&os.maze.state==Maze::Paused);
    os.key(KeyAction::Back);assert(os.page==Pause);
    os.go(Record);os.hw.audio=5;fake.sound=5;
    os.key(KeyAction::Quick);assert(fake.sound==5&&os.page==Quick);
    os.key(KeyAction::Back);assert(os.page==Record&&fake.sound==5);
    os.key(KeyAction::Home);assert(os.page==Record&&fake.sound==0);
    os.hw.audio=0;os.advance(5100,tm);assert(os.page==Home);
    os.go(Focus);os.command(Go);os.key(KeyAction::Power);
    os.advance(7100,tm);assert(os.asleep&&os.focus.seconds(os.now)==1498);
    os.key(KeyAction::Power);assert(!os.asleep&&os.page==Focus);
    os.alert=true;os.hw.audio=7;fake.sound=7;os.key(KeyAction::Back);
    assert(!os.alert&&os.page==Focus&&fake.sound==0);
    os.go(Home);os.lock=os.alert=false;os.message[0]=0;
    auto side=[&](float x,float y,int time){
        Sample s{x,y,0,0,0,0};os.orient(s,time);os.orient(s,time+490);
    };
    side(-1,0,1000);assert(os.page==Computer&&os.turn==3&&os.tab==0);
    side(0,-1,2000);assert(os.turn==2&&os.tab==1);
    side(1,0,3000);assert(os.turn==1&&os.tab==3);
    side(0,0,4000);assert(os.tab==3);
    os.command(Orientation);side(0,1,5000);assert(os.page==Computer);
    os.command(Orientation);side(0,1,6000);assert(os.page==Home&&os.turn==0);
    os.go(Computer);os.hw.feed.stamp=os.now;os.tab=1;
    os.hw.sourceMask=1|2|8;os.hw.feed.seq=17;
    for(int i:{1,3,0}){
        os.render();os.swipe(220,29,220,29,50);
        assert(os.hw.source==i&&!os.live()&&!os.hw.feed.seq&&os.hw.feed.chart[29]==-1);
        os.hw.feed.stamp=os.now;os.hw.feed.seq=1;
    }
    os.hw.sourceMask=0;
    for(int rot=0;rot<4;rot++){
        os.turn=rot;int x=385,y=278;Paint::rotate(x,y,rot);Paint::rotate(x,y,(4-rot)%4);
        assert(x==385&&y==278);
        for(int state=0;state<7;state++){
            os.hw.feed.state=state;os.render();
            os.now+=150;os.jobCat();
            std::vector<uint16_t> partial(os.buf,os.buf+480*480);
            os.render();assert(std::equal(partial.begin(),partial.end(),os.buf));
        }
    }
    os.advance(os.now+1100,tm); // settle the orientation toast first
    os.focus.stop();os.p.theme=0;os.go(Home);os.render();
    for(int background:{Ivory,Sky,Sage,Black,Ocean,Plum}){
        assert(os.p.wall==background&&os.p.valid());
        os.go(Menu);os.render();
        assert(os.buf[0]==(os.material?os.finish[os.material[0]]:rgb(os.resolve(Ink))));
        assert(os.resolve(Ink)!=os.resolve(White));
        os.go(Computer);os.tab=1;os.hw.feed.stamp=os.now;
        for(int state=0;state<=3;state++){
            os.hw.feed.state=state;os.render();os.now+=150;os.jobCat();
            auto updated=work;os.render();assert(work==updated);
        }
        os.command(ThemeWall);
    }
    assert(os.p.wall==Ivory);
    os.go(Home);os.render();
    assert(os.find(90,54)==Calendar&&os.find(140,399)==Focus&&os.find(399,399)==Weather);
    os.advance(os.now+1300,tm);assert(!os.dirty);
    auto next=tm;next.tm_hour=(next.tm_hour+1)%24;
    os.advance(os.now+1300,next);assert(os.dirty);
    os.advance(os.now+100,tm);
    for(int rotation=0;rotation<4;rotation++){
        Paint view;view.turn=rotation;view.buf=work.data();view.begin();
        for(int d=0;d<10;d++)view.digit(10+91*(d%5),20+200*(d/5),d,14,White);
        assert(std::count(work.begin(),work.end(),rgb(White))>24000);
    }
    os.go(Menu);os.render();os.advance(os.now+1100,tm);assert(!os.dirty);
    std::vector<uint16_t> cache(480*480);
    os.layer=cache.data();
    for(int rot=0;rot<4;rot++){
        os.go(Computer);os.tab=1;os.turn=rot;os.hw.feed.state=1;
        os.render();auto first=work;os.render();assert(work==first);
        os.hw.feed.jobTemp=71+rot;os.hw.feed.jobGpu=90+rot;
        os.now+=150;os.jobCat();os.jobReadings();auto updated=work;
        auto count=os.texts;std::vector<Caption> labels(os.captions,os.captions+os.texts);
        os.render();assert(work==updated&&os.texts==count);
        for(int i=0;i<count;i++)assert(!strcmp(labels[i].str,os.captions[i].str));
    }
    os.go(Menu);os.render();
    auto original=work;
    int cx,cy;os.p.motion=true;
    assert(os.pressLens(80,64,92,70,cx,cy)&&work!=original);
    assert(os.find(80,64)==Cell);
    for(int i=0;i<480*480;i++)if(work[i]!=original[i])
        assert(i%480>=cx-48&&i%480<cx+48&&i/480>=cy-48&&i/480<cy+48);
    os.render();assert(work==original);
    for(int n=0;n<3;n++){os.command(ThemeFont);assert(os.p.themeFont==(n+1)%3);}
    puts("PASS: material cache, edge lighting, four orientations and three clock fonts");
    assert(!os.fastSwipe(160,200,130,200,50));
    assert(!os.fastSwipe(160,200,60,100,50));
    std::array<double,300> times{};
    for(auto &us:times){
        int old=os.pg;
        auto start=std::chrono::steady_clock::now();
        assert(os.fastSwipe(160,200,99,200,60));
        assert(os.pg==(old+1)%3);
        os.render();
        us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
    }
    std::sort(times.begin(),times.end());
    printf("Desktop menu CPU only (300 swipes), p50 %.1f us, p95 %.1f us, max %.1f us\n",times[149],times[284],times.back());
    puts("PASS: orientation, early swipe, static idle, 7 states x 4 rotations partial refresh");
    puts("PASS: button debounce, boot, tap/double/hold, power, native return, maze, focus, recording, alerts");
}
static void cloudFrameTests(){
    const char topic[]="cubeos/example/pc",body[]="{\"state\":1}";
    uint8_t packet[8+sizeof(body)-1+32]{};
    packet[7]=100;
    memcpy(packet+8,body,sizeof(body)-1);
    packet[sizeof(packet)-1]=7;
    char sample[769];
    uint64_t stamp=0;
    auto verify=[&](const uint8_t* p,size_t n,const uint8_t* tag){
        return n==sizeof(topic)+sizeof(packet)-32&&!memcmp(topic,p,sizeof(topic))&&
            !memcmp(packet,p+sizeof(topic),sizeof(packet)-32)&&tag[31]==7;
    };
    auto check=[&](int now,int last,bool retained=false,int len=sizeof(packet)){
        return readFrame(topic,packet,len,retained,now,last,verify,sample,stamp);
    };
    assert(check(102,99)==FrameResult::Accept&&stamp==100&&!strcmp(sample,body));
    assert(check(100,100)==FrameResult::Ignore&&check(100,101)==FrameResult::Ignore);
    assert(check(109,0)==FrameResult::Invalid&&check(91,0)==FrameResult::Invalid);
    assert(check(100,0,true)==FrameResult::Ignore&&check(100,0,false,33)==FrameResult::Ignore);
    packet[sizeof(packet)-1]=0;
    assert(check(100,0)==FrameResult::Invalid);
    puts("PASS cloud frame layout, timestamp, duplicate, retained, malformed, failed verification");
}

static void testTouchAndPatches(){
    Fake fake;OS os(fake);
    std::vector<uint16_t> work(480*480),cache(work.size()),wall(work.size());
    os.buf=work.data();os.layer=cache.data();
    for(size_t i=0;i<wall.size();i++)wall[i]=uint16_t(i*7);
    std::tm date{};date.tm_year=126;date.tm_mon=11;date.tm_mday=27;date.tm_hour=11;
    os.advance(4000,date);os.p.idle=os.p.plugIdle=0;
    os.render();
    for(int i=0;i<120;i++){
        int64_t t=os.now;
        int step=i<60?1:-1;
        int previous=os.p.theme;
        os.beginTouch(224,185,t);Damage still;
        os.advance(t+190,date);assert(!os.patchFrame(still));
        assert(!os.moveTouch(224-step*18,190,t+191));
        assert(os.moveTouch(224-step*30,190,t+205));
        // Even with another frame while pressed, only the initial flick counts.
        os.render();
        assert(!os.moveTouch(224+step*160,188,t+240));
        assert(!os.endTouch(224,185,t+280));
        assert(os.page==Home&&os.p.theme==(previous+step+5)%5);
        os.beginTouch(123,405,t+300);os.endTouch(123,405,t+350);
        assert(os.page==Home);
        os.advance(t+500,date);os.render();
        os.beginTouch(225,157,t+501);os.endTouch(225,157,t+560);
        assert(os.page==Home);
    }
    assert(os.p.theme==0);
    os.beginTouch(124,403,os.now+120);
    os.moveTouch(144,403,os.now+140);os.endTouch(123,403,os.now+200);
    assert(os.page==Home);
    os.beginTouch(122,401,os.now+300);os.endTouch(126,405,os.now+380);
    assert(os.page==Focus);
    os.go(Home);os.render();
    os.beginTouch(200,150,os.now+600);os.cancelTouch();os.endTouch(225,151,os.now+1450);
    assert(os.page==Home);
    os.beginTouch(205,149,os.now+1600);os.endTouch(245,149,os.now+1700);
    assert(os.p.theme==4);
    os.beginTouch(211,148,os.now+2000);os.endTouch(150,148,os.now+2800);
    assert(os.p.theme==0);
    puts("PASS: 120 reversing swipes, tap guard, contact loss, slow and release-only swipes");
    int tested=0;
    auto compare=[&](int dt,bool expect=true){
        auto before=work;
        os.advance(os.now+dt,date);
        assert(!os.dirty);
        Damage changes;
        bool changed=os.patchFrame(changes);
        if(expect)assert(changed);
        if(changed){
            for(int k=0;k<changes.count;k++){
                auto r=changes.areas[k];
                assert(r.x>=0&&r.y>=0&&r.x+r.w<=480&&r.y+r.h<=480);
                assert(r.w*r.h<480*480/2);
                for(int y=r.y;y<r.y+r.h;y++)std::copy_n(&work[y*480+r.x],r.w,&before[y*480+r.x]);
            }
            if(work!=before){
                int px=int(std::mismatch(work.begin(),work.end(),before.begin()).first-work.begin());
                fprintf(stderr,"Missed damage page %d face %d font %d wall %d at %d,%d delta %d\n",int(os.page),os.p.theme,os.p.themeFont,os.p.wall,px%480,px/480,dt);
                assert(false);
            }
        }
        auto actual=work;
        std::vector<Caption> labels(os.captions,os.captions+os.texts);
        os.render();
        if(work!=actual){
            int px=int(std::mismatch(work.begin(),work.end(),actual.begin()).first-work.begin());
            fprintf(stderr,"Mismatch page %d theme %d font %d wall %d at (%d,%d) dt=%d\n",
                    int(os.page),os.p.theme,os.p.themeFont,os.p.wall,px%480,px/480,dt);
            assert(false);
        }
        assert(int(labels.size())==os.texts);
        for(int j=0;j<os.texts;j++)assert(!strcmp(os.captions[j].str,labels[j].str));
        tested++;
    };
    for(int bg:{Ivory,Sky,Ocean,Wallpaper}){
        os.p.wall=bg;os.hw.wallpaper=wall.data();
        for(int font=0;font<3;font++){
            os.p.themeFont=font;
            for(int face:{0,1,2,3,4}){
                os.p.theme=face;os.go(Home);os.render();
                for(int n=0;n<8;n++)compare(171,false);
                os.hw.online=!os.hw.online;os.hw.battery=os.hw.battery<0?70:-1;
                compare(50);
                if(face==3){date.tm_sec=41;compare(200);date.tm_sec=0;compare(100);}
                if(face!=1&&face!=2){date.tm_min=(date.tm_min+1)%60;compare(100);}
                os.focus.start(os.now,300);os.render();compare(1010);
                os.focus.stop();os.render();
                compare(20500,face!=0);
            }
            os.go(Focus);os.focus.start(os.now,1500);os.render();
            for(int n=0;n<12;n++)compare(251,false);
            os.focus.stop();os.go(Pet);os.feedAt=os.now;os.render();
            for(int n=0;n<8;n++)compare(182,false);
        }
    }
    os.layer=nullptr;os.p.theme=1;os.go(Home);os.render();compare(175);
    os.p.motion=false;
    for(Page page:{Home,Focus,Pet}){
        os.go(page);os.render();os.advance(os.now+1500,date);
        Damage d;assert(!os.dirty&&!os.patchFrame(d));
    }
    printf("PASS: %d pixel and label comparisons for partial vs full frames, static idle\n",tested);
}

int main(){
    testTouchAndPatches();
    cloudFrameTests();
    test_keys();
    test_maze();
    Gesture g;int actions=0;
    auto feed=[&](int n,float x,float gx=0,Move m=Move::Shake){
        static int i=1;while(n--){actions+=g.update(m,{x,0,1,gx,0,0},i);i+=10;}};
    feed(50,0);feed(10,1.8f);feed(10,-1.8f);feed(10,1.8f);feed(80,0);assert(actions==1);
    feed(40,0);feed(10,1.7f,150,Move::Toss);feed(40,0,0,Move::Toss);assert(actions==2);
    feed(50,0);
    for(int i=0;i<30;++i)feed(10,i%2?1.7f:-1.7f);
    feed(60,0);assert(actions==3);
    feed(10,1.4f);feed(200,0);assert(actions==3);
    Chance chance;std::mt19937 gen(13);
    for(int i=0;i<10000;i++){
        chance.dice.count=i%6+1;chance.rolling=false;assert(chance.play(false,0,[&](){return gen();}));
        assert(!chance.play(false,100,[&](){return gen();}));
        for(int j=0;j<chance.dice.count;j++)assert(chance.dice.faces[j]>=1&&chance.dice.faces[j]<=6);
        assert(chance.dice.sum()==chance.history[0].sum());
    }
    assert(chance.used==10);
    assert(dayNum(2024,3,1)-dayNum(2024,2,28)==2);
    char chinese[80];lunar(chinese,sizeof(chinese),2026,2,17);
    assert(!strcmp(chinese,"农历 1 月 1 日"));
    Date d{2024,2,29,true,true};assert(d.distance(2028,2,28)==1);
    Work night{1320,360,60,30,2};auto work=night.status(2,120);assert(work.working&&work.remain==240&&work.done==210);
    Work weekdays;
    assert(weekdays.toggle(100)&&weekdays.status(0,610,100).working);
    assert(weekdays.toggle(100)&&!weekdays.status(1,610,100).working);
    assert(weekdays.toggle(100)&&weekdays.status(1,610,100).working);
    assert(weekdays.status(5,1120).next==3740);
    assert(weekdays.status(3,749).done==180);
    for(int i=0;i<32;i++)assert(weekdays.toggle(200+i));
    assert(!weekdays.toggle(232));
    Fake fake;OS os(fake);uint16_t frame[480*480];os.buf=frame;
    std::tm tm{};tm.tm_year=126;tm.tm_mon=11;tm.tm_mday=27;os.advance(2000,tm);
    os.render();os.swipe(211,470,203,312,100);assert(os.page==Menu);
    os.render();os.swipe(75,214,75,214,80);assert(os.page==Park);
    os.command(Dice);os.command(Go);os.command(Go);assert(os.chance.used==1);
    os.go(Focus);os.command(Go);os.advance(1502000,tm);assert(os.resting&&os.p.focusCount==1);
    os.advance(1802000,tm);assert(!os.focus.active());
    for(int i=0;i<Music;i++){
        os.go(Page(i));os.render();
        assert(os.texts>0);for(int j=0;j<os.texts;j++){assert(os.captions[j].x<480);assert(os.captions[j].y<480);}
    }
    for(int i=0;i<27;i++){os.go(Menu);os.pg=i/9;os.render();os.command(Cell+i%9);
        if(layout[i]>=Music)assert(fake.app==layout[i]-Music);
        else assert(os.page==layout[i]);}
    os.alert=false;os.message[0]=0;
    os.go(Home);os.render();os.swipe(300,320,300,320,800);assert(os.page==Themes);
    os.command(Choice+3);assert(os.page==Preview&&os.p.theme==0);
    os.command(Save);assert(os.page==Home&&os.p.theme==3);
    os.go(Services);os.command(Choice);assert(os.p.slot(1)==2&&os.p.slot(26)==-1);
    os.command(Choice);assert(os.p.slot(1)==1&&os.p.slot(26)==26);
    os.go(Menu);os.pg=0;os.render();os.swipe(80,64,80,64,700);os.command(Cell+3);
    assert(os.p.order[0]==Park&&os.p.order[3]==Focus&&os.p.valid());
    os.go(Levels);os.assist=true;os.command(LevelID);os.command(Go);
    os.drag(100,100,200,150);assert(os.maze.ax>0);
    os.swipe(200,10,200,160,200);assert(os.page==Quick&&os.maze.state==Maze::Paused);
    os.command(Back);assert(os.page==Pause);os.command(Resume);assert(os.maze.state==Maze::Playing);
    os.countdown.start(os.now,1);os.advance(os.now+1100,tm);assert(os.alert&&os.page==Pause);
    os.swipe(200,200,200,200,50);assert(!os.alert);
    os.go(Busy);os.command(Go);os.command(SetMode+2);os.advance(os.now+1900000,tm);assert(os.p.busy==2);
    os.go(Frame);os.command(FrameStart);assert(fake.app==Album-Music&&os.slideshow);
    os.go(Home);os.render();os.swipe(250,470,220,200,850);assert(os.page==Recent);
    for(int n=0;n<50;n++){
        os.go(Park);os.go(Coin);os.command(Go);os.command(Go);assert(os.chance.heads+os.chance.tails==1);
        os.go(Home);os.render();os.go(Menu);os.render();
    }
    puts("PASS: 12 mazes, collisions, pause, IMU, 10000 dice rolls, calendar, shift exceptions, focus, 27 routes, gestures, 50 UI loops");
}
