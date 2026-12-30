#include "device.hpp"
#include <atomic>
#include <cstdlib>
#include <new>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "mqtt_client.h"
#include "cloud_frame.hpp"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "psa/crypto.h"
#include "cJSON.h"
#include "lwip/sockets.h"
#include "storage_service.h"
#include "nvs.h"

namespace cube {
namespace {
struct Pairing { char ip[16]{}; unsigned char key[32]{}; };
struct Options {
    Pairing pc;
    float lat=0,lon=0;
    char city[32]{},url[256]{};
    bool weather=false;
};
struct Report : Telemetry {
    int cpu=-1,gpu=-1,mem=-1,tcpu=-1,tgpu=-1;
    char ticket[33]{};
};
struct Action {uint8_t slot=0;char ticket[33]{};};
static QueueHandle_t actions=nullptr;
static TaskHandle_t worker=nullptr;
static std::atomic<int> feedback{0};
struct Buffer {
    char data[8193]{};
    int used=0;
    bool overflow=false;
    void clear(){data[0]=0;used=0;overflow=false;}
};
static SemaphoreHandle_t guard;
static std::atomic<bool> online{false},paired{false},forget{false},configured{false};
static Report reports[5];
static auto &latest=reports[0];
static int64_t received[5]{};
static std::atomic<int> sources{0},cloudState{0};
static Feed *cached;
static unsigned revision;
static Options options;
static std::atomic<const uint16_t*> wallpaper{nullptr};
// One immutable, dimmed 480x480 wallpaper in PSRAM. Only uncompressed 24-bit
// Windows BMP files with the standard BITMAPINFOHEADER are accepted.
static void loadWallpaper(FILE *fp){
    unsigned char header[54]{};
    if(fread(header,1,54,fp)!=54||memcmp(header,"BM",2))return;
    auto word=[&](int p){return unsigned(header[p])|(unsigned(header[p+1])<<8);};
    auto dword=[&](int p){return word(p)|(word(p+2)<<16);};
    if(dword(10)!=54||dword(14)!=40||dword(18)!=480||dword(22)!=480||
       word(26)!=1||word(28)!=24||dword(30)!=0)return;
    auto *pixels=(uint16_t*)heap_caps_malloc(480*480*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pixels)return;
    unsigned char row[480*3];
    for(int y=479;y>=0;y--){
        if(fread(row,1,sizeof(row),fp)!=sizeof(row)){heap_caps_free(pixels);return;}
        for(int x=0;x<480;x++){
            auto *b=row+x*3;
            pixels[y*480+x]=rgb((b[2]/2<<16)|(b[1]/2<<8)|(b[0]/2));
        }
    }
    wallpaper=pixels;
}

template<size_t N> void strcopy(char (&dst)[N],const char *v){
    if(!v){dst[0]=0;return;}
    size_t len=strnlen(v,N);
    if(len>=N){
        len=N-1;
        while(len&&((unsigned char)v[len]&0xc0)==0x80)--len;
    }
    memcpy(dst,v,len);dst[len]=0;
}
static cJSON *get(cJSON *j,const char *k){return cJSON_GetObjectItemCaseSensitive(j,k);}
static cJSON *at(cJSON *j,int i){return cJSON_GetArrayItem(j,i);}
static int value(cJSON *j,const char *k,int hi=100){
    auto *n=get(j,k);return cJSON_IsNumber(n)&&n->valuedouble>=0&&n->valuedouble<=hi?n->valueint:-1;
}
static bool localAddress(const char *ip){
    in_addr a{};
    if(inet_pton(AF_INET,ip,&a)!=1)return false;
    uint32_t n=ntohl(a.s_addr);
    return (n>>24)==10||(n>>16)==0xc0a8||(n>>20)==0xac1;
}
static void config(){
    // Only read this small settings file on boot. No credentials are printed.
    storage_service_lease_t lease{};
    if(storage_service_acquire(&lease)!=ESP_OK)return;
    if(auto *wall=fopen("/sdcard/CubeOS/wallpaper.bmp","rb")){
        loadWallpaper(wall);fclose(wall);
    }
    char raw[1100]={};
    if(auto *file=fopen("/sdcard/CubeOS/config.json","rb")){
        size_t n=fread(raw,1,sizeof(raw)-1,file);fclose(file);raw[n]=0;
    }
    storage_service_release(&lease);
    cJSON *j=cJSON_Parse(raw);if(!j)return;
    auto *a=get(j,"latitude"),*b=get(j,"longitude");
    if(cJSON_IsNumber(a)&&cJSON_IsNumber(b)&&std::abs(a->valuedouble)<=90&&std::abs(b->valuedouble)<=180){
        options.lat=a->valuedouble;options.lon=b->valuedouble;options.weather=true;
        strcopy(options.city,cJSON_GetStringValue(get(j,"city")));
    }
    auto *url=cJSON_GetStringValue(get(j,"feed_url"));
    if(url&&strncmp(url,"https://",8)==0&&strlen(url)<sizeof(options.url))strcopy(options.url,url);
    auto *ip=cJSON_GetStringValue(get(j,"pc_ip")),*key=cJSON_GetStringValue(get(j,"pc_key"));
    if(ip&&key&&localAddress(ip)&&strlen(key)==64&&strspn(key,"0123456789abcdefABCDEF")==64){
        strcopy(options.pc.ip,ip);
        for(int i=0;i<32;i++){
            char hex[3]={key[2*i],key[2*i+1],0};options.pc.key[i]=strtoul(hex,nullptr,16);
        }
        sources=1;
    }
    cJSON_Delete(j);
}
static Report decode(cJSON *j){
    Report r;
    r.cpu=value(j,"cpu");r.gpu=value(j,"gpu");r.mem=value(j,"mem");
    r.tcpu=value(j,"tcpu",150);r.tgpu=value(j,"tgpu",150);
    r.vram=value(j,"vram",1000000);r.total=value(j,"total",1000000);
    r.watts=value(j,"watts",5000);r.fan=value(j,"fan");
    r.rx=value(j,"rx",100000000);r.tx=value(j,"tx",100000000);
    r.readKB=value(j,"read",100000000);r.writeKB=value(j,"write",100000000);
    r.fps=value(j,"fps",9999);r.low=value(j,"low",9999);r.minutes=value(j,"minutes",99999);
    r.state=value(j,"state",6);if(r.state<0)r.state=5;
    r.remote=value(j,"remote",1)==1;
    r.jobGpu=value(j,"jg");r.jobTemp=value(j,"jt",150);
    r.jobMem=value(j,"jm",1000000);r.jobTotal=value(j,"js",1000000);
    return r;
}
#include "cloud.hpp"
static void requestMetrics(const Action &action){
    sockaddr_in remote{};remote.sin_family=AF_INET;remote.sin_port=htons(49321);
    inet_pton(AF_INET,options.pc.ip,&remote.sin_addr);
    int fd=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(fd<0)return;
    timeval timeout={0,420000};
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
    // Only a numbered slot and a one-use ticket may accompany a poll.
    uint8_t packet[960]={},request[81]{};esp_fill_random(request,16);
    int len=16;
    if(action.slot){request[16]=action.slot;memcpy(request+17,action.ticket,32);len=49;}
    int64_t start=esp_timer_get_time();
    psa_key_attributes_t attrs=PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attrs,PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attrs,PSA_KEY_USAGE_SIGN_MESSAGE|PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attrs,PSA_ALG_HMAC(PSA_ALG_SHA_256));
    mbedtls_svc_key_id_t id{};
    if(psa_crypto_init()!=PSA_SUCCESS||psa_import_key(&attrs,options.pc.key,32,&id)!=PSA_SUCCESS){close(fd);return;}
    size_t macSize=0;
    int n=-1;
    if(psa_mac_compute(id,PSA_ALG_HMAC(PSA_ALG_SHA_256),request,len,request+len,32,&macSize)==PSA_SUCCESS&&
       macSize==32&&connect(fd,(sockaddr*)&remote,sizeof(remote))==0&&send(fd,request,len+32,0)==len+32)
        n=recv(fd,packet,sizeof(packet)-1,0);
    close(fd);
    bool ok=n>48 && memcmp(request,packet,16)==0 &&
        psa_mac_verify(id,PSA_ALG_HMAC(PSA_ALG_SHA_256),packet,n-32,packet+n-32,32)==PSA_SUCCESS;
    psa_destroy_key(id);
    if(!ok||!paired)return;
    packet[n-32]=0;
    auto *j=cJSON_Parse((char*)packet+16);
    if(j){
        Report r=decode(j);
        r.rtt=int((esp_timer_get_time()-start)/1000);
        if(action.slot)feedback=value(j,"ack",1)==1?1:-1;
        auto *ticket=cJSON_GetStringValue(get(j,"ticket"));
        if(ticket&&strlen(ticket)==32){
            strcopy(r.ticket,ticket);
            for(int i=0;i<9;i++){
                auto *k=at(get(j,"keys"),i);
                if(cJSON_IsNumber(k)&&k->valueint>=0&&k->valueint<=16)r.keys[i]=k->valueint;
            }
        }
        if((r.cpu>=0&&r.mem>=0)||r.ticket[0]){
            xSemaphoreTake(guard,portMAX_DELAY);r.seq=latest.seq+1;latest=r;received[0]=esp_timer_get_time();xSemaphoreGive(guard);
        }
        cJSON_Delete(j);
    }
}
static esp_err_t httpEvent(esp_http_client_event_t *event){
    if(event->event_id==HTTP_EVENT_ON_DATA&&event->data_len>0){
        auto &b=*(Buffer*)event->user_data;
        if(event->data_len>8192-b.used){b.overflow=true;return ESP_FAIL;}
        memcpy(b.data+b.used,event->data,event->data_len);b.used+=event->data_len;b.data[b.used]=0;
    }
    return ESP_OK;
}
static cJSON *fetch(const char *url,Buffer &body){
    body.clear();
    esp_http_client_config_t cfg{};
    cfg.url=url;cfg.crt_bundle_attach=esp_crt_bundle_attach;cfg.event_handler=httpEvent;
    cfg.user_data=&body;cfg.timeout_ms=5500;cfg.disable_auto_redirect=true;
    auto c=esp_http_client_init(&cfg);
    if(!c)return nullptr;
    bool success=esp_http_client_perform(c)==ESP_OK&&esp_http_client_get_status_code(c)==200&&!body.overflow;
    esp_http_client_cleanup(c);
    return success?cJSON_Parse(body.data):nullptr;
}
static const char* sky(int c){
    if(c<0)return "--";
    if(!c)return "晴";
    if(c<=3)return "多云";
    if(c<50)return "雾";
    if(c>=95)return "雷雨";
    return (c>=71&&c<80)||c>=85?"雪":"雨";
}
static bool weather(Feed &f,Buffer &b){
    char url[380];
    snprintf(url,sizeof(url),"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code&daily=temperature_2m_max,temperature_2m_min,weather_code&forecast_days=4&timezone=auto",options.lat,options.lon);
    auto *j=fetch(url,b);
    auto *current=get(j,"current"),*daily=get(j,"daily");
    auto *t=get(current,"temperature_2m");
    bool ok=cJSON_IsNumber(t);
    if(ok){
        snprintf(f.weather[0],sizeof(f.weather[0]),"%s  %.0f C",sky(value(current,"weather_code")),t->valuedouble);
        for(int i=1;i<=3;i++){
            auto *hi=at(get(daily,"temperature_2m_max"),i),*lo=at(get(daily,"temperature_2m_min"),i);
            auto *code=at(get(daily,"weather_code"),i);
            auto *date=cJSON_GetStringValue(at(get(daily,"time"),i));
            if(date&&strlen(date)==10&&cJSON_IsNumber(hi)&&cJSON_IsNumber(lo)&&cJSON_IsNumber(code))
                snprintf(f.weather[i],76,"%.5s    %s     %.0f / %.0f C",date+5,sky(code->valueint),lo->valuedouble,hi->valuedouble);
        }
    }
    cJSON_Delete(j);
    snprintf(url,sizeof(url),"https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.4f&longitude=%.4f&current=us_aqi",options.lat,options.lon);
    j=fetch(url,b);
    int aqi=value(get(j,"current"),"us_aqi",1000);
    if(aqi>=0)snprintf(f.air,sizeof(f.air),"%.24s    US AQI %d",options.city,aqi);
    else snprintf(f.air,sizeof(f.air),"%.24s    空气数据不可用",options.city);
    cJSON_Delete(j);return ok;
}
static bool feed(Feed &f,Buffer &b){
    auto *j=fetch(options.url,b);if(!j)return false;
    auto *items=get(j,"news"),*stocks=get(j,"stocks");
    bool ok=cJSON_IsArray(items)||cJSON_IsArray(stocks);
    if(ok){
        for(int i=0;i<6;i++)strcopy(f.news[i],cJSON_GetStringValue(at(items,i)));
        for(int i=0;i<3;i++){
            auto *item=at(stocks,i);strcopy(f.stock[i],cJSON_GetStringValue(get(item,"label")));
            auto *data=get(item,"ohlc");f.barCount[i]=0;
            for(int k=0;k<16&&k<cJSON_GetArraySize(data);k++){
                auto *row=at(data,k);float a[4]{};bool good=true;
                for(int x=0;x<4;x++){
                    auto *v=at(row,x);
                    if(!cJSON_IsNumber(v)||v->valuedouble<=0||v->valuedouble>=1e8){good=false;break;}
                    a[x]=v->valuedouble;
                }
                if(good&&a[1]>=std::max(a[0],a[3])&&a[2]<=std::min(a[0],a[3]))
                    std::copy_n(a,4,f.bars[i][f.barCount[i]++]);
            }
        }
    }
    cJSON_Delete(j);return ok;
}
static void webTask(void*){
    Buffer *buf=new(std::nothrow) Buffer;Feed *next=new(std::nothrow) Feed;
    if(!buf||!next){delete buf;delete next;vTaskDelete(nullptr);return;}
    for(;;){
        if(!online||time(nullptr)<1700000000){vTaskDelay(pdMS_TO_TICKS(3000));continue;}
        bool localWeather=options.weather&&weather(*next,*buf);
        bool localFeed=options.url[0]&&feed(*next,*buf);
        bool ok=localWeather||localFeed;
        if(ok){
            time_t t=time(nullptr);tm date{};localtime_r(&t,&date);
            if(localWeather){
                strftime(next->weatherTime,32,"%m-%d %H:%M",&date);
                next->weatherStamp=t;
            }
            if(localFeed){
                strftime(next->updated,32,"%m-%d %H:%M",&date);
                next->dataStamp=t;
            }
            xSemaphoreTake(guard,portMAX_DELAY);*cached=*next;revision++;xSemaphoreGive(guard);
        }
        vTaskDelay(pdMS_TO_TICKS(ok?900000:60000));
    }
}
static void metricsTask(void*){
    config();
    readCloud();
    if(sources.load()){
        nvs_handle_t h;uint8_t disabled=0;
        if(nvs_open("cube_os",NVS_READONLY,&h)==ESP_OK){
            nvs_get_u8(h,"pc_off",&disabled);nvs_close(h);
        }
        paired=!disabled;
        configured=true;
    }
    if(options.weather||options.url[0])xTaskCreate(webTask,"cube_feed",11008,nullptr,2,nullptr);
    for(;;){
        if(forget.exchange(false)){
            nvs_handle_t h;
            if(nvs_open("cube_os",NVS_READWRITE,&h)==ESP_OK){
                nvs_set_u8(h,"pc_off",paired?0:1);nvs_commit(h);nvs_close(h);
            }
        }
        Action action{};
        xQueueReceive(actions,&action,0);
        if(action.slot)feedback=-2;
        manageCloud();
        if(online&&paired&&(sources.load()&1))requestMetrics(action);
        if(action.slot&&feedback==-2)feedback=-1;
        ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1800));
    }
}
}
void networkStart(){
    guard=xSemaphoreCreateMutex();cached=new(std::nothrow) Feed;
    actions=xQueueCreate(1,sizeof(Action));
    if(guard&&cached&&actions)xTaskCreate(metricsTask,"cube_stats",10240,nullptr,2,&worker);
}
bool sendShortcut(int slot,unsigned seq){
    if(!worker||!paired||!online||slot<0||slot>=9||xSemaphoreTake(guard,0)!=pdTRUE)return false;
    Action a{};
    if(seq==latest.seq&&latest.keys[slot]&&latest.ticket[0]){
        a.slot=uint8_t(slot+1);memcpy(a.ticket,latest.ticket,33);latest.ticket[0]=0;
    }
    xSemaphoreGive(guard);
    if(!a.slot||xQueueSend(actions,&a,0)!=pdTRUE)return false;
    xTaskNotifyGive(worker);return true;
}
void disconnectHelper(){if(configured){paired=!paired;forget=true;}}
void networkUpdate(Device &d,int64_t now){
    static uint32_t rev=0;
    if(!guard||!cached)return;
    online=d.online;d.configured=configured.load();d.paired=paired.load();
    d.cloudStatus=cloudState.load();
    if(!d.sourceMask&&d.configured){
        d.sourceMask=sources.load();
        // Use the first cloud feed by default when cloud pairing is present.
        for(int i=1;i<=4;i++)if(d.sourceMask&(1<<i)){d.source=i;break;}
    }
    int result=feedback.load();
    if((result==1||result==-1)&&feedback.compare_exchange_strong(result,0))
        snprintf(d.notice,sizeof(d.notice),"%s",result==1?"电脑已响应":"未确认执行，请检查电脑");
    d.wallpaper=wallpaper.load();
    if(!d.paired)d.feed.stamp=0;
    if(xSemaphoreTake(guard,0)!=pdTRUE)return;
    auto &f=d.feed;
    if(rev!=revision){
        rev=revision;f.dataStamp=cached->dataStamp;f.weatherStamp=cached->weatherStamp;
        strcopy(f.weatherTime,cached->weatherTime);
        memcpy(f.weather,cached->weather,sizeof(f.weather));memcpy(f.air,cached->air,sizeof(f.air));
        memcpy(f.news,cached->news,sizeof(f.news));memcpy(f.stock,cached->stock,sizeof(f.stock));
        memcpy(f.bars,cached->bars,sizeof(f.bars));memcpy(f.barCount,cached->barCount,sizeof(f.barCount));
        strcopy(f.updated,cached->updated);
    }
    const auto &sample=reports[d.source];
    int64_t age=(esp_timer_get_time()-received[d.source])/1000;
    if(d.paired&&sample.seq!=f.seq&&age<10000){
        static_cast<Telemetry&>(f)=sample;
        f.cpu=sample.cpu;f.gpu=sample.gpu;f.mem=sample.mem;
        f.tcpu=sample.tcpu;f.tgpu=sample.tgpu;f.stamp=now-age;
        memmove(f.chart,f.chart+1,29*sizeof(int));f.chart[29]=f.cpu;
    }
    xSemaphoreGive(guard);
}
}
