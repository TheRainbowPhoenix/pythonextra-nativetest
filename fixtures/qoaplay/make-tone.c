/* Generated mono sine wave, no external recordings. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <qoa.h>
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    qoa_desc q={0};q.channels=1;q.samplerate=22050;q.samples=44100;
    short *s=malloc(q.samples*sizeof(*s));
    if(!s)return 2;
    for(unsigned i=0;i<q.samples;i++)s[i]=8000*sin(6.283185307179586*440*i/q.samplerate);
    unsigned n=0;void *p=qoa_encode(s,&q,&n);free(s);
    if(!p)return 3;
    FILE *f=fopen(argv[1],"wb");if(!f){free(p);return 4;}
    int rc=fwrite(p,1,n,f)!=n;fclose(f);free(p);return rc;
}
