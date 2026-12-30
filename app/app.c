/* SPDX-License-Identifier: MPL-2.0
 * Adapted from Chimera Vocal app/app.c
 * Copyright (C) 2026 Charles Vestal and Shan-Sherif */
#include "fastmath.h"
#include "ch_wave.h"
#include "ch_speech.h"
/* Sample rate and voice-control interval in samples. */
enum { VM_FS = 44100, VM_CTRL = 64 };
#include "voice_bodies.h"
#include "broadcast.h"
#include "receiver.h"
#include "seek.h"
#ifdef PLAT_HOST
static int tx_override;
#endif
#include "am_call.h"
#include "numbers.h"
#include "program.h"
#include "panel/analog.h"
#include "panel/digital.h"
#include "panel/station.h"
#include "panel/antenna.h"
#include "panel/vna.h"
#include "panel/world.h"
#include "panel/cw.h"
#include "am_morse.h"
enum { IDLE, SPEECH, SONG, TELEGRAM };

#define NSUB (APP_BLOCK / VM_CTRL)
typedef struct {
    ch_shape_t shape;
    ch_glottis_params_t glottis;
    float pressure;
    int changed;
} radio_step;
static ch_tract_t tract PLAT_POOL;
static ch_control_t ctl PLAT_POOL;
static ch_wave_t wave PLAT_POOL;
#include "presenters.h"
static radio_step blocks[2][NSUB] PLAT_POOL;
static float samples[APP_BLOCK] PLAT_POOL;
static unsigned current, speaker, playing_slot, playing_band, lines_left;
static int dual;
enum { RX_LISTEN, RX_ANT, RX_VNA, RX_WORLD, RX_CW };
static unsigned rx_page, listen_panel;
enum { VIEW_NONE, VIEW_ANALOG, VIEW_DIGITAL, VIEW_STATION, VIEW_ANT, VIEW_VNA, VIEW_WORLD, VIEW_CW };
static unsigned displayed, displayed_antenna;
static uint32_t prev_keys, prev_buttons;
#ifdef PLAT_HOST
static float level;
static int dry_style;
#endif
static volatile unsigned active, stopped;
static volatile uint32_t next_ms;
static unsigned gap;
static unsigned cue_sample;

/* Two gently gated notes before the announcement, inside the AM path. */
static float bulletin_cue(void)
{
    unsigned i=cue_sample++;
    unsigned second=i>=VM_FS/4;
    if(second) i-=VM_FS/4;
    unsigned length=second ? VM_FS/5 : VM_FS/7;
    if(i>=length) return 0.f;
    float env=i<441 ? i/441.f : 1.f;
    env*=1.f-(float)i/length;
    float phase=i*(second ? 880.f : 660.f)/VM_FS;
    return .105f*env*fm_sinf(6.2831853f*(phase-(int)phase));
}
static volatile uint32_t control_peak, tract_peak, fallbacks;

static void prepare_block(unsigned index)
{
    for (unsigned i=0; i<NSUB; ++i) {
        radio_step *d = &blocks[index][i];
        d->changed = ch_control_step(&ctl, &tract);
        if (d->changed) ch_tract_shape(&tract, &d->shape);
        d->glottis = ctl.glottis;
        d->pressure = ctl.p_lung;
    }
}

__attribute__((section(".c1_text"))) static void tract_job(uint32_t index)
{
    uint32_t start = PLAT_FAR(plat_ticks24)();
    for (unsigned i=0; i<NSUB; ++i) {
        radio_step *d = &blocks[index][i];
        ch_wave_block(&wave, d->changed ? &d->shape : 0, 4, &d->glottis, d->pressure);
        ch_wave_render(&wave, samples + i*VM_CTRL, VM_CTRL);
    }
    uint32_t elapsed = PLAT_FAR(plat_ticks24)() - start;
    if (elapsed > tract_peak) tract_peak = elapsed;
}

static const uint8_t preset_keys[] = PLAT_WHITE_KEYS;
static uint32_t lit_page, lit_selection, available_buttons, available_keys;

