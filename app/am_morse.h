/* SPDX-License-Identifier: MPL-2.0
 * Short / long / short groups of random letters. Share only the read-only
 * tone table and alphabet with the REC key. Timing is in audio samples. */
enum { TELEGRAM_UNIT=VM_FS*8/100, TELEGRAM_EDGE=VM_FS/200 };
static struct {
    unsigned frame, index, count;
    unsigned char mark[36], rest[36]; /* nine letters, at most four marks each */
} telegram;

static void telegram_begin(uint32_t now)
{
    if(!contact.cursor){
        unsigned units=3;
        telegram.count=0;
        for(int i=0;i<9;i++){
            unsigned node=2+pick(30);
            while(cw_letters[node]==' ') --node;
            unsigned mask=1;
            while((mask<<1)<=node) mask<<=1;
            for(mask>>=1;mask;mask>>=1){
                unsigned k=telegram.count++;
                telegram.mark[k]=(node&mask)?3:1;
                telegram.rest[k]=mask>1 ? 1 : (i==1 || i==6) ? 7 : i==8 ? 0 : 3;
                units+=telegram.mark[k]+telegram.rest[k];
            }
        }
        contact.morse_start=now;
        contact.morse_ms=units*80;
        contact.cursor=1;
#ifdef PLAT_HOST
        fprintf(stderr,"telegram %u %u ",now,contact.morse_ms);
        for(unsigned k=0;k<telegram.count;k++){
            fputc(telegram.mark[k]==1?'.':'-',stderr);
            if(telegram.rest[k]>=3) fputs(telegram.rest[k]==7?" / ":" ",stderr);
        }
        fputc('\n',stderr);
#endif
    }
    telegram.index=0;
    telegram.frame=(now-contact.morse_start)*VM_FS/1000;
}

static inline float telegram_sample(void)
{
    unsigned t=telegram.frame++;
    if(t<3*TELEGRAM_UNIT) return 0.f;
    t-=3*TELEGRAM_UNIT;
    while(telegram.index<telegram.count){
        unsigned k=telegram.index;
        unsigned on=telegram.mark[k]*TELEGRAM_UNIT;
        unsigned span=on+telegram.rest[k]*TELEGRAM_UNIT;
        if(t<span){
            if(t>=on) return 0.f;
            unsigned edge=t<on-t?t:on-t;
            float env=edge<TELEGRAM_EDGE?(float)edge/TELEGRAM_EDGE:1.f;
            return cw_wave[t%70]*env;
        }
        telegram.frame-=span;
        t-=span;
        telegram.index++;
    }
    return 0.f;
}
