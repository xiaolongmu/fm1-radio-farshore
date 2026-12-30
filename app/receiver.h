/* SPDX-License-Identifier: MPL-2.0
 * FM in 50 kHz ticks, AM in 1 kHz ticks. Slot numbers are local to a band. */
enum { RX_COUNT=8, RX_SIGNALS=RX_COUNT+1, NO_VOICE=-1, MUSIC_ONLY=-2 };
typedef struct { int tick, voice; const char *name; } Station;
static const Station fm_stations[RX_COUNT]={
    {1764,0,"RADIO LONDON"},
    {1834,1,"RADIO DONGFENG"},
    {1874,2,"RADIO SAKURA"},
    {1926,3,"RADIO VOSTOK"},
    {1970,4,"RADIO HILAL"},
    {2028,MUSIC_ONLY,"RADIO PIXEL"},
    {2074,0,"RADIO SUNSET"},
    {2142,MUSIC_ONLY,"RADIO CLASSIC"}
};
static const Station am_stations[]={
    {639,0,"WORLD SERVICE"},
    {837,MUSIC_ONLY,"RADIO NOMADE"},
    {1161,MUSIC_ONLY,"RADIO SICILIA"},
    {1458,0,"AIR CONTROL"}
};
static const unsigned station_count[2]={RX_COUNT,sizeof am_stations/sizeof am_stations[0]};
/* An on-air transmission can be received but never gets a preset number. */
static struct {
    Station station;
    unsigned band;
    int active;
    float power;
} transient;
static unsigned signal_count(unsigned band)
{
    return station_count[band]+(transient.active && transient.band==band);
}
static const Station *programme(unsigned band,unsigned slot)
{
    if(slot==RX_COUNT) return &transient.station;
    return band ? &am_stations[slot] : &fm_stations[slot];
}
static unsigned signal_slot(unsigned band,unsigned index)
{
    return index<station_count[band]?index:RX_COUNT;
}
static int station_tick(unsigned band,unsigned slot)
{
    return programme(band,slot)->tick;
}
static volatile unsigned am_band;
enum { RX_ROD, RX_DONUT };
static volatile unsigned antenna;  /* independent of band, tuning and presets */
static int saved_tick[2];
static int dial;
static volatile unsigned wanted;
static volatile float strength;
static int redraw;
static volatile float noise_reduction, bandwidth;
enum { GAIN_REFERENCE = 12 }; /* K3 display 0 dB: original receiver response. */
static volatile float gain_setting;
/* Fixed full-volume reference for the LCD, independent of the MASTER pot. */
#define RX_FULL_GAIN 7800000.f
static volatile float meter_input, meter_envelope;
static struct {
    uint32_t seed;
    float q, gain, noise, dark, dc, pop, high, low, narrow;
    float mismatch, envelope, syllable;
    float tail, nr, bw, trim, am, flutter, wind, phase, master;
} rx;
#ifdef PLAT_HOST
static int dry_voice;
#endif

static int band_low(void)  { return am_band ? 531 : 1750; }
static int band_high(void) { return am_band ? 1602 : 2160; }
static float signal_power(unsigned slot)
{
    return slot==RX_COUNT ? transient.power : 1.f;
}

static void tune(int tick)
{
    int lower=band_low(), upper=band_high();
    if (tick < lower) tick = lower;
    if (tick > upper) tick = upper;
    dial = tick;
    unsigned closest = 0;
    int distance = 2000;
    for (unsigned k=0; k<signal_count(am_band); ++k) {
        unsigned i=signal_slot(am_band,k);
        int d = tick - station_tick(am_band,i);
        if (d<0) d = -d;
        if (d<distance) { distance=d; closest=i; }
    }
    float t = distance < 16 ? 1.f - distance/16.f : 0.f;
    strength = t*t*(3.f-2.f*t)*signal_power(closest);
    wanted = closest;
    redraw = 1;
#ifdef PLAT_HOST
    if (getenv("RADIO_DIAL"))
        fprintf(stderr,"dial %u %d %s %d\n",plat_ms(),dial,programme(am_band,closest)->voice==NO_VOICE?"EMPTY":programme(am_band,closest)->voice==MUSIC_ONLY?"MUSIC":styles[programme(am_band,closest)->voice].name,(int)(strength*100.f));
#endif
}

