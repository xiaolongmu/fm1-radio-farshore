/* SPDX-License-Identifier: MPL-2.0
 * Interactive standard-time reference, without clock or daylight-saving changes. */
#include "../world/map.h"

static void world_pixel(int x,int y,uint16_t color)
{
    unsigned row=y-2*ay0;
    if(row<cv_h) cv_px[row*240+x]=swap16(color);
}

enum { W_TEXT=38,W_BLUE,W_HOT,W_COUNT=sizeof world_offsets };
static int world_index;

static void world_init(void)
{
    panel_ink[W_TEXT]=swap16(RGB(203,235,255));
    panel_ink[W_BLUE]=swap16(RGB(91,160,220));
    panel_ink[W_HOT]=swap16(RGB(255,132,16));
    for(int i=0;i<W_COUNT;i++) if(world_offsets[i]==32) world_index=i;
}

static uint16_t world_color(int q)
{
    static const uint16_t blues[]={
        RGB(36,102,176),RGB(64,145,210),RGB(34,87,161),
        RGB(50,128,202),RGB(43,99,184),RGB(70,151,224)
    };
    if(q==world_offsets[world_index]) return RGB(255,132,16);
    if(q%2) return RGB(221,248,255);
    if(q%4) return RGB(132,205,255);
    return blues[(q/4+12)%6];
}

static void world_map(void)
{
    if(!ay0) for(int z=-9;z<=14;z++)
        for(int j=42;j<=44;j++) for(int i=-3;i<=3;i++)
            world_pixel(96+z*9+i,j,world_color(z*4));
    int x=0,y=0;
    for(unsigned k=0;k<sizeof world_runs;k+=2){
        int n=world_runs[k+1],q=world_runs[k]-99;
        if(y+47>=ay0*2 && y+47<ay0*2+120){
            uint16_t base=q==-99?RGB(3,12,28):q==-98?RGB(83,126,168):world_color(q);
            for(int i=x;i<x+n;i++){
                uint16_t color=base;
                if(q==-99 && ((i+6)%9==0 || y==21 || y==48 || y==74 || y==101))
                    color=RGB(13,31,55);
                if(q==-99 && (y==74 || i==84)) color=RGB(23,48,78);
                world_pixel(i+12,y+47,color);
            }
        }
        x+=n;
        if(x==216){ x=0; ++y; }
    }
}

/* Small signed UTC offsets over the longitude graticule. */
static void world_axis(void)
{
    static const uint8_t digits[][7]={
        {14,17,17,17,17,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,4,8,8},{14,17,17,14,17,17,14}
    };
    for(int z=-8;z<=12;z+=2){

        int n=z<0?-z:z, center=96+9*z;
        int x=center-(n>=10?7:n?4:2);
        uint16_t ink=RGB(132,184,228);
        if(z){
            for(int i=0;i<3;i++) world_pixel(x+i,37,ink);
            if(z>0){ world_pixel(x+1,36,ink); world_pixel(x+1,38,ink); }
            x+=4;
        }
        for(int j=n>=10?10:1;j;j/=10,x+=6)
            for(int r=0;r<7;r++) for(int c=0;c<5;c++)
                if(digits[n/j%10][r]&(16>>c))world_pixel(x+c,34+r,ink);
    }
}

static void world_draw(void)
{
    for(int y=0;y<120;y+=60){
        ax0=0;ay0=y;
        cv_begin(240,120,RGB(3,9,22));
        if(!y){
            d_text(6,7,"WORLD",W_TEXT);
            d_text(58,7,"STANDARD TIME",W_BLUE);
            world_axis();
        }
        world_map();
        if(y){
            int q=world_offsets[world_index],a=q<0?-q:q,m=a%4*15;
            char hr[]={q<0?'-':'+','0'+a/40,'0'+a/4%10,0};
            char min[]={'0'+m/10,'0'+m%10,0};
            for(int i=0;i<W_COUNT;i++){
                int x=6+i*107/(W_COUNT-1);
                if(i==world_index) ink_box(x-1,92,3,5,W_HOT);
                else ink_box(x,94,1,world_offsets[i]%4?1:2,W_BLUE);
            }
            d_text(6,105,"UTC",W_TEXT);
            d_text(22,105,hr,W_HOT);
            ink_dot(35,106,W_HOT);ink_dot(35,108,W_HOT);
            d_text(37,105,min,W_HOT);
            d_text(87,105,"K4 ZONE",W_BLUE);
        }
        art_send();
    }
}
