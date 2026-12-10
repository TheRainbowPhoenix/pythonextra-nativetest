/* Native fixture: the original QOA codec and tc.S are linked unchanged.
 * This intentionally does not emulate or replace QOAPlay's audio output. */
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <qoa.h>
#include <tc.h>

static void logtext(const char *s)
{
    volatile uint8_t *tx=(volatile uint8_t *)0xa441000c;
    for (;*s;s++) *tx=(uint8_t)*s;
}
int main(void)
{
    FILE *f=fopen("/tone.qoa","rb");
    if(!f)return 1;
    if(fseek(f,0,SEEK_END)){fclose(f);return 2;}
    long n=ftell(f);
    if(n<=0 || n>1048576){fclose(f);return 3;}
    rewind(f);
    unsigned char *b=malloc(n);
    if(!b){fclose(f);return 4;}
    if(fread(b,1,n,f)!=(size_t)n){fclose(f);free(b);return 5;}
    fclose(f);
    qoa_desc desc={0};
    short *pcm=qoa_decode(b,n,&desc);
    free(b);
    if(!pcm || desc.channels!=1 || desc.samplerate!=22050 || desc.samples!=44100){
        free(pcm);return 6;
    }
    logtext("QOA: decoded 44100 mono samples\n");
    dclear(C_WHITE);
    dprint(5,5,C_BLACK,"QOA: %u samples",desc.samples);
    dtext(5,25,C_BLACK,"1: TcPredictive");
    dtext(5,45,C_BLACK,"2: SigmaDelta");
    dtext(5,65,C_BLACK,"3: SigmaDelta2");
    dupdate();
    int key;
    do { key=getkey().key; }while(key!=KEY_1 && key!=KEY_2 && key!=KEY_3);
    int16_t k[2]={0x6000,0x1800};
    uint16_t sample=(uint16_t)((int32_t)pcm[100]+32768);
    free(pcm);
    uint32_t dsr=(key==KEY_1)?0xb0a:0x302;
    __asm__ volatile("clrdmxy\n\tlds %0,dsr"::"r"(dsr):"memory");
    uint32_t result;
    if(key==KEY_1){
        tc_predictive_state_entry_t state[2]={0x2000,0};
        logtext("QOA: enter TcPredictive\n");
        result=TcPredictive(state,k,sample);
    }else if(key==KEY_2){
        sigma_delta_state_entry_t state[2]={{0x20000000,0},{0,0}};
        logtext("QOA: enter SigmaDelta\n");
        result=SigmaDelta(state,k,sample);
    }else{
        sigma_delta2_state_entry_t state[2]={{0x20000000,0,0},{0,0,0}};
        logtext("QOA: enter SigmaDelta2\n");
        result=SigmaDelta2(state,k,sample);
    }
    char msg[64];
    snprintf(msg,sizeof msg,"QOA: DSP returned %08lx\n",(unsigned long)result);
    logtext(msg);
    dprint(5,90,C_BLACK,"DSP result: %08lx",(unsigned long)result);
    dupdate();
    return 0;
}
