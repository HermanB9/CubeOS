#include "model.hpp"
#include "work.hpp"
namespace cube {
static const char *soundLabel(int id){
    if(id>=1&&id<=4)return sounds[id-1];
    return id==5?"录音中":id==6?"回放中":id==7?"提示音":"已停止";
}
void OS::media(){
    title(names[page]);
    char t[96]={};auto &f=hw.feed;
    if(page==Sound){
        for(int i=0;i<4;i++)card(i,sounds[i],SetTune+i,hw.audio==1+i?"停止":i?"TF 卡":"内置");
        if(soundEnd>now)snprintf(t,sizeof(t),"%lld 分钟",(long long)(soundEnd-now+59999)/60000);
        card(4,"定时关闭",SoundTimer,t[0]?t:"关闭");
        txt(240,417,Soft,20,"当前  %s",soundLabel(hw.audio));
    }else if(page==Record){
        int sec=(hw.audio==5||hw.audio==6)?int((now-hw.audioStart)/1000):0;
        dot(240,122,21,hw.audio==5?Coral:Soft);digits(sec/60,sec%60,183,10,White);
        txt(240,344,hw.audio==5?Coral:Soft,20,"%s  /  WAV 24 kHz",soundLabel(hw.audio));
        pairButtons(hw.audio==5?"停止保存":"开始录音",RecordToggle,hw.audio==6?"停止回放":"回放最新",PauseSound);
    }else if(page==Files){
        btn(337,6,128,50,"上级目录",Main);
        if(!hw.sd)txt(240,211,Soft,24,"请插入 TF 卡");
        else{
            txt(240,85,accent,20,"剩余 %lld / %lld MB",(long long)hw.freeMB,(long long)hw.cardMB);
            if(!hw.entries)txt(240,226,Soft,20,"此页没有文件");
            for(int i=0;i<hw.entries&&i<6;i++)btn(20,107+46*i,440,43,hw.files[i],Entry+i);
            pairButtons("上页",Prev,"下页",Next);
        }
    }else if(page==CardReader){
        txt(240,152,White,30,"切换为 USB 读卡器");
        txt(240,216,Soft,20,"请先退出访问存储卡的应用");
        txt(240,251,Soft,20,"确认后设备会重启，结束时安全弹出");
        pairButtons("确认切换",USB,"取消",Back);

    }else{
        const char *data=page==Weather?f.weather[0]:page==Market?f.stock[tab]:f.news[tab];
        if(!*data){
            symbol(240,158,page==Weather?glyph::Weather:page==Market?glyph::Market:glyph::News,Soft);
            txt(240,229,White,24,"暂无数据");
            txt(240,272,Soft,20,"检查网络与数据源设置");
        }else if(page==Weather){
            for(int i=0;i<4;i++){
                if(i)rect(34,70+i*60,412,1,Rule);
                txt(240,100+i*60,i?White:accent,20,"%s",f.weather[i]);
            }
            txt(240,350,Soft,20,"%s",f.air);
        }else if(page==Market){
            txt(240,105,White,20,"%s",data);
            float hi=0,lo=1e9f;
            for(int i=0;i<f.barCount[tab];i++){
                hi=std::max(hi,f.bars[tab][i][1]);lo=std::min(lo,f.bars[tab][i][2]);
            }
            if(hi>lo){
                auto y=[&](float value){return 309-int(165*(value-lo)/(hi-lo));};
                for(int i=0;i<f.barCount[tab];i++){
                    float *a=f.bars[tab][i];int x=35+i*27;Color c=a[3]>=a[0]?Coral:Mint;
                    line(x,y(a[1]),x,y(a[2]),c);rect(x-7,std::min(y(a[0]),y(a[3])),15,std::abs(y(a[0])-y(a[3]))+2,c);
                }
            }
        }else{
            int row=0;
            while(*data&&row<6){
                int n=0,width=0;
                while(data[n]&&width<38){
                    auto c=(unsigned char)data[n];int advance=c<128?1:c<224?2:c<240?3:4;
                    if(std::strlen(data+n)<size_t(advance))break;
                    n+=advance;width+=c<128?1:2;
                }
                if(!n)break;
                txt(240,110+row*36,row?Soft:White,20,"%.*s",n,data);data+=n;row++;
            }
        }
        if(page!=Weather)pairButtons("上一条",Prev,"下一条",Next);
        auto *date=page==Weather?f.weatherTime:f.updated;
        auto age=std::time(nullptr)-(page==Weather?f.weatherStamp:f.dataStamp);
        if(*date)txt(240,page==Weather?393:354,Soft,20,"%s %s",!hw.online||age>1800||age<0?"旧数据":"更新",date);
        if(page==Weather)txt(240,437,Soft,20,"Open-Meteo  /  CAMS");
    }
}
}
