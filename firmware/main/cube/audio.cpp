#include "device.hpp"
#include <atomic>
#include <dirent.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_random.h"
#include "storage_service.h"
#include "audio_session.h"
#include "nvs.h"

namespace cube {
namespace {
std::atomic<int> desired{0},active{0},problem{0};
TaskHandle_t task=nullptr;
struct Wav {
    char riff[4]={'R','I','F','F'};uint32_t length=36;
    char format[8]={'W','A','V','E','f','m','t',' '};uint32_t fmt=16;
    uint16_t encoding=1,channels=1;
    uint32_t rate=24000,bytes=48000;uint16_t block=2,bits=16;
    char data[4]={'d','a','t','a'};uint32_t size=0;
    bool supported()const{
        return !memcmp(riff,"RIFF",4)&&!memcmp(format,"WAVEfmt ",8)&&fmt==16&&
            encoding==1&&(channels==1||channels==2)&&rate==24000&&bits==16&&!memcmp(data,"data",4)&&size>0;
    }
};
static_assert(sizeof(Wav)==44);

bool pathForRecording(char *path,size_t size,bool create){
    nvs_handle_t h;
    if(nvs_open("cube_os",NVS_READWRITE,&h)!=ESP_OK)return false;
    uint32_t id=0;nvs_get_u32(h,"record",&id);
    if(create)mkdir("/sdcard/music",0775);
    struct stat sb{};
    do{
        if(create)++id;
        snprintf(path,size,"/sdcard/music/Cube-%08lu.wav",(unsigned long)id);
    }while(create&&stat(path,&sb)==0);
    bool ok=!create||(nvs_set_u32(h,"record",id)==ESP_OK&&nvs_commit(h)==ESP_OK);
    nvs_close(h);return ok;
}

bool stream(int mode){
    if(session_codec_init()!=ESP_OK)return false;
    if(mode==5){
        if(session_codec_set_voice_fs(24000,16,CODEC_VOICE_INPUT_CHANNELS,
            ES7210_TDM_ALL_SLOTS_MASK,ES7210_PHYSICAL_FRONT_MIC_MASK)!=ESP_OK)return false;
    }else if(session_codec_set_fs(24000,16,I2S_SLOT_MODE_STEREO)!=ESP_OK)return false;
    char path[100]={};
    FILE *file=nullptr;
    Wav wav{};
    if(mode==5||mode==6){
        storage_service_info_t info{};
        if(mode==5&&(storage_service_get_info(&info)!=ESP_OK||info.free_bytes<1024*1024))return false;
        if(!pathForRecording(path,sizeof(path),mode==5))return false;
    }else if(mode>=2&&mode<=4){
        const char *names[]={"rain","ocean","forest"};
        snprintf(path,sizeof(path),"/sdcard/CubeOS/%s.wav",names[mode-2]);
    }
    if(*path){
        file=fopen(path,mode==5?"wb":"rb");if(!file)return false;
        bool ok=mode==5?fwrite(&wav,1,sizeof(wav),file)==sizeof(wav):
            fread(&wav,1,sizeof(wav),file)==sizeof(wav)&&wav.supported();
        if(!ok){fclose(file);return false;}
    }
    bool ok=true;
    constexpr int frames=240;
    alignas(16) int16_t samples[frames*4];
    unsigned int block=0;uint32_t state=esp_random()|1;
    active=mode;
    int fade=160;
    while(desired.load()==mode||(desired.load()==-1&&mode<=4&&fade>0)){
        if(mode==5){
            size_t n=0;
            if(session_i2s_read(samples,sizeof(samples),&n,1000)!=ESP_OK||n!=sizeof(samples)){ok=false;break;}
            for(int i=0;i<frames;i++)samples[i]=samples[i*4];
            size_t bytes=fwrite(samples,1,frames*2,file);
            wav.size+=bytes;
            if(bytes!=frames*2||wav.size>=0x7f000000u){ok=false;break;}
            if(++block%400==0)fflush(file);
            continue;
        }
        size_t count=frames;
        if(file){
            count=fread(samples,2*wav.channels,frames,file);
            if(!count){
                if(ferror(file)||!block){ok=false;break;}
                if(mode==6)break;
                if(fseek(file,sizeof(wav),SEEK_SET)){ok=false;break;}
                block=0;continue;
            }
            if(wav.channels==1)for(int i=int(count)-1;i>=0;--i)samples[i*2+1]=samples[i*2]=samples[i];
        }else{
            if(mode==7&&block>=145)break;
            for(int i=0;i<frames;i++){
                state^=state<<13;state^=state>>17;state^=state<<5;
                int s=mode==7?(block%50<23?int(4200*std::sin(i*.26179939f)):0):int(state%3601)-1800;
                samples[2*i]=samples[2*i+1]=s;
            }
        }
        if(desired.load()==-1){
            for(size_t i=0;i<count*2;i++)samples[i]=int(samples[i])*fade/160;
            --fade;
        }
        ++block;
        size_t written=0;
        if(session_i2s_write(samples,count*4,&written,1000)!=ESP_OK||written!=count*4){ok=false;break;}
    }
    if(file){
        if(mode==5){
            wav.length+=wav.size;
            if(fseek(file,0,SEEK_SET)||fwrite(&wav,1,sizeof(wav),file)!=sizeof(wav))ok=false;
        }
        if(fclose(file))ok=false;
    }
    return ok;
}

void player(void*){
    for(;;){
        int mode=desired.load();
        if(mode<0){desired.compare_exchange_strong(mode,0);continue;}
        if(!mode){ulTaskNotifyTake(pdTRUE,portMAX_DELAY);continue;}
        storage_service_lease_t lease{};
        bool ok=mode==1||mode==7||storage_service_acquire(&lease)==ESP_OK;
        bool acquired=ok&&audio_session_acquire(AUDIO_OWNER_CUBE)==ESP_OK;
        ok=acquired&&stream(mode);
        if(acquired){session_codec_dev_stop();audio_session_release(AUDIO_OWNER_CUBE);}
        if(lease.active)storage_service_release(&lease);
        if(!ok)problem=1;
        active=0;
        desired.compare_exchange_strong(mode,0);
    }
}
}
int audioStatus(){int mode=active.load();return mode?mode:std::max(desired.load(),0);}
int audioProblem(){return problem.exchange(0);}
void audioRequest(int mode){
    if(!task&&xTaskCreate(player,"cube_audio",8192,nullptr,5,&task)!=pdPASS){problem=1;return;}
    desired=mode;xTaskNotifyGive(task);
}

void browse(Device &dev,int action){
    static int offset=0;static char paths[6][128]{};
    if(action>=0&&action<6&&action<dev.entries){
        if(paths[action][0])strcpy(dev.path,paths[action]);
        else{snprintf(dev.notice,sizeof(dev.notice),"请从对应的媒体应用打开");return;}
        offset=0;
    }else if(action==-2){
        if(char *p=strrchr(dev.path,'/');p&&p>dev.path)*p=0;
        offset=0;
    }else if(action==-3&&dev.entries==6)offset+=6;
    else if(action==-4)offset=std::max(offset-6,0);
    else if(action==-1){offset=0;strcpy(dev.path,"/sdcard");}
    dev.entries=0;dev.sd=false;
    storage_service_lease_t lease{};
    if(storage_service_acquire(&lease)!=ESP_OK)return;
    storage_service_info_t info{};
    if(storage_service_get_info(&info)==ESP_OK){
        dev.freeMB=info.free_bytes>>20;dev.cardMB=info.capacity_bytes>>20;
    }
    DIR *dir=opendir(dev.path);
    if(dir){
        dev.sd=true;int i=0;
        while(dev.entries<6){
            dirent *e=readdir(dir);if(!e)break;
            if(e->d_name[0]=='.'||i++<offset)continue;
            int k=dev.entries++;bool isDir=e->d_type==DT_DIR;
            snprintf(dev.files[k],sizeof(dev.files[k]),"%s%.50s",isDir?"> ":"",e->d_name);
            paths[k][0]=0;
            if(isDir&&strlen(dev.path)+strlen(e->d_name)+2<=sizeof(paths[k])){
                strcpy(paths[k],dev.path);strcat(paths[k],"/");strcat(paths[k],e->d_name);
            }
        }
        closedir(dir);
    }
    storage_service_release(&lease);
}
}
