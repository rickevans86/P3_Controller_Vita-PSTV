#ifndef MODEL_H
#define MODEL_H
#include <stdint.h>
#include <string.h>
#define BUTTON_COUNT 16
typedef struct {
    uint32_t buttons;
    uint8_t axis[4], pressure[BUTTON_COUNT];
} Input;
typedef struct {
    Input live;
    uint32_t seen;
    uint8_t min[4], max[4], peak[BUTTON_COUNT], type;
    unsigned valid, sampled, reset_frames;
} Port;
static const uint32_t masks[BUTTON_COUNT]={
    0x10,0x80,0x40,0x20,0x1000,0x8000,0x4000,0x2000,
    0x400,0x800,0x100,0x200,0x2,0x4,0x1,0x8
};
static const char *const names[BUTTON_COUNT]={
    "UP","LEFT","DOWN","RIGHT","TRIANGLE","SQUARE","CROSS","CIRCLE",
    "L1","R1","L2","R2","L3","R3","SELECT","START"
};
static inline void clear_history(Port *p) {
    p->seen=0;
    memset(p->peak,0,sizeof p->peak);
    memcpy(p->min,p->live.axis,4); memcpy(p->max,p->live.axis,4);
}
static inline int update_port(Port *p, unsigned type, const Input *input) {
    if(!type || !input) {
        if(!type || p->type!=type) memset(p,0,sizeof *p);
        p->valid=0; p->type=(uint8_t)type; p->reset_frames=0;
        return 0;
    }
    int fresh=!p->sampled || p->type!=type;
    if(fresh) { memset(p,0,sizeof *p);p->live=*input; clear_history(p); }
    unsigned newpress=(fresh||!p->valid)?input->buttons:(input->buttons&~p->live.buttons);
    p->valid=1;p->sampled=1;p->type=(uint8_t)type;p->live=*input;
    /* Hold Select + Start roughly one second at 60 Hz to reset this port. */
    if((input->buttons&9u)==9u) {
        if(p->reset_frames<60 && ++p->reset_frames==60) clear_history(p);
        if(p->reset_frames==60) return newpress!=0;
    } else p->reset_frames=0;
    p->seen|=input->buttons & 0xffffu;
    for(int i=0;i<4;i++){
        if(input->axis[i]<p->min[i])p->min[i]=input->axis[i];
        if(input->axis[i]>p->max[i])p->max[i]=input->axis[i];
    }
    for(int i=0;i<BUTTON_COUNT;i++) if(input->pressure[i]>p->peak[i])p->peak[i]=input->pressure[i];
    return newpress!=0;
}
static inline unsigned count_seen(uint32_t m) {
    unsigned n=0;for(int i=0;i<BUTTON_COUNT;i++)n+=(m&masks[i])!=0;return n;
}
#endif
