/* SPDX-License-Identifier: MPL-2.0
 * Experimental rhythm and phoneme palettes, using CHIMERA's English inventory. */
typedef struct {
    const char *name, *syllable[24];
    float rate, accent;
    unsigned group, pause_ms;
} radio_style;
static const radio_style styles[] = {
    {"EN",{"DH AH0","B R IH1", "F AO1 R","L IH0","SH AH0 N","T EY1","K AH0","W EH1","S T AE1","P IH0","D AH0","N AY1 T"},1.04f,.17f,3,150},
    /* Nasal finals, two sibilant series, then open syllables. */
    {"ZH",{
        "JH IY1 NG","M IY0 NG","CH IY1 NG","D UH1 NG","ZH UH0 NG","K UH1 NG",
        "R AH0 N","F AH0 N","SH AH0 N","SH AA1 NG","D AA0 NG","L AA1 NG",
        "JH ER0","CH ER0","SH ER0","D S IH0","T S IH0","S IH0",
        "W AA0","L AY1","Y EH0","B AW1","K EH0","D AA1"
    },1.02f,.19f,2,165},
    /* Single vowels, ka row, ta row and other common short morae. */
    {"JA",{
        "AA0","IY0","UW0","EH0","AO0",
        "K AA0","K IY0","K UW0","K EH0","K AO0",
        "T AA0","CH IY0","T S UW0","T EH0","T AO0",
        "S AA0","SH IY0","S UW0","N AA0","N IY0","N AO0","M AA0","M IY0","Y AA0"
    },1.0f,.08f,4,125},
    {"RU",{"V R AH0","S K OW1","D AH0","N IY0","G R AA1","Z AH0","P R EH1","T IH0","S T AH0","L OW1","V IH0 CH","N AA1"},1.08f,.20f,3,165},
    {"AR",{"AH0 L","HH AA1","K AH0","R IY1","B AH0","S AA1","M UW1","T AH0","L IY0","D AA1","W AH0","N AH1 M"},.92f,.19f,3,215},
    {"DE",{"D EH1 R","SH T AA1","B AH0","T UH1 NG","F ER0","G AY1","K AH0","N IH1 CH","T S AE1","L AH0","S T IH1 M","EH0 N"},.98f,.16f,2,180}
};
static uint32_t radio_seed;
static unsigned pick(unsigned count)
{
    radio_seed ^= radio_seed << 13;
    radio_seed ^= radio_seed >> 17;
    radio_seed ^= radio_seed << 5;
    return radio_seed % count;
}

/* Give each short Japanese unit a similar beat, including vowel-only
 * units. Keep the frication audible in chi, shi and tsu. */
static void ja_timing(ch_seg_t *p, int count, unsigned i, unsigned len)
{
    float beat = .136f + .001f * pick(20);
    if (i+1 == len) beat += .035f;
    if (count == 3) {
        p[0].dur = .032f;
        p[1].dur = .050f;
        beat -= .082f;
    } else if (count == 2) {
        p[0].dur = .055f;
        beat -= .055f;
    }
    p[count-1].dur = beat;
    p[count-1].stress = i % 4 == 1;
}

static void zh_timing(ch_seg_t *p, int count, unsigned k)
{
    if (k < 12) {
        p[0].dur = .065f;
        p[1].dur = .105f + .001f * pick(25);
        p[2].dur = .085f;
    } else if (k < 18) {
        if (count == 3) p[0].dur = .035f;
        p[count-2].dur = .092f;
        p[count-1].dur = .114f;
        p[count-1].stress = pick(2);
    }
}

static int plan_line(const radio_style *style, float pitch, unsigned units, int bulletin, ch_score_t *score)
{
    static ch_seg_t segs[48];
    ch_plan_opts_t opt;
    ch_plan_t plan = {0};
    int ja = style->name[0] == 'J', zh = style->name[0] == 'Z';
    unsigned len = units ? units : ja ? 10 + pick(6) : 7 + pick(6);
    unsigned limit = ja || zh ? 24 : 12, last = limit;
    unsigned bag[4] = {0, 0, 12, 18};
    int n = 0;
    for (unsigned i = 0; i < len; ++i) {
        unsigned k;
        if (zh) {
            /* Shuffle two nasal finals, one sibilant and one open
             * syllable per group. Avoid consecutive copies. */
            unsigned slot = i % 4, j = slot + pick(4-slot);
            unsigned base = bag[j], size = base ? 6 : 12;
            bag[j] = bag[slot];
            bag[slot] = base;
            k = base + pick(size);
            if (k == last) k = base + (k-base+1+pick(size-1))%size;
        } else {
            k = pick(limit);
            if (ja && last < 5 && k < 5) k = pick(2) ? 5 : 10;
            if (k == last) k = (k + 1 + pick(limit-1)) % limit;
        }
        last = k;
        int added = ch_arpabet(style->syllable[k], segs + n, 48 - n);
        if (added <= 0) return 0;
        if (ja) ja_timing(segs+n, added, i, len);
        if (zh) zh_timing(segs+n, added, k);
#ifdef PLAT_HOST
        if ((ja || zh) && getenv("RADIO_TRACE")) fprintf(stderr, "%s%u%s", i ? "" : "phones ", k, i+1 == len ? "\n" : " ");
#endif
        n += added;
        segs[n-1].word_end = (i+1) % style->group == 0 || i+1 == len;
    }
    ch_plan_defaults(&opt);
    opt.t0 = bulletin ? .64f : .04f;
    opt.f0 = pitch * (.94f + .01f * pick(13));
    opt.rate = style->rate * (.93f + .01f * pick(15));
    if(bulletin) opt.rate=style->rate*.98f;
    else if(units) opt.rate *= 1.10f;
    opt.accent = style->accent;
    opt.intonation = bulletin || pick(6) ? CH_INTON_STATEMENT : CH_INTON_QUESTION;
    plan.g = score->g;
    plan.cap = CH_SCORE_CAP;
    ch_plan_utterance(segs, n, &opt, &plan);
    score->n = plan.n;
    score->end = plan.end;
    return plan.n > 0 && !plan.dropped;
}
