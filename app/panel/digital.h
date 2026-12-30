/* SPDX-License-Identifier: MPL-2.0
 * FM1-Digital.png. Shared logical 120x120 pixel grid and LCD staging buffer. */
enum { D_BG=12,D_ON,D_DIM,D_OFF,D_GRID,D_GOLD,D_SOFT };
static uint32_t spectrum_ms;
static volatile float spectrum_level;
static int last_drive[RX_SIGNALS], start_drive[RX_SIGNALS];
static unsigned shown_station, shown_band;
static uint32_t handoff_ms;
enum { SPECTRUM_MS=48 };

static void digital_init(void)
{
    spectrum_level=0;
    shown_band=2;
    static const uint16_t palette[]={
        RGB(8,20,25),RGB(165,243,205),RGB(31,65,64),RGB(16,40,43),
        RGB(55,103,94),RGB(255,180,81),RGB(112,183,159)
    };
    for(int i=0;i<7;i++) panel_ink[D_BG+i]=swap16(palette[i]);
}

/* One octal digit per three-pixel row, top to bottom. */
static void d_text(int x,int y,const char *s,int ink)
{
    static const uint16_t caps[]={
        025755,065656,034443,065556,074647,074644,034553,055755,072227,
        071152,055655,044447,057775,057755,075557,075744,025573,075655,
        074317,072222,055557,055552,055775,055255,055222,071247
    };
    for(;*s;s++,x+=4) {
        unsigned c=*s;
        if(c>='0' && c<='9') { analog_digit(x,y,c-'0',ink); continue; }
        int mask=(c>='A' && c<='Z') ? caps[c-'A'] :
                 c=='-' ? 000700 : c=='+' ? 002720 : 0;
        for(int j=0;j<15;j++)
            if(mask&(1<<(14-j))) ink_dot(x+j%3,y+j/3,ink);
    }
}

static void d_number(int x,int n)
{
    /* Bits in clockwise order from the top, then the middle bar. */
    static const uint8_t segments[]={63,6,91,79,102,109,125,7,127,111,0};
    static const uint8_t pos[][2]={{2,28},{13,30},{13,43},{2,54},{0,43},{0,30},{2,41}};
    for(int i=0;i<7;i++) {
        int color=segments[n]&(1<<i)?D_ON:D_OFF;
        int u=x+pos[i][0],v=pos[i][1];
        if(i%3==0) {
            ink_box(u+1,v,10,3,color);
            ink_box(u,v+1,12,1,color);
        } else {
            ink_box(u,v+1,3,10,color);
            ink_box(u+1,v,1,12,color);
        }
    }
}

static void digital_readout(void)
{
    int locked=wanted<RX_COUNT && dial==station_tick(am_band,wanted);
    char preset[]="P--";
    if(am_band) preset[0]='A';
    if(locked) { preset[1]='0'; preset[2]='1'+wanted; }
    d_text(5,16,strength>.05f?programme(am_band,wanted)->name:"---",D_ON);
    if(seeking()) d_text(67,16,seek.direction>0?"SEEK +":"SEEK -",D_GOLD);
    else d_text(74,16,preset,D_SOFT);
    ink_box(94,14,21,9,D_GOLD);
    d_text(101,16,am_band?"AM":"FM",D_BG);
    int f=am_band?dial:dial*5;
    if(am_band) {
        for(int i=0;i<4;i++,f/=10) d_number(87-19*i,f?f%10:10);
    } else {
        static const int places[]={87,68,43,24,5};
        for(int i=0;i<5;i++,f/=10) d_number(places[i],f?f%10:10);
        ink_box(61,53,4,4,D_ON);
    }
    d_text(105,52,am_band?"KHZ":"MHZ",D_SOFT);
}

static void status_text(int cx,int y,const char *text,int ink)
{
    for(const char *s=text;*s;s++) cx-=2;
    d_text(cx,y,text,ink);
}

/* One column per physical encoder on both listening panels. */
static void receiver_status(int top,int label,int value,int rule)
{
    static const char *const titles[]={"STEP","NR","GAIN","BW"};
    unsigned band=am_band;
    int step=select_step[band][knob[0]]*(band?1:50);
    int mhz=step==1000;
    int gain=2*(knob[2]-GAIN_REFERENCE);
    char khz[]="0000KHZ",nr[]="00",db[]="+00DB",bw[]="00";
    int first=4;
    do { khz[--first]+=step%10; step/=10; } while(step);
    nr[0]+=knob[1]/10; nr[1]+=knob[1]%10;
    if(gain<0) { db[0]='-'; gain=-gain; }
    db[1]+=gain/10; db[2]+=gain%10;
    bw[0]+=knob[3]/10; bw[1]+=knob[3]%10;
    const char *values[]={mhz?"1MHZ":khz+first,nr,db,bw};
    for(int i=0;i<4;i++){
        int cx=20+27*i;
        if(i) ink_box(cx-14,top+1,1,10,rule);
        status_text(cx,top,titles[i],label);
        status_text(cx,top+6,values[i],value);
    }
}

static void digital_meter(void)
{
    float a=meter_envelope;
    int count=clamp((int)(40.f*a/(.045f+a)+.5f),0,34);
    d_text(5,5,"S",D_SOFT);
    for(int i=0;i<34;i++)
        ink_box(14+3*i,5,2,i%4?4:6,i>=count?D_DIM:i<23?D_ON:D_GOLD);
}

