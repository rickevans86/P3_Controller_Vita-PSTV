#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include "font.h"
#include "config.h"
#include "firmware.h"
#include "payload.h"

#define W 960
#define H 544
#define FRAME_BYTES (2u*1024u*1024u)
#define RGB(r,g,b) (0xff000000u|((uint32_t)(b)<<16)|((uint32_t)(g)<<8)|(uint32_t)(r))
#define BG RGB(13,20,33)
#define WHITE RGB(235,243,251)
#define MUTED RGB(156,174,195)
#define BLUE RGB(67,166,255)
#define GREEN RGB(65,221,160)
#define AMBER RGB(255,200,100)
#define POLICY "ur0:tai/P3Compat.txt"
static uint32_t *screen;
static char original[MAX_CFG+1],edited[MAX_CFG+1024],scratch[MAX_CFG+1025],status[96],detail[96];
static char cfg[64],backup[64],stage[64];
static int ready,fw_warning;
static char fw_message[96];
static void rect(int x,int y,int w,int h,uint32_t c){
    for(int j=y;j<y+h&&j<H;j++)for(int i=x;i<x+w&&i<W;i++)if(i>=0&&j>=0)screen[j*W+i]=c;
}
static void label(int x,int y,const char *s,uint32_t c,int scale){
    for(;*s&&x<W-10*scale;s++,x+=11*scale){
        unsigned ch=(unsigned char)*s;if(ch<32||ch>126)ch='?';
        for(int r=0;r<22;r++)for(int i=0;i<11;i++)if(glyphs[ch-32][r]&(1u<<i))rect(x+i*scale,y+r*scale,scale,scale,c);
    }
}
static int exists(const char *p){
    SceIoStat st;int r=sceIoGetstat(p,&st);
    if(r>=0)return 1;
    return (uint32_t)r==0x80010002u?0:-1;
}
static int readfile(const char *p,char *out,size_t cap){
    SceUID fd=sceIoOpen(p,SCE_O_RDONLY,0);
    if(fd<0)return -1;
    size_t n=0;int r=0;
    while(n<cap){r=sceIoRead(fd,out+n,cap-n);if(r<=0)break;n+=(size_t)r;}
    int c=sceIoClose(fd);
    if(r<0||c<0||n==cap)return -1;
    out[n]=0;return (int)n;
}
static int write_new(const char *p,const void *data,size_t len){
    SceUID fd=sceIoOpen(p,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if(fd<0)return -1;
    size_t n=0;int ok=1;
    while(n<len){int r=sceIoWrite(fd,(const char*)data+n,len-n);if(r<=0){ok=0;break;}n+=(size_t)r;}
    if(sceIoSyncByFd(fd,0)<0)ok=0;
    if(sceIoClose(fd)<0)ok=0;
    int got=ok?readfile(p,scratch,sizeof scratch):-1;
    if(got<0||(size_t)got!=len||memcmp(scratch,data,len))ok=0;
    if(!ok)sceIoRemove(p);
    return ok?0:-1;
}
static int ensure_payload(const char *p,const unsigned char *data,size_t len,int preserve){
    int e=exists(p);if(e<0)return -1;
    if(e==0)return write_new(p,data,len);
    if(preserve)return 0;
    int n=readfile(p,scratch,sizeof scratch);
    return n==(int)len&&!memcmp(scratch,data,len)?0:-1;
}
static int detect(void){
    detail[0]=0;
    SceKernelSystemSwVersion fw={.size=sizeof fw};
    int fw_result=sceKernelGetSystemSwVersion(&fw);
    fw_warning=firmware_warning_needed(fw_result,fw.version);
    firmware_message(fw_message,sizeof fw_message,fw_result,fw.version);
    if(sceKernelIsPSVitaTV()!=1){strcpy(status,"This installer is for PlayStation TV only.");return 0;}
    /* Report an unknown/spoofed firmware to the user, but allow confirmation.
     * Do not bypass configuration checks or change the kernel's firmware guard. */
    int u=exists("ur0:tai/config.txt"),x=exists("ux0:tai/config.txt");
    if(u<0||x<0){strcpy(status,"Cannot inspect taiHEN configuration.");return 0;}
    if(u&&x){strcpy(status,"Both ur0 and ux0 configs exist. No changes made.");strcpy(detail,"Resolve which config is active before using installer.");return 0;}
    if(!u&&!x){strcpy(status,"No taiHEN config found. Modded PS TV required.");return 0;}
    strcpy(cfg,u?"ur0:tai/config.txt":"ux0:tai/config.txt");
    if(!u){strcpy(status,"ux0 config only. Move to ur0 manually first.");strcpy(detail,"This installer intentionally uses ur0 for safe boot.");return 0;}
    int n=readfile(cfg,original,sizeof original);
    if(n<=0||transform(original,(size_t)n,edited,sizeof edited,0)<0){strcpy(status,"Cannot safely parse taiHEN config.");return 0;}
    strcpy(status,"Ready. No changes made.");return 1;
}
static void operation(int install){
    detail[0]=0;
    if(!detect())return;
    int n=readfile(cfg,original,sizeof original);
    if(n<0){strcpy(status,"Cannot read configuration.");return;}
    int m=transform(original,(size_t)n,edited,sizeof edited,install);
    if(m<0){strcpy(status,"Invalid configuration. Nothing changed.");return;}
    if(install){
        if(ensure_payload(ENTRY,plugin_bytes,sizeof plugin_bytes,0)<0){
            strcpy(status,"Plugin write failed or a different binary exists.");return;
        }
        if(ensure_payload(POLICY,auto_bytes,sizeof auto_bytes,1)<0){
            strcpy(status,"Cannot create pairing config. Kernel config unchanged.");return;
        }
    }
    if(n==m&&!memcmp(original,edited,(size_t)n)){
        strcpy(status,install?"Already enabled. Reboot if needed.":"Already disabled. Reboot if needed.");return;
    }
    int slot;
    for(slot=1;slot<=999;slot++){
        snprintf(backup,sizeof backup,"ur0:tai/config.p3compat.%03d.bak",slot);
        snprintf(stage,sizeof stage,"ur0:tai/config.p3compat.%03d.tmp",slot);
        int a=exists(backup),b=exists(stage);
        if(a<0||b<0){strcpy(status,"Cannot inspect backup paths.");return;}
        if(!a&&!b)break;
    }
    if(slot>999){strcpy(status,"Backup slots exhausted. No config change.");return;}
    if(write_new(stage,edited,(size_t)m)<0){strcpy(status,"Failed to stage config. Original unchanged.");return;}
    if(readfile(cfg,scratch,sizeof scratch)!=n||memcmp(scratch,original,(size_t)n)){
        sceIoRemove(stage);strcpy(status,"Config changed during operation. Try again.");return;
    }
    /* Rename original to a unique backup only after stage is synced and verified. */
    if(sceIoRename(cfg,backup)<0){sceIoRemove(stage);strcpy(status,"Backup failed. Original unchanged.");return;}
    if(sceIoRename(stage,cfg)<0){
        if(sceIoRename(backup,cfg)<0){strcpy(status,"RESTORE REQUIRED before reboot!");snprintf(detail,sizeof detail,"%s -> config.txt",backup);return;}
        sceIoRemove(stage);strcpy(status,"Activation failed. Original restored.");return;
    }
    int sync=sceIoSync("ur0:",0);
    int actual=readfile(cfg,scratch,sizeof scratch);
    if(actual!=m||memcmp(scratch,edited,(size_t)m)){
        if(sceIoRemove(cfg)>=0&&sceIoRename(backup,cfg)>=0){
            strcpy(status,"Verification failed. Original restored.");return;
        }
        strcpy(status,"RESTORE REQUIRED before reboot!");snprintf(detail,sizeof detail,"%s -> config.txt",backup);return;
    }
    strcpy(status,sync<0?"Config changed; sync uncertain. Verify before reboot.":install?"Installed. Exit and reboot PS TV.":"Disabled. Exit and reboot PS TV.");
    snprintf(detail,sizeof detail,"Backup: %s",backup);
}
static void render(uint32_t *fb,int confirm){
    screen=fb;rect(0,0,W,H,BG);
    label(26,22,"P3COMPAT",WHITE,2);
    label(26,79,"INSTALLER  /  V1.14",BLUE,1);
    label(26,116,"PlayStation TV - firmware 3.65 only",MUTED,1);
    rect(26,158,908,234,RGB(25,35,51));
    label(42,174,confirm==1?"CONFIRM INSTALL":confirm==2?"CONFIRM DISABLE":"INSTALL OR DISABLE",WHITE,1);
    if(confirm==1){
        label(42,210,"New installs use automatic P3 detection.",WHITE,1);
        label(42,238,"Matching devices can spoof identity. Use in a controlled area.",AMBER,1);
        label(42,266,"Existing pairing config is kept. Older P3 entries are disabled.",MUTED,1);
        label(42,304,"CROSS: Confirm install      CIRCLE: Cancel",GREEN,1);
        if(fw_warning)label(42,345,"Continue only if your actual system firmware is 3.65.",AMBER,1);
    }else if(confirm==2){
        label(42,210,"Disable active P3Compat kernel entries only.",WHITE,1);
        label(42,240,"Plugin files and pairing settings are retained for recovery.",MUTED,1);
        label(42,304,"CROSS: Confirm disable      CIRCLE: Cancel",GREEN,1);
    }else{
        label(42,210,"CROSS      Install / enable P3Compat v1.1",ready?GREEN:MUTED,1);
        label(42,252,"SQUARE     Disable P3Compat",ready?WHITE:MUTED,1);
        label(42,294,"CIRCLE     Exit to LiveArea",WHITE,1);
        label(42,345,"Keep a working wired or genuine controller available.",MUTED,1);
    }
    label(26,408,status,WHITE,1);
    label(26,440,detail,AMBER,1);
    label(26,470,fw_message,fw_warning?AMBER:MUTED,1);
    label(26,502,"Config backup created before changes. Reboot manually after success.",MUTED,1);
}
int main(void){
    SceUID block=sceKernelAllocMemBlock("P3InstallerFB",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,FRAME_BYTES*2,NULL);
    void *base=NULL;
    if(block<0||sceKernelGetMemBlockBase(block,&base)<0){sceKernelExitProcess(1);return 1;}
    ready=detect();unsigned prev=0,buf=0;int confirm=0,armed=0;
    while(1){
        SceCtrlData d={0};
        if(sceCtrlPeekBufferPositive(0,&d,1)>0){
            if(!armed){if(!d.buttons)armed=1;prev=d.buttons;}
            else{
                unsigned press=d.buttons&~prev;prev=d.buttons;
                if(press&SCE_CTRL_CIRCLE){if(confirm)confirm=0;else break;}
                else if(press&SCE_CTRL_CROSS){
                    if(confirm){operation(confirm==1);confirm=0;}
                    else if(ready)confirm=1;
                }else if((press&SCE_CTRL_SQUARE)&&!confirm&&ready)confirm=2;
            }
        }
        uint32_t *fb=(uint32_t*)((uint8_t*)base+buf*FRAME_BYTES);render(fb,confirm);
        SceDisplayFrameBuf f={.size=sizeof f,.base=fb,.pitch=W,.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,.width=W,.height=H};
        if(sceDisplaySetFrameBuf(&f,SCE_DISPLAY_SETBUF_NEXTFRAME)<0)break;
        sceDisplayWaitVblankStart();buf^=1;
    }
    sceKernelExitProcess(0);return 0;
}
