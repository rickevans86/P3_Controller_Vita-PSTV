#include <stdint.h>
#include <psp2kern/io/fcntl.h>
#include <psp2kern/kernel/modulemgr.h>
#include <psp2kern/kernel/threadmgr.h>
#include <psp2kern/kernel/sysclib.h>
#include <psp2kern/kernel/suspend.h>
#include <taihen.h>

#include "enrollment.h"
#define LOG_PATH "ur0:tai/P3Compat.log"
#define CONFIG_PATH "ur0:tai/P3Compat.txt"
#define LIMIT 2048u
enum Kind { BOOT, HOOK, GUARD, ENROLLED, REQUEST, LINK, ROLE, ACTIVATION, DISCOVERY, CONFLICT, AUTO_CANDIDATE, FEATURE, PACE_WAIT, POWER_REGISTER, SYS_EVENT, RESUME_RESET, HCI_RESET };
static const char *const kinds[]={"BOOT","HOOK","GUARD","ENROLLED","REQUEST","LINK","ROLE","ACTIVATION","DISCOVERY","CONFLICT","AUTO_CANDIDATE","FEATURE","PACE_WAIT","POWER_REGISTER","SYS_EVENT","RESUME_RESET","HCI_RESET"};
typedef struct {
    volatile uint32_t ready;
    uint32_t kind, a, b, c, d, e;
    int result;
    uint64_t us;
} Record;
static Record records[LIMIT];
static volatile uint32_t issued, dropped;
static tai_hook_ref_t serializer_ref,rx_ref,pace_ref;
static uintptr_t fmt_header,fmt_param,code_base,data_base,data_last;
static volatile uintptr_t pending_accept;
static volatile uint32_t enabled;
static Enrollment enrollment;
static volatile uint32_t admission_busy;
static volatile uint32_t tracking_gate;
typedef struct {
    volatile uint32_t state,start,busy,request,request_at,role_sent;
    uintptr_t context;
} Pad;
static Pad pads[MAX_PADS];
static unsigned char handles[4096];
static SceUID worker_id=-1;
#define ACTIVATION_OFF 0x3b2cu
#define LOOKUP_OFF 0x11544u
#define SETUP_OFF 0x13458u
#define INTR_OFF 0x12800u
#define CTRL_OFF 0x12a48u
#define PACE_OFF 0xc3f0u
#define HANDLE_OFF 0x1ef84u
#define RX_OFF 0xc848u
#define SERIALIZER_OFF 0x1cf48u
#define HEADER_OFF 0x1f054u
#define PARAM_OFF 0x1ef70u
#define CHANNEL_BASE 0x14b0u
#define CHANNEL_STEP 0x268u
#define CHANNEL_END 0x3b30u
extern int module_get_offset(SceUID pid,SceUID modid,int segidx,size_t offset,uintptr_t *addr);
static void record(uint32_t kind, uint32_t a, uint32_t b, uint32_t c,
                   uint32_t d, uint32_t e, int result) {
    uint32_t index = __sync_fetch_and_add(&issued, 1);
    if (index >= LIMIT) { __sync_fetch_and_add(&dropped, 1); return; }
    Record *r = &records[index];
    r->kind = kind; r->a = a; r->b = b; r->c = c; r->d = d; r->e = e;
    r->result = result;
    r->us = (uint64_t)ksceKernelGetSystemTimeWide();
    __atomic_store_n(&r->ready, 1, __ATOMIC_RELEASE);
}

static unsigned le16(const unsigned char *p) {return p[0]|((unsigned)p[1]<<8);}
static unsigned le32(const unsigned char *p) {return le16(p)|(le16(p+2)<<16);}
#define CLONE_FEATURE_HIGH 0x83792dc8u
#define TRIAL_FEATURE_HIGH 0x83712dc8u
static int activation_candidate(unsigned step,unsigned flags,unsigned vp,unsigned type,
                                unsigned marker,unsigned df,unsigned lo,unsigned hi) {
    return step<2 && flags==(step?0x20100u:0u) &&
        vp==0x0268054cu && type==0x40u && marker==0x50u && df==0x3000u &&
        lo==0xfa8dfebfu && hi==CLONE_FEATURE_HIGH;
}
static int feature_exchange(volatile uint32_t *word,uint32_t old,uint32_t next) {
    return __sync_bool_compare_and_swap(word,old,next);
}
static int data_range(uintptr_t p,unsigned size) {
    return size && !(p&3u) && data_base && p>=data_base && p<=data_last &&
        size-1u<=data_last-p;
}


/* Append-only, bounded runtime candidates. A slot's address is immutable
 * after publication. No persistence, no eviction/reuse until reboot. */
