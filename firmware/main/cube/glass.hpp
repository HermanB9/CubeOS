#pragma once
#include "paint.hpp"
namespace cube {
namespace {
#include "material.inc"
inline uint16_t tint565(uint32_t bg,uint32_t fg,unsigned a){
    uint32_t rb=(((bg&0xf81fu)*(32-a)+(fg&0xf81fu)*a)>>5)&0xf81fu;
    uint32_t g=(((bg&0x7e0u)*(32-a)+(fg&0x7e0u)*a)>>5)&0x7e0u;
    return uint16_t(rb|g);
}
}
void Paint::startGlass(const char *map,const uint16_t *table){
    material=reinterpret_cast<const uint8_t*>(map);
    finish=table;
    texts=buttons=0;
    if(!material){begin();return;}
    if(layer&&cachedMaterial==material&&cachedFinish==finish&&turn==cachedRotation){
        std::copy_n(layer,480*480,buf);
        return;
    }
    // Most transitions are unrotated. Use a contiguous lookup pass, without
    // per-pixel coordinate transforms or a second copy of the material map.
    int du[]={1,-480,-1,480},dv[]={480,1,-480,-1};
    int from[]={0,479*480,480*480-1,479};
    if(!turn){
        for(int i=0;i<480*480;i++)buf[i]=table[material[i]];
    }else for(int row=0;row<480;row++){
        int pos=from[turn]+dv[turn]*row;
        auto *out=buf+480*row;
        for(int i=0;i<480;i++,pos+=du[turn])out[i]=finish[material[pos]];
    }
    if(layer){
        std::copy_n(buf,480*480,layer);
        cachedMaterial=material;cachedFinish=finish;cachedRotation=turn;
    }
}
void Paint::restoreGlass(int x,int y,int w,int h){
    if(!material){rect(x,y,w,h,Ink);return;}
    if(layer&&material==cachedMaterial&&finish==cachedFinish&&turn==cachedRotation){
        for(int i=0;i<turn;i++){int t=x;x=480-y-h;y=t;std::swap(w,h);}
        for(int row=0;row<h;row++){
            int off=(y+row)*480+x;
            std::copy_n(layer+off,w,buf+off);
        }
        return;
    }
    int stride[]={1,480,-1,-480};
    for(int j=y;j<y+h;j++){
        int u=x,v=j;rotate(u,v,turn);
        auto *src=material+480*j+x;
        for(int i=0;i<w;i++)buf[v*480+u+i*stride[turn]]=finish[src[i]];
    }
}
// A softly tinted center, directional specular rim and short contact shadow.
void Paint::frost(int x,int y,int w,int h,int radius,int opacity,Color tint){
    int r=std::min({radius,w/2,h/2});
    int stride[]={1,480,-1,-480};
    for(int row=0;row<h+3;row++){
        int a=x,b=y+std::min(row,h-1);
        int edge=std::min(row,h-1-row);
        int q=std::max(0,r-1-std::max(0,edge));
        int start=r-int(std::sqrt(float(r*r-q*q)));
        if(row>=h&&y+row>=480)continue;
        int v=y+row;if(v<0||v>=480)continue;
        a+=start;b=v;rotate(a,b,turn);
        int count=w-2*start;
        int power=std::clamp(opacity+3-6*row/h,0,32);
        uint16_t fill=rgb(tint);
        for(int n=0;n<count;n++){
            if(x+start+n<0||x+start+n>=480)continue;
            auto &p=buf[b*480+a+n*stride[turn]];
            int d=std::min({n,count-1-n,edge});
            if(d<0)p=tint565(p,0x28c9,3+edge);
            else if(!d)p=tint565(p,0xffff,row<h/2?29:21);
            else{
                p=tint565(p,fill,power);
                if(d<3)p=tint565(p,0x28c9,4-d);
            }
        }
    }
}
}
