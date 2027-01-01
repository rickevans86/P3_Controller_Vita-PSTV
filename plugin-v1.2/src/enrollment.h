#ifndef P3_ENROLLMENT_H
#define P3_ENROLLMENT_H
#include <stdint.h>
#define MAX_PADS 8
#define MAX_CONFIG 2048
/* Stored in HCI wire order. Automatic mode requires explicit opt-in. */
typedef struct { unsigned count, automatic; unsigned char mac[MAX_PADS][6]; } Enrollment;
static inline int hexval(unsigned char c) {
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static inline unsigned find_pad(const Enrollment *e,const unsigned char *mac) {
    for(unsigned d=0;d<e->count;d++){
        unsigned same=1;
        for(unsigned i=0;i<6;i++)same&=mac[i]==e->mac[d][i];
        if(same)return d+1;
    }
    return 0;
}
static inline int blank(unsigned char c){return c==' '||c=='\t'||c=='\r';}
static inline int parse_enrollment(Enrollment *out,const char *s,unsigned n) {
    Enrollment tmp={0};
    if(n>MAX_CONFIG)return -1;
    unsigned i=0,mode_seen=0;
    if(n>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)i=3;
    while(i<n){
        while(i<n&&blank(s[i]))i++;
        if(i==n)break;
        if(s[i]=='\n'){i++;continue;}
        if(s[i]=='#'){while(i<n&&s[i]!='\n'){if(!s[i])return -2;i++;}continue;}
        if(n-i>=5&&s[i]=='m'&&s[i+1]=='o'&&s[i+2]=='d'&&s[i+3]=='e'&&s[i+4]=='='){
            if(mode_seen++)return -2;
            i+=5;
            if(n-i>=4&&s[i]=='a'&&s[i+1]=='u'&&s[i+2]=='t'&&s[i+3]=='o'){
                tmp.automatic=1;i+=4;
            }else if(n-i>=6&&s[i]=='m'&&s[i+1]=='a'&&s[i+2]=='n'&&s[i+3]=='u'&&s[i+4]=='a'&&s[i+5]=='l'){
                tmp.automatic=0;i+=6;
            }else return -2;
            while(i<n&&blank(s[i]))i++;
            if(i<n&&s[i]=='#')while(i<n&&s[i]!='\n'){if(!s[i])return -2;i++;}
            if(i<n&&s[i++]!='\n')return -2;
            continue;
        }
        unsigned char mac[6];unsigned nonzero=0,notff=0;
        for(unsigned j=0;j<6;j++){
            if(i+2>n)return -2;
            int a=hexval(s[i++]),b=hexval(s[i++]);
            if(a<0||b<0)return -2;
            mac[5-j]=(unsigned char)((a<<4)|b);
            nonzero|=mac[5-j];notff|=mac[5-j]^255u;
            if(j<5&&(i==n||s[i++]!=':'))return -2;
        }
        if(!nonzero||!notff)return -2;
        while(i<n&&blank(s[i]))i++;
        if(i<n&&s[i]=='#')while(i<n&&s[i]!='\n'){if(!s[i])return -2;i++;}
        if(i<n&&s[i++]!='\n')return -2;
        if(find_pad(&tmp,mac))continue;
        if(tmp.count==MAX_PADS)return -3;
        for(unsigned j=0;j<6;j++)tmp.mac[tmp.count][j]=mac[j];
        tmp.count++;
    }
    *out=tmp;return 0;
}
/* Session epoch, handle and phase are published together. */
#define HANDLE(s) ((s)&0xfffu)
#define PHASE(s) (((s)>>12)&15u)
#define EPOCH(s) ((s)&0xffff0000u)
static inline uint32_t next_session(uint32_t old,unsigned h) {
    return ((EPOCH(old)+0x10000u)&0xffff0000u)|0x1000u|(h&0xfffu);
}
static inline uint32_t phase_as(uint32_t s,unsigned phase) {
    return (s&0xffff0fffu)|(phase<<12);
}
static inline int session_live(uint32_t s,unsigned h,unsigned phase,uint32_t now,uint32_t start) {
    return HANDLE(s)==h&&PHASE(s)==phase&&(uint32_t)(now-start)<40000000u;
}
#endif
