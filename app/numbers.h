/* SPDX-License-Identifier: MPL-2.0
 * One voice, one digit per beat. Read each five-digit group twice. */
static int plan_number(ch_score_t *score,unsigned *pause_ms)
{
    static const char *const digits[]={
        "Z IH1 R OW0","W AH1 N","T UW1","TH R IY1","F AO1 R",
        "F AY1 V","S IH1 K S","S EH1 V AH0 N","EY1 T","N AY1 N"
    };
    unsigned pos=contact.cursor;
    if(!pos) for(unsigned i=0;i<5;i++) contact.digits[i]=pick(10);
    unsigned digit=contact.digits[pos%5];
    ch_speech_body(1);
    static ch_seg_t seg[6];
    int n=ch_arpabet(digits[digit],seg,6);
    if(n<=0) return 0;
    seg[n-1].word_end=1;
    ch_plan_opts_t opt;
    ch_plan_defaults(&opt);
    opt.t0=.025f;
    opt.intonation=CH_INTON_FLAT;
    opt.f0=pos%5==4 ? 177.f : 189.f;
    opt.accent=.025f;
    opt.rate=.90f;
    ch_plan_t plan={0};
    plan.g=score->g;
    plan.cap=CH_SCORE_CAP;
    ch_plan_utterance(seg,n,&opt,&plan);
    if(!plan.n || plan.dropped) return 0;
    score->n=plan.n;
    score->end=plan.end;
    unsigned duration=(unsigned)(plan.end*1000.f);
    *pause_ms=(duration<670 ? 720-duration : 50)
              +(pos==4 ? 740 : pos==9 ? 1460 : 0);
#ifdef PLAT_HOST
    fprintf(stderr,"digit %u %u %u\n",plat_ms(),pos,digit);
#endif
    contact.cursor=(pos+1)%10;
    return 1;
}
