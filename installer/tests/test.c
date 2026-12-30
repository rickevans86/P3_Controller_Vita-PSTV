#include <assert.h>
#include <stdio.h>
#include "../src/config.h"
static char out[70000],again[70000];
int main(void){
    const char *cfg="*KERNEL\r\nur0:tai/storagemgr.skprx\r\nur0:tai/P3Compat-Debug.skprx\r\n#ur0:tai/P3Compat-old.skprx\r\n*NPXS10015\r\nur0:tai/other.suprx\r\n*KERNEL\r\nux0:tai/P3Compat.skprx";
    int n=transform(cfg,strlen(cfg),out,sizeof out,1);assert(n>0);
    assert(strstr(out,"*KERNEL\r\n" ENTRY "\r\n"));
    assert(strstr(out,"\r\n#ur0:tai/P3Compat-Debug.skprx\r\n"));
    assert(strstr(out,"\r\n#ux0:tai/P3Compat.skprx"));
    assert(strstr(out,"ur0:tai/storagemgr.skprx\r\n"));
    assert(strstr(out,"*NPXS10015\r\nur0:tai/other.suprx\r\n"));
    int m=transform(out,n,again,sizeof again,1);assert(m==n&&!memcmp(out,again,n));
    m=transform(out,n,again,sizeof again,0);assert(m>0&&strstr(again,"#" ENTRY));
    n=transform("*main\nfoo.suprx",15,out,sizeof out,1);assert(n>0&&strstr(out,"\n*KERNEL\n" ENTRY "\n"));
    const char *dup="\xef\xbb\xbf*KERNEL\n" ENTRY "\n*KERNEL\n" ENTRY "\n";
    n=transform(dup,strlen(dup),out,sizeof out,1);assert(n>0&&strstr(out,"\xef\xbb\xbf*KERNEL\n" ENTRY "\n*KERNEL\n#" ENTRY "\n"));
    assert(transform("bad",3,out,sizeof out,1)<0);
    assert(transform("*KERNEL\0",8,out,sizeof out,1)<0);
    assert(transform(cfg,strlen(cfg),out,5,1)<0);
    puts("PASS: insertion, duplicates, older versions, unrelated sections, CRLF, BOM, idempotence, disable, invalid and capacity checks.");
}