static unsigned device_id(const unsigned char *p){
    unsigned count=__atomic_load_n(&enrollment.count,__ATOMIC_ACQUIRE);
    for(unsigned d=0;d<count;d++){
        unsigned same=1;
        for(unsigned i=0;i<6;i++)same&=p[i]==enrollment.mac[d][i];
        if(same)return d+1;
    }
    return 0;
}
static unsigned admit_candidate(const unsigned char *p,unsigned cod){
    if(!enrollment.automatic||cod!=0x2504u||!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return 0;
    unsigned nonzero=0,notff=0;
    for(unsigned i=0;i<6;i++){nonzero|=p[i];notff|=p[i]^255u;}
    if(!nonzero||!notff)return 0;
    if(!__sync_bool_compare_and_swap(&admission_busy,0,1))return 0;
    unsigned dev=device_id(p);
    unsigned count=__atomic_load_n(&enrollment.count,__ATOMIC_RELAXED);
    if(!dev&&count<MAX_PADS){
        for(unsigned i=0;i<6;i++)enrollment.mac[count][i]=p[i];
        dev=count+1;
        __atomic_store_n(&enrollment.count,dev,__ATOMIC_RELEASE);
        record(AUTO_CANDIDATE,le32(p),le16(p+4),dev,cod,0,0);
    }
    __atomic_store_n(&admission_busy,0,__ATOMIC_RELEASE);
    return dev;
}
static uint32_t now32(void){return (uint32_t)ksceKernelGetSystemTimeWide();}
static unsigned context_device(const unsigned char *p) {
    if(!data_range((uintptr_t)p,CHANNEL_END))return 0;
    unsigned dev=device_id(p+24),h=le16(p+48)&0xfffu;
    return dev&&dev==__atomic_load_n(&handles[h],__ATOMIC_ACQUIRE)?dev:0;
}
static unsigned table_offset(const unsigned char *ch) {
    uintptr_t v=le32(ch+60);
    if(!v) return 0;
    /* Only report offsets in the validated SceBt text, never addresses. */
    if(code_base && v>=code_base && v-code_base<0x21484u)
        return (unsigned)(v-code_base);
    return 0xffffffffu;
}
/* Require exactly the observed channel phase; no foreign services,
 * duplicate channels, unknown callback tables or unconfigured CIDs. */
static int activation_channel_stage(const unsigned char *p,unsigned step) {
    unsigned ctrl=0,intr=0;
    if(step>1) return 0;
    for(unsigned o=CHANNEL_BASE;o<CHANNEL_END;o+=CHANNEL_STEP) {
        const unsigned char *ch=p+o;
        unsigned psm=le16(ch+52), flags=le32(ch+4);
        if(!psm) continue;
        if(le16(ch+54)<0x40u || le16(ch+56)<0x40u) return 0;
        if(psm==0x11 && !ctrl && table_offset(ch)==0x1f3a4u &&
           flags==(step?0x10f6u:2u)) ctrl=1;
        else if(psm==0x13 && step==1 && !intr && table_offset(ch)==0x1f394u &&
                flags==2u) intr=1;
        else return 0;
    }
    return ctrl && intr==step;
}
/* Only matched enrollment slots can alter a native call. Unknown peripheral
 * connection requests are reported as addresses for explicit enrollment. */
static void cancel(Pad *slot,unsigned handle){
    uint32_t old=__atomic_load_n(&slot->state,__ATOMIC_ACQUIRE);
    if(HANDLE(old)==handle&&PHASE(old))
        __sync_bool_compare_and_swap(&slot->state,old,phase_as(old,0));
}
static void rx_impl(void *ctx,const unsigned char *p,int len){
    if(p&&len>=2&&len<=257&&p[1]==len-2){
        unsigned ev=p[0],n=p[1],dev=0,h=0;
        if(ev==0x0e&&n==4&&le16(p+3)==0x0c03u){
            record(HCI_RESET,p[5],0,0,0,0,0);
        }else if(ev==4&&n==10&&p[11]==1){
            dev=device_id(p+2);
            unsigned cod=le16(p+8)|((unsigned)p[10]<<16);
            if(!dev)dev=admit_candidate(p+2,cod);
            if(dev&&cod==0x2504u){
                Pad *s=&pads[dev-1];
                __atomic_store_n(&s->role_sent,0,__ATOMIC_RELEASE);
                __atomic_store_n(&s->request_at,now32(),__ATOMIC_RELAXED);
                __atomic_store_n(&s->request,1,__ATOMIC_RELEASE);
                record(REQUEST,dev,0,cod,0,0,0);
            }else if(dev){
                __atomic_store_n(&pads[dev-1].request,0,__ATOMIC_RELEASE);
                __atomic_store_n(&pads[dev-1].role_sent,0,__ATOMIC_RELEASE);
                record(REQUEST,dev,0,cod,0,0,-1);
            }else if((cod&0x1f00u)==0x500u)
                record(DISCOVERY,le32(p+2),le16(p+6),0,cod,0,0);
        }else if(ev==3&&n==11){
            dev=device_id(p+5);h=le16(p+3)&0xfffu;
            if(p[2]==0){
                unsigned prior=__atomic_exchange_n(&handles[h],dev,__ATOMIC_ACQ_REL);
                if(prior)cancel(&pads[prior-1],h);
            }
            if(dev){
                Pad *s=&pads[dev-1];
                unsigned role=__atomic_exchange_n(&s->role_sent,0,__ATOMIC_ACQ_REL);
                __atomic_store_n(&s->request,0,__ATOMIC_RELEASE);
                record(LINK,dev,h,ev,p[2],role,0);
                if(p[2]==0){
                    uint32_t old=__atomic_load_n(&s->state,__ATOMIC_ACQUIRE);
                    uint32_t next=next_session(old,h);
                    /* Reconnects are allowed; do not arm during another setup. */
                    if(!role||!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||
                       __atomic_load_n(&s->busy,__ATOMIC_ACQUIRE)||
                       (uint32_t)(now32()-__atomic_load_n(&s->request_at,__ATOMIC_RELAXED))>=10000000u)
                        next=phase_as(next,0);
                    __atomic_store_n(&s->start,now32(),__ATOMIC_RELAXED);
                    __atomic_store_n(&s->state,next,__ATOMIC_RELEASE);
                }
            }
        }else if((ev==5||ev==6||ev==8)&&n==(ev==6?3u:4u)){
            h=le16(p+3)&0xfffu;dev=__atomic_load_n(&handles[h],__ATOMIC_ACQUIRE);
            if(dev){
                if(ev!=5||p[2]==0)cancel(&pads[dev-1],h);
                if(ev==5&&p[2]==0)__atomic_store_n(&handles[h],0,__ATOMIC_RELEASE);
                record(LINK,dev,h,ev,p[2],n==4?p[5]:0,0);
            }
        }else if(ev==0x0b&&n==11){
            h=le16(p+3)&0xfffu;dev=__atomic_load_n(&handles[h],__ATOMIC_ACQUIRE);
            if(dev)record(FEATURE,dev,h,p[2],p[2]?0:le32(p+5),p[2]?0:le32(p+9),0);
        }else if(ev==0x12&&n==8&&(dev=device_id(p+3))){
            Pad *s=&pads[dev-1];uint32_t old=__atomic_load_n(&s->state,__ATOMIC_ACQUIRE);
            if(p[2]==0&&p[9]==0&&PHASE(old)==1&&
               __atomic_load_n(&handles[HANDLE(old)],__ATOMIC_ACQUIRE)==dev&&
               (uint32_t)(now32()-__atomic_load_n(&s->start,__ATOMIC_RELAXED))<40000000u)
                __sync_bool_compare_and_swap(&s->state,old,phase_as(old,2));
            record(ROLE,dev,HANDLE(old),p[2],p[9],PHASE(old),0);
        }
    }
    TAI_CONTINUE(void,rx_ref,ctx,p,len);
}
static int serializer_impl(unsigned char *dest,int capacity,const char *fmt,void *arglist){
    uintptr_t token=dest?__atomic_exchange_n(&pending_accept,0,__ATOMIC_ACQ_REL):0;
    int ret=TAI_CONTINUE(int,serializer_ref,dest,capacity,fmt,arglist);
    if(!dest||ret<=0||capacity<ret||!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return ret;
    if((uintptr_t)fmt==fmt_header&&ret==3&&capacity==3&&dest[0]==9&&dest[1]==4&&dest[2]==7)
        __atomic_store_n(&pending_accept,(uintptr_t)dest,__ATOMIC_RELEASE);
    else if((uintptr_t)fmt==fmt_param&&ret==7&&capacity==7&&token&&
            token<=UINTPTR_MAX-3u&&(uintptr_t)dest==token+3u&&dest[6]==0){
        const unsigned char *h=(const unsigned char *)token;
        unsigned dev=device_id(dest);
        if(dev&&h[0]==9&&h[1]==4&&h[2]==7){
            Pad *s=&pads[dev-1];
            if(__atomic_exchange_n(&s->request,0,__ATOMIC_ACQ_REL)&&
               (uint32_t)(now32()-__atomic_load_n(&s->request_at,__ATOMIC_RELAXED))<10000000u){
                dest[6]=1;
                __atomic_store_n(&s->role_sent,1,__ATOMIC_RELEASE);
                record(ROLE,dev,0,1,0,0,0);
            }
        }
    }
    return ret;
}
static int pace_impl(void *ctx){
    unsigned char *p=ctx;unsigned dev=context_device(p);
    if(!dev)return TAI_CONTINUE(int,pace_ref,ctx);
    Pad *s=&pads[dev-1];unsigned h=le16(p+48)&0xfffu,flags=le32(p+4);
    if(__atomic_load_n(&s->busy,__ATOMIC_ACQUIRE))return 0;
    if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE))return TAI_CONTINUE(int,pace_ref,ctx);
    uint32_t sess=__atomic_load_n(&s->state,__ATOMIC_ACQUIRE);
    unsigned phase=PHASE(sess);
    if((flags&0x200u)||phase<2||phase>3||
       !session_live(sess,h,phase,now32(),__atomic_load_n(&s->start,__ATOMIC_RELAXED))){
        if(phase==1||phase==2||phase==3)record(PACE_WAIT,dev,h,phase,flags,le32(p+36),0);
        return TAI_CONTINUE(int,pace_ref,ctx);
    }
    if(!__sync_bool_compare_and_swap(&s->busy,0,1))return 0;
    unsigned step=phase-2;uintptr_t desc=le32(p+0x14a4);
    const unsigned char *d=(const unsigned char *)desc;
    if(!__atomic_load_n(&enabled,__ATOMIC_ACQUIRE)||
       __atomic_load_n(&s->state,__ATOMIC_ACQUIRE)!=sess||context_device(p)!=dev||
       (le16(p+48)&0xfffu)!=h||
       !session_live(sess,h,phase,now32(),__atomic_load_n(&s->start,__ATOMIC_RELAXED))||
       (step&&s->context!=(uintptr_t)ctx)||!data_range(desc,0x81)||
       !activation_candidate(step,le32(p+4),le32(d+40),le32(d+32),d[128],le32(d+36),le32(p+32),le32(p+36))||
       !activation_channel_stage(p,step)){
        record(ACTIVATION,dev,h,step,flags,le32(p+36),-1);
        __sync_bool_compare_and_swap(&s->state,sess,phase_as(sess,0));
        __atomic_store_n(&s->busy,0,__ATOMIC_RELEASE);
        return TAI_CONTINUE(int,pace_ref,ctx);
    }
    s->context=(uintptr_t)ctx;
    volatile uint32_t *word=(volatile uint32_t *)(p+36);
    if(!feature_exchange(word,CLONE_FEATURE_HIGH,TRIAL_FEATURE_HIGH)){
        __sync_bool_compare_and_swap(&s->state,sess,phase_as(sess,0));
        __atomic_store_n(&s->busy,0,__ATOMIC_RELEASE);
        return TAI_CONTINUE(int,pace_ref,ctx);
    }
    int ret=TAI_CONTINUE(int,pace_ref,ctx);
    uint32_t current=__atomic_load_n(&s->state,__ATOMIC_ACQUIRE);
    /* A disconnect can cancel the phase, but never restore into a newer epoch. */
    int restored=EPOCH(current)==EPOCH(sess)&&HANDLE(current)==h&&context_device(p)==dev&&
                 (le16(p+48)&0xfffu)==h&&feature_exchange(word,TRIAL_FEATURE_HIGH,CLONE_FEATURE_HIGH);
    unsigned after=le32(p+4);
    record(restored?ACTIVATION:CONFLICT,dev,h,step,after,*word,ret);
    if(!restored){
        /* Disable all further interventions; reboot required after conflict. */
        __atomic_store_n(&enabled,0,__ATOMIC_RELEASE);
    }
    unsigned next=(restored&&ret==1&&after==0x20100u)?phase+1:0;
    __sync_bool_compare_and_swap(&s->state,sess,phase_as(sess,next));
    __atomic_store_n(&s->busy,0,__ATOMIC_RELEASE);
    return ret;
}
/* Only private session metadata is reset; native SceBt objects, feature
 * words, enrollment, and the sticky conflict latch are never reset here.
 * The count includes nested original calls and the expiry worker. Pending
 * permits tracking until the last active call finishes (including restoring
 * any temporary feature change). No sleeping or I/O in the power callback. */
