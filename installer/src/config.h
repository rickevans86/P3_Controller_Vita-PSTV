#ifndef CONFIG_H
#define CONFIG_H
#include <stddef.h>
#include <string.h>
#include <ctype.h>
#define ENTRY "ur0:tai/P3Compat-v1.1.skprx"
#define MAX_CFG 65536
/* Preserve every unrelated byte, including CRLF and comments. */
static int ieq(const char *s,size_t n,const char *v) {
    if(n!=strlen(v))return 0;
    for(size_t i=0;i<n;i++)if(tolower((unsigned char)s[i])!=tolower((unsigned char)v[i]))return 0;
    return 1;
}
static int prefix(const char *s,size_t n,const char *v) {
    size_t k=strlen(v);return n>=k&&ieq(s,k,v);
}
static int is_p3(const char *s,size_t n) {
    if(!prefix(s,n,"ur0:tai/")&&!prefix(s,n,"ux0:tai/")&&!prefix(s,n,"ur0:/tai/")&&!prefix(s,n,"ux0:/tai/"))return 0;
    const char *p=strrchr(s,'/'); /* caller passes NUL-terminated line copy */
    if(!p)return 0;
    size_t k=(size_t)(p+1-s);if(k>=n)return 0;
    return prefix(s+k,n-k,"P3Compat")&&n-k>=13&&ieq(s+n-6,6,".skprx");
}
static int add(char *out,size_t cap,size_t *used,const char *p,size_t n) {
    if(*used>=cap||n>=cap-*used)return -1;
    memcpy(out+*used,p,n);*used+=n;out[*used]=0;return 0;
}
static int transform(const char *in,size_t len,char *out,size_t cap,int install) {
    if(!len||len>MAX_CFG||!cap)return -1;
    for(size_t i=0;i<len;i++)if((unsigned char)in[i]<32&&in[i]!='\n'&&in[i]!='\r'&&in[i]!='\t')return -1;
    size_t start=0,used=0;int found=0,kernel=0,sections=0,canonical=0;
    const char *nl="\n";size_t nls=1;
    for(size_t i=0;i+1<len;i++)if(in[i]=='\r'&&in[i+1]=='\n'){nl="\r\n";nls=2;break;}
    /* first pass: detect section / canonical entry */
    if(len>=3&&!memcmp(in,"\xef\xbb\xbf",3))start=3;
    for(size_t p=start;p<len;) {
        size_t e=p;while(e<len&&in[e]!='\n')e++;
        size_t a=p,b=e;while(a<b&&(in[a]==' '||in[a]=='\t'))a++;
        while(b>a&&(in[b-1]=='\r'||in[b-1]==' '||in[b-1]=='\t'))b--;
        if(a<b&&in[a]=='*'){sections++;kernel=ieq(in+a,b-a,"*KERNEL");}
        else if(kernel&&ieq(in+a,b-a,ENTRY))canonical=1;
        p=e+(e<len);
    }
    if(!sections)return -1;
    kernel=0;out[0]=0;
    if(start&&add(out,cap,&used,in,start))return -1;
    for(size_t p=start;p<len;) {
        size_t e=p;while(e<len&&in[e]!='\n')e++;
        size_t end=e+(e<len),a=p,b=e;
        while(a<b&&(in[a]==' '||in[a]=='\t'))a++;
        while(b>a&&(in[b-1]=='\r'||in[b-1]==' '||in[b-1]=='\t'))b--;
        if(a<b&&in[a]=='*') {
            kernel=ieq(in+a,b-a,"*KERNEL");
            if(add(out,cap,&used,in+p,end-p))return -1;
            if(kernel&&install&&!canonical&&!found){
                if(e==len&&add(out,cap,&used,nl,nls))return -1;
                if(add(out,cap,&used,ENTRY,strlen(ENTRY))||add(out,cap,&used,nl,nls))return -1;
                found=1;
            }
        } else {
            int match=0,exact=0;
            if(kernel&&b>a&&in[a]!='#'){
                char line[512];size_t n=b-a;
                if(n<sizeof line){memcpy(line,in+a,n);line[n]=0;match=is_p3(line,n);exact=ieq(line,n,ENTRY);}
            }
            if(match&&install&&exact&&!found){found=1;}
            else if(match&&add(out,cap,&used,"#",1))return -1;
            if(add(out,cap,&used,in+p,end-p))return -1;
        }
        p=end;
    }
    if(install&&!found){
        if(used&&out[used-1]!='\n'&&add(out,cap,&used,nl,nls))return -1;
        if(add(out,cap,&used,"*KERNEL",7)||add(out,cap,&used,nl,nls)||add(out,cap,&used,ENTRY,strlen(ENTRY))||add(out,cap,&used,nl,nls))return -1;
    }
    return (int)used;
}
#endif
