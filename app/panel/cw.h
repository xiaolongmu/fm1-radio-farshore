/* SPDX-License-Identifier: MPL-2.0
 * Heap numbering: dot = 2n, dash = 2n+1. */
enum { CW_DASH_MS=200, CW_GAP_MS=480, CW_LINGER_MS=500, CW_CAP=16, CW_INVALID=32 };
static const char cw_letters[]="  ETIANMSURWDKGOHVF L PJBXCYZQ  ";
static struct {
    unsigned node, length;
    uint32_t down, up, committed;
    int held, pending;
    char text[CW_CAP+1];
} cw;

static volatile unsigned cw_key;
static float cw_wave[70],cw_env;
static unsigned cw_phase;

static void cw_reset(void)
{
    cw.node=1;
    cw.held=cw.pending=cw.length=0;
    cw.text[0]=0;
}

enum { CW_CORE=41,CW_FRAME,CW_BLUE,CW_LIGHT,CW_STRIP };
static void cw_init(void)
{
    static const uint16_t colors[]={
        RGB(14,40,73),RGB(46,95,149),RGB(150,207,255),
        RGB(255,235,32),RGB(13,31,55)
    };
    for(int i=0;i<5;i++) panel_ink[CW_CORE+i]=swap16(colors[i]);
    cw_reset();
    cw_key=cw_phase=0;
    cw_env=0;
    for(int i=0;i<70;i++) cw_wave[i]=.095f*fm_sinf(6.2831853f*i/70.f);
}

/* 630 Hz at 44.1 kHz. 4 ms edges keep the key click out of the audio.
 * Reserve headroom only while the local sidetone is active. */
static inline float cw_mix(float radio)
{
    if(!cw_key && cw_env<=0) return radio;
    cw_env+=cw_key?1.f/176.f:-1.f/176.f;
    if(cw_env>1) cw_env=1;
    if(cw_env<0) cw_env=0;
    if(++cw_phase==70) cw_phase=0;
    return radio*(1.f-.1f*cw_env)+cw_env*cw_wave[cw_phase];
}

static void cw_input(int press,int down,uint32_t now)
{
    if(cw.pending && now-cw.up>=CW_GAP_MS){
        if(cw.node==CW_INVALID){
            /* Expire the warning without consuming a character slot. */
            cw.node=1;
        }else{
            if(cw.length==CW_CAP){
                for(int i=1;i<CW_CAP;i++) cw.text[i-1]=cw.text[i];
                cw.length--;
            }
            cw.text[cw.length++]=cw_letters[cw.node];
            cw.text[cw.length]=0;
            cw.committed=now;
        }
        cw.pending=0;
        redraw=1;
    }
    if(!cw.pending && !cw.held && cw.node!=1 && now-cw.committed>=CW_LINGER_MS){
        cw.node=1;
        redraw=1;
    }
    if(press){
        if(!cw.pending) cw.node=1;
        cw.pending=0;
        cw.down=now;
        cw.held=1;
        redraw=1;
    }
    if(cw.held && !down){
        unsigned next=cw.node*2+(now-cw.down>=CW_DASH_MS);
        cw.node=next>=CW_INVALID || cw_letters[next]==' '?CW_INVALID:next;
        cw.held=0;
        cw.pending=1;
        cw.up=now;
        redraw=1;
    }
}

static void cw_bar(int x,int y,int w,int h,int ink)
{
    for(int j=y;j<y+h;j++){
        unsigned row=j-2*ay0;
        if(row<cv_h) for(int i=x;i<x+w;i++) cv_px[240*row+i]=panel_ink[ink];
    }
}

/* Native LCD coordinates. The physical card folds both branches downwards.
 * Node index still encodes the signal, independent of the drawing direction. */