#define RESET_PENDING 0x80000000u
#define RESET_RUNNING 0x40000000u
#define RESET_FLAGS (RESET_PENDING|RESET_RUNNING)
#define RESUME_EVENT 0x100000u
static void try_reset(void){
    if(!__sync_bool_compare_and_swap(&tracking_gate,RESET_PENDING,RESET_RUNNING))return;
    unsigned active=0, busy=0, mapped=0;
    for(unsigned i=0;i<MAX_PADS;i++){
        Pad *s=&pads[i];
        active+=PHASE(s->state)!=0;
        busy+=s->busy!=0;
    }
    /* Unexpected busy state: preserve metadata rather than risk clearing a
     * session with an outstanding feature restoration. */
    if(!busy){
        for(unsigned h=0;h<sizeof handles;h++){
            mapped+=handles[h]!=0;handles[h]=0;
        }
        pending_accept=0;
        for(unsigned i=0;i<MAX_PADS;i++){
            Pad *s=&pads[i];
            s->state=(EPOCH(s->state)+0x10000u)&0xffff0000u;
            s->start=0;s->request=0;s->request_at=0;s->role_sent=0;s->context=0;
        }
    }
    record(RESUME_RESET,active,mapped,enrollment.count,busy,enabled,busy?-1:0);
    __atomic_fetch_and(&tracking_gate,~RESET_RUNNING,__ATOMIC_RELEASE);
}
static int tracking_enter(void){
    for(;;){
        uint32_t g=__atomic_load_n(&tracking_gate,__ATOMIC_ACQUIRE);
        if(g&RESET_RUNNING)return 0;
        if(g==RESET_PENDING){try_reset();continue;}
        if((g&~RESET_FLAGS)==~RESET_FLAGS)return 0;
        if(__sync_bool_compare_and_swap(&tracking_gate,g,g+1))return 1;
    }
}
static void tracking_leave(void){
    if(__atomic_sub_fetch(&tracking_gate,1,__ATOMIC_ACQ_REL)==RESET_PENDING)try_reset();
}
static int power_event(int resume,int event_id,void *event_param,void *args){
    (void)event_param;(void)args;
    record(SYS_EVENT,(unsigned)resume,(unsigned)event_id,
           __atomic_load_n(&tracking_gate,__ATOMIC_ACQUIRE),0,0,0);
    if(resume==1&&(unsigned)event_id==RESUME_EVENT){
        __atomic_fetch_or(&tracking_gate,RESET_PENDING,__ATOMIC_ACQ_REL);
        try_reset();
    }
    return 0;
}
static void rx_hook(void *ctx,const unsigned char *p,int len){
    if(!tracking_enter()){TAI_CONTINUE(void,rx_ref,ctx,p,len);return;}
    rx_impl(ctx,p,len);tracking_leave();
}
static int serializer_hook(unsigned char *dest,int capacity,const char *fmt,void *arglist){
    if(!tracking_enter())return TAI_CONTINUE(int,serializer_ref,dest,capacity,fmt,arglist);
    int ret=serializer_impl(dest,capacity,fmt,arglist);tracking_leave();return ret;
}
static int pace_hook(void *ctx){
    if(!tracking_enter())return TAI_CONTINUE(int,pace_ref,ctx);
    int ret=pace_impl(ctx);tracking_leave();return ret;
}
static int check_bytes(SceUID modid, uintptr_t base, unsigned offset,
                       const unsigned char *expected, unsigned length) {
    uintptr_t first=0, last=0;
    if (!length || module_get_offset(KERNEL_PID, modid, 0, offset, &first)<0 ||
        module_get_offset(KERNEL_PID, modid, 0, offset+length-1, &last)<0 ||
        first != base+offset || last != first+length-1) return 0;
    const unsigned char *actual=(const unsigned char *)first;
    for (unsigned i=0; i<length; ++i)
        if (actual[i]!=expected[i]) return 0;
    return 1;
}
static int serializer_guard(const tai_module_info_t *m) {
    static const unsigned char prologue[] = {0x2d,0xe9,0xf0,0x4f,0x85,0xb0,0x02,0x90,0x90,0x46,0x99,0x46,0x00,0x28};
    static const unsigned char callsite[] = {0xf8,0x1c,0x0c,0xf0,0x39,0xfd};
    static const unsigned char header[] = {'2','1',0}, param[] = {'6','1',0};
    uintptr_t base=0;
    if (m->module_nid != 0x67e0c2ebu ||
        module_get_offset(KERNEL_PID,m->modid,0,0,&base)<0 || !base ||
        base > UINT32_MAX-0x21484u || (base&3u)) return 1;
    if (!check_bytes(m->modid,base,SERIALIZER_OFF,prologue,sizeof(prologue))) return 2;
    if (!check_bytes(m->modid,base,0x104d0u,callsite,sizeof(callsite))) return 3;
    if (!check_bytes(m->modid,base,HEADER_OFF,header,sizeof(header))) return 4;
    if (!check_bytes(m->modid,base,PARAM_OFF,param,sizeof(param))) return 5;
    fmt_header=base+HEADER_OFF; fmt_param=base+PARAM_OFF;
    return 0;
}

