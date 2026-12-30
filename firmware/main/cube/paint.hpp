#pragma once
#include <cstdarg>
#include <cstdio>
#include "games.hpp"
#include "glyphs.hpp"

namespace cube {
using Color=uint32_t;
constexpr Color Ink=0x000000,Card=0x202023,Soft=0xa5a6ab,White=0xf6f6f3,
 Rule=0x303134,Muted=0x75787e,Orange=0xff784a,
 Mint=0x75dfbc,Gold=0xffbd61,Coral=0xff625c,Blue=0x8abfff,Lilac=0xb5acff;
// The existing wall field lives in NVS. Leave 1..3 assigned to their old choices.
enum Background {Ivory,Ocean,Plum,Wallpaper,Sky,Sage,Black,BackgroundCount};
constexpr const char *backgroundNames[]={"暖米白","深海","暮紫","TF 壁纸","雾蓝","薄荷绿","墨黑"};
constexpr int nextBackground[]={Sky,Plum,Wallpaper,Ivory,Sage,Black,Ocean};
struct Paper {Color bg,tile,primary,secondary,muted,rule,highlight;};
inline constexpr Paper papers[]={
    {0xf8eee3,0xfffcfa,0x2d2726,0x615852,0x746961,0xd6c8bb,0xb33f18},
    {0xe1effa,0xf8fcff,0x152e46,0x405e75,0x587289,0xbacfe2,0x2158be},
    {0xe0f3e8,0xf8fff9,0x15382f,0x406255,0x547669,0xb7d6c6,0x006a52}
};
constexpr Color Fur=0xffb95b,Milk=0xfff9ee,Charcoal=0x211e1c;
constexpr uint16_t rgb(Color c){return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);}
struct Caption {int16_t x,y;uint8_t size;Color c;char str[96];};
struct Hit {int16_t x,y,w,h,action;};
struct Paint {
    // Clockwise quarter turns. Rotate primitive coordinates, not a second framebuffer.
    int turn=0;
    static void rotate(int &x,int &y,int turns){
        for(int i=0;i<turns;i++){int t=x;x=479-y;y=t;}
    }
    uint16_t *buf=nullptr;
    Caption captions[54]{};
    Hit hits[42]{};
    int texts=0,buttons=0;
    Color accent=Orange;
    const Paper *paper=nullptr;
    Color backdrop=Ink;
    void setPaper(int wall){
        paper=wall==Ivory?&papers[0]:wall==Sky?&papers[1]:wall==Sage?&papers[2]:nullptr;
        backdrop=wall==Ocean?0x112834:wall==Plum?0x211831:Ink;
    }
    Color resolve(Color c)const{
        if(!paper)return c==Ink?backdrop:c;
        switch(c){
        case Ink:return paper->bg;
        case Card:return paper->tile;
        case White:return paper->primary;
        case Soft:return paper->secondary;
        case Muted:return paper->muted;
        case Rule:return paper->rule;
        case Orange:return paper->highlight;
        case Mint:return 0x036649;
        case Gold:return 0x8c5108;
        case Coral:return 0xb82633;
        case Blue:return 0x2055aa;
        case Lilac:return 0x7442a5;
        default:return c;
        }
    }
    bool slim=false,script=false;
    // Optional one-layer PSRAM cache. The indexed fallback uses no extra frame.
    const uint8_t *material=nullptr,*cachedMaterial=nullptr;
    const uint16_t *finish=nullptr,*cachedFinish=nullptr;
    uint16_t *layer=nullptr;
    int cachedRotation=-1;
    void startGlass(const char *map,const uint16_t *table);
    void restoreGlass(int x,int y,int w,int h);
    void frost(int x,int y,int w,int h,int radius,int opacity=12,Color tint=0xffffff);
    void begin(Color c=Ink){texts=buttons=0;std::fill_n(buf,480*480,rgb(resolve(c)));}
    void rect(int x,int y,int w,int h,Color c,int rad=0){
        for(int i=0;i<turn;i++){
            int t=x;x=480-y-h;y=t;std::swap(w,h);
        }
        int left=std::max(0,x),right=std::min(480,x+w);
        if(left>=right)return;
        rad=std::max(0,std::min({rad,h/2,w/2}));
        uint16_t val=rgb(resolve(c));
        for(int j=std::max(0,y);j<std::min(y+h,480);j++){
            int d=std::max(0,rad-std::min(j-y,y+h-1-j)-1);
            int inset=d?rad-int(std::sqrt(float(rad*rad-d*d))):0;
            int a=std::max(left,x+inset),b=std::min(right,x+w-inset);
            if(b>a)std::fill_n(buf+j*480+a,b-a,val);
        }
    }
    void dot(int x,int y,int r,Color c){rect(x-r,y-r,r*2+1,r*2+1,c,r);}
    // Precomputed 4x supersampled coverage. Rotating the run, rather than the
    // whole canvas, keeps the same memory budget in all four orientations.
    void glyphRun(int x,int y,int id,Color c){
        uint16_t fg=rgb(resolve(c));
        auto *end=glyph::runs+glyph::offset[id+1];
        for(auto *run=glyph::runs+glyph::offset[id];run!=end;run+=4){
            int u=x+run[0],v=y+run[1],n=run[2],a=run[3];
            int step=turn==0?1:turn==1?480:turn==2?-1:-480;
            if(v<0||v>=480||u>=480||u+n<=0)continue;
            if(u<0){n+=u;u=0;}
            n=std::min(480-u,n);
            rotate(u,v,turn);
            auto *p=buf+v*480+u;
            if(a==16&&step==1){std::fill_n(p,n,fg);continue;}
            for(int i=0;i<n;i++){
                auto &pixel=p[i*step];
                if(a==16){pixel=fg;continue;}
                uint32_t bg=pixel;
                uint32_t rb=(((fg&0xf81fu)*a+(bg&0xf81fu)*(16-a)+0x4008u)>>4)&0xf81fu;
                uint32_t g=(((fg&0x7e0u)*a+(bg&0x7e0u)*(16-a)+0x100u)>>4)&0x7e0u;
                pixel=uint16_t(rb|g);
            }
        }
    }
    void symbol(int x,int y,int id,Color c){glyphRun(x-24,y-24,id,c);}
    void chevron(int x,int y,bool back,Color c){
        int d=back?-1:1;
        line(x-5*d,y-10,x+5*d,y,c,1);line(x+5*d,y,x-5*d,y+10,c,1);
    }
    void line(int x,int y,int a,int b,Color c,int r=1){
        int n=std::max({std::abs(a-x),std::abs(b-y),1});
        for(int i=0;i<=n;i++)rect(x+(a-x)*i/n-r,y+(b-y)*i/n-r,r*2+1,r*2+1,c);
    }
    void txt(int x,int y,Color c,int size,const char *fmt,...) __attribute__((format(printf,6,7))){
        if(texts>=54)return;
        auto &v=captions[texts++];
        v.x=x;v.y=y;v.c=resolve(c);v.size=size;
        va_list args;va_start(args,fmt);vsnprintf(v.str,sizeof(v.str),fmt,args);va_end(args);
    }
    void hit(int x,int y,int w,int h,int act){
        if(buttons<42)hits[buttons++]={int16_t(x),int16_t(y),int16_t(w),int16_t(h),int16_t(act)};
    }
    int find(int x,int y)const{
        for(int i=buttons-1;i>=0;i--){
            auto &b=hits[i];if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return b.action;
        }
        return 0;
    }
    void btn(int x,int y,int w,int h,const char *name,int act,Color c=Card){
        bool top=y<16&&h<=52&&c==Card;
        if(!top){
            if(material)frost(x,y,w,h,std::min(30,h/2),c==Card?14:28,c==Card?0xffffff:resolve(c));
            else rect(x,y,w,h,c,std::min(24,h/2));
        }
        txt(x+w/2,y+h/2,top?accent:c==Card?White:Ink,20,"%s",name);
        hit(x,y,w,h,act);
    }
    void digit(int x,int y,int d,int s,Color c){
        int base=s==14?glyph::N14_0:s==13?glyph::N13_0:s==12?glyph::N12_0:
                 s==10?glyph::N10_0:s==9?glyph::N9_0:-1;
        if(!slim&&base>=0&&d>=0){glyphRun(x,y,base+d%10,c);return;}
        constexpr unsigned masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,7,0x7f,0x6f};
        int m=masks[d%10];
        if(slim){
            for(int i=0;i<3;i++)if(m&(i==0?1:i==1?64:8))rect(x+s,y+i*5*s+s/2,4*s,s,c);
            for(int i=0;i<4;i++)if(m&(i==0?32:i==1?2:i==2?16:4))
                rect(x+(i%2)*4*s+s/2,y+(i/2)*s*5+s,s,s*5,c);
            return;
        }
        for(int i=0;i<3;i++)if(m&(i==0?1:i==1?64:8))rect(x+s,y+i*5*s,4*s,s*2,c,s);
        for(int i=0;i<4;i++)if(m&(i==0?32:i==1?2:i==2?16:4))
            rect(x+(i%2)*4*s,y+(i/2)*s*5+s,s*2,s*5,c,s);
    }
    void digits(int a,int b,int y,int s,Color c,int ox=0){
        if(script&&!slim){
            int base=s==14?glyph::Pen14_0:s==13?glyph::Pen13_0:s==12?glyph::Pen12_0:
                     s==10?glyph::Pen10_0:s==9?glyph::Pen9_0:-1;
            if(base>=0){
                int at=240+ox;
                int ds[]={a/10%10,a%10,b/10%10,b%10};
                for(int i=0;i<4;i++){
                    int screenX=at+(-160+i*64+(i>=2?28:0))*s/10;
                    glyphRun(screenX,y,base+std::clamp(ds[i],0,9),c);
                }
                int r=std::max(3,4*s/10);
                dot(at+s/2,y+4*s,r,accent);dot(at-s/2,y+7*s,r,accent);
                return;
            }
        }
        int x=240-15*s+ox;
        digit(x,y,a/10,s,c);digit(x+7*s,y,a%10,s,c);
        int r=std::max(4,2*s/3);
        dot(x+15*s,y+4*s,r,accent);dot(x+15*s,y+8*s,r,accent);
        digit(x+17*s,y,b/10,s,c);digit(x+24*s,y,b%10,s,c);
    }
    void cat(int x,int y,int k,int phase,bool asleep=false){
        static const char *sprite[]={
            "..a.......a...", "..aa.....aa...", "..apaa aaapa..",
            "..aaaaaaaaa...", ".aaaoaoaoaaa..",".aaaaaaaaaaa..",
            ".aakaaaaakaa..",".aawwwkwwwaa..","..awwwwwwwa...",
            "...aaaaaaa....","...attttta....","..aaawwwaaa...",
            "..aoawwwaoa...","..aaawwwaaa...","..aww...wwa..."};
        for(int i=0;i<8;i++)rect(x+(10+i/2)*k,y+(12-i/2)*k+(phase?i*k/4:0),2*k,2*k,Fur);
        for(int j=0;j<15;j++)for(int i=0;i<14;i++){
            char p=sprite[j][i]; if(p=='.')continue;
            Color col=p=='p'?0xed7965:p=='t'?0x42bc9b:p=='w'?Milk:p=='k'?Charcoal:p=='o'?0xd4772d:Fur;
            if(j==6&&p=='k'&&(asleep||phase==3))rect(x+(i-1)*k,y+j*k,2*k,k/2+1,Charcoal);
            else rect(x+i*k,y+j*k,k,k,col);
        }
    }
    void fish(int x,int y,int k,int dir,Color c,int t){
        for(int i=0;i<5;i++)rect(x-dir*(7+i)*k,y-(i+1)*k+(t%2)*k,k,k*(3+2*i),c);
        rect(x-7*k,y-4*k,14*k,9*k,c,4*k);
        rect(x-3*k,y-5*k,3*k,11*k,White,k);
        rect(x+2*k,y-4*k,2*k,9*k,White,k);
        dot(x+dir*5*k,y-k,k+1,Ink);
    }
    void flower(int x,int y,int r,Color c){
        for(int j=0;j<5;j++)dot(x+r*std::cos(j*1.25664f),y+r*std::sin(j*1.25664f),r*2/3,c);
        dot(x,y,r/2,Gold);
    }
    void die(int x,int y,int k,int n,Color c){
        int r=k/10,d=k*26/100;
        rect(x-k/2,y-k/2,k,k,c,k/4);
        if(n&1)dot(x,y,r,Ink);
        if(n>1){dot(x-d,y-d,r,Ink);dot(x+d,y+d,r,Ink);}
        if(n>=4){dot(x+d,y-d,r,Ink);dot(x-d,y+d,r,Ink);}
        if(n==6){dot(x+d,y,r,Ink);dot(x-d,y,r,Ink);}
    }
};
}
