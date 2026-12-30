#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include "ui.h"
#define FRAME_BYTES (2u*1024u*1024u)
static Port ports[5];
static int poll(unsigned n,Input *in){
    SceCtrlData d={0};
    int r=sceCtrlPeekBufferPositiveExt2(n,&d,1);
    if(r<=0)r=sceCtrlPeekBufferPositive2(n,&d,1);
    if(r<=0)return 0;
    *in=(Input){.buttons=d.buttons,.axis={d.lx,d.ly,d.rx,d.ry},
      .pressure={d.up,d.left,d.down,d.right,d.triangle,d.square,d.cross,d.circle,d.l1,d.r1,d.lt,d.rt}};
    return 1;
}
int main(void){
    SceUID block=sceKernelAllocMemBlock("ControllerTestFB",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,FRAME_BYTES*2,NULL);
    void *base=NULL;
    if(block<0||sceKernelGetMemBlockBase(block,&base)<0){if(block>=0)sceKernelFreeMemBlock(block);sceKernelExitProcess(1);return 1;}
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceCtrlSetSamplingModeExt(SCE_CTRL_MODE_ANALOG_WIDE);
    unsigned focus=1,buf=0;
    while(1){
        SceCtrlPortInfo info={0};
        int status=sceCtrlGetControllerPortInfo(&info), ext=0;
        if(status>=0) { for(int i=1;i<5;i++) if(info.port[i])ext=1; }
        unsigned first=ext?1:0,last=ext?4:0;
        if(focus<first||focus>last)focus=first;
        for(unsigned i=0;i<5;i++){
            unsigned type=(status>=0)?info.port[i]:0;
            if(i<first||i>last){update_port(&ports[i],0,NULL);continue;}
            Input in={0}; int ok=(type||!ext)&&poll(i,&in);
            if(!ext&&ok&&!type)type=255; /* readable fallback, identity unknown */
            if(update_port(&ports[i],type,ok?&in:NULL))focus=i;
        }
        if(!ports[focus].valid)for(unsigned i=first;i<=last;i++)if(ports[i].valid){focus=i;break;}
        uint32_t *fb=(uint32_t *)((uint8_t *)base+buf*FRAME_BYTES);
        render(fb,ports,focus,!ext);
        SceDisplayFrameBuf f={.size=sizeof f,.base=fb,.pitch=W,.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,.width=W,.height=H};
        if(sceDisplaySetFrameBuf(&f,SCE_DISPLAY_SETBUF_NEXTFRAME)<0)break;
        sceDisplayWaitVblankStart();
        buf^=1;
    }
    sceKernelExitProcess(1);return 1;
}
