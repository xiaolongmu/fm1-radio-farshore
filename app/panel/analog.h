/* SPDX-License-Identifier: MPL-2.0
 * FM-1 ANALOG. Logical coordinates only. Each pixel is an LCD 2x2 block. */
#include "dial_rom.h"
enum { A_WHITE,A_ORANGE,A_PAPER,A_SILVER,A_GREEN,A_RED,A_GREY,A_PANEL,
       A_BLACK,A_BRASS,A_STEEL,A_INK };
static int ax0,ay0;
static uint16_t panel_ink[46];

static float meter_level;
static int meter_last;
static int knob[4], wheel_angle;
static const int select_step[2][5]={{1,2,4,10,20},{1,5,9,10,50}};

static unsigned art_at(int x,int y)
{
    unsigned pair=dial_rom[y][x/2];
    return (x&1)?pair&15:pair>>4;
}

static void ink_dot(int x,int y,unsigned ink)
{
    unsigned dx=2u*(unsigned)(x-ax0),dy=2u*(unsigned)(y-ay0);
    if (dx>=cv_w || dy>=cv_h) return;
    uint16_t *p=cv_px+dy*cv_w+dx;
    p[0]=p[1]=p[cv_w]=p[cv_w+1]=panel_ink[ink];
}

static void ink_box(int x,int y,int w,int h,unsigned ink)
{
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) ink_dot(x+i,y+j,ink);
}

static void art_region(int x,int y,int w,int h)
{
    ax0=x;
    ay0=y;
    cv_begin(2*w,2*h,0);
    for(int v=y;v<y+h;v++)
        for(int u=x;u<x+w;u++) ink_dot(u,v,art_at(u,v));
}

static void art_send(void) { cv_blit(2*ax0,2*ay0); }

/* Only restore pixels covered by the example needles. */
static void analog_meter(int angle)
{
    art_region(10,10,53,27);
    for(int y=13;y<=33;y++) for(int x=22;x<=34;x++)
        if(art_at(x,y)==A_RED) ink_dot(x,y,A_PAPER);
    ink_dot(25,18,A_BLACK);
    ink_dot(26,20,A_BLACK);
    float a=angle*.017453293f;
    float dx=fm_sinf(a),dy=-fm_cosf(a);
    /* One dot per step on the dominant axis keeps the diagonal continuous. */
    float scale=fm_fabsf(dx)>-dy ? fm_fabsf(dx) : -dy;
    int length=(int)(24.f*scale+.5f);
    for(int r=2;r<=length;r++)
        ink_dot((int)(36.5f+dx*r/scale),(int)(35.5f+dy*r/scale),A_RED);
    art_send();
    meter_last=angle;
}

static void meter_tick(int force)
{
    float level=meter_input;
    meter_level+=(level-meter_level)*(level>meter_level?.57f:.095f);
    float v=meter_level*10.f;
    if(v>1.f) v=1.f;
    int angle=(int)(v*103.f)-51;
    if(force || angle!=meter_last) analog_meter(angle);
}

static void radial_mark(int x,int y,float degrees,int inner,int outer,int width,unsigned ink)
{
    float a=degrees*.017453293f,dx=fm_sinf(a),dy=-fm_cosf(a);
    for(int r=2*inner;r<=2*outer;r++) {
        int px=(int)(x+.5f+dx*.5f*r),py=(int)(y+.5f+dy*.5f*r);
        ink_dot(px,py,ink);
        if(fm_fabsf(dy)>fm_fabsf(dx)) ink_box(px-(width-1)/2,py,width,1,ink);
        else ink_box(px,py-(width-1)/2,1,width,ink);
    }
}

