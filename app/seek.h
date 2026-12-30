/* SPDX-License-Identifier: MPL-2.0
 * Nonblocking OCTAVE seek. Display frames may skip ticks, detection never does. */
enum { SEEK_FRAME_MS=32, SEEK_LISTEN_MS=1800 };
static struct {
    int direction, resting, origin, skip, left;
    uint32_t since;
} seek;

static void seek_stop(void)
{
    seek.direction=seek.resting=0;
}

static void seek_start(int direction,uint32_t now)
{
    seek.direction=direction;
    seek.resting=0;
    seek.origin=dial;
    seek.left=band_high()-band_low()+1;
    seek.skip=strength>=.5f ? station_tick(am_band,wanted) : -1;
    seek.since=now;
}

static int seek_signal(int tick)
{
    if(tick==seek.skip || antenna!=(am_band?RX_DONUT:RX_ROD)) return 0;
    for(unsigned k=0;k<signal_count(am_band);k++){
        unsigned slot=signal_slot(am_band,k);
        if(station_tick(am_band,slot)!=tick) continue;
        /* Match RF at carrier centre, never the instantaneous audio level.
         * Empty music slots are still directly selectable with PRESET. */
        return programme(am_band,slot)->voice!=NO_VOICE && signal_power(slot)>=.35f;
    }
    return 0;
}

static void seek_update(uint32_t buttons,uint32_t pressed,uint32_t now)
{
    const uint32_t up=1u<<B_OCTUP,down=1u<<B_OCTDN;
    if(pressed&(up|down)){
        if(seek.direction || (buttons&(up|down))==(up|down)) seek_stop();
        else seek_start(pressed&up?1:-1,now);
        return;
    }
    if(!seek.direction) return;
    int held=(buttons&(seek.direction>0?up:down))!=0;
    if(seek.resting){
        if(!held) seek_stop();
        else if(now-seek.since>=SEEK_LISTEN_MS || !seek_signal(dial)){
            seek_start(seek.direction,now);
            redraw=1;
        }
        return;
    }
    uint32_t frames=(now-seek.since)/SEEK_FRAME_MS;
    if(!frames) return;
    if(frames>4) frames=4;
    seek.since+=frames*SEEK_FRAME_MS;
    int tick=dial;
    for(unsigned step=0;step<frames*(am_band?6u:2u);step++){
        tick+=seek.direction;
        if(tick>band_high()) tick=band_low();
        if(tick<band_low()) tick=band_high();
        if(!--seek.left){
            tick=seek.origin;
            seek_stop();
            break;
        }
        if(seek_signal(tick)){
            if(held){
                seek.resting=1;
                seek.since=now;
            }else seek_stop();
            break;
        }
    }
    tune(tick);
}

static int seeking(void) { return seek.direction && !seek.resting; }

#ifdef PLAT_HOST
/* Inject a live carrier for integration tests without adding it to PRESET.
 * RADIO_TEST_TX = band center_tick start_ms end_ms power_percent. */
static uint32_t tx_begin,tx_end;
static void test_tx_init(void)
{
    unsigned band,begin,end,power;
    int tick;
    tx_begin=tx_end=0;
    const char *spec=getenv("RADIO_TEST_TX");
    if(!spec || sscanf(spec,"%u %d %u %u %u",&band,&tick,&begin,&end,&power)!=5
       || band>1 || power>100 || !power || begin>=end) return;
    transient.station=(Station){tick,0,"ON AIR"};
    transient.band=band;
    transient.power=power*.01f;
    tx_begin=begin;
    tx_end=end;
}
static void test_tx_update(uint32_t now)
{
    int on=now>=tx_begin && now<tx_end;
    if(transient.active==on) return;
    transient.active=on;
    if(transient.band==am_band) tune(dial);
}
#endif