static int rx_guard(const tai_module_info_t *m) {
    static const unsigned char entry[] = {0x2d,0xe9,0xf0,0x4f};
    static const unsigned char validation[] = {0x01,0x2a,0xa5,0xb0,0x92,0x46};
    static const unsigned char dispatch[] = {0x0a,0x78,0x88,0x1c,0x01,0x3a,0xfe,0x2a};
    uintptr_t base=0;
    if(m->module_nid!=0x67e0c2ebu || module_get_offset(KERNEL_PID,m->modid,0,0,&base)<0 ||
       !base || base>UINT32_MAX-0x21484u || (base&3u)) return 1;
    if(!check_bytes(m->modid,base,RX_OFF,entry,sizeof(entry))) return 2;
    if(!check_bytes(m->modid,base,RX_OFF+12,validation,sizeof(validation))) return 3;
    if(!check_bytes(m->modid,base,0xc87cu,dispatch,sizeof(dispatch))) return 4;
    return 0;
}

static int hid_trace_guard(const tai_module_info_t *m) {
    uintptr_t base=0,last=0;
    static const unsigned char lookup[]={0xf8,0xb5,0x00,0xf5,0x6c,0x53,0x06,0x46,0x14,0x46,0x30,0x33,0x00,0x68};
    static const unsigned char site[]={0x05,0x21,0x92,0xb2,0x58,0x46,0x0a,0xf0,0xa7,0xfc,0x01,0x46,0x00,0x28,0x3f,0xf4};
    static const unsigned char dispatch[]={0xc3,0x6b,0x00,0x2b,0x3f,0xf4,0xb7,0xac,0x9e,0x68,0x00,0x2e,0x3f,0xf4,0xb3,0xac,0x58,0x46,0x05,0xf1,0x08,0x02,0x10,0x9b,0xb0,0x47};
    static const unsigned char setup[]={0x10,0xb5,0x04,0x46,0x91,0xb1,0x8b,0x8e,0x11,0x2b,0x15,0xd0,0x13,0x2b,0x02,0xbf};
    static const unsigned char setupsite[]={0x58,0x46,0x39,0x46,0x00,0x22,0x0c,0xf0,0x9f,0xfc};
    static const unsigned char entry[]={0x2d,0xe9,0xf0,0x4f};
    static const unsigned char intrargs[]={0x8a,0x46,0x83,0xb0,0x06,0x46,0xdb,0xf8,0x00,0x10,0x91,0x46,0x1f,0x46};
    static const unsigned char ctrlargs[]={0x83,0xb0,0x06,0x46,0x0d,0x46,0x3c,0x68,0x91,0x46,0x9a,0x46,0x3c,0xb1};
    if(m->module_nid!=0x67e0c2ebu || module_get_offset(KERNEL_PID,m->modid,0,0,&base)<0 ||
       !base || base>UINT32_MAX-0x21484u || (base&3u) ||
       module_get_offset(KERNEL_PID,m->modid,0,0x21483u,&last)<0 || last!=base+0x21483u) return 1;
    if(!check_bytes(m->modid,base,LOOKUP_OFF,lookup,sizeof(lookup)) ||
       !check_bytes(m->modid,base,0x6becu,site,sizeof(site)) ||
       !check_bytes(m->modid,base,0x6bfeu,dispatch,sizeof(dispatch))) return 2;
    if(!check_bytes(m->modid,base,SETUP_OFF,setup,sizeof(setup)) ||
       !check_bytes(m->modid,base,0x6b10u,setupsite,sizeof(setupsite))) return 3;
    if(!check_bytes(m->modid,base,INTR_OFF,entry,sizeof(entry)) ||
       !check_bytes(m->modid,base,INTR_OFF+12,intrargs,sizeof(intrargs)) ||
       !check_bytes(m->modid,base,CTRL_OFF,entry,sizeof(entry)) ||
       !check_bytes(m->modid,base,CTRL_OFF+12,ctrlargs,sizeof(ctrlargs))) return 4;
    /* Confirm the relocated callback table slots point at the observed
     * fixed four-argument report handlers. */
    if(le32((const unsigned char *)(base+0x1f39cu))!=((base+INTR_OFF)|1u) ||
       le32((const unsigned char *)(base+0x1f3acu))!=((base+CTRL_OFF)|1u)) return 5;
    code_base=base;
    return 0;
}