static void receiver_lights(void)
{
    static const uint8_t pages[] = {B_HOME, B_ENV, B_LFO, B_GLO, B_SEQ};
    uint32_t buttons = 1u << pages[rx_page], keys = 0;
    uint32_t choices = (1u << B_OCTDN) | (1u << B_OCTUP), options = 0;
    for (unsigned i=0;i<sizeof pages/sizeof pages[0];i++) choices |= 1u << pages[i];
    if (seek.direction) buttons |= 1u << (seek.direction>0 ? B_OCTUP : B_OCTDN);
    if (rx_page==RX_CW) {
        choices |= 1u << B_REC;
        if (cw_key) buttons |= 1u << B_REC;
    } else if (rx_page==RX_ANT || rx_page==RX_VNA) {
        options = (1u << preset_keys[0]) | (1u << preset_keys[1]);
        keys = 1u << preset_keys[antenna==RX_DONUT];
    } else if (rx_page==RX_LISTEN) {
        for (unsigned i=0;i<station_count[am_band];i++) {
            uint32_t key = 1u << preset_keys[i];
            options |= key;
            if (dial==station_tick(am_band,i)) keys |= key;
        }
    }
    if (buttons==lit_page && keys==lit_selection &&
        choices==available_buttons && options==available_keys) return;
    lit_page=buttons; lit_selection=keys;
    available_buttons=choices; available_keys=options;
    plat_lights(buttons,keys,0,0,2);
    plat_lights_mid(choices & ~buttons,options & ~keys);
#ifdef PLAT_HOST
    if (getenv("RADIO_LIGHTS"))
        fprintf(stderr,"lights %x %x %x %x\n",(unsigned)buttons,(unsigned)keys,
                (unsigned)choices,(unsigned)options);
#endif
}

#ifdef PLAT_WEB
/* The web controls read the actual dial. All tuning still uses panel inputs. */
/* plat_host.c masks device attributes while including app.c. */
#pragma push_macro("__attribute__")
#undef __attribute__
#define WEB_API __attribute__((used,visibility("default")))
static uint32_t web_session_seed;
WEB_API void radio_seed_session(uint32_t seed) { web_session_seed=seed; }
/* Web shortcut, independent of tuning and the current panel. */
WEB_API void radio_toggle_antenna(void)
{
    antenna = antenna == RX_ROD ? RX_DONUT : RX_ROD;
    redraw = 1;
}
WEB_API unsigned radio_state(void)
{
    return (unsigned)dial | (am_band<<12) | (antenna<<13) | (rx_page<<14);
}
WEB_API unsigned radio_count(unsigned band) { return band<2 ? station_count[band] : 0; }
WEB_API const Station *radio_preset(unsigned band,unsigned i)
{
    if(i>=radio_count(band)) return 0;
    return programme(band,i);
}
#undef WEB_API
#pragma pop_macro("__attribute__")
#endif

void app_init(void)
{
    stopped = active = lines_left = 0;
    next_ms = plat_ms();
    radio_seed = 0x564f5841u ^ plat_ticks24();
    playing_band = 0;
    playing_slot = 1;
#ifdef PLAT_HOST
    const char *lang = getenv("RADIO_STYLE");
    if (lang) for (unsigned i=0; i<6; ++i)
        if (!strcmp(lang,styles[i].name)) {
            dry_style=i;
            for(unsigned k=0;k<RX_COUNT;k++)
                if(fm_stations[k].voice==(int)i){ playing_slot=k; break; }
        }
    if(!lang) dry_style=1;
#ifdef PLAT_WEB
    radio_seed ^= web_session_seed;
#else
    radio_seed = 12345;
    if (getenv("RADIO_SEED")) radio_seed = (uint32_t)atoi(getenv("RADIO_SEED"));
#endif
#endif
    if (!radio_seed) radio_seed = 1;
    show_entry = 1;
    show_lines = 0;
    for(unsigned b=0;b<2;b++) for(unsigned k=0;k<RX_COUNT;k++) next_track[b][k]=0;
    rx_init(playing_slot);
    seek_stop();
    contact.kind=contact.complete=contact.heard=contact.previous=contact.since=contact.delay=0;
#ifdef PLAT_HOST
    tx_override=getenv("RADIO_TEST_TX")!=0;
    test_tx_init();
#endif
    analog_init();
    digital_init();
    station_init();
    antenna_init();
    vna_init();
    world_init();
    cw_init();
    listen_panel = VIEW_ANALOG;
    displayed = VIEW_NONE;
    rx_page = RX_LISTEN;
    prev_keys = plat_keys();
    prev_buttons = plat_buttons();
    speaker = pick(2);
    dual = plat_cpu2_set(1) == 0;
}

