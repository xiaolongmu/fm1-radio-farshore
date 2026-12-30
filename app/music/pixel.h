/* SPDX-License-Identifier: MPL-2.0
 * RADIO PIXEL A. Reuse the station's voice and reverb memory. */
#pragma once
typedef struct { uint32_t noise; float hiss; } PixelState;
static float pulse_a(uint32_t phase,unsigned narrow){
    float x=(phase>>8)*(1.f/16777216.f);
    float d=narrow?.25f:.5f;
    float v=x<d?1.f-d:-d;
    if(x<.03125f)v+=32.f*x-1.f;
    if(x>=d && x<d+.03125f)v+=1.f-32.f*(x-d);
    return 2.f*v;
}

static void pixel_trigger(Music *m,const MusicNote *n){
    MusicVoice *v=&m->voice[n->part];
    v->age=m->frame-n->start;
    v->gate=n->ms*441u/10u;
    v->step=n->step;
    v->phase=v->age*v->step;
    v->gain=n->velocity*.001f;
    if(v->age){
        if(v->age>=v->gate) v->amp=v->gain=0;
        else {
            if(n->part==3)v->gain*=fm_exp2f(-.00173227f*v->age);
            v->amp=v->gain;
        }
    }
}

static void pixel_seek(Music *m,PixelState *p,uint32_t frame){
    *p=(PixelState){87,0};
    m->frame=frame;
    /* Only the last trigger on each monophonic channel can still sound. */
    const MusicNote *last[4]={0};
    while(m->pos<m->count && m->events[m->pos].start<frame){
        const MusicNote *n=&m->events[m->pos++];
        last[n->part]=n;
    }
    for(int i=0;i<4;i++)if(last[i])pixel_trigger(m,last[i]);
}

static float pixel_sample(Music *m,PixelState *p){
    while(m->pos<m->count && m->events[m->pos].start<=m->frame)
        pixel_trigger(m,&m->events[m->pos++]);
    unsigned frame=m->frame++;
    uint32_t noise=p->noise;
    float hiss=p->hiss;
    float sum=0;
    for(int j=0;j<4;j++){
        MusicVoice *v=m->voice+j;
        if(!v->gate)continue;
        float target=v->age<v->gate?v->gain:0;
        v->amp+=(target-v->amp)*.028f;
        v->phase+=v->step;v->age++;
        float x;
        if(j==0)x=pulse_a(v->phase,1);
        else if(j==1)x=.79f*pulse_a(v->phase,0);
        else if(j==2)x=1.f-4.f*fm_fabsf((v->phase>>8)*(1.f/16777216.f)-.5f);
        else{
            if(!(frame%5)){noise^=noise<<13;noise^=noise>>17;noise^=noise<<5;hiss=(noise&1)?1.f:-1.f;}
            x=hiss*.54f;v->gain*=.9988f;
        }
        sum+=v->amp*x;
    }
    p->noise=noise;
    p->hiss=hiss;
    return .85f*sum+.08f*music_room(m,sum);
}
