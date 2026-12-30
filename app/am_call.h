/* SPDX-License-Identifier: MPL-2.0
 * One temporary AM contact. Keep a heard contact until another programme is tuned.
 * Calls and numbers share this policy. Finite bulletins (3-4 repeats) and Morse
 * (one message) should end on programme completion instead. */
enum { TX_CALL, TX_NUMBERS, TX_BULLETIN, TX_MORSE, TX_DX };
static struct {
    int heard, previous;
    volatile unsigned kind, complete;
    unsigned repeats;
    uint32_t message_seed, morse_start, morse_ms;
    volatile unsigned cursor;
    unsigned digits[5];
    uint32_t since, delay;
} contact;

/* Keep the seek carrier stable. Only the received audio and displayed
 * spectrum follow propagation. The announcer keeps speaking during nulls. */
static struct {
    uint32_t rng, since, span, last;
    float from, to;
    volatile float level;
    unsigned stage;
} dx;

static unsigned dx_pick(unsigned n)
{
    dx.rng=1664525u*dx.rng+1013904223u;
    return (dx.rng>>8)%n;
}

static void dx_update(uint32_t now)
{
    if(now-dx.last<16) return;
    dx.last=now;
    if(now-dx.since>=dx.span){
        dx.since=now;
        dx.from=dx.to;
        /* Unequal rises, partial recoveries and occasional deep fades. */
        if(dx.stage==0 || dx.stage==2){
            dx.to=(dx.stage==0 ? .78f : .58f)+.01f*dx_pick(22);
            dx.span=1500+dx_pick(2200);
        }else{
            dx.to=dx.stage==1 ? .008f : .07f+.01f*dx_pick(24);
            dx.span=1000+dx_pick(2400);
        }
        dx.stage=(dx.stage+1)%4;
    }
    float t=(float)(now-dx.since)/dx.span;
    dx.level=dx.from+(dx.to-dx.from)*t*t*(3.f-2.f*t);
#ifdef PLAT_HOST
    if(getenv("RADIO_DX")) fprintf(stderr,"dx %u %.4f\n",now,(double)dx.level);
#endif
}

static int call_clear(int tick,int other)
{
    return tick-other>=45 || other-tick>=45;
}

static void call_update(uint32_t now)
{
#ifdef PLAT_HOST
    if(tx_override) return;
#endif
    if(transient.active){
        if(contact.kind==TX_DX) dx_update(now);
        /* A started telegram runs to its end even across an empty channel. */
        if(contact.kind==TX_MORSE && contact.cursor &&
           now-contact.morse_start>=contact.morse_ms) contact.complete=1;
        if(!contact.complete){
            /* Crossing empty spectrum, including a seek in progress, does
             * not end the conversation. A held seek counts once it rests. */
            if(seeking() || antenna!=(am_band ? RX_DONUT : RX_ROD)) return;
            if(wanted==RX_COUNT){
                if(am_band && strength>=.35f) contact.heard=1;
                return;
            }
            /* Same lock threshold as seek_start. Ignore silent presets. */
            if(!contact.heard || strength<.5f ||
               programme(am_band,wanted)->voice==NO_VOICE) return;
        }
        contact.complete=0;
        contact.heard=transient.active=0;
        contact.previous=transient.station.tick;
        contact.since=now;
        contact.delay=8000+pick(12001);
#ifdef PLAT_HOST
        if(getenv("RADIO_DIAL")) fprintf(stderr,"depart %u %d\n",now,contact.previous);
#endif
        if(am_band && wanted==RX_COUNT) tune(dial);
        redraw=1;
        return;
    }
    if(!am_band || now-contact.since<contact.delay) return;
    /* Search the 9 kHz raster, leaving space around presets and the dial. */
    int start=pick(116);
    for(int i=0;i<116;i++){
        int tick=9*(61+(start+i)%116);
        if(!call_clear(tick,contact.previous) || !call_clear(tick,dial)) continue;
        unsigned k=0;
        while(k<station_count[1] && call_clear(tick,am_stations[k].tick)) ++k;
        if(k<station_count[1]) continue;
        unsigned languages=sizeof styles/sizeof styles[0];
        unsigned draw=pick(6*languages);
        /* Five approximately equal categories. Use high bits for the two
         * special carriers and the existing language draw for the rest. */
        unsigned bucket=radio_seed/(UINT32_MAX/5u);
        unsigned choice=draw%(2*languages);
        contact.kind=bucket==0 ? TX_MORSE : bucket==1 ? TX_DX :
                     draw>=4*languages ? TX_BULLETIN :
                     choice<languages ? TX_NUMBERS : TX_CALL;
        contact.cursor=0;
        if(contact.kind==TX_DX){
            transient.station=(Station){tick,(int)(choice%languages),"DISTANT"};
            dx.rng=radio_seed;
            dx.last=dx.since=now;
            dx.span=dx.stage=0;
            dx.to=dx.level=.02f;
        }else if(contact.kind==TX_MORSE){
            transient.station=(Station){tick,0,"MORSE"};
        }else if(contact.kind==TX_BULLETIN){
            contact.repeats=3+pick(2);
            contact.message_seed=radio_seed;
            transient.station=(Station){tick,(int)(choice%languages),"BULLETIN"};
        }else if(contact.kind==TX_NUMBERS) transient.station=(Station){tick,0,"NUMBERS"};
        else transient.station=(Station){tick,(int)(choice-languages),"RADIO CALL"};
        transient.band=1;
        transient.power=contact.kind==TX_DX ? .70f : .85f+.01f*pick(14);
        transient.active=redraw=1;
#ifdef PLAT_HOST
        static const char *const labels[]={"call","numbers","bulletin","morse","distant"};
        if(getenv("RADIO_DIAL")) fprintf(stderr,"%s %u %d %s\n",labels[contact.kind],
            now,tick,contact.kind==TX_MORSE?"CW":styles[transient.station.voice].name);
#endif
        break;
    }
}
