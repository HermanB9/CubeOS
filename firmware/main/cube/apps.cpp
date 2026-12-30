#include "model.hpp"
namespace cube {
void OS::petCat(){
    cat(163,123-(now-feedAt<900?15:0),11,p.motion?int(now/180%4):0,p.asleep);
}
void OS::focusCat(){
    cat(187,207,8,p.motion?int(now/250%4):0,resting);
    rect(142,322,196,4,Rule,2);
    if(!resting){rect(207,281,97,40,Soft,5);dot(253,300,7,Card);}
}
void OS::widgets(){
    char v[64];
    const char *timeout[]={"常显","1 分钟","3 分钟","5 分钟"};
    int t=p.motion?int((now/120)%1000000):0;
    if(page==Tank){
        if(p.tankStill)t=0;
        for(int i=0;i<24;i++)rect(0,i*20,480,20,0x0c334e - i*0x000102);
        for(int i=0;i<14;i++){
            int x=i*38+10;
            for(int j=0;j<7+i%5;j++){
                int u=x+7*std::sin((j+t*.14)*.6);
                rect(u,455-j*10,6,13,0x2e826f);rect(u+(j%2?6:-10),454-j*10,12,5,0x4fd0a0);
            }
            dot(x,472,25+i%8,0x193851);
            dot((i*87+int(7*std::sin(.13*t))+480)%480,448-(t*2+i*37)%410,2+i%4,0x669bba);
        }
        int age=int(now-feedAt);float k=std::clamp(std::min(age/1200.f,(4900-age)/2000.f),0.f,1.f);
        for(int i=0;i<4;i++){
            int u=(t*(i+1)+163*i+230)%620-70;if(i&1)u=480-u;
            int y=111+i*68+20*std::sin(t*.08+i);
            fish(int(u*(1-k)+(foodX+(i-2)*40)*k),int(y*(1-k)+(foodY+(i%2)*50)*k),i?3:6,i&1?-1:1,palette[(i+2)%5],t/3);
        }
        if(age<1300)for(int i=0;i<5;i++)dot(foodX+i*6-12,foodY+age/30+i%2*9,3,Gold);
        if(p.tankClock)txt(74,35,White,30,"%02d:%02d",clock.tm_hour,clock.tm_min);
        btn(223,9,119,48,p.tankClock?"隐藏时间":"显示时间",TankClock);
        btn(353,9,109,48,p.tankStill?"游动":"静止",TankMotion);
    }else if(page==Pet){
        title("像素桌宠");
        petCat();
        if(p.asleep)txt(345,142,accent,24,"Z z z");
        txt(240,353,White,20,"等级 %d     喂食 %d     互动 %d",1+(p.plays+p.fed)/8,p.fed,p.plays);
        btn(18,390,140,60,"喂食",PetFeed,accent);btn(170,390,140,60,"陪玩",PetPlay);btn(322,390,140,60,p.asleep?"唤醒":"睡觉",PetSleep);hit(70,100,340,212,PetPlay);
    }else if(page==Busy){
        Color c=p.busy==0?Mint:p.busy==1?accent:p.busy==2?Coral:Blue;
        title("工作牌");const char *badges[]={"FREE","BUSY","DND","REST"};
        dot(240,105,7,c);
        txt(240,162,White,42,"%s",badges[p.busy]);txt(240,217,c,24,"%s",states[p.busy]);
        if(busyBefore>=0){
            int sec=busyEnd?int((busyEnd-now)/1000):focus.seconds(now);
            txt(240,310,c,30,"%02d:%02d",sec/60,sec%60);
        }else btn(90,283,300,55,focus.active()?"跟随专注":"忙碌 30 分钟",Go);
        for(int i=0;i<4;i++)btn(16+114*i,379,106,63,states[i],SetMode+i,p.busy==i?c:Card);
    }else if(page==Quick){
        title("快捷面板");
        for(int i=0;i<2;i++){
            int k=i?p.volume:p.bright;
            txt(57,91+i*89,White,20,"%s",i?"音量":"亮度");txt(403,91+i*89,Soft,20,"%d%%",k);
            bar(123+i*89,k,100);dot(34+412*k/100,126+i*89,8,White);
            hit(21,98+i*89,438,59,i?Volume:Brightness);
        }
        btn(20,251,137,74,hw.wifiOn?"关闭网络":"开启网络",Internet);btn(171,251,137,74,p.silent?"恢复声音":"静音",Quiet);btn(322,251,137,74,"工作牌",Busy);
        btn(20,343,137,74,p.night?"夜间开启":"夜间关闭",Dark);btn(171,343,137,74,"锁触控",Lock);btn(322,343,137,74,"息屏",Sleep);
    }else if(page==Preferences){
        title("设置");btn(356,7,108,48,tab?"上一页":"下一页",Mode);
        if(!tab){
            card(0,"原厂设置",Settings,"网络与存储");card(1,"手动校时",SetTime);card(2,"个性主题",Themes,themes[p.theme]);
            card(3,"在线入口",Services);card(4,"按键检测",Keys);card(5,"电子相框",Frame);
        }else{
            card(0,"电池息屏",Standby,timeout[p.idle]);card(1,"充电息屏",PlugIdle,timeout[p.plugIdle]);
            card(2,"夜间降亮",Dark,p.night?"22:00 - 07:00":"关闭");
            card(3,"闲置展示",Watch,p.idleShow==0?"表盘":p.idleShow==1?"鱼缸":"相册");
            card(4,"动态效果",Cycle,p.motion?"开":"关");
            card(5,"体感灵敏度",Speed,p.sensitivity==0?"低":p.sensitivity==1?"中":"高");
        }
    }else if(page==Services){
        title("在线入口");
        for(int i=0;i<5;i++)card(i,names[services[i]],Choice+i,p.visible(services[i])?"显示":"隐藏");
        txt(240,421,Soft,20,"只调整菜单显示，点按切换");
    }else if(page==Frame){
        title("电子相框");
        const char *folders[]={"pictures","photos","CubeOS/frame"};
        const char *delays[]={"4 秒","10 秒","30 秒","60 秒"};
        card(0,"相册目录",FrameFolder,folders[p.folder]);card(1,"轮播间隔",FrameInterval,delays[p.slide]);
        card(2,"播放顺序",FrameShuffle,p.shuffle?"随机":"顺序");card(3,"显示比例",FrameFill,p.fill?"铺满":"适应");
        card(4,"叠加时间",FrameClock,p.overlay?"开":"关");card(5,"开始轮播",FrameStart);
    }else if(page==Themes){
        title("主题");btn(356,7,108,48,tab?"选表盘":"外观",Mode);
        if(!tab){
            for(int i=0;i<5;i++)card(i,themes[i],Choice+i,i==p.theme?"当前":"预览");
            card(5,"恢复默认",Reset);
        }else{
            card(0,"主题配色",Accent,"切换");dot(285,96,8,accent);
            card(1,"图标",ThemeIcon,p.iconStyle?"圆形":"圆角方形");
            card(2,"时钟字体",ThemeFont,p.themeFont==0?"花体":p.themeFont==1?"数码":"圆体");
            card(3,"背景",ThemeWall,backgroundNames[p.wall]);
            card(4,"启动标志",ThemeBoot,p.boot?"开":"关");card(5,"动态效果",Cycle,p.motion?"开":"关");
        }
    }else{snprintf(v,sizeof(v),"CubeOS");title(v);}
}

void OS::timePage(){
    char v[96];
    if(page==Calendar){
        title("万年历");btn(24,70,70,48,"<",Prev);btn(386,70,70,48,">",Next);
        txt(240,94,White,30,"%04d / %02d",calY,calM);
        for(int i=0;i<7;i++)txt(46+i*65,146,(i==0||i==6)?Gold:Soft,20,"%s",days[i]);
        for(int j=1;j<=monthDays(calY,calM);j++){
            int pos=dayNum(calY,calM,1)%7+j-1,x=46+pos%7*65,y=186+pos/7*42;
            if(j==calD)rect(x-25,y-19,50,39,accent,13);
            txt(x,y,j==calD?Ink:White,20,"%d",j);hit(x-30,y-20,60,41,400+j);
        }
        lunar(v,sizeof(v),calY,calM,calD);txt(133,434,accent,20,"%s",v);
        int day=dayNum(calY,calM,calD);const char *kind="正常";
        for(int ex:p.job.exceptions)if(std::abs(ex)==day)kind=ex>0?"上班":"休息";
        snprintf(v,sizeof(v),"调休 / %s",kind);btn(270,409,180,48,v,ToggleDay);
    }else if(page==Focus){
        title(resting?"休息中":"专注");
        int sec=focus.active()?focus.seconds(now):p.minutes*60;
        digits(sec/60,sec%60,78,9,White);
        focusCat();
        if(focus.active())bar(350,int(focus.total)-sec*1000,int(focus.total));
        else{
            btn(28,226,74,62,"-",Less);btn(378,226,74,62,"+",More);
            char s[50];snprintf(s,sizeof(s),"%s %d 分钟  /  今日 %d 次",field?"休息":"专注",field?p.rest:p.minutes,p.focusCount);
            txt(240,355,Soft,20,"%s",s);hit(100,334,280,48,Change);
        }
        pairButtons(focus.active()?(focus.end?"暂停":"继续"):"开始",Go,focus.active()?"结束":"切换时长",focus.active()?Reset:Change);
    }else if(page==Alarm){
        title(tab==0?"闹钟":tab==1?"倒计时":"秒表");btn(348,6,118,50,"切换",Mode);
        int64_t runtime=stopwatchAccum+(stopwatchAt?now-stopwatchAt:0);
        int sec=tab==0?p.alarmMinute:tab==1?(countdown.active()?countdown.seconds(now):duration?duration:300):int(runtime/1000);
        digits(sec/60,sec%60,118,12,White);
        if(tab<2){
            btn(31,304,99,56,"-",Less);btn(350,304,99,56,"+",More);
            btn(143,304,194,56,tab?(field?"调整十秒":"调整分钟"):(field?"调整分钟":"调整小时"),Change);
        }else txt(240,317,accent,30,"%d 小时  %d 毫秒",sec/3600,int(runtime%1000));
        if(!tab)btn(69,389,342,58,p.alarm?"已开启，点此关闭":"每天提醒",Go,accent);
        else pairButtons((tab==1?bool(countdown.end):bool(stopwatchAt))?"暂停":"开始",Go,"重置",Reset);
    }else if(page==Dates){
        title(tab==0?"下班倒计时":tab==1?"重要日期":"班次设置");
        btn(354,6,110,50,"切换",Mode);
        if(!validTime()){btn(90,198,300,70,"请先校时",SetTime,accent);return;}
        if(tab==0){
            int today=dayNum(year(),month(),clock.tm_mday);
            auto j=p.job.status(clock.tm_wday,minute(),today);
            int mins=j.working?j.remain:j.next;
            txt(240,116,Soft,24,"%s",j.working?"距离下班":"距离上班");
            if(mins>=1440)txt(240,213,White,42,"%d天 %02d:%02d",mins/1440,mins%1440/60,mins%60);
            else digits(mins/60,mins%60,155,10,White);
            if(j.working)bar(309,j.done,j.total);
            int off=0;while(off<7&&p.job.works((clock.tm_wday+off)%7,today+off))off++;
            if(off==7)txt(240,354,Gold,20,"本周每天上班");
            else txt(240,354,Gold,20,"距离下个休息日 %d 天",off);
            pairButtons("重要日期",Next,"设置班次",Prev);
        }else if(tab==1){
            for(int i=0;i<5;i++){
                int idx=i==0&&p.pinned>=0?p.pinned:i==p.pinned?0:i;
                auto d=p.dates[idx];int n=d.distance(year(),month(),clock.tm_mday);
                if(!d.on)snprintf(v,sizeof(v),"点击添加");
                else if(n==0)snprintf(v,sizeof(v),"今天");
                else snprintf(v,sizeof(v),"%s %d 天",n<0?"已过":"还有",std::abs(n));
                card(i,eventNames[idx],SetDate+idx,v);
                if(idx==p.pinned)dot(22,96+i*62,4,accent);
            }
        }else{
            for(int i=0;i<7;i++)btn(10+i*66,85,60,57,days[i],Choice+i,p.job.mask&(1<<i)?accent:Card);
            int values[]={p.job.from,p.job.to,p.job.lunch,p.job.rest};const char* fields[]={"上班","下班","午休","休息时长"};
            int cmds[]={WorkTime,WorkWeek,WorkPause,Wave};
            for(int j=0;j<4;j++){snprintf(v,sizeof(v),"%02d:%02d   +",values[j]/60,values[j]%60);card(j+2,fields[j],cmds[j],v);}
        }
    }else{
        bool e=page==Edit;title(e?eventNames[editId]:"手动校时");
        const char* fields[]={"年","月","日","小时","分钟"};
        txt(240,123,White,30,"%04d / %02d / %02d",e?edit.year:clockEdit.tm_year+1900,e?edit.month:clockEdit.tm_mon+1,e?edit.day:clockEdit.tm_mday);
        if(e){btn(33,170,200,56,edit.annual?"每年重复":"仅一次",Mode);btn(246,170,201,56,p.pinned==editId?"取消置顶":"保存并置顶",Pin);}
        else txt(240,197,White,36,"%02d:%02d",clockEdit.tm_hour,clockEdit.tm_min);
        btn(25,264,90,68,"-",Less);btn(365,264,90,68,"+",More);
        snprintf(v,sizeof(v),"切换  /  %s",fields[field]);btn(128,264,224,68,v,Change);
        pairButtons("保存",Save,e?"停用":"取消",e?Hide:Back);
    }
}
}
