#ifndef UI_H
#define UI_H
#include <stdio.h>
#include "model.h"
#include "font.h"
#define W 960
#define H 544
#define RGB(r,g,b) (0xff000000u|((uint32_t)(b)<<16)|((uint32_t)(g)<<8)|(uint32_t)(r))
#define BG RGB(13,20,33)
#define PANEL RGB(25,35,51)
#define LINE RGB(48,63,83)
#define WHITE RGB(235,243,251)
#define MUTED RGB(156,174,195)
#define GREEN RGB(65,221,160)
#define BLUE RGB(67,166,255)
#define ACTIVE RGB(25,106,78)
#define SEEN RGB(24,64,62)
#define EMPTY RGB(35,46,64)
static uint32_t *screen;
static void rect(int x,int y,int w,int h,uint32_t c) {
    if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
    if(x+w>W)w=W-x;
    if(y+h>H)h=H-y;
    if(w<=0||h<=0)return;
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)screen[j*W+i]=c;
}
static void label(int x,int y,const char *s,uint32_t c,int scale){
    for(;*s;s++,x+=11*scale){
        unsigned ch=(unsigned char)*s;
        if(ch<32||ch>126)ch='?';
        for(int r=0;r<22;r++)for(int i=0;i<11;i++)
            if(glyphs[ch-32][r]&(1u<<i))rect(x+i*scale,y+r*scale,scale,scale,c);
    }
}
static void frame(int x,int y,int w,int h,uint32_t c) {
    rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);
}
static const char *type_name(unsigned t){
    switch(t){case 1:return "VITA";case 2:return "VIRTUAL";case 4:return "DS3 / P3";case 8:return "DS4";default:return t?"UNKNOWN":"EMPTY";}
}
static void stick(const Port *p,int x,int y,int idx,const char *name){
    char tmp[64];
    label(x,y,name,WHITE,1);
    int sx=x+12,sy=y+29,sz=136;
    rect(sx,sy,sz,sz,BG);frame(sx,sy,sz,sz,LINE);
    rect(sx+sz/2,sy,1,sz,LINE);rect(sx,sy+sz/2,sz,1,LINE);
    if(p->valid){
        int a=sx+4+p->live.axis[idx]*(sz-9)/255;
        int b=sy+4+p->live.axis[idx+1]*(sz-9)/255;
        rect(a-4,b-4,9,9,GREEN);
        snprintf(tmp,sizeof tmp,"X %3u Y %3u",p->live.axis[idx],p->live.axis[idx+1]);
        label(x,sy+sz+8,tmp,WHITE,1);
        snprintf(tmp,sizeof tmp,"X %u-%u",p->min[idx],p->max[idx]);
        label(x,sy+sz+31,tmp,MUTED,1);
        snprintf(tmp,sizeof tmp,"Y %u-%u",p->min[idx+1],p->max[idx+1]);
        label(x,sy+sz+54,tmp,MUTED,1);
    } else label(x,sy+sz+8,"NO DATA",MUTED,1);
}
static void render(uint32_t *fb,const Port ports[5],unsigned focus,int fallback){
    screen=fb;rect(0,0,W,H,BG);
    label(24,15,"P3COMPAT",WHITE,2);
    label(230,27,"CONTROLLER TEST",MUTED,1);
    label(802,27,"V1.1",BLUE,1);
    char tmp[80];
    /* Four independent port cards, or port 0 when no external port is reported. */
    for(unsigned i=0;i<4;i++){
        unsigned n=fallback?i:i+1;
        unsigned show=!fallback||i==0;
        const Port *p=&ports[n];int x=24+(int)i*230;
        rect(x,70,222,62,PANEL);
        if(show&&focus==n)frame(x,70,222,62,BLUE);
        if(show) {
            snprintf(tmp,sizeof tmp,"P%u  %s",n,type_name(p->type));
            label(x+10,76,tmp,p->valid?WHITE:MUTED,1);
            snprintf(tmp,sizeof tmp,"%s  %02u/16",p->valid?"INPUT":(p->type?"NO DATA":"OFF"),count_seen(p->seen));
            label(x+10,100,tmp,p->valid?GREEN:MUTED,1);
        }
    }
    const Port *p=&ports[focus];
    rect(24,147,568,344,PANEL);rect(606,147,330,344,PANEL);
    snprintf(tmp,sizeof tmp,"PORT %u   TESTED %u / 16",focus,count_seen(p->seen));
    label(38,161,tmp,WHITE,1);
    rect(38,190,540,5,LINE);rect(38,190,540*(int)count_seen(p->seen)/16,5,GREEN);
    for(int i=0;i<BUTTON_COUNT;i++){
        int x=38+(i%4)*136,y=210+(i/4)*67;
        int down=p->valid&&(p->live.buttons&masks[i]);
        int seen=(p->seen&masks[i])!=0;
        rect(x,y,128,59,down?ACTIVE:seen?SEEN:EMPTY);
        if(down)frame(x,y,128,59,GREEN);
        label(x+7,y+4,names[i],down?WHITE:seen?GREEN:MUTED,1);
        if(i<12 && p->valid)snprintf(tmp,sizeof tmp,"%3u / %3u",p->live.pressure[i],p->peak[i]);
        else snprintf(tmp,sizeof tmp,"%s",down?"PRESSED":seen?"TESTED":"---");
        label(x+7,y+29,tmp,WHITE,1);
    }
    label(620,161,"ANALOG STICKS",WHITE,1);
    stick(p,620,193,0,"LEFT");stick(p,782,193,2,"RIGHT");
    snprintf(tmp,sizeof tmp,"MASK %08X",p->valid?p->live.buttons:0);
    label(620,441,tmp,MUTED,1);
    label(24,500,"PRESS ANY BUTTON TO SELECT PORT   |   HOLD SELECT + START TO RESET",MUTED,1);
    label(24,522,"BRIGHT = HELD  GREEN = TESTED  VALUES = LIVE / PEAK   |   PS = HOME",MUTED,1);
}
#endif