/* The receiver synthesizes one programme. Give other stations independent
 * display envelopes without running more synthesis or advancing audio RNG. */
static int background_drive(unsigned station,uint32_t now)
{
    uint32_t t=now+station*247u;
    uint32_t k=t/192u;
    int a=(int)(((k*2654435761u)^(k*974711u))>>28);
    ++k;
    int b=(int)(((k*2654435761u)^(k*974711u))>>28);
    return 2+(a*(192-(int)(t%192))+b*(int)(t%192))/192;
}

static void digital_spectrum(void)
{
    spectrum_ms=plat_ms();
    uint32_t noise=(spectrum_ms/SPECTRUM_MS+1)*2654435761u;
    float envelope=spectrum_level;
#ifdef PLAT_HOST
    if(getenv("TRACE_SPECTRUM")) fprintf(stderr,"env %u %f\n",spectrum_ms,envelope);
#endif
    int modulation=clamp((int)(envelope*120.f+.5f),0,17);
    int center[RX_SIGNALS], height[RX_SIGNALS];
    unsigned count=signal_count(am_band);
    if(shown_band!=am_band || shown_station!=wanted) {
        /* Blend envelopes when the audio engine changes stations. A pan
         * alone must never fade a carrier or reset its modulation. */
        handoff_ms=spectrum_ms-(shown_band!=am_band ? 240u : 0u);
        for(unsigned i=0;i<count;i++) start_drive[i]=last_drive[i];
        shown_band=am_band;
        shown_station=wanted;
    }
    uint32_t elapsed=spectrum_ms-handoff_ms;
    for(unsigned i=0;i<count;i++) {
        unsigned slot=signal_slot(am_band,i);
        int delta=station_tick(am_band,slot)-dial;
        center[i]=60+(am_band ? (delta+(delta<0?-2:2))/5 : 2*delta);
        int drive=slot==wanted ? modulation : background_drive(i,spectrum_ms);
        if(elapsed<240u)
            drive=(start_drive[i]*(240-(int)elapsed)+drive*(int)elapsed+120)/240;
        last_drive[i]=drive;
        height[i]=am_band ? 14+drive : 9+(11*drive+8)/17;
        if(slot==RX_COUNT){
            float power=signal_power(slot);
            if(contact.kind==TX_DX) power*=dx.level;
            height[i]=(int)(height[i]*power);
        }
    }
    int matched=antenna==(am_band?RX_DONUT:RX_ROD);
    ink_box(5,63,110,38,D_GRID);
    ink_box(6,64,108,36,D_BG);
    for(int y=66;y<100;y+=5)
        for(int x=10;x<114;x+=5) ink_dot(x,y,D_DIM);
    int last=95;
    for(int x=6;x<114;x++) {
        noise=noise*1664525u+1013904223u;

        int peak=0;
        for(unsigned i=0;i<count;i++) {
            int delta=x-center[i];
            int distance=delta<0?-delta:delta;
            /* A smooth, broad FM crown. Percent of height at each pixel
             * from the station centre, tapering into the noise floor. */
            static const uint8_t dome[]={
                100,100,100,100,99,98,96,94,92,89,86,82,78,73,68,62,
                56,50,44,38,32,27,21,17,13,10,7,5,3,2,1
            };
            if(distance>=(int)sizeof dome) continue;
            int h;
            if(am_band) {
                h=distance==0 ? height[i] : distance==1 ? height[i]-2 :
                  distance==2 ? height[i]/5 : 0;
            } else {
                h=(height[i]*dome[distance]+50)/100;
            }
            if(h>peak) peak=h;
        }
        if(!matched) peak/=3;
        int jitter=(int)((noise>>28)%6);
        if(!am_band && peak>=6) {
            /* Sparse one-pixel grain on the FM contour. Keep the 25 px ceiling. */
            unsigned grain=(noise>>24)&15u;
            jitter=grain<3 ? 1 : grain>=13 && peak<20 ? 3 : 2;
        }
        else if(!am_band && peak>=3) jitter=1+jitter/2;
        else if(peak>5) jitter=1+jitter/3;
        int y=clamp(97-jitter-peak,66,98);
        ink_box(x,y,1,100-y,x&1?D_OFF:D_DIM);
        if(x==6) last=y;
        int mid=(last+y)/2;
        ink_box(x,mid<y?mid:y,1,1+(mid<y?y-mid:mid-y),D_ON);
        if(x>6 && mid!=last) ink_box(x-1,mid<last?mid+1:last,1,mid<last?last-mid:mid-last,D_ON);
        last=y;
    }
    ink_box(58,63,5,1,D_GOLD);
    ink_box(59,64,3,1,D_GOLD);
    ink_box(60,65,1,35,D_GOLD);
}

static void digital_begin(int y,int h)
{
    ax0=0; ay0=y;
    cv_begin(240,2*h,RGB(8,20,25));
}

static void digital_draw(void)
{
    digital_begin(0,61);
    digital_meter();
    digital_readout();
    art_send();
    digital_begin(61,59);
    digital_spectrum();
    receiver_status(105,D_SOFT,D_ON,D_DIM);
    art_send();
}

static void digital_tick(void)
{
    if(plat_ms()-spectrum_ms<SPECTRUM_MS) return;
    digital_begin(5,6);
    digital_meter();
    art_send();
    digital_begin(63,38);
    digital_spectrum();
    art_send();
}











