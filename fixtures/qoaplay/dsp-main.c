/* Native fixture: QOAPlay's original qoa.c and tc.S, not a C DSP fallback.
 * Convert the complete decoded tone with the actual assembly feeder sequence
 * and every original kernel. Export the raw 32-bit output words for a host
 * numerical oracle. No SCIF, DMA or physical audio is claimed. */
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <qoa.h>
#include <tc.h>

#define NUM_SAMPLES 44100
#define NUM_WORDS (NUM_SAMPLES * 2)
volatile uint32_t *dsp_words;
volatile uint16_t *dsp_tray;
volatile int16_t *decoded_samples;
volatile uint32_t dsp_final_state[3];
volatile uint32_t dsp_done;

static void logtext(const char *s)
{
    volatile uint8_t *tx=(volatile uint8_t *)0xa441000c;
    for (;*s;s++) *tx=(uint8_t)*s;
}

/* Same SH4AL-DSP volume/sign conversion instructions as QOAPlay's Feed().
 * Reload the two constants per call so they cannot be clobbered by a kernel. */
static uint16_t feed_one(int16_t sample)
{
    static const uint16_t sign_flip=0x8000;
    static const int16_t volume=0x6000;
    uint16_t result;
    register const uint16_t *flip_ptr __asm__("r2")=&sign_flip;
    __asm__ volatile("MOVS.W @%0, X0"::"r"(flip_ptr):"memory");
    register const int16_t *vol_ptr __asm__("r2")=&volume;
    __asm__ volatile("MOVS.W @%0, Y1"::"r"(vol_ptr):"memory");
    register const int16_t *src __asm__("r2")=&sample;
    register uint16_t *dst __asm__("r3")=&result;
    __asm__ volatile("MOVS.W @%0, X1\n\tPMULS X1, Y1, M1\n\tPXOR X0, M1, M1\n\tMOVS.W M1, @%1"::"r"(src),"r"(dst):"memory","cc");
    return result;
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
    if(!pcm || desc.channels!=1 || desc.samplerate!=22050 || desc.samples!=NUM_SAMPLES){
        free(pcm);return 6;
    }
    dsp_words=malloc(NUM_WORDS*sizeof(*dsp_words));
    dsp_tray=malloc(NUM_SAMPLES*sizeof(*dsp_tray));
    decoded_samples=malloc(NUM_SAMPLES*sizeof(*decoded_samples));
    if(!dsp_words || !dsp_tray || !decoded_samples)return 7;
    /* Retain capture buffers until QMP retrieves them after return. */
    for(unsigned i=0;i<NUM_SAMPLES;i++)decoded_samples[i]=pcm[i];
    logtext("QOA: decoded 44100 mono samples\n");
    dclear(C_WHITE);
    dprint(5,5,C_BLACK,"QOA: %u samples",desc.samples);
    dtext(5,25,C_BLACK,"1: TcPredictive");
    dtext(5,45,C_BLACK,"2: SigmaDelta");
    dtext(5,65,C_BLACK,"3: SigmaDelta2");
    dupdate();
    int key;
    do { key=getkey().key; }while(key!=KEY_1 && key!=KEY_2 && key!=KEY_3);
    int16_t k[2]={29858,2910}; /* PCMInit coefficients at 22050 Hz, 2x, 38100 ns */
    uint32_t dsr=(key==KEY_1)?0xb0a:0x302;
    __asm__ volatile("clrdmxy\n\tlds %0,dsr"::"r"(dsr):"memory");
    logtext("QOA: convert PCM volume/sign\n");
    for(unsigned i=0;i<NUM_SAMPLES;i++)dsp_tray[i]=feed_one(pcm[i]);
    free(pcm);
    /* Feed changes DSR status but not its selection fields. Initialize the
     * kernel run explicitly to make the experiment reproducible. */
    __asm__ volatile("lds %0,dsr"::"r"(dsr):"memory");
    tc_predictive_state_entry_t t[2]={0x2000,0};
    sigma_delta_state_entry_t s[2]={{0x20000000,0},{0,0}};
    sigma_delta2_state_entry_t s2[2]={{0x20000000,0,0},{0,0,0}};
    logtext(key==KEY_1?"QOA: enter TcPredictive\n":key==KEY_2?"QOA: enter SigmaDelta\n":"QOA: enter SigmaDelta2\n");
    for(unsigned i=0;i<NUM_WORDS;i++){
        uint16_t sample=dsp_tray[i/2];
        uint32_t v;
        if(key==KEY_1){v=TcPredictive(t,k,sample);t[0]=t[1];}
        else if(key==KEY_2){v=SigmaDelta(s,k,sample);s[0]=s[1];}
        else {v=SigmaDelta2(s2,k,sample);s2[0]=s2[1];}
        dsp_words[i]=v;
    }
    if(key==KEY_1)dsp_final_state[0]=(int32_t)t[0];
    else if(key==KEY_2){dsp_final_state[0]=s[0].current;dsp_final_state[1]=s[0].error_accumulator;}
    else {dsp_final_state[0]=s2[0].current;dsp_final_state[1]=s2[0].error_accumulator;dsp_final_state[2]=s2[0].second_accumulator;}
    dsp_done=0x44535021;
    char msg[80];
    snprintf(msg,sizeof msg,"QOA: DSP returned %u words, first=%08lx last=%08lx\n",NUM_WORDS,(unsigned long)dsp_words[0],(unsigned long)dsp_words[NUM_WORDS-1]);
    logtext(msg);
    dclear(C_WHITE);
    dtext(5,5,C_BLACK,"QOAPlay native DSP");
    dtext(5,25,C_BLACK,key==KEY_1?"TcPredictive":key==KEY_2?"SigmaDelta":"SigmaDelta2");
    dtext(5,45,C_BLACK,"44100 decoded samples");
    dtext(5,65,C_BLACK,"88200 DSP output words");
    dprint(5,85,C_BLACK,"First: %08lx",(unsigned long)dsp_words[0]);
    dprint(5,105,C_BLACK,"Last:  %08lx",(unsigned long)dsp_words[NUM_WORDS-1]);
    /* Plot bit-density for the first 10 ms. Real computed words, not
     * a mock audio visualisation. */
    drect(0,160,319,400,C_LIGHT);
    for(int x=0;x<320;x++){
        unsigned ones=__builtin_popcount(dsp_words[x]);
        dline(x,400,x,400-(int)ones*7,C_BLUE);
    }
    dtext(5,425,C_BLACK,"First 320 bit-density words");
    dupdate();
    return 0;
}
