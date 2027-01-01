"""Execute the real connection hooks and activation helpers on a native C host.
Mocked original calls; not firmware emulation or a physical controller test."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.c').read_text()
body=s[s.index('static unsigned le16'):s.index('static int check_bytes')]
harness=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "enrollment.h"
#define CHANNEL_BASE 0x14b0u
#define CHANNEL_STEP 0x268u
#define CHANNEL_END 0x3b30u
static uintptr_t fmt_header=1,fmt_param=2,code_base=0x100000,data_base,data_last;
static volatile uintptr_t pending_accept;
static volatile uint32_t enabled=1;
static Enrollment enrollment;
static volatile uint32_t admission_busy;
static volatile uint32_t tracking_gate;
typedef struct {
    volatile uint32_t state,start,busy,request,request_at,role_sent;
    uintptr_t context;
} Pad;
static Pad pads[MAX_PADS];
static unsigned char handles[4096];
enum {REQUEST,LINK,ROLE,ACTIVATION,DISCOVERY,CONFLICT,AUTO_CANDIDATE,FEATURE,PACE_WAIT,POWER_REGISTER,SYS_EVENT,RESUME_RESET,HCI_RESET};
static unsigned rec[13], forwarded;
static uint64_t clock_us=1000;
static uint64_t ksceKernelGetSystemTimeWide(void){return clock_us;}
static void record(unsigned kind,unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,int r){
  (void)a;(void)b;(void)c;(void)d;(void)e;(void)r;rec[kind]++;
}
static void orig_rx(void *ctx,const unsigned char *p,int len){(void)ctx;(void)p;(void)len;forwarded++;}
static int orig_ser(unsigned char *dest,int capacity,const char *fmt,void *args){
 (void)dest;(void)fmt;(void)args;return capacity;
}
static int masked_calls,normal_calls;
static int request_resume_during_pace;
static int power_event(int,int,void*,void*);
static int orig_pace(void *ctx){
 uint32_t *p=ctx;
 if(p[9]==0x83712dc8){masked_calls++;if(request_resume_during_pace){power_event(1,0x100000,0,0);assert(p[9]==0x83712dc8);assert(rec[RESUME_RESET]==0);}p[1]=0x20100;return 1;}
 normal_calls++;return 0;
}
#define TAI_CONTINUE(type,ref,...) orig_##ref(__VA_ARGS__)
#define orig_rx_ref orig_rx
#define orig_serializer_ref orig_ser
#define orig_pace_ref orig_pace
'''
tests=r'''
static unsigned char ctx[2][0x3c20] __attribute__((aligned(4)));
static unsigned char desc[2][0x90] __attribute__((aligned(4)));
static void w32(unsigned char *p,uint32_t n){for(int i=0;i<4;i++)p[i]=n>>(8*i);}
static void begin(unsigned dev,unsigned h,int expect){
 unsigned char req[]={4,10,0,0,0,0,0,0,4,0x25,0,1};
 const unsigned char *mac=dev?enrollment.mac[dev-1]:(const unsigned char*) "\x01\x02\x03\x04\x05\x06";
 memcpy(req+2,mac,6); rx_hook(0,req,sizeof req);
 unsigned char pkt[]={9,4,7,0,0,0,0,0,0,0};
 memcpy(pkt+3,mac,6);
 serializer_hook(pkt,3,(const char*)fmt_header,0);
 serializer_hook(pkt+3,7,(const char*)fmt_param,0);assert(pkt[9]==expect);
 unsigned char conn[]={3,11,0,h&255,h>>8,0,0,0,0,0,0,1,0};
 memcpy(conn+5,mac,6);rx_hook(0,conn,sizeof conn);
 unsigned char role[]={0x12,8,0,0,0,0,0,0,0,0};memcpy(role+3,mac,6);rx_hook(0,role,sizeof role);
}
static void prep(unsigned n,unsigned h){
 unsigned char *p=ctx[n],*d=desc[n];
 memset(p,0,sizeof ctx[n]);memset(d,0,sizeof desc[n]);memcpy(p+24,enrollment.mac[n],6);
 w32(p+32,0xfa8dfebf);w32(p+36,CLONE_FEATURE_HIGH);p[48]=h;
 w32(p+0x14a4,(uintptr_t)d);w32(d+32,0x40);w32(d+36,0x3000);w32(d+40,0x0268054c);d[128]=0x50;
 unsigned char *ch=p+CHANNEL_BASE;w32(ch+4,2);ch[52]=0x11;ch[54]=ch[56]=0x40;w32(ch+60,code_base+0x1f3a4);
}
static void intr(unsigned n){
 unsigned char *p=ctx[n],*ch=p+CHANNEL_BASE;w32(ch+4,0x10f6);ch+=CHANNEL_STEP;
 w32(ch+4,2);ch[52]=0x13;ch[54]=ch[56]=0x41;w32(ch+60,code_base+0x1f394);
}
static void disc(unsigned h){unsigned char p[]={5,4,0,h,0,0x13};rx_hook(0,p,sizeof p);}
int main(void){
 const char *cfg="\xef\xbb\xbf# test\r\n02:00:00:00:00:FB\r\n12:34:56:78:9a:bc # second\n02:00:00:00:00:FB\n";
 assert(!parse_enrollment(&enrollment,cfg,strlen(cfg))&&enrollment.count==2);
 assert(enrollment.mac[0][0]==0xfb&&enrollment.mac[1][0]==0xbc);
 Enrollment bad={0};assert(parse_enrollment(&bad,"*",1)<0&&!bad.count);
 assert(parse_enrollment(&bad,"00:00:00:00:00:00",17)<0);
 assert(parse_enrollment(&bad,"FF:FF:FF:FF:FF:FF",17)<0);
 assert(parse_enrollment(&bad,"AA:BB:CC:DD:EE:FF extra",23)<0);
 assert(!parse_enrollment(&bad,"# empty\n",8)&&!bad.count);
 puts("PASS config: strict addresses, BOM, CRLF, deduplication, invalid and empty files");
 data_base=(uintptr_t)ctx;data_last=(uintptr_t)desc+sizeof desc-1;
 if((uintptr_t)desc<data_base){data_base=(uintptr_t)desc;data_last=(uintptr_t)ctx+sizeof ctx-1;}
 assert((uintptr_t)desc<=UINT32_MAX);
 begin(1,1,1);begin(2,2,1);begin(0,3,0);
 assert(PHASE(pads[0].state)==2&&PHASE(pads[1].state)==2&&handles[3]==0&&rec[DISCOVERY]==1);
 prep(0,1);prep(1,2);
 assert(pace_hook(ctx[0])==1&&le32(ctx[0]+36)==CLONE_FEATURE_HIGH&&PHASE(pads[0].state)==3);
 assert(pace_hook(ctx[1])==1&&le32(ctx[1]+36)==CLONE_FEATURE_HIGH&&PHASE(pads[1].state)==3);
 intr(0);intr(1);
 assert(pace_hook(ctx[1])==1&&PHASE(pads[1].state)==4);
 assert(pace_hook(ctx[0])==1&&PHASE(pads[0].state)==4);
 assert(masked_calls==4&&rec[CONFLICT]==0);
 assert(pace_hook(ctx[0])==0&&masked_calls==4);
 puts("PASS independent simultaneous activation, two steps, exact restoration and no third modification");
 uint32_t old=pads[0].state;disc(1);assert(!PHASE(pads[0].state)&&PHASE(pads[1].state)==4);
 begin(1,1,1);assert(EPOCH(old)!=EPOCH(pads[0].state));prep(0,1);
 assert(pace_hook(ctx[0])==1&&masked_calls==5);
 disc(1);begin(1,1,1);prep(0,1);w32(ctx[0]+36,0x80001808);
 assert(pace_hook(ctx[0])==0&&masked_calls==5&&!PHASE(pads[0].state));
 disc(1);begin(1,1,1);prep(0,1);clock_us+=40000000;
 assert(pace_hook(ctx[0])==0&&masked_calls==5);
 disc(1);begin(1,1,1);prep(0,1);ctx[0][CHANNEL_BASE+CHANNEL_STEP+52]=1;
 assert(pace_hook(ctx[0])==0&&masked_calls==5);
 disc(1);begin(1,1,1);prep(0,1);begin(0,1,0);
 assert(pace_hook(ctx[0])==0&&masked_calls==5&&!PHASE(pads[0].state));
 assert(forwarded>0&&normal_calls>=5);
 puts("PASS reconnect, expiry, feature mismatch, non-HID guard, unknown handle reuse and original forwarding");
 assert(!enrollment.automatic);
 assert(!parse_enrollment(&bad,"mode=auto\n",10)&&bad.automatic&&!bad.count);
 assert(!parse_enrollment(&bad,"mode=manual\n",12)&&!bad.automatic);
 assert(parse_enrollment(&bad,"mode=autoX\n",11)<0);
 const char *duplicate="mode=auto\nmode=manual\n";
 assert(parse_enrollment(&bad,duplicate,strlen(duplicate))<0);
 memset(pads,0,sizeof pads);memset(handles,0,sizeof handles);
 assert(!parse_enrollment(&enrollment,"mode=auto\n",10)&&!enrollment.count);
 unsigned char unknown[]={1,2,3,4,5,6};
 unsigned char req[]={4,10,1,2,3,4,5,6,4,5,0,1};
 rx_hook(0,req,sizeof req);assert(!enrollment.count);
 req[9]=0x25;req[11]=0;rx_hook(0,req,sizeof req);assert(!enrollment.count);
 assert(!admit_candidate((const unsigned char*)"\0\0\0\0\0\0",0x2504));
 begin(0,3,1);assert(enrollment.count==1&&device_id(unknown)==1&&PHASE(pads[0].state)==2);
 assert(rec[AUTO_CANDIDATE]==1);
 prep(0,3);w32(ctx[0]+36,0x80001808);
 assert(pace_hook(ctx[0])==0&&masked_calls==5);
 disc(3);begin(0,3,1);assert(enrollment.count==1&&rec[AUTO_CANDIDATE]==1);
 prep(0,3);assert(pace_hook(ctx[0])==1&&masked_calls==6);
 intr(0);assert(pace_hook(ctx[0])==1&&masked_calls==7);
 for(unsigned i=1;i<MAX_PADS;i++){
    unsigned char a[6]={8,9,10,11,12,(unsigned char)i};
    assert(admit_candidate(a,0x2504)==i+1);
 }
 unsigned char ninth[6]={9,9,9,9,9,9};
 assert(!admit_candidate(ninth,0x2504)&&enrollment.count==MAX_PADS);
 puts("PASS explicit auto mode, wrong class and link type rejection, matching candidate discovery, feature recheck, reconnect, and bounded slots");
 /* A suspend/other event must not discard live tracking. */
 uint32_t before=pads[0].state;
 power_event(0,RESUME_EVENT,0,0);power_event(1,0x1234,0,0);
 assert(pads[0].state==before&&rec[SYS_EVENT]==2&&rec[RESUME_RESET]==0);
 disc(3);begin(1,3,1);prep(0,3);
 /* Resume inside native call must defer metadata reset until restoration. */
 request_resume_during_pace=1;
 assert(pace_hook(ctx[0])==1&&le32(ctx[0]+36)==CLONE_FEATURE_HIGH);
 request_resume_during_pace=0;
 assert(rec[RESUME_RESET]==1&&!tracking_gate&&!pads[0].busy&&!PHASE(pads[0].state));
 assert(!handles[3]&&!pending_accept&&!pads[0].context&&enabled&&enrollment.count==MAX_PADS);
 begin(1,3,1);begin(2,2,1);prep(0,3);prep(1,2);
 assert(pace_hook(ctx[0])==1&&pace_hook(ctx[1])==1);
 intr(0);intr(1);assert(pace_hook(ctx[0])==1&&pace_hook(ctx[1])==1);
 assert(PHASE(pads[0].state)==4&&PHASE(pads[1].state)==4);
 enabled=0;power_event(1,RESUME_EVENT,0,0);
 assert(!enabled&&!handles[2]&&!handles[3]&&!PHASE(pads[0].state)&&!PHASE(pads[1].state));
 assert(rec[RESUME_RESET]==2&&enrollment.count==MAX_PADS&&!rec[CONFLICT]);
 unsigned char reset[]={0x0e,4,1,3,0x0c,0};rx_hook(0,reset,sizeof reset);
 assert(rec[HCI_RESET]==1&&rec[RESUME_RESET]==2);
 puts("PASS power-event filtering, deferred reset during feature restoration, two-pad reconnection and sticky fail-closed latch");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(harness+body+tests)
 subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-no-pie','-I',str(root/'src'),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
