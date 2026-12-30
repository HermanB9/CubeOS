#include <cstring>
#include <cstdlib>
#include <new>
#include "Gallery.hpp"
#include <sys/time.h>
#include "device.hpp"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_brookesia.hpp"
#include "esp_log.h"
#include "factory_io.h"
#include "app_fonts.h"
#include "audio_session.h"
#include "system_status.hpp"
#include "usb_storage.h"
#include "rtc_service.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "Motion.hpp"
#include "esp_sntp.h"
#include "driver/gpio.h"

namespace cube {
using Phone = esp_brookesia::systems::phone::Phone;
using Context = esp_brookesia::systems::base::Context;
class Board final: public Port {
public:
    int app=-1;
    uint32_t random32() override {return esp_random();}
    void startApp(int i) override {app=i;}
    bool shortcut(int slot,unsigned seq) override {return sendShortcut(slot,seq);}
    QueueHandle_t writes=nullptr;
    void startWriter(){
        writes=xQueueCreate(1,sizeof(Prefs));
        if(writes&&xTaskCreate([](void *ctx){
            Board *b=static_cast<Board*>(ctx);
            Prefs p;
            for(;;)if(xQueueReceive(b->writes,&p,portMAX_DELAY))b->writePrefs(p);
        },"cube_prefs",4096,this,1,nullptr)!=pdPASS){
            vQueueDelete(writes);writes=nullptr;
        }
    }
    void save(const Prefs &p) override {
        if(writes)xQueueOverwrite(writes,&p);
        else writePrefs(p);
    }
    void writePrefs(const Prefs &p){
        nvs_handle_t h;
        if(nvs_open("cube_os",NVS_READWRITE,&h)!=ESP_OK)return;
        esp_err_t r=nvs_set_blob(h,"prefs1",&p,sizeof(p));
        if(r==ESP_OK)r=nvs_commit(h);
        if(r!=ESP_OK)ESP_LOGW("Cube","save failed: %s",esp_err_to_name(r));
        nvs_close(h);
    }
    void load(Prefs &p){
        nvs_handle_t h;
        if(nvs_open("cube_os",NVS_READONLY,&h)!=ESP_OK)return;
        size_t n=sizeof(p);Prefs tmp;
        if(nvs_get_blob(h,"prefs1",&tmp,&n)==ESP_OK&&n==sizeof(p)&&tmp.valid())p=tmp;
        nvs_close(h);
    }
    void light(int n) override {factory_display_brightness_set(n);}
    void volume(int n) override {session_codec_volume_set(n,nullptr);}
    void wifi(bool on) override {brookesia::system_status::set_wifi_enabled(on);}
    void setClock(std::tm t) override {
        t.tm_isdst=-1;timeval v={mktime(&t),0};
        if(v.tv_sec>0&&settimeofday(&v,nullptr)==0)rtc_service_store_utc();
    }
    void audio(int mode) override {audioRequest(mode);}
    void files(int item) override;
    void reader() override;
    void unpair() override {disconnectHelper();}
};
static Board board;
static OS *ui=nullptr;
static Phone *phone=nullptr;
static int ids[12];
static lv_obj_t *canvas=nullptr,*labels[54]{},*backing=nullptr;
static const lv_font_t *font;
static int64_t boot=0,nextCheck=0,lastSensor=0;
static int used=0,failures=0;
static bool external=false,catFrame=false;
static Buttons buttons;
static lv_timer_t *uiTimer=nullptr;
static int64_t gestureAt=0;
static bool awaitingRefresh=false;
static void refreshDone(lv_event_t*){
    if(!awaitingRefresh)return;
    static int samples[50]{},count=0;
    awaitingRefresh=false;
    samples[count++]=int((esp_timer_get_time()-gestureAt)/1000);
    gestureAt=0;
    if(count==50){
        std::sort(samples,samples+count);
        ESP_LOGI("CubeUI","50 gestures to LVGL refresh: median %d ms, p95 %d ms, max %d ms",
                 samples[24],samples[47],samples[49]);
        count=0;
    }
}
static bool ioEnabled=false,powerEnabled=false;
static lv_obj_t *sleepCover=nullptr;
static int64_t millis(){return esp_timer_get_time()/1000-boot;}
void Board::files(int item){browse(ui->hw,item);}
void Board::reader(){if(usb_storage_request()!=ESP_OK)ui->notify("读卡器切换失败");}

static void touch(lv_event_t *ev){
    lv_indev_t *indev=lv_event_get_indev(ev);if(!indev)return;
    lv_point_t pt;lv_indev_get_point(indev,&pt);
    int x=pt.x,y=pt.y;
    Paint::rotate(x,y,(4-ui->turn)%4);pt.x=x;pt.y=y;
    auto code=lv_event_get_code(ev);
    const int64_t at=millis();
    if(code==LV_EVENT_PRESS_LOST){
        ui->cancelTouch();
        if(ui->page==Menu)ui->dirty=true;
        return;
    }
    if(code==LV_EVENT_PRESSED){
        buttons.cancelNavigation();
        ui->beginTouch(x,y,at);
    }
    bool switched=false;
    if(code==LV_EVENT_PRESSING)switched=ui->moveTouch(x,y,at);
    if(code==LV_EVENT_RELEASED)switched=ui->endTouch(x,y,at);
    if(switched&&!gestureAt)gestureAt=esp_timer_get_time();
    if((switched||code==LV_EVENT_RELEASED)&&uiTimer)lv_timer_ready(uiTimer);
    auto &t=ui->touch;
    static int px=0,py=0;
    if(t.down&&!t.consumed&&(code==LV_EVENT_PRESSED||(code==LV_EVENT_PRESSING&&
       (std::abs(px-x)>=6||std::abs(py-y)>=6)))){
        px=x;py=y;int cx,cy;
        if(ui->pressLens(t.x,t.y,x,y,cx,cy)){
            lv_area_t region={cx-48,cy-48,cx+47,cy+47};
            lv_obj_invalidate_area(canvas,&region);
        }
    }
}
static bool create(){
    ui->buf=(uint16_t*)heap_caps_malloc(480*480*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!ui->buf)return false;
    canvas=lv_canvas_create(lv_layer_sys());
    if(!canvas){heap_caps_free(ui->buf);ui->buf=nullptr;return false;}
    lv_canvas_set_buffer(canvas,ui->buf,480,480,LV_COLOR_FORMAT_RGB565);
    ui->layer=(uint16_t*)heap_caps_malloc(480*480*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    ui->cachedMaterial=nullptr;
    lv_obj_set_size(canvas,480,480);lv_obj_center(canvas);
    lv_obj_add_flag(canvas,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(canvas,lv_obj_flag_t(LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE));
    for(lv_event_code_t code:{LV_EVENT_PRESSED,LV_EVENT_PRESSING,LV_EVENT_RELEASED,LV_EVENT_PRESS_LOST})
        lv_obj_add_event_cb(canvas,touch,code,nullptr);
    // LVGL searches the active screen, not the system layer, for an opaque
    // covering object per QSPI strip. Let it skip the hidden native desktop.
    backing=lv_obj_create(lv_screen_active());
    if(backing){
        lv_obj_null_on_delete(&backing);
        lv_obj_remove_style_all(backing);
        lv_obj_add_flag(backing,LV_OBJ_FLAG_FLOATING);
        lv_obj_remove_flag(backing,lv_obj_flag_t(LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE));
        lv_obj_set_size(backing,480,480);lv_obj_center(backing);
        lv_obj_set_style_bg_color(backing,lv_color_black(),0);
        lv_obj_set_style_bg_opa(backing,LV_OPA_COVER,0);
    }
    app_fonts_acquire();font=app_font_text_20();
    ui->wake();ui->oldLight=-1;return true;
}
static void destroy(){
    if(!canvas)return;
    gestureAt=0;awaitingRefresh=false;
    ui->cancelTouch();catFrame=false;lv_obj_delete(canvas);canvas=nullptr;
    if(backing)lv_obj_delete(backing);
    std::fill_n(labels,54,nullptr);used=0;
    app_fonts_release();heap_caps_free(ui->buf);ui->buf=nullptr;
    heap_caps_free(ui->layer);ui->layer=nullptr;ui->cachedMaterial=nullptr;
}
// Save the background just under the marble so motion does not repaint the
// entire RGB565 frame. Redraw normally on HUD, level or marker changes.
static uint16_t under[32*32];
static bool tracking=false;
static int bx,by,second,stars,checkpoint,stage;
static void tile(bool store){
    for(int row=0;row<32;row++){
        uint16_t *p=ui->buf+(by-16+row)*480+bx-16;
        if(store)std::copy_n(p,32,under+32*row);
        else std::copy_n(under+32*row,32,p);
    }
}
static void syncLabels(int rotation){
    for(int i=0;i<ui->texts;i++){
        auto &txt=ui->captions[i];
        if(!labels[i]){
            labels[i]=lv_label_create(canvas);
            lv_obj_remove_flag(labels[i],LV_OBJ_FLAG_CLICKABLE);
        }
        auto *l=labels[i];
        lv_obj_remove_flag(l,LV_OBJ_FLAG_HIDDEN);
        bool latin=true;for(auto p=txt.str;*p;p++)if((unsigned char)*p>=128){latin=false;break;}
        const lv_font_t *f=font;
        if(latin)f=txt.size>=42?&lv_font_montserrat_42:txt.size>=30?&lv_font_montserrat_30:txt.size>=24?&lv_font_montserrat_24:&lv_font_montserrat_20;
        static Caption previous[54]{};
        static int turns[54]{};
        auto &old=previous[i];
        if(i<used&&turns[i]==rotation&&old.x==txt.x&&old.y==txt.y&&old.size==txt.size&&
           old.c==txt.c&&!strcmp(old.str,txt.str))continue;
        if(i>=used||turns[i]!=rotation){
            lv_obj_set_style_transform_pivot_x(l,lv_pct(50),0);
            lv_obj_set_style_transform_pivot_y(l,lv_pct(50),0);
            lv_obj_set_style_transform_rotation(l,rotation*900,0);
        }
        old=txt;turns[i]=rotation;
        lv_obj_set_style_text_font(l,f,0);
        lv_obj_set_style_text_color(l,lv_color_hex(txt.c),0);
        if(strcmp(lv_label_get_text(l),txt.str)!=0)lv_label_set_text(l,txt.str);
        int cx=txt.x,cy=txt.y;Paint::rotate(cx,cy,rotation);
        lv_obj_align(l,LV_ALIGN_CENTER,cx-240,cy-240);
    }
    for(int i=ui->texts;i<used;i++)lv_obj_add_flag(labels[i],LV_OBJ_FLAG_HIDDEN);
    used=ui->texts;
}

static void draw(){
    static unsigned seq=0;
    static int rotation=0,source=-1,remote=-1,state=-1;
    bool cat=ui->page==Computer&&ui->tab==1&&ui->live()&&!ui->message[0]&&!ui->lock&&!ui->alert;
    auto &feed=ui->hw.feed;
    if(cat&&catFrame&&rotation==ui->turn&&source==ui->hw.source&&remote==feed.remote){
        if(seq!=feed.seq){
            seq=feed.seq;
            ui->jobReadings();
            syncLabels(rotation);
        }
        bool animate=state!=feed.state||(!ui->touch.down&&ui->p.motion&&state<=2&&ui->now-ui->lastFrame>=150);
        ui->dirty=false;
        if(!animate)return;
        state=feed.state;
        ui->jobCat();ui->lastFrame=ui->now;
        int a=104,b=64,c=375,d=223;
        Paint::rotate(a,b,rotation);Paint::rotate(c,d,rotation);
        lv_area_t area={std::min(a,c),std::min(b,d),std::max(a,c),std::max(b,d)};
        lv_obj_invalidate_area(canvas,&area);return;
    }
    catFrame=cat;seq=feed.seq;rotation=ui->turn;
    state=feed.state;source=ui->hw.source;remote=feed.remote;
    const auto &m=ui->maze;
    bool moving=ui->page==Labyrinth&&m.state==Maze::Playing&&!ui->message[0];
    int x=Maze::left+int(m.x),y=Maze::top+int(m.y);
    if(moving&&tracking&&stage==m.level&&second==m.elapsed/1000&&stars==m.collected&&checkpoint==m.respawn){
        ui->dirty=false;ui->lastFrame=ui->now;
        if(bx==x&&by==y)return;
        lv_area_t area={std::min(bx,x)-16,std::min(by,y)-16,std::max(bx,x)+15,std::max(by,y)+15};
        tile(false);bx=x;by=y;tile(true);
        ui->dot(x,y,m.r,ui->accent);ui->dot(x-3,y-3,3,Milk);
        lv_obj_invalidate_area(canvas,&area);
        return;
    }
    tracking=moving;
    ui->render(moving);
    if(moving){
        stage=m.level;second=m.elapsed/1000;stars=m.collected;checkpoint=m.respawn;
        bx=x;by=y;tile(true);
        ui->dot(x,y,m.r,ui->accent);ui->dot(x-3,y-3,3,Milk);
    }
    syncLabels(rotation);
    lv_obj_invalidate(canvas);
}

// Native apps own their screens. Cover them while dark so a wake tap cannot
// also activate an underlying control.
static void coverNativeScreen(){
    if(external&&ui->asleep){
        if(sleepCover)return;
        sleepCover=lv_obj_create(lv_layer_sys());
        if(!sleepCover){ui->wake();return;}
        lv_obj_remove_style_all(sleepCover);
        lv_obj_set_size(sleepCover,480,480);
        lv_obj_center(sleepCover);
        lv_obj_add_flag(sleepCover,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(sleepCover,lv_obj_flag_t(LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_GESTURE_BUBBLE));
        lv_obj_add_event_cb(sleepCover,[](lv_event_t*){ui->wake();},LV_EVENT_RELEASED,nullptr);
    }else if(sleepCover){
        lv_obj_delete(sleepCover);sleepCover=nullptr;
    }
}

static void pollButtons(int64_t now){
    using Navigate=esp_brookesia::systems::base::Manager::NavigateType;
    KeyAction action=buttons.poll(now,ioEnabled&&gpio_get_level(GPIO_NUM_18)==0,
                                 powerEnabled&&gpio_get_level(GPIO_NUM_16)!=0);
    if(action==KeyAction::None)return;
    auto *active=external?phone->getManager().getActiveApp():nullptr;
    // Let the factory button test observe a complete press and release.
    if(active&&active->getId()==ids[Keys-Music]&&
       (action==KeyAction::Back||action==KeyAction::Power))return;
    ui->cancelTouch();
    if(!active||action==KeyAction::Power||ui->asleep){
        ui->key(action);return;
    }
    if(action==KeyAction::Back){
        phone->sendNavigateEvent(Navigate::BACK);
        return;
    }
    int id=active->getId();
    if(!phone->sendNavigateEvent(Navigate::HOME)||phone->getManager().getActiveApp())return;
    external=false;
    ui->key(action);
    if(action==KeyAction::Quick){
        for(int i=0;i<12;i++)if(ids[i]==id)ui->beforeQuick=Page(Music+i);
    }
}

static void tick(lv_timer_t*){
    int64_t now=millis();
    if(now<620)return;
    if(board.app>=0){
        int index=board.app;board.app=-1;
        if(index>=12||ids[index]<0){ui->notify("应用启动失败");return;}
        if(index==Album-Music){
            constexpr uint32_t timing[]={4000,10000,30000,60000};
            auto &p=ui->p;
            esp_brookesia::apps::Gallery::requestInstance()->configureFrame(
                ui->slideshow,p.folder,timing[p.slide],p.shuffle,p.fill,p.overlay);
            ui->slideshow=false;
        }
        Context::AppEventData e{ids[index],Context::AppEventType::START,nullptr};
        tracking=false;destroy();external=phone->sendAppEvent(&e);
        if(!external)ui->notify("无法打开应用");
        return;
    }
    if(external&&!phone->getManager().getActiveApp()){
        external=false;buttons.cancelNavigation();ui->wake();ui->oldLight=-1;
    }
    pollButtons(now);
    // On navigation, present the requested page before querying the RTC,
    // IMU, network snapshot or audio service. Run those on the next tick.
    if(gestureAt&&!awaitingRefresh&&!external&&canvas&&ui->dirty&&!ui->asleep){
        if(board.app>=0){gestureAt=0;return;}
        ui->now=now;
        draw();
        awaitingRefresh=true;
        return;
    }
    if(external)ui->idleSince=now;
    if(now>=nextCheck){
        nextCheck=now+1000;
        if(esp_sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED)rtc_service_store_utc();
        auto &h=ui->hw;
        int battery=h.battery;
        bool online=h.online,charging=h.charging,wifiOn=h.wifiOn;
        brookesia::system_status::Snapshot s;
        if(brookesia::system_status::get_snapshot(s)){
            ui->hw.battery=s.battery_valid&&s.battery_present?s.battery_percent:-1;
            ui->hw.online=s.wifi_connected;ui->hw.wifiOn=s.wifi_enabled;
            ui->hw.charging=s.charging||!s.battery_present||
                s.battery_power_state==brookesia::system_status::BatteryPowerState::STANDBY;
        }
        if(ui->page==Quick&&(battery!=h.battery||charging!=h.charging||online!=h.online||wifiOn!=h.wifiOn))
            ui->dirty=true;
    }
    static int64_t nextFeed=0;
    if(now>=nextFeed){
        nextFeed=now+(ui->page==Computer?90:500);
        auto &h=ui->hw;
        auto previous=static_cast<Telemetry&>(h.feed);
        bool paired=h.paired,live=ui->live();
        int cloud=h.cloudStatus,mask=h.sourceMask;
        auto weather=h.feed.weatherStamp;
        auto wall=h.wallpaper;
        networkUpdate(h,now);
        const auto &f=h.feed;
        if(ui->page==Home&&(weather!=f.weatherStamp||(wall!=h.wallpaper&&ui->p.wall==Wallpaper)))ui->dirty=true;
        if(ui->page==Computer){
            if(live!=ui->live()||paired!=h.paired||mask!=h.sourceMask||(!ui->live()&&cloud!=h.cloudStatus))ui->dirty=true;
            if(previous.seq!=f.seq){
                if(ui->tab==3)ui->dirty|=memcmp(previous.keys,f.keys,sizeof(f.keys))!=0;
                else ui->dirty=true;
            }
        }
        if(previous.seq!=f.seq&&previous.seq&&previous.state!=f.state&&(f.state==2||f.state==3)&&!ui->alert)
            ui->notify(h.feed.state==2?"训练完成":"训练异常退出");
    }
    int mode=audioStatus();
    if(mode!=ui->hw.audio){ui->hw.audio=mode;ui->hw.audioStart=now;ui->dirty=true;}
    if(audioProblem())ui->notify("音频失败，请检查存储卡或设备");
    bool orienting=!external&&!ui->touch.down&&ui->wantsOrientation();
    if(!external&&(ui->wantsImu()||(orienting&&now-lastSensor>=90))&&(failures<6||now-lastSensor>=1000)){
        esp_brookesia::apps::motion_sample_t sample{};
        auto *motion=esp_brookesia::apps::Motion::requestInstance();
        if(motion && motion->sampleForLauncher(&sample)==ESP_OK){
            failures=0;ui->hw.imu=true;
            Sample frame{sample.accel[0],sample.accel[1],sample.accel[2],sample.gyro[0],sample.gyro[1],sample.gyro[2]};
            if(orienting)ui->orient(frame,now);
            else ui->input(frame,std::clamp((now-lastSensor)*.001f,.001f,.04f));
        }else if(++failures>5)ui->hw.imu=false;
        lastSensor=now;
    }
    time_t raw=time(nullptr);std::tm clock{};localtime_r(&raw,&clock);
    ui->advance(now,clock);
    coverNativeScreen();
    if(external)return;
    if(!canvas&&!create())return;
    if(ui->asleep)return;
    if(ui->dirty){
        draw();
        if(gestureAt)awaitingRefresh=true;
    }else{
        Damage changes;
        if(!ui->patchFrame(changes))return;
        if(changes.labels)syncLabels(ui->turn);
        for(int i=0;i<changes.count;i++){
            auto &r=changes.areas[i];
            lv_area_t area={r.x,r.y,r.x+r.w-1,r.y+r.h-1};
            lv_obj_invalidate_area(canvas,&area);
        }
    }
}

void launch(Phone *core,const int *app_ids){
    phone=core;std::copy_n(app_ids,12,ids);
    void *mem=heap_caps_malloc(sizeof(OS),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!mem){ESP_LOGE("Cube","Failed to allocate launcher");return;}
    boot=esp_timer_get_time()/1000;
    setenv("TZ","CST-8",1);tzset();
    ui=new(mem) OS(board);board.load(ui->p);board.startWriter();
    // Keep the board's external pulls and AXP2101 power handling intact.
    ioEnabled=gpio_input_enable(GPIO_NUM_18)==ESP_OK;
    powerEnabled=gpio_input_enable(GPIO_NUM_16)==ESP_OK;
    if(!ioEnabled||!powerEnabled)ESP_LOGW("Cube","Key inputs IO18=%d PWR=%d",ioEnabled,powerEnabled);
    board.volume(ui->p.silent?0:ui->p.volume);
    networkStart();
    lv_display_add_event_cb(lv_display_get_default(),refreshDone,LV_EVENT_REFR_READY,nullptr);
    uiTimer=lv_timer_create(tick,10,nullptr);
}
}