static void analog_scale(void);
static void analog_controls(int entering)
{
    /* Keep the VU face out of repeated tuning DMA transfers. */
    if(entering) art_region(0,0,120,60);
    else art_region(65,0,55,60);
    for(int bank=0;bank<2;bank++) {
        if(bank) art_region(0,48,120,72);
        for(int y=53;y<=60;y++) for(int x=39;x<=46;x++)
            if(art_at(x,y)==A_WHITE) ink_dot(x,y,art_at(72-x,y));
        /* Copy uncovered portions from the other three identical knobs.
         * The bevel remains fixed when the position marks rotate. */
        for(int k=0;k<4;k++) {
            int x=79+25*(k&1), y=17+32*(k>>1);
            for(int j=-8;j<=0;j++) for(int i=-7;i<=7;i++)
                if(art_at(x+i,y+j)==A_PAPER) {
                    for(int other=0;other<4;other++) {
                        unsigned c=art_at(79+25*(other&1)+i,17+32*(other>>1)+j);
                        if(c!=A_PAPER) { ink_dot(x+i,y+j,c); break; }
                    }
                }
            float degrees=-135.f+270.f*knob[k]/(k?24.f:4.f);
            radial_mark(x,y,degrees,3,8,2,A_PAPER);
        }
        radial_mark(36,66,(float)wheel_angle,8,16,3,A_WHITE);
        if(bank) analog_scale();
        art_send();
    }
}

/* Three by five pixel digits in the reference style. */
static void analog_digit(int x,int y,int n,unsigned ink)
{
    static const uint8_t digits[10][5]={
        {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
        {7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}
    };
    for(int i=0;i<5;i++) for(int j=0;j<3;j++)
        if(x+j>=8 && x+j<112 && (digits[n][i]&(4>>j))) ink_dot(x+j,y+i,ink);
}

static void analog_scale(void)
{
    int selected=wanted<RX_COUNT && dial==station_tick(am_band,wanted) ? (int)wanted : -1;

    if(am_band) {
        /* Replace the printed P with the AM bank prefix A. */
        ink_box(89,74,3,5,A_BLACK);
        for(int j=0;j<15;j++) if(025755&(1<<(14-j))) ink_dot(89+j%3,74+j/3,A_PAPER);
        ink_box(74,74,3,5,A_BLACK);
        ink_dot(75,75,A_GREEN);
        ink_box(75,77,1,2,A_GREEN);
    }
    ink_box(97,74,7,5,A_BLACK);
    if(seeking()){
        int dir=seek.direction;
        for(int i=0;i<3;i++){
            ink_dot(100+dir*(i-1),74+i,A_ORANGE);
            ink_dot(100+dir*(i-1),78-i,A_ORANGE);
        }
    } else if(selected>=0) {
        analog_digit(97,74,0,A_PAPER);
        analog_digit(101,74,selected+1,A_PAPER);
    } else {
        ink_box(97,76,3,1,A_PAPER);
        ink_box(101,76,3,1,A_PAPER);
    }
    if(strength<.5f) ink_box(108,74,3,5,A_INK);
    for(int y=85;y<99;y++) for(int x=76;x<=83;x++) {
        unsigned c=art_at(x,y);
        if(c==A_ORANGE || c==A_RED) ink_dot(x,y,art_at(x-18,y));
    }
    /* Paper tape travels one logical pixel per minimum tuning increment.
     * Draw beyond both stops. Only the receiver limits the tuned frequency. */
    const int needle=60, major=20;
    ink_box(8,90,104,15,A_PAPER);
    for(int t=dial-60;t<=dial+60;t++) {
        int x=needle+t-dial;
        if(x>=8 && x<112 && t%(am_band?5:2)==0)
            ink_box(x,91,1,t%major==0?6:(t%10==0?4:2),A_INK);
        if(t%major) continue;
        int n=am_band?t:t/20;
        int right=x+(n>=1000?5:n>=100?3:1);
        for(;n;n/=10,right-=4) analog_digit(right,99,n%10,A_INK);
    }
    for(int i=0;i<4;i++) ink_box(needle-4+i,85+i,8-2*i,1,A_ORANGE);
    ink_box(needle-1,89,1,10,A_ORANGE);
    ink_box(needle,89,1,10,A_RED);
    for(int k=0;k<8;k++) {
        int x=7+14*k;
        unsigned lamp=(k==selected)?A_ORANGE:((unsigned)k<station_count[am_band]?A_GREY:A_INK);
        ink_box(x+1,111,6,3,lamp);
        ink_box(x+1,111,6,1,k==selected?A_WHITE:((unsigned)k<station_count[am_band]?A_STEEL:A_INK));
    }
}

static void analog_init(void)
{
    for(int i=0;i<12;i++) panel_ink[i]=swap16(dial_colors[i]);
    wheel_angle=36;
    knob[0]=knob[1]=0;
    knob[2]=GAIN_REFERENCE;
    knob[3]=12;
    meter_level=0;
    meter_last=-100;
}