static void rx_init(unsigned station)
{
    transient.active=0;
    rx.seed = 0x71ea31u;
    rx.tail = rx.noise = rx.dark = rx.dc = rx.pop = rx.high = rx.low = rx.narrow = 0;
    rx.flutter = rx.wind = rx.phase = rx.master = 0;
    rx.gain = rx.q = 1;
    am_band = 0;
    antenna = RX_ROD;
    rx.mismatch = rx.envelope = rx.syllable = 0;
    saved_tick[0] = station_tick(0,station);
    saved_tick[1] = station_tick(1,0);
    rx.trim = gain_setting = 0;
    rx.nr = noise_reduction = 0;
    rx.bw = bandwidth = 0;
    meter_input = meter_envelope = 0;
    rx.am = 0;
    tune(saved_tick[0]);
#ifdef PLAT_HOST
    dry_voice = getenv("RADIO_DRY") != 0;
#endif
}

static inline float rx_sample(float voice, float target, float same)
{
    /* Independent noise stream so tuning never changes the speech RNG. */
    uint32_t x = rx.seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rx.seed = x;
    float white = (int32_t)x * (1.f/2147483648.f);

    rx.gain += .005f*(same-rx.gain);
    rx.am += .001f*((float)am_band-rx.am);
    rx.q += .00038f*(target-rx.q);
    rx.wind += .00012f*(white-rx.wind);
    rx.flutter += .00023f*(rx.wind-rx.flutter);
    float edge = rx.q*(1.f-rx.q);
    float drift = rx.flutter*75.f;
    if (drift> .86f) drift=.86f;
    if (drift<-.86f) drift=-.86f;
    float q = rx.q + edge*drift;
    float loss = 1.f-q;
    /* Narrow the intelligible band when the signal is marginal. */
    /* K4 changes only audio bandwidth. Smooth encoder steps and band
     * changes. At BW 12 the original programme and hiss paths are exact. */
    rx.bw += .001f*(bandwidth-rx.bw);
    float bw=rx.bw;
    /* Broaden the FM control range without changing the AM response. */
    float fm=rx.am>.999f ? 0.f : 1.f-rx.am;
    float hp=.018f+.011f*rx.am+.053f*loss;
    float bass=bw<0.f ? .004f+.047f*rx.am : .003f+.012f*rx.am;
    bass+=fm*(bw<0.f ? .015f : .009f);
    rx.high += (hp-bw*bass)*(voice-rx.high);
    float cutoff = .145f + (.52f-.295f*rx.am)*q;
    float treble=bw<0.f ? .065f+.50f*rx.am : .055f+.39f*rx.am;
    treble+=fm*(bw<0.f ? .265f : .225f);
    cutoff*=1.f+bw*treble;
    rx.low += cutoff*(voice-rx.high-rx.low);
    rx.narrow += cutoff*(rx.low-rx.narrow);
    float program = rx.gain*q*(rx.narrow + q*q*(.34f-.32f*rx.am)*(voice-rx.narrow));
    /* Shaped hiss with a slower rustle, sparse static and a soft tuning whistle. */
    float hiss_width=bw<0.f ? .04f+.30f*rx.am : .035f+.105f*rx.am;
    hiss_width+=fm*(bw<0.f ? .10f : .06f);
    rx.noise += (.54f+bw*hiss_width)*(white-rx.noise);
    rx.dark += .105f*(rx.noise-rx.dark);
    rx.dc += .025f*(rx.dark-rx.dc);
    if ((x & 65535u) < 4u) rx.pop += white*.105f;
    rx.pop *= .972f;
    rx.phase += .014f + .044f*loss;
    if (rx.phase>=1.f) rx.phase-=1.f;
    float u = 2.f*rx.phase-1.f;
    float whistle = 4.f*u*(1.f-fm_fabsf(u));
    float hiss = (.078f*(rx.noise-rx.dc)+.053f*(rx.dark-rx.dc))*(1.f+.13f*drift);
    /* Keep static under speech and in pauses. Both bands meet the
     * original off-station level, so tuning out does not add a jump. */
    float bed = .078f + .245f*rx.am;
    float mix = bed + (1.012f-bed)*loss*loss;
    float rustle = .062f*(rx.dark-rx.dc);
    hiss += rx.am*(rustle-.20f*hiss);
    float air = mix*hiss + (.012f+.10f*rx.am+loss*loss)*rx.pop
              + .010f*edge*loss*whistle;
    /* One broadband envelope only. No formants, pitch or voice samples
     * enter the mismatched path. Track even while matched for mid-word swaps. */
    float magnitude = fm_fabsf(voice);
    rx.envelope += (magnitude-rx.envelope)*(magnitude>rx.envelope ? .0038f : .00072f);
    rx.syllable += .002f*(rx.envelope-rx.syllable);
    float pulse = rx.syllable*16.f;
    if (pulse>1.9f) pulse=1.9f;
    /* A finite 15 ms fade reaches exactly zero direct speech. */
    if ((am_band != 0) != (antenna == RX_DONUT)) {
        rx.mismatch += .0015f;
        if (rx.mismatch>1.f) rx.mismatch=1.f;
    } else {
        rx.mismatch -= .0015f;
        if (rx.mismatch<0.f) rx.mismatch=0.f;
    }
    /* Brief squelch tail when a caller releases the transmit key. */
    if(rx.tail>.0001f){
        air += rx.tail*q*(rx.noise-rx.dark);
        rx.tail *= .99952f;
    }
    /* K3 models front-end gain with AGC. Smooth only the physical control.
     * Derive the boost from this sample's reception, never the previous boost. */
    float setting=gain_setting;
    if(rx.trim!=setting) {
        rx.trim += .002f*(setting-rx.trim);
        if(fm_fabsf(setting-rx.trim)<.00002f) rx.trim=setting;
    }
    float trim=rx.trim;
    if (trim>0.f) {
        /* G = 1 + trim. At low q the voltage ratio approaches G.
         * AGC tapers the extra gain to zero at full lock. */
        float extra=trim*loss;
        program *= (1.f+extra)/(1.f+q*extra);
        air *= 1.f+edge*(trim*(1.f/14.848932f));
        if(trim>6.943282f) {
            /* Signal-correlated grain above +18 dB, kept out of NR and
             * the wrong-antenna path. Do not drive the DAC into clipping. */
            float excess=(trim-6.943282f)*(1.f/7.90565f);
            float drive=excess*excess*q*q*q;
            program += drive*fm_fabsf(program)*(.36f*(rx.noise-rx.dark));
        }
    } else if(trim<0.f) {
        /* Receiver noise floor stays audible as sensitivity falls. */
        program *= (1.f+trim)/(1.f+.90f*q*trim);
    }
    rx.nr += .001f*(noise_reduction-rx.nr);
    air *= 1.f-rx.nr;
    float masked = air + q*(.23f*hiss + rx.gain*pulse*
                          (.11f*(rx.noise-rx.dc)+.19f*(rx.dark-rx.dc)));
    float result=(1.f-rx.mismatch)*(program+air) + rx.mismatch*masked;
    /* Smooth knee before the independent local CW sidetone and MASTER. */
    float over=fm_fabsf(result)-.90f;
    if(trim>0.f && over>0.f) {
        float limited=.90f+over/(1.f+10.f*over);
        return result<0.f ? -limited : limited;
    }
    return result;
}

/* Identical normalization to the previous output tap with MASTER at 4096.
 * The digital bar follows audio blocks, the mechanical VU smooths per frame. */
static void update_reception_meter(float amplitude)
{
    float previous=meter_envelope;
    meter_input=amplitude;
    meter_envelope=previous+(amplitude-previous)*(amplitude>previous?.46f:.065f);
}