static void draw_receiver(void)
{
    if (rx_page == RX_LISTEN) {
        if (listen_panel==VIEW_STATION) {
            station_draw();
            displayed=VIEW_STATION;
            redraw=0;
            return;
        }
        if (listen_panel==VIEW_DIGITAL) {
            displayed=VIEW_DIGITAL;
            digital_draw();
            redraw=0;
            return;
        }
        int entering=displayed!=VIEW_ANALOG;
        displayed=VIEW_ANALOG;
        analog_controls(entering);
        meter_tick(entering);
        redraw = 0;
        return;
    }
    if (rx_page==RX_CW) {
        cw_draw();
        displayed=VIEW_CW;
    } else if (rx_page==RX_WORLD) {
        world_draw();
        displayed=VIEW_WORLD;
    } else if (rx_page==RX_VNA) {
        vna_draw();
        displayed=VIEW_VNA;
    } else if(displayed!=VIEW_ANT || displayed_antenna!=antenna) {
        antenna_draw();
        displayed_antenna=antenna;
        displayed=VIEW_ANT;
    }
    redraw = 0;
}
void app_ui_init(void)
{
    lcd_fill(0,0,240,240,C_BLACK);
    draw_receiver();
    lit_page=0;
    receiver_lights();
}
void app_input_only(void)
{
    uint32_t buttons = plat_buttons(), keys = plat_keys();
    uint32_t pressed = buttons & ~prev_buttons, notes = keys & ~prev_keys;
    prev_buttons = buttons;
    prev_keys = keys;
    unsigned previous_page=rx_page;
    uint32_t now=plat_ms();
#ifdef PLAT_HOST
    if(tx_override) test_tx_update(now);
#endif
    if (pressed & (1u<<B_SEQ)) rx_page = RX_CW;
    if (pressed & (1u<<B_ENV)) rx_page = RX_ANT;
    if (pressed & (1u<<B_LFO)) rx_page = RX_VNA;
    if (pressed & (1u<<B_GLO)) rx_page = RX_WORLD;
    if (pressed & (1u<<B_HOME)) {
        if (rx_page==RX_LISTEN)
            listen_panel=listen_panel==VIEW_STATION ? VIEW_ANALOG : listen_panel+1;
        rx_page = RX_LISTEN;
    }
    if(previous_page==RX_CW && rx_page!=RX_CW) cw_reset();
    if(rx_page==RX_CW) cw_input((pressed>>B_REC)&1u,(buttons>>B_REC)&1u,plat_ms());
    /* Only a press begun in CW owns the sidetone. Leaving cancels it. */
    cw_key=rx_page==RX_CW && cw.held;
    if (pressed & ~(1u<<B_REC)) redraw = 1;
    if ((rx_page==RX_ANT || rx_page==RX_VNA) && (notes & 5u)) {
        antenna = (notes & 1u) ? RX_ROD : RX_DONUT;
        redraw = 1;
#ifdef PLAT_HOST
        if (getenv("RADIO_DIAL"))
            fprintf(stderr,"antenna %u %s %d\n",plat_ms(),antenna == RX_ROD ? "ROD" : "DONUT",dial);
#endif
    }
    int d = plat_enc(EN_SELECT), p = plat_enc(EN_PRESET);
    int band_changed=plat_enc(EN_ALGO)%2;
    int manual=d || p || band_changed;
    if (band_changed) {
        saved_tick[am_band] = dial;
        am_band ^= 1;
        tune(saved_tick[am_band]);
    }
    if (rx_page == RX_LISTEN && notes) {
        for(unsigned i=0;i<station_count[am_band];i++)
            if(notes & (1u<<preset_keys[i])) { manual=1; tune(station_tick(am_band,i)); break; }
    }
    if(pressed & (1u<<B_LFO)) vna_tick=dial;
    for(int i=0;i<4;i++) {
        int delta=plat_enc(EN_K1+i);
        if(!delta) continue;
        if(i==3 && rx_page==RX_WORLD){
            world_index=(world_index+delta%W_COUNT+W_COUNT)%W_COUNT;
            redraw=1;
            continue;
        }
        if(i==3 && rx_page==RX_VNA){
            unsigned band=am_band;
            vna_tick=clamp(vna_tick+delta*(band?10:4),band?531:1750,band?1602:2160);
            redraw=1;
            continue;
        }
        knob[i]=clamp(knob[i]+delta,0,i ? 24 : 4);
        if(i==1) noise_reduction=knob[i]*(.85f/24.f);
        if(i==2) {
            int steps=knob[i]-GAIN_REFERENCE;
            /* 2 dB per detent, voltage ratio 10^(dB/20). */
            gain_setting=steps ? fm_exp2f(steps*.33219281f)-1.f : 0.f;
        }
        if(i==3) bandwidth=(knob[i]-12)*(1.f/12.f);
        redraw=1;
    }
    if (d) {
        /* Endless encoder, even if the receiver reaches a band limit. */
        wheel_angle=(wheel_angle+360+(d%30)*12)%360;
        tune(dial+d*select_step[am_band][knob[0]]);
    }
    if (p) {
        int count = (int)station_count[am_band];
        int base=(int)wanted;
        if(base==RX_COUNT){
            base=0;
            while(base<count && station_tick(am_band,base)<dial) ++base;
            if(p>0) --base;
        }
        tune(station_tick(am_band,(base + p%count + count)%count));
    }
    int before=dial;
    if(manual) seek_stop();
    else seek_update(buttons,pressed,now);
    call_update(now);
    if(rx_page==RX_VNA && (manual || before!=dial)) vna_tick=dial;
    receiver_lights();
}
void app_say(const char *a, const char *b) { (void)a; (void)b; }
void app_panic(void) { stopped = 1; }

