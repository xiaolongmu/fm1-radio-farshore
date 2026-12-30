/* SPDX-License-Identifier: MPL-2.0
 * 44.1 kHz, six oscillators, no allocation or libm in the sample loop. */
#pragma once
#include <stdint.h>
#ifndef MUSIC_BASS_SCALE
#define MUSIC_BASS_SCALE 1.f
#endif
#ifndef MUSIC_ROOM_RETURN
#define MUSIC_ROOM_RETURN .23f
#endif
typedef struct {
    uint32_t start, step;
    uint16_t ms;
    uint8_t part, velocity;
} MusicNote;
typedef struct {
    uint32_t phase, step, age, gate;
    float amp, gain;
} MusicVoice;
typedef struct {
    const MusicNote *events;
    uint32_t count, pos, frame, vibrato;
    MusicVoice voice[6]; /* alternating flute, three pad notes, bass */
    unsigned lead, pad;
    float table[1025], damp[4];
    int16_t delay[8022];
    unsigned tap[6];
} Music;

static void music_init(Music *s,const MusicNote *notes,unsigned count)
{
    *s=(Music){0};
    s->events=notes;
    s->count=count;
    for (int i=0;i<=1024;i++) s->table[i]=fm_sinf(.00613592315f*i);
}

static inline float osc_read(const Music *s,uint32_t p)
{
    unsigned i=p>>22;
    float f=(p&4194303u)*(1.f/4194304.f);
    return s->table[i]+f*(s->table[i+1]-s->table[i]);
}

static void music_trigger(Music *s,const MusicNote *n)
{
    unsigned id=n->part==0 ? (s->lead++ & 1) : n->part==1 ? 2+(s->pad++%3) : 5;
    MusicVoice *v=&s->voice[id];
    v->age=s->frame-n->start;
    v->gate=(n->ms*441u)/10;
    v->step=n->step;
    v->gain=n->velocity*(id<2 ? .00137f : id==5 ? .00104f*MUSIC_BASS_SCALE : .00048f);
    if (id<2) v->phase=0;
#ifdef MUSIC_BOX
    if (id<2) {
        /* Compensate for the lower average level of a decaying note. */
        v->gain*=1.42f;
        v->amp=v->age<176 ? v->gain*v->age/176.f :
               v->gain*fm_exp2f(-.00015693f*(v->age-176));
    }
#endif
}

/* Seek to any frame, retaining notes already sounding, without replaying
 * all the preceding audio. Delay buffers start empty on first tune-in. */
static void music_seek(Music *s,uint32_t frame)
{
    s->frame=frame;
    while(s->pos<s->count && s->events[s->pos].start<frame) {
        const MusicNote *n=&s->events[s->pos++];
        if(frame-n->start<n->ms*441u/10) music_trigger(s,n);
    }
}

static inline float music_room(Music *s,float input)
{
    /* Four damped feedback paths, two allpasses. Delay lengths sum to 8022. */
    static const unsigned len[]={1493,1699,1877,2053,557,343};
    /* Optional four loop gains calculated offline from desired low-band RT60. */
#ifndef MUSIC_FEEDBACK
#define MUSIC_FEEDBACK .904f,.894f,.882f,.87f
#endif
    static const float feedback[]={MUSIC_FEEDBACK};
    unsigned base=0;
    float sum=0;
    for(unsigned k=0;k<6;k++) {
        unsigned i=base+s->tap[k];
        float old=s->delay[i]*(1.f/32768.f), next;
        if(k<4) {
            s->damp[k]+=.56f*(old-s->damp[k]);
            next=.22f*input+feedback[k]*s->damp[k];
            sum+=old;
        } else {
            float y=old-.59f*sum;
            next=sum+.59f*y;
            sum=y;
        }
        if(next>.999f) next=.999f;
        if(next<-.999f) next=-.999f;
        s->delay[i]=(int16_t)(next*32768.f);
        if(++s->tap[k]>=len[k]) s->tap[k]=0;
        base+=len[k];
    }
    return sum;
}
static float music_sample(Music *s)
{
    while(s->pos<s->count && s->events[s->pos].start<=s->frame)
        music_trigger(s,&s->events[s->pos++]);
    ++s->frame;
    s->vibrato+=496704u;
    float lfo=osc_read(s,s->vibrato), sum=0;
    for(int i=0;i<6;i++) {
        MusicVoice *v=&s->voice[i];
        if(!v->gate) continue;
        int held=v->age<v->gate;
#ifdef MUSIC_BOX
        if(i<2) {
            /* 4 ms attack, no sustain. Decay to -20 dB in 480 ms.
             * Key-up accelerates the remaining tail by 40 dB in 130 ms. */
            if(held && v->age<176) v->amp=v->gain*(v->age+1)/176.f;
            else v->amp*=held ? .99989123f : .99919706f;
            if(v->amp<.00001f) { v->gate=0; continue; }
        } else
#endif
        {
            float speed=held ? (i<2?.00124f:i==5?.0016f:.00048f) : (i<2?.00049f:.00038f);
            v->amp+=speed*((held?v->gain:0)-v->amp);
            if(!held && v->amp<.00001f) { v->gate=0; continue; }
        }
        float modulation=i<2 ? .0039f*lfo*(v->age<11200?v->age/11200.f:1.f)
                              : i==5 ? 0.f : .00095f*(i-3);
        v->phase+=(uint32_t)(v->step*(1.f+modulation));
        ++v->age;
#ifdef MUSIC_TRIANGLE
        if(i<2) {
            /* Fold the wrapping phase into a triangle starting at zero.
             * Match the original lead's RMS, preserving the envelope. */
            float phase=(int32_t)v->phase*(1.f/1073741824.f);
            float tri=1.f-fm_fabsf(phase-1.f);
            if(phase < -1.f) tri=-2.f-phase;
            sum+=v->amp*1.246f*tri*(1.f+.022f*lfo);
            continue;
        }
#endif
        float a=osc_read(s,v->phase);
        float b=osc_read(s,2u*v->phase);
        float c=a*(3.f-4.f*a*a);
        if(i<2) sum+=v->amp*(a+.17f*b+.078f*c)*(1.f+.022f*lfo);
        else sum+=v->amp*(a+(i==5?.24f:.08f)*b+.04f*c);
    }
    return .84f*sum+MUSIC_ROOM_RETURN*music_room(s,sum);
}
