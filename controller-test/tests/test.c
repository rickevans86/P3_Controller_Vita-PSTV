#include <assert.h>
#include <stdlib.h>
#include "../src/ui.h"
int main(void){
    Port p[5]={0};
    Input a={.axis={128,127,128,127}};
    assert(!update_port(&p[1],4,&a));
    assert(p[1].valid && p[1].min[0]==128 && p[1].max[0]==128);
    for(int i=0;i<16;i++){
        a.buttons=masks[i]; a.pressure[i]=i<12?180:0;
        assert(update_port(&p[1],4,&a)); assert(p[1].seen&masks[i]);
        assert(!update_port(&p[1],4,&a));
    }
    assert(count_seen(p[1].seen)==16);
    assert(p[1].peak[6]==180);
    a.axis[0]=0;a.axis[1]=255;a.axis[2]=255;a.axis[3]=0;
    update_port(&p[1],4,&a);
    assert(p[1].min[0]==0&&p[1].max[1]==255&&p[1].max[2]==255&&p[1].min[3]==0);
    a.buttons=9;
    for(int i=0;i<60;i++)update_port(&p[1],4,&a);
    assert(!p[1].seen&&!p[1].peak[6]&&p[1].min[0]==0&&p[1].max[0]==0);
    a.buttons=0;update_port(&p[1],4,&a);
    a.buttons=0x4000;update_port(&p[1],4,&a);
    assert(count_seen(p[1].seen)==1);
    update_port(&p[2],4,&a);assert(p[2].seen==0x4000);
    update_port(&p[2],0,NULL);assert(!p[2].valid&&!p[2].seen);
    update_port(&p[1],4,NULL);assert(!p[1].valid);
    a.buttons=0;update_port(&p[1],4,&a);assert(p[1].seen==0x4000);
    a.buttons=0;update_port(&p[1],8,&a);assert(!p[1].seen&&p[1].type==8);
    puts("PASS: 16 digital masks, repeat suppression, pressure peaks, range tracking, reset, port isolation, disconnect and controller replacement.");
    a=(Input){.axis={128,128,128,128}};
    update_port(&p[1],4,&a);
    for(int i=0;i<10;i++){a.buttons=masks[i];memset(a.pressure,0,sizeof a.pressure);a.pressure[i]=255;update_port(&p[1],4,&a);}
    memset(a.pressure,0,sizeof a.pressure);a.buttons=0x4000|0x100; a.axis[0]=39;a.axis[1]=216;a.axis[2]=232;a.axis[3]=84;a.pressure[6]=255;a.pressure[10]=178;
    update_port(&p[1],4,&a);
    a.buttons=0;update_port(&p[2],4,&a);
    static uint32_t pixels[W*H];render(pixels,p,1,0);
    FILE *fp=fopen("tests/preview.ppm","wb");assert(fp);
    fprintf(fp,"P6\n%d %d\n255\n",W,H);
    for(int i=0;i<W*H;i++){fputc(pixels[i]&255,fp);fputc(pixels[i]>>8&255,fp);fputc(pixels[i]>>16&255,fp);}
    fclose(fp);
    puts("PASS: native UI render with simulated input (not a hardware test).");
}
