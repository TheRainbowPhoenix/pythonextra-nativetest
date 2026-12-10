#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(void)
{
    FILE *f=fopen("/hello.txt","rb");
    char buf[16]={0};
    if(!f)return 1;
    size_t n=fread(buf,1,5,f);
    fclose(f);
    if(n!=5 || memcmp(buf,"HELLO",5))return 2;
    char *p=malloc(128);
    if(!p)return 3;
    memset(p,0x5a,128);
    char *q=realloc(p,16);
    if(!q){free(p);return 4;}
    for(int i=0;i<16;i++)if(q[i]!=0x5a)return 5;
    free(q);
    dclear(C_WHITE);
    drect(0,0,DWIDTH/2-1,DHEIGHT-1,C_RED);
    drect(DWIDTH/2,0,DWIDTH-1,DHEIGHT-1,C_BLUE);
    dtext(8,8,C_WHITE,"HH3 smoke: file + heap OK");
    dupdate();
    while(getkey().key!=KEY_EXE){}
    return 0;
}