typedef struct { uint8_t x,y,lx,ly; } cw_mark;
static const cw_mark cw_card[32]={
    {0},{119,46,0,0},
    {143,46,140,26}, {93,46,90,26},                        /* E T */
    {167,46,164,26}, {143,118,126,120},                    /* I A */
    {93,118,106,110}, {61,46,58,26},                      /* N M */
    {191,46,188,26}, {167,70,152,66},                     /* S U */
    {167,118,164,130}, {143,164,126,164},                 /* R W */
    {93,164,106,156}, {61,118,46,98},                     /* D K */
    {61,70,74,66}, {29,46,26,26},                         /* G O */
    {215,46,212,26}, {191,70,202,66},                     /* H V */
    {167,94,180,90}, {0}, {191,118,204,114}, {0},          /* F L */
    {167,164,180,160}, {143,186,156,182},                 /* P J */
    {93,186,76,182}, {61,164,42,160},                     /* B X */
    {61,142,74,138}, {29,118,26,98},                      /* C Y */
    {61,94,74,90}, {29,70,26,80}, {0}, {0}                /* Z Q */
};

static void cw_disc(int x,int y,int r,int ink)
{
    for(int j=-r;j<=r;j++){
        int w=r;
        while(w*w+j*j>r*r+r) --w;
        cw_bar(x-w,y+j,2*w+1,1,ink);
    }
}

static void cw_draw(void)
{
    unsigned path=0;
    if(cw.node!=CW_INVALID) for(unsigned n=cw.node;n;n>>=1) path|=1u<<n;
    for(int half=0;half<120;half+=60){
        ax0=0;ay0=half;
        cv_begin(240,120,RGB(3,9,22));
        cw_bar(6,3,228,2,CW_FRAME);
        cw_bar(6,235,228,2,CW_FRAME);
        cw_bar(4,5,2,230,CW_FRAME);
        cw_bar(234,5,2,230,CW_FRAME);
        d_text(8,6,"MORSE CODE",CW_BLUE);
        /* Mirror both slopes about the LCD centre between columns 119 and 120. */
        const int center=120;
        cw_bar(center-13,13,26,2,CW_BLUE);
        cw_bar(center-1,17,2,30,CW_BLUE);
        for(int k=0;k<13;k++){
            cw_bar(center-13+k,13+k,2,2,CW_BLUE);
            cw_bar(center+11-k,13+k,2,2,CW_BLUE);
        }
        cw_bar(center-5,17,10,2,CW_BLUE);
        for(unsigned n=2;n<32;n++){
            if(!cw_card[n].x) continue;
            cw_mark m=cw_card[n],p=cw_card[n/2];
            int left=m.x<p.x?m.x:p.x;
            cw_bar(left-1,p.y-1,m.x+p.x-2*left+2,m.y-p.y+2,CW_BLUE);
        }
        for(unsigned n=2;n<32;n++){
            cw_mark m=cw_card[n];
            if(!m.x) continue;
            int on=path&(1u<<n);
            int fill=on?CW_LIGHT:CW_CORE;
            if(!(n&1)){
                cw_disc(m.x,m.y,7,CW_BLUE);
                cw_disc(m.x,m.y,5,fill);
            }else if(cw_card[n/2].x==m.x){
                cw_bar(m.x-5,m.y-9,11,19,CW_BLUE);
                cw_bar(m.x-3,m.y-7,7,15,fill);
            }else{
                cw_bar(m.x-10,m.y-5,21,11,CW_BLUE);
                cw_bar(m.x-8,m.y-3,17,7,fill);
            }
            char name[]={cw_letters[n],0};
            d_text(m.lx/2,m.ly/2,name,CW_BLUE);
        }
        if(half){
            cw_bar(10,200,220,26,CW_STRIP);
            ant_label(8,103,cw.text,W_HOT);
            if(cw.node==CW_INVALID) {
                for(int j=0;j<15;j++) if(071202&(1<<(14-j))) ink_dot(106+j%3,104+j/3,D_GOLD);
            }
            if(cw.held) cw_bar(220,204,4,18,CW_BLUE);
        }
        art_send();
    }
}