/* Only the main loop touches the voice while idle. Publish after planning
 * and priming the first block. Reset the control clock for every sentence. */
void app_frame(void)
{
    app_input_only();
    if (redraw) draw_receiver();
    else if (rx_page==RX_LISTEN) {
        if (listen_panel==VIEW_DIGITAL) digital_tick();
        else if (listen_panel==VIEW_ANALOG) meter_tick(0);
    }
    if (!active && (playing_band != am_band || playing_slot != wanted)) {
        playing_band = am_band;
        playing_slot = wanted;
        show_entry = 1;
        show_lines = 0;
        lines_left = 0;
        next_ms = plat_ms();
    }
    if (stopped || active || (int32_t)(plat_ms()-next_ms)<0) return;
    int call=playing_band && playing_slot==RX_COUNT;
    if(call && !contact.heard && strength<.01f) return;
    int voice_id=programme(playing_band,playing_slot)->voice;
#ifdef PLAT_HOST
    if(dry_voice) voice_id=dry_style;
#endif
    /* Reserved music channels keep their carrier and noise floor only. */
    if(voice_id==NO_VOICE) return;
    int program = !call;
#ifdef PLAT_HOST
    if (dry_voice) program = 0;
#endif
    if (program && begin_music(playing_band,playing_slot,voice_id>=0)) {
        lines_left = 0;
        __asm__ volatile("" ::: "memory");
        active = SONG;
        return;
    }
    if(voice_id<0) return;
    if(call && contact.kind==TX_MORSE){
        if(!contact.heard) return;
        telegram_begin(plat_ms());
        gap=0;
        __asm__ volatile("" ::: "memory");
        active=TELEGRAM;
        return;
    }
    int distant=call && contact.kind==TX_DX;
    int numbers=call && contact.kind==TX_NUMBERS;
    int bulletin=call && contact.kind==TX_BULLETIN;
    if(bulletin && (!contact.heard || contact.cursor>=contact.repeats)) return;
    if(distant){
        speaker=0;
        lines_left=1;
    }else if(numbers || bulletin){
        speaker=1;
        lines_left=1;
    }else if (!lines_left) {
        speaker ^= 1;
        lines_left = 1;
    }
    unsigned profile=presenters[playing_band][playing_slot][speaker];
#ifdef PLAT_HOST
    if(dry_voice) profile=BASE;
#endif
    radio_style style=styles[voice_id];
    float pitch=presenter_setup(&hosts[profile],speaker,&style);
    unsigned units=distant ? 0 : bulletin ? 12 : call && !numbers ? (pick(3) ? 7+pick(5) : 3+pick(3)) : 0;
    /* Replay exactly the same notice without rewinding the station RNG. */
    uint32_t saved_seed=radio_seed;
    if(bulletin) radio_seed=contact.message_seed;
    int ok=numbers ? plan_number(&ctl.score,&gap) : plan_line(&style,pitch,units,bulletin,&ctl.score);
    if(bulletin){
        radio_seed=saved_seed;
        cue_sample=0;
        gap=870;
#ifdef PLAT_HOST
        fprintf(stderr,"notice %u %u %u\n",plat_ms(),contact.cursor+1,contact.repeats);
#endif
    }
    if (!ok) {
#ifdef PLAT_HOST
        fprintf(stderr,"invalid plan\n");
        abort();
#endif
        return;
    }
    --lines_left;
    if(distant) gap=180+pick(190);
    else if(!numbers && !bulletin) gap = call ? 480+pick(620) : style.pause_ms + pick(125) + (lines_left ? 0 : 190);
#ifdef PLAT_HOST
    fprintf(stderr,"%u %s %s %d profile=%u\n",plat_ms(),style.name,CH_BODIES[speaker].name,ctl.score.n,profile);
#endif
    current = 0;
#ifdef PLAT_HOST
    level = 0;
#endif
    prepare_block(0);
    __asm__ volatile("" ::: "memory");
    active = SPEECH;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    if (stopped) {
        for (unsigned i=0; i<2*n; ++i) lr[i] = 0;
        return;
    }
    int playing = active;
    if (playing == SPEECH) {
        int running = dual && plat_cpu2_on() && plat_cpu2_run(tract_job,current);
        uint32_t start = plat_ticks24();
        prepare_block(current^1);
        uint32_t elapsed = plat_ticks24()-start;
        if (elapsed > control_peak) control_peak = elapsed;
        if (!running || plat_cpu2_wait()!=0) {
            ++fallbacks;
            PLAT_FAR(tract_job)(current);
        }
        current ^= 1;
    }
    float same = playing_band == am_band && playing_slot == wanted ? 1.f : 0.f;
    int bulletin=playing==SPEECH && playing_band && playing_slot==RX_COUNT && contact.kind==TX_BULLETIN;
    float target = strength;
    if(am_band && wanted==RX_COUNT && contact.kind==TX_DX) target*=dx.level;
    if(same && playing_band && playing_slot==RX_COUNT && contact.kind==TX_CALL)
        target *= playing==SPEECH ? (speaker ? .89f : 1.f) : .25f;
    float gain = master_q12 * (RX_FULL_GAIN / 4096.f);
    float peak = 0, absolute_sum = 0;
    for (unsigned i=0; i<n; ++i) {
        float v = playing == TELEGRAM ? telegram_sample() : playing == SONG ? show_audio() : playing == SPEECH ? presenter_sample(samples[i]) : 0.f;
        if(bulletin && cue_sample<VM_FS/2) v+=bulletin_cue();
        if (fm_fabsf(v)>peak) peak = fm_fabsf(v);
        float received = rx_sample(v, target, same);
        absolute_sum += fm_fabsf(received * RX_FULL_GAIN);
        rx.master += .004f*(gain-rx.master);
        float x = cw_mix(received)*rx.master;
#ifdef PLAT_HOST
        level += (gain-level)*.004f;
        if (dry_voice) x = v*level;
        if (!(x >= -8388607.f && x <= 8388607.f)) abort();
#endif
        if (x > 8388607.f) x = 8388607.f;
        if (x < -8388607.f) x = -8388607.f;

        lr[2*i] = lr[2*i+1] = (int32_t)x;

    }
    /* Publish the receiver's pre-hiss, pre-master programme envelope once per block. */
    spectrum_level=rx.syllable*same;
    if(n) update_reception_meter(absolute_sum/(8388608.f*n));
    int finished = playing == TELEGRAM ? telegram.index>=telegram.count :
                   playing == SONG ? show_player.frame >= show_end :
                   playing == SPEECH && !ctl.score.n && ctl.gate < .0001f && peak < 32.f/RX_FULL_GAIN;
    if (playing && ((!same && rx.gain < .001f) || finished)) {
        if(same && playing==SPEECH && playing_band && playing_slot==RX_COUNT && contact.kind==TX_CALL) rx.tail=.13f;
        if(same && playing==TELEGRAM && finished) contact.complete=1;
        if(same && bulletin && finished && ++contact.cursor>=contact.repeats) contact.complete=1;
        next_ms = plat_ms() + (playing == SONG ? 30u : gap);
        __asm__ volatile("" ::: "memory");
        active = 0;
    }
}










