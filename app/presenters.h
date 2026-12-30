/* SPDX-License-Identifier: MPL-2.0
 * Fixed pairs by band and preset. Age is Chimera's child weight, not years.
 * Level trims compensate for different source levels before the receiver. */
typedef struct {
    float level, age, hz, scale, pharynx, breath, tension, brightness, rough, fry, pressure, drift;
    int senior;
} Presenter;
enum { BASE, DEEP, CLEAR, GRAIN, WARM, BRIGHT, AIRY, YOUNG_M, YOUNG_F, ELDER_M, ELDER_F };
static const Presenter hosts[] = {
    [BASE]    = {.level=1},
    [DEEP]    = {1.25,0,88,1.045,1.065,.09,.39,.13,.21,.12,8.1,3,0},
    [CLEAR]   = {.85,0,147,.929,.915,.08,.68,.53,.035,0,7.7,4,0},
    [GRAIN]   = {1,0,104,1.01,.987,.26,.56,.33,.57,.27,8.5,8,0},
    [WARM]    = {.8,0,164,.956,.952,.12,.53,.19,.10,.035,8.2,3,0},
    [BRIGHT]  = {.8,0,237,.852,.835,.08,.62,.54,.035,0,7.7,5,0},
    [AIRY]    = {1.2,0,188,.916,.89,.52,.35,.18,.12,0,7.6,7,0},
    [YOUNG_M] = {.level=1.65,.age=.35},
    [YOUNG_F] = {.level=1.2,.age=.35},
    [ELDER_M] = {1.15,0,121,0,0,.36,.39,.15,.43,.15,7.7,10,1},
    [ELDER_F] = {1.6,0,170,0,0,.39,.43,.18,.34,.08,7.6,9,1}
};
static const uint8_t presenters[2][RX_SIGNALS][2] = {
    { [0]={DEEP,AIRY},       /* London */
      [1]={BASE,WARM},       /* Beijing */
      [2]={YOUNG_M,BRIGHT},  /* Tokyo */
      [3]={ELDER_M,BASE},    /* Moscow */
      [4]={GRAIN,YOUNG_F},   /* Cairo */
      [6]={CLEAR,ELDER_F} }, /* America */
    { [0]={DEEP,BASE},       /* News */
      [3]={CLEAR,WARM} }     /* Air Control */
};
/* Only the idle planner writes this shared phoneme table. */
static uint32_t articulation[9888/4] PLAT_POOL;
static float presenter_level;
static float presenter_setup(const Presenter *v, unsigned sex, radio_style *style)
{
    ch_body_t body=CH_BODIES[sex];
    float fade=.995f;
    float a=v->age;
    if(a>0){
        float weights[3]={0,0,a};
        weights[sex]=1-a;
        int status=ch_speech_blend(weights,articulation,sizeof articulation);
#ifdef PLAT_HOST
        if(status) abort();
#endif
        if(!status){
            /* All current blends are below 50%, retaining adult airway indices. */
            const ch_body_t *child=&CH_BODIES[2];
            body.scale=(1-a)*body.scale+a*child->scale;
            body.pharynx=(1-a)*body.pharynx+a*child->pharynx;
            body.lip_width=(1-a)*body.lip_width+a*child->lip_width;
            body.tongue_radius=(1-a)*body.tongue_radius+a*child->tongue_radius;
            body.f0=fm_exp2f((1-a)*fm_log2f(body.f0)+a*fm_log2f(child->f0));
            fade=(1-a)*fade+a*.98f;
        }
    }else ch_speech_body(sex);
    if(v->scale){
        body.scale=v->scale;
        body.pharynx=v->pharynx;
    }
    body_tract_setup(&tract,&body);
    ch_control_init(&ctl,VM_FS,VM_CTRL,body.scale);
    ctl.anat_every=4;
    ctl.defer_contacts=1;
    ch_source_t src=ctl.source;
    src.f0=v->hz ? v->hz : body.f0;
    if(v->hz){
        src.breathiness=v->breath;
        src.tension=v->tension;
        src.brightness=v->brightness;
        src.roughness=v->rough;
        src.fry=v->fry;
        src.pressure=v->pressure;
        src.drift=v->drift;
    }
    if(v->senior){
        style->rate*=.87f;
        style->accent*=.84f;
        src.vibrato_depth=2.7f;
        src.vibrato_rate=4.7f;
    }
    ch_control_set_source(&ctl,&src);
    ch_tract_apply(&tract,ctl.x,0);
    ch_wave_init(&wave,VM_FS,VM_CTRL,tract.k,tract.lip_s);
    wave.fade=fade;
    presenter_level=v->level;
    return src.f0;
}

/* Preserve the original engine's 0.75 peak ceiling after level matching. */
static inline float presenter_sample(float sample)
{
    float x=sample*presenter_level;
    float over=fm_fabsf(x)-.60f;
    if(presenter_level>1.f && over>0.f){
        float y=.60f+over/(1.f+over*(1.f/.15f));
        return x<0.f ? -y : y;
    }
    return x;
}
