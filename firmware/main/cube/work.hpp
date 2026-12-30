#pragma once
#include "model.hpp"
namespace cube {
void OS::jobCat(){
    int phase=p.motion?int((now/150)%4):0;
    int state=live()?hw.feed.state:5;
    restoreGlass(104,64,272,160);
    int rise=state==2&&phase%2?16:0;
    if(state==0){
        int y=143-(phase/2)*4;
        rect(167,y+8,143,46,Fur,18);
        rect(270,y+20,51,34,0xf39745,14);
        rect(279,y+40,39,14,Fur,6);
        for(int i=0;i<3;i++)rect(235+i*15,y+8,8,16,0xf39745);
        rect(152,y-3,78,54,Fur,9);
        for(int i=0;i<2;i++){
            int x=153+i*54;
            rect(x,y-20,22,23,Fur);rect(x+6,y-14,10,11,Coral);
            rect(x+9-i*15,y+23,19,5,Charcoal);
            rect(x+4,y+44,22,10,Milk,3);
        }
        rect(186,y+30,9,6,Charcoal);
        rect(145,y+55,180,5,Rule);
    }else cat(188,88-rise,7,phase);
    if(state==1){
        rect(158,151,164,52,0x4b4d51,6);rect(166,158,148,37,Card,4);
        for(int i=0;i<3;i++)rect(178,165+9*i,38+((phase+i)*17)%78,4,i==1?White:accent);
        rect(154,198,172,17,Soft,3);
        for(int j=0;j<2;j++)for(int i=0;i<12;i++)rect(161+13*i,200+7*j,10,5,Card,1);
        for(int i=0;i<2;i++)rect(171+i*108,187+((phase+i)%2)*13,27,13,Fur,4);
    }else if(state==2){
        for(int i=0;i<12;i++)rect(129+(i*49)%216,76+(phase*12+i*29)%72,7,8,i%2?accent:White);
        for(int i=0;i<2;i++)line(211+i*58,156-rise,169+i*142,121-rise,Fur,7);
    }else if(state==3){
        rect(300,107,6,89,Soft);rect(270,80,66,57,Coral,9);
        line(255,165,300,154,Fur,5);
        rect(298,89,10,24,Ink,3);dot(303,124,5,Ink);
    }else if(state==0){
        for(int i=0;i<2;i++){
            int x=295+i*21,y=104-17*i-2*phase;
            rect(x,y,15,3,Mint);line(x+13,y,x,y+13,Mint);rect(x,y+13,15,3,Mint);
        }
    }
}

void OS::gpuReadings(bool job,int y){
    auto &f=hw.feed;
    auto number=[&](int x,int lineY,int value,const char *suffix){
        if(value<0)txt(x,lineY,Muted,30,"--");
        else txt(x,lineY,White,30,"%d%s",value,suffix);
    };
    int mem=job?f.jobMem:f.vram,total=job?f.jobTotal:f.total;
    int temp=job?f.jobTemp:f.tgpu;
    txt(81,y,Soft,20,"GPU");txt(240,y,Soft,20,"显存 GiB");txt(399,y,Soft,20,"温度");
    number(81,y+40,job?f.jobGpu:f.gpu,"%");
    if(mem>=0&&total>0)txt(240,y+40,White,24,"%.1f/%.1f",mem/1024.,total/1024.);
    else txt(240,y+40,Muted,24,"--");
    number(399,y+40,temp," C");
    for(int x:{151,329})rect(x,y-5,1,54,Rule);
}

void OS::jobReadings(){
    auto &f=hw.feed;
    texts=readingsAt;
    const char *status[]={"等待启动","运行中","已完成","异常退出","已停止 · 结果未知","监控不可用","多个匹配"};
    Color col=f.state==3?Coral:f.state==2?Mint:f.state==1?accent:Soft;
    txt(240,251,col,24,"%s",status[f.state]);
    gpuReadings(true,304);
}

void OS::workScreen(){
    auto &f=hw.feed;
    const bool online=live();
    const char *tabs[]={"性能","训练","游戏","快捷键"};
    const char *heads[]={"电脑性能",online?(f.remote?"远程训练":"本机训练"):"训练监控","游戏副屏","快捷控制"};
    if(hw.sourceMask>1){
        const char *names[]={"LAN","PC","GPU1","GPU2","GPU3"};
        char label[64];
        bool multiple=(hw.sourceMask&(hw.sourceMask-1))!=0;
        snprintf(label,sizeof(label),"%s · %s%s",names[hw.source],heads[tab],multiple?"  >":"");
        title(label);
        if(multiple)hit(80,0,280,60,NextSource);
    }else title(heads[tab]);
    glyphRun(407,17,autoTurn?glyph::Rotate:glyph::Lock,autoTurn?Soft:accent);
    hit(365,2,104,62,Orientation);
    if(!material)rect(27,385,426,1,Rule);
    for(int i=0;i<4;i++){
        int x=75+i*110;
        if(tab==i){
            if(material)frost(x-51,394,102,52,26,22);
            else rect(x-22,384,44,3,accent,1);
        }
        txt(x,420,tab==i?accent:Soft,20,"%s",tabs[i]);
        hit(x-55,386,110,65,WorkTab+i);
    }
    if(tab==3&&hw.source){
        symbol(240,154,glyph::Lock,Soft);
        txt(240,230,White,24,"快捷键仅限局域网");
        txt(240,271,Soft,20,"%s",hw.sourceMask&1?"点顶部标题切换至 LAN":"在 Studio 配对局域网");
        return;
    }
    if(!online){
        if(tab==1)jobCat();
        else{
            symbol(240,158,glyph::Computer,White);
            for(int i=-1;i<=1;i++)dot(240+14*i,202,3,i?Rule:accent);
        }
        const char *tip=hw.configured?"检查电脑助手与局域网":"在电脑端打开 Studio 配对";
        if(hw.source){
            const char *messages[]={"等待网络和校时","连接云端中","等待采集端上报","检查网络、时间与账户","检查主题权限","检查校时与配对文件"};
            tip=messages[hw.cloudStatus];
        }else if(hw.cloudStatus==6)tip="请检查 cloud.json";
        txt(240,247,White,24,"%s",!hw.paired?"监控未启用":hw.source?"云端监控":"等待电脑连接");
        txt(240,286,Soft,20,"%s",tip);
        if(hw.configured)btn(134,315,212,50,hw.paired?"停用监控":"启用监控",Reset);
        return;
    }
    auto number=[&](int x,int y,int value,const char *suffix,Color c=White,int size=30){
        if(value<0)txt(x,y,Muted,size,"--");
        else txt(x,y,c,size,"%d%s",value,suffix);
    };
    auto speed=[&](int x,int y,const char *label,int kb){
        txt(x,y,Soft,20,"%s",label);
        if(kb<0)txt(x+91,y,Muted,20,"--");
        else if(kb>=1024000)txt(x+91,y,White,20,"%.1f GB/s",kb/1048576.);
        else if(kb>=1024)txt(x+91,y,White,20,"%.1f MB/s",kb/1024.);
        else txt(x+91,y,White,20,"%d KB/s",kb);
    };
    if(tab==0){
        const char *names[]={"CPU","GPU","RAM"};int values[]={f.cpu,f.gpu,f.mem};
        for(int i=0;i<3;i++){
            int x=84+i*156;
            txt(x,94,Soft,20,"%s",names[i]);
            number(x,137,values[i],"%",White,42);
            for(int j=0;j<18;j++)
                rect(x-53+j*6,174,4,9,values[i]*18>=100*j+50?(i?White:accent):Rule,1);
        }
        // Give the chart a quiet baseline without another surrounding panel.
        for(int i=0;i<30;i++){
            int x=37+14*i;
            for(int j=0;j<3;j++)rect(x,212+25*j,2,2,Rule);
            if(i&&f.chart[i]>=0&&f.chart[i-1]>=0)
                line(x-14,262-f.chart[i-1]*6/10,x,262-f.chart[i]*6/10,accent);
        }
        if(f.chart[29]>=0)dot(443,262-f.chart[29]*6/10,4,accent);
        txt(61,284,Soft,20,"CPU");number(150,284,f.tcpu," C",White,20);
        txt(278,284,Soft,20,"GPU");number(369,284,f.tgpu," C",White,20);
        speed(61,316,"下载",f.rx);speed(278,316,"上传",f.tx);
        speed(61,349,"读取",f.readKB);speed(278,349,"写入",f.writeKB);
    }else if(tab==1){
        jobCat();
        readingsAt=texts;
        jobReadings();
    }else if(tab==2){
        txt(129,88,Soft,20,"FPS");txt(351,88,Soft,20,"1%% LOW");
        number(129,135,f.fps,"",accent,42);number(351,135,f.low,"",White,42);
        gpuReadings(false,194);
        rect(38,259,404,1,Rule);
        number(81,282,f.watts," W",White,24);number(240,282,f.fan,"%",White,24);number(399,282,f.rtt," ms",White,24);
        txt(81,312,Soft,20,"功耗");txt(240,312,Soft,20,"风扇");txt(399,312,Soft,20,"电脑延迟");
        if(f.minutes>=0)txt(139,348,Soft,20,"游戏 %d 分钟",f.minutes);
        else txt(139,348,Soft,20,"等待游戏");
        const char *jobs[]={"等待启动","训练中","训练完成","训练异常","结果未知","监控不可用","多个匹配"};
        txt(341,348,f.state==3?Coral:f.state==1?accent:Soft,20,"%s",jobs[f.state]);
    }else{
        const char *labels[]={"未设置","静音","音量减","音量加","上一首","播放暂停","下一首","截图","桌面","任务管理","计算器","记事本","文件夹","工作区","应用一","应用二","应用三"};
        const int icons[]={0,glyph::Mute,glyph::Quieter,glyph::Louder,glyph::Previous,glyph::Play,glyph::Next,
            glyph::Capture,glyph::Desktop,glyph::Computer,glyph::Calculator,glyph::Reader,glyph::Files,glyph::Launch,
            glyph::Launch,glyph::Launch,glyph::Launch};
        bool any=false;
        for(int i=0;i<9;i++){
            int x=90+i%3*150,y=113+i/3*101;
            int code=f.keys[i];if(code<0||code>16)code=0;
            if(code){
                symbol(x,y-4,icons[code],code==5?accent:White);
                txt(x,y+31,Soft,20,"%s",labels[code]);
                any=true;
            }else{
                rect(x-9,y+5,19,3,Muted,1);rect(x-1,y-3,3,19,Muted,1);
            }
            hit(x-70,y-40,140,98,DeckKey+i);
        }
        if(!any)txt(240,347,Soft,20,"在 Studio 中设置快捷键");
    }
}
}