static int activation_guard(const tai_module_info_t *m) {
    static const unsigned char entry[]={0x43,0x68,0x94,0x46,0x2d,0xe9,0xf0,0x4f,0x04,0x46,0x2d,0xed,0x02,0x8b,0x89,0x46,0xd8,0x05};
    static const unsigned char callsite[]={0x63,0x68,0x30,0x46,0x4f,0xf0,0x01,0x08,0x00,0x21,0x1a,0x6a,0xf7,0xf7,0x39,0xfb};
    static const unsigned char queue[]={0x06,0xf5,0x6f,0x56,0x06,0xf1,0x38,0x04,0xa5,0x68};
    uintptr_t base=0;
    if(m->module_nid!=0x67e0c2ebu || module_get_offset(KERNEL_PID,m->modid,0,0,&base)<0 ||
       base!=code_base || !base) return 1;
    if(!check_bytes(m->modid,base,ACTIVATION_OFF,entry,sizeof(entry))) return 2;
    if(!check_bytes(m->modid,base,0xc4aau,callsite,sizeof(callsite))) return 3;
    if(!check_bytes(m->modid,base,0x12872u,queue,sizeof(queue))) return 4;
    return 0;
}

static int pace_guard(const tai_module_info_t *m) {
    static const unsigned char entry[]={0x2d,0xe9,0xf0,0x47,0x06,0x46,0xd0,0xe9,0x00,0x71,0x84,0xb0};
    static const unsigned char authsite[]={0x40,0xf2,0x11,0x41,0x03,0xf0,0xf2,0xfe};
    static const unsigned char fmt[]={'2',0};
    uintptr_t base=0;
    if(m->module_nid!=0x67e0c2ebu || module_get_offset(KERNEL_PID,m->modid,0,0,&base)<0 ||
       !base || base>UINT32_MAX-0x21484u || (base&3u)) return 1;
    if(!check_bytes(m->modid,base,PACE_OFF,entry,sizeof(entry))) return 2;
    if(!check_bytes(m->modid,base,0xc648u,authsite,sizeof(authsite))) return 3;
    if(!check_bytes(m->modid,base,HANDLE_OFF,fmt,sizeof(fmt))) return 4;
    static const unsigned char gate[]={0x11,0xf0,0x02,0x08,0x00,0xf0,0x03,0x81,0x11,0xf0,0x04,0x08,0x00,0xf0,0x0a,0x81};
    static const unsigned char helper[]={0x00,0xf5,0xa5,0x53,0x00,0xf5,0x6c,0x51,0xf0,0xb5,0x10,0x33,0x87,0xb0,0x30,0x31,0x9a,0x8e,0x22,0xb1};
    static const unsigned char site[]={0x30,0x46,0xfa,0xf7,0x5a,0xf8};
    static const unsigned char psm[]={0xac,0x86,0x28,0x46,0xef,0x86,0xab,0x60,0xf8,0xbd};
    static const unsigned char type40[]={0x40,0x6a,0x40,0x06,0x3f,0xf5,0x19,0xaf,0x70,0x6a,0x00,0x22,0x00,0xf4,0x00,0x23,0x52,0xea,0x03,0x00,0x3f,0xf4,0x19,0xaf,0x0f,0xe7};
    if(!check_bytes(m->modid,base,0xc5f4u,type40,sizeof(type40))) return 7;
    if(!check_bytes(m->modid,base,0xc42eu,gate,sizeof(gate)) ||
       !check_bytes(m->modid,base,0x64f8u,helper,sizeof(helper)) ||
       !check_bytes(m->modid,base,0xc43eu,site,sizeof(site)) ||
       !check_bytes(m->modid,base,0x1163eu,psm,sizeof(psm))) return 5;
    if(module_get_offset(KERNEL_PID,m->modid,1,0,&data_base)<0 ||
       module_get_offset(KERNEL_PID,m->modid,1,0x473cfu,&data_last)<0 ||
       !data_base || data_last!=data_base+0x473cfu) return 6;
    static const unsigned char registration[]={0x07,0xf5,0x58,0x33,0x93,0xf8,0xe1,0x22,0x03,0x2a,0x00,0xf2,0x04,0x81,0x01,0x32,0x83,0xf8,0xe1,0x22,0x73,0x68,0x43,0xf4,0x00,0x33,0x73,0x60};
    if(!check_bytes(m->modid,base,0xc484u,registration,sizeof(registration))) return 8;
    return 0;
}
static int write_all(SceUID fd, const char *p, unsigned n) {
    while (n) {
        int res = ksceIoWrite(fd, p, n);
        if (res <= 0 || (unsigned)res > n) return -1;
        p += res; n -= (unsigned)res;
    }
    return 0;
}

