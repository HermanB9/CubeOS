#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#undef near
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "model.hpp"

using namespace cube;
struct Desktop final:Port{
    OS *os=nullptr;
    std::mt19937 rng{std::random_device{}()};
    uint32_t random32()override{return rng();}
    void save(const Prefs&)override{}
    void startApp(int)override{os->notify("此应用需要开发板");}
    void light(int)override{}
    void volume(int)override{}
    void wifi(bool)override{os->notify("预览版不联网");}
    void setClock(std::tm)override{os->notify("预览版不修改电脑时间");}
    void audio(int)override{os->notify("请在开发板上使用音频");}
    void files(int)override{}
    void reader()override{os->notify("预览版不访问存储卡");}
    void unpair()override{}
};
static Desktop port;
static OS ui(port);
static uint16_t buf[480*480];
static uint16_t layer[480*480];
static DWORD boot;
static HDC surface;
static HBITMAP dib;
static uint32_t *pixels;
static HFONT fonts[4];
static int sx,sy;
static int mx,my;
static bool pressed=false;
static Buttons buttons;
static bool ioKey=false,powerKey=false;
static DWORD tick;
static void init(){
    ui.buf=buf;ui.layer=layer;port.os=&ui;ui.assist=ui.maze.touch=true;
    surface=CreateCompatibleDC(nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=480;bi.bmiHeader.biHeight=-480;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    dib=CreateDIBSection(surface,&bi,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
    SelectObject(surface,dib);SetBkMode(surface,TRANSPARENT);
    int sizes[]={20,24,30,42};
    for(int i=0;i<4;i++)fonts[i]=CreateFontW(-sizes[i],0,0,0,i==0?FW_NORMAL:FW_MEDIUM,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
}
static bool sample=false;
static void dashboard(int tab,int state=1){
    sample=true;
    ui.go(Computer);ui.tab=tab;
    auto &f=ui.hw.feed;
    f.stamp=std::max<int64_t>(1,ui.now);f.state=state;f.remote=1;
    f.gpu=91;f.mem=64;f.cpu=37;f.tcpu=58;f.tgpu=72;f.rtt=6;
    f.vram=8400;f.total=12288;f.fan=65;f.watts=189;
    f.jobGpu=98;f.jobMem=19600;f.jobTotal=24576;f.jobTemp=73;
    f.fps=143;f.low=104;f.minutes=42;
    f.rx=21100;f.tx=540;f.readKB=76100;f.writeKB=4900;
    for(int n=0;n<30;n++)f.chart[n]=20+(n*31)%43+(n%4)*6;
    int codes[]={2,1,3,4,5,6,7,8,13};std::copy_n(codes,9,f.keys);
}
static void drawFrame(bool patched=false){
    if(!patched)ui.render();
    if(pressed&&!ui.touch.consumed){int cx,cy;ui.pressLens(sx,sy,mx,my,cx,cy);}
    for(int i=0;i<480*480;i++){int p=buf[i];pixels[i]=ui.asleep?0:((p&0xf800)<<8)|((p&0x7e0)<<5)|((p&31)<<3);}
    if(ui.asleep)return;
    for(int i=0;i<ui.texts;i++){
        auto &a=ui.captions[i];
        wchar_t line[100]{};
        MultiByteToWideChar(CP_UTF8,0,a.str,-1,line,100);
        bool latin=true;for(auto p=a.str;*p;p++)if((unsigned char)*p>=128)latin=false;
        SelectObject(surface,fonts[!latin?0:a.size>=42?3:a.size>=30?2:a.size>=24?1:0]);
        SetTextColor(surface,RGB((a.c>>16)&255,(a.c>>8)&255,a.c&255));
        RECT bounds={a.x-240,a.y-25,a.x+240,a.y+25};
        DrawTextW(surface,line,-1,&bounds,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    }
    GdiFlush();
}
static LRESULT CALLBACK handle(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    int x=std::clamp(GET_X_LPARAM(lp),0,479),y=std::clamp(GET_Y_LPARAM(lp),0,479);
    switch(msg){
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);
        BitBlt(dc,0,0,480,480,surface,0,0,SRCCOPY);EndPaint(hwnd,&ps);return 0;}
    case WM_LBUTTONDOWN:
        pressed=true;SetCapture(hwnd);sx=mx=x;sy=my=y;tick=GetTickCount();
        buttons.cancelNavigation();ui.beginTouch(x,y,tick-boot);if(ui.page==Menu)ui.dirty=true;return 0;
    case WM_MOUSEMOVE:if(pressed){
            mx=x;my=y;if(ui.page==Menu&&!ui.touch.consumed)ui.dirty=true;
            ui.moveTouch(x,y,GetTickCount()-boot);
        }return 0;
    case WM_LBUTTONUP:if(pressed){pressed=false;ReleaseCapture();ui.endTouch(x,y,GetTickCount()-boot);}return 0;
    case WM_KEYDOWN:
        if(wp>='1'&&wp<='4')dashboard(int(wp-'1'));
        else if(wp=='T'&&!(lp&(1L<<30)))ui.command(ThemeWall);
        else if(wp=='F'&&!(lp&(1L<<30)))ui.command(ThemeFont);
        else if(wp=='C')dashboard(1,(ui.hw.feed.state+1)%4);
        else if(wp=='B')ioKey=true;
        else if(wp=='P')powerKey=true;
        else if(wp==VK_ESCAPE)ui.key(KeyAction::Back);
        else if(wp==VK_SPACE)ui.command(Go);
        else if(wp==VK_UP)ui.go(Menu);
        else if(wp==VK_DOWN)ui.key(KeyAction::Quick);
        else if(wp==VK_LEFT||wp==VK_RIGHT)ui.swipe(240,240,wp==VK_LEFT?360:120,240,80);
        else if(wp=='M')ui.go(Park);
        else if(wp=='H')ui.key(KeyAction::Home);
        return 0;
    case WM_KEYUP:
        if(wp=='B')ioKey=false;
        if(wp=='P')powerKey=false;
        return 0;
    case WM_KILLFOCUS:
        ioKey=powerKey=pressed=false;ui.cancelTouch();buttons=Buttons{};
        return 0;
    case WM_TIMER:{
        time_t raw=std::time(nullptr);tm local{};localtime_s(&local,&raw);
        DWORD now=GetTickCount()-boot;
        ui.key(buttons.poll(now,ioKey,powerKey));
        if(sample)ui.hw.feed.stamp=now;
        ui.advance(now,local);
        Damage changes;
        if(ui.dirty||ui.patchFrame(changes)){drawFrame(!ui.dirty);InvalidateRect(hwnd,nullptr,FALSE);}
        return 0;}
    default:return DefWindowProcW(hwnd,msg,wp,lp);
    }
}
static void capture(const char *dir){
    tm t{};t.tm_year=126;t.tm_mon=11;t.tm_mday=27;t.tm_hour=10;t.tm_min=8;t.tm_wday=0;
    ui.advance(3000,t);
    int i=0;
    for(Page page:{Home,Home,Home,Home,Home,Menu,Menu,Menu,Park,Dice,Coin,Labyrinth,Focus,Tank,Pet,Computer,Busy,Quick,Calendar,Dates,Preferences,Levels,Market,News,Frame,Services,Themes,Alarm,Record,Weather,Computer,Computer,Computer,Computer,Computer,Computer,Computer,
                   Home,Menu,Computer,Home,Menu,Computer,Home,Home,Home,Home,Home,Home,Home}){
        if(i<5)ui.p.theme=i;
        ui.go(page);
        if(i>=43){
            int times[]={1008,941,1234,1657,2053,2359,634};
            ui.p.wall=Ivory;ui.p.theme=0;
            t.tm_wday=i-43;t.tm_mday=6+t.tm_wday;t.tm_hour=times[i-43]/100;t.tm_min=times[i-43]%100;
            ui.advance(5000+i*100,t);
        }else if(i>=37){
            ui.p.wall=i<40?Sky:Sage;ui.p.theme=0;
            if(page==Computer)dashboard(1);
        }else if(i>=30){
            int tabs[]={0,1,1,1,1,2,3},states[]={1,1,2,3,0,1,1};
            dashboard(tabs[i-30],states[i-30]);
        }
        if(page==Menu)ui.pg=i>=37?0:i-5;
        if(page==Labyrinth){ui.maze.load(5,true);ui.maze.state=Maze::Playing;}
        drawFrame();
        char path[320];snprintf(path,sizeof(path),"%s\\%02d.bmp",dir,i++);
        FILE *f=fopen(path,"wb");if(!f)std::exit(5);
        BITMAPFILEHEADER header{};header.bfType=0x4d42;header.bfSize=54+480*480*4;header.bfOffBits=54;
        BITMAPINFOHEADER img{};img.biWidth=480;img.biHeight=-480;img.biSize=40;img.biPlanes=1;img.biBitCount=32;
        fwrite(&header,sizeof(header),1,f);fwrite(&img,40,1,f);fwrite(pixels,4,480*480,f);fclose(f);
    }
}
int main(int argc,char** argv){
    SetProcessDPIAware();init();
    if(argc==3&&!strcmp(argv[1],"--capture")){capture(argv[2]);return 0;}
    boot=GetTickCount();
    WNDCLASSW cls{};cls.lpfnWndProc=handle;cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=L"CubePreview";cls.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&cls);
    auto flags=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;RECT bounds={0,0,480,480};AdjustWindowRect(&bounds,flags,FALSE);
    HWND win=CreateWindowW(cls.lpszClassName,L"CubeOS   |   B 模拟 IO18   P 息屏   M 体感   ↑ 菜单",flags,
        CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,cls.hInstance,nullptr);
    if(!win)return 1;
    SetTimer(win,1,16,nullptr);ShowWindow(win,SW_SHOW);
    MSG msg{};while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
    return 0;
}