static int writer(SceSize args, void *argp) {
    (void)args; (void)argp;
    uint32_t next = 0;
    int saturated = 0;
    for (;;) {
        ksceKernelDelayThread(500000);
        /* Retire abandoned setup windows before the low clock word wraps. */
        try_reset();
        if(tracking_enter()){
        for(unsigned i=0;i<__atomic_load_n(&enrollment.count,__ATOMIC_ACQUIRE);i++){
            Pad *s=&pads[i];uint32_t old=__atomic_load_n(&s->state,__ATOMIC_ACQUIRE);
            unsigned phase=PHASE(old);
            if(phase>=1&&phase<=3&&
               (uint32_t)(now32()-__atomic_load_n(&s->start,__ATOMIC_RELAXED))>=40000000u)
                __sync_bool_compare_and_swap(&s->state,old,phase_as(old,0));
        }
        tracking_leave();
        }
        if (next >= LIMIT && saturated) continue;
        if (next < LIMIT && !__atomic_load_n(&records[next].ready, __ATOMIC_ACQUIRE)) continue;
        SceUID fd = ksceIoOpen(LOG_PATH, SCE_O_WRONLY | SCE_O_APPEND, 0666);
        if (fd < 0) continue;
        while (next < LIMIT && __atomic_load_n(&records[next].ready, __ATOMIC_ACQUIRE)) {
            const Record *r = &records[next];
            char line[192];
            int len = snprintf(line, sizeof(line),
                 "%04u t=%08x%08x %-10s a=%08x b=%08x c=%08x d=%08x e=%08x ret=%08x\n",
                 (unsigned)next, (unsigned)(r->us>>32), (unsigned)r->us,
                 kinds[r->kind], (unsigned)r->a, (unsigned)r->b, (unsigned)r->c,
                 (unsigned)r->d, (unsigned)r->e, (unsigned)r->result);
            if(r->kind==DISCOVERY || r->kind==ENROLLED || r->kind==AUTO_CANDIDATE)
                len=snprintf(line,sizeof(line),"%s %02X:%02X:%02X:%02X:%02X:%02X id=%u class=%06x\n",
                    kinds[r->kind],(unsigned)(r->b>>8)&255,(unsigned)r->b&255,
                    (unsigned)(r->a>>24)&255,(unsigned)(r->a>>16)&255,(unsigned)(r->a>>8)&255,(unsigned)r->a&255,
                    (unsigned)r->c,(unsigned)r->d);
            if (len <= 0 || len >= (int)sizeof(line) || write_all(fd, line, (unsigned)len) < 0) break;
            ++next;
        }
        if (next >= LIMIT && !saturated) {
            const char msg[] = "TRACE FULL: reboot for new capture. Earlier records retained.\n";
            if (write_all(fd, msg, sizeof(msg)-1) == 0) saturated = 1;
        }
        ksceIoClose(fd);
    }
    return 0;
}
static int load_enrollment(void){
    static char buf[MAX_CONFIG+1];
    SceUID fd=ksceIoOpen(CONFIG_PATH,SCE_O_RDONLY,0);
    if(fd<0)return -4;
    unsigned total=0;
    while(total<sizeof(buf)){
        int n=ksceIoRead(fd,buf+total,sizeof(buf)-total);
        if(n<0){ksceIoClose(fd);return -5;}
        if(!n)break;
        total+=(unsigned)n;
    }
    ksceIoClose(fd);
    return parse_enrollment(&enrollment,buf,total);
}
int module_start(SceSize args,void *argp){
    (void)args;(void)argp;
    SceUID fd=ksceIoOpen(LOG_PATH,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
    if(fd<0)return SCE_KERNEL_START_FAILED;
    const char header[]="\n=== P3Compat 1.2 standby beta / new boot ===\n";
    write_all(fd,header,sizeof(header)-1);
    SceKernelFwInfo fw={0};fw.size=sizeof(fw);
    int fr=ksceKernelGetSystemSwVersion(&fw);
    int cfg=load_enrollment();char line[128];
    int n=snprintf(line,sizeof(line),"Firmware=%08x config_result=%d enrolled=%u mode=%s\n",(unsigned)fw.version,cfg,enrollment.count,enrollment.automatic?"auto":"manual");
    if(n>0&&n<(int)sizeof(line))write_all(fd,line,(unsigned)n);
    ksceIoClose(fd);
    if(fr<0||fw.version!=0x03650000u||cfg<0)return SCE_KERNEL_START_FAILED;
    tai_module_info_t module={0};module.size=sizeof(module);
    if(taiGetModuleInfoForKernel(KERNEL_PID,"SceBt",&module)<0)return SCE_KERNEL_START_FAILED;
    worker_id=ksceKernelCreateThread("P3CompatLog",writer,0x10000100,0x4000,0,0,NULL);
    if(worker_id<0)return SCE_KERNEL_START_FAILED;
    if(ksceKernelStartThread(worker_id,0,NULL)<0){
        ksceKernelDeleteThread(worker_id);worker_id=-1;return SCE_KERNEL_START_FAILED;
    }
    for(unsigned i=0;i<enrollment.count;i++)
        record(ENROLLED,le32(enrollment.mac[i]),le16(enrollment.mac[i]+4),i+1,0,0,0);
    int a=serializer_guard(&module),b=rx_guard(&module),c=pace_guard(&module),d=hid_trace_guard(&module);
    int e=d?1:activation_guard(&module);
    record(GUARD,a,b,c,d,e,0);
    if(a||b||c||d||e)return SCE_KERNEL_START_SUCCESS;
    SceUID rx=taiHookFunctionOffsetForKernel(KERNEL_PID,&rx_ref,module.modid,0,RX_OFF,1,rx_hook);
    record(HOOK,1,RX_OFF,0,0,0,rx);
    SceUID serial=taiHookFunctionOffsetForKernel(KERNEL_PID,&serializer_ref,module.modid,0,SERIALIZER_OFF,1,serializer_hook);
    record(HOOK,2,SERIALIZER_OFF,0,0,0,serial);
    SceUID pace=taiHookFunctionOffsetForKernel(KERNEL_PID,&pace_ref,module.modid,0,PACE_OFF,1,pace_hook);
    record(HOOK,3,PACE_OFF,0,0,0,pace);
    if(rx>=0&&serial>=0&&pace>=0&&(enrollment.count||enrollment.automatic))__atomic_store_n(&enabled,1,__ATOMIC_RELEASE);
    if(rx>=0&&serial>=0&&pace>=0){
        int power=ksceKernelRegisterSysEventHandler("P3CompatPower",power_event,NULL);
        record(POWER_REGISTER,RESUME_EVENT,0,0,0,0,power);
    }
    record(BOOT,fw.version,module.module_nid,enrollment.count,enabled,enrollment.automatic,0);
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args,void *argp){
    (void)args;(void)argp;return worker_id>=0?SCE_KERNEL_STOP_CANCEL:SCE_KERNEL_STOP_SUCCESS;
}
int _start(SceSize args,void *argp) __attribute__((alias("module_start")));
