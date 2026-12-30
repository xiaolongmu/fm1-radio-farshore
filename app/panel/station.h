/* SPDX-License-Identifier: MPL-2.0
 * Glass frequency scale. Fixed station marks, moving tuning hairline.
 * 120 x 120 logical pixels, each drawn as a 2 x 2 block. */
enum { S_GLASS=D_SOFT+1, S_INK, S_RULE, S_RUST, S_EDGE };
static void station_init(void)
{
    panel_ink[S_GLASS]=swap16(RGB(232,222,185));
    panel_ink[S_INK]=swap16(RGB(47,62,53));
    panel_ink[S_RULE]=swap16(RGB(180,176,144));
    panel_ink[S_RUST]=swap16(RGB(177,60,34));
    panel_ink[S_EDGE]=swap16(RGB(116,111,82));
}

/* Each labelled interval spans an integer number of equal divisions.
 * Interpolate only the hairline and station marks, never the ruler ticks. */
enum { SCALE_FIRST=9, SCALE_PITCH=3, SCALE_LAST=105 };
static int station_x(int tick)
{
    if(am_band) return 6+((tick-500)*27+150)/300;
    return 3+((tick-1720)*18+40)/80;
}

/* Leave one clear logical pixel either side of every decimal point. */
static void scale_number(int x,int y,int value,int places,int ink)
{
    int n=1;
    for(int v=value;v>=10;v/=10) ++n;
    int w=4*n-1+(places?2:0);
    int right=clamp(x-w/2,8,112-w)+w;
    for(int i=0;i<n;i++) {
        if(places && i==places) {
            ink_dot(right-1,y+4,ink);
            right-=2;
        }
        analog_digit(right-3,y,value%10,ink);
        value/=10;
        right-=4;
    }
}

static void station_face(void)
{
    ink_box(1,1,118,118,S_EDGE);
    ink_box(2,2,116,116,S_GLASS);
    ink_box(2,2,116,1,A_WHITE);
    ink_box(2,2,1,116,A_WHITE);
    ink_box(6,6,15,9,S_INK);
    d_text(10,8,am_band?"AM":"FM",S_GLASS);
    if(seeking()) d_text(76,8,seek.direction>0?"SEEK +":"SEEK -",S_RUST);
    d_text(103,8,am_band?"KHZ":"MHZ",S_INK);
    scale_number(60,8,am_band?dial:5*dial,am_band?0:2,S_RUST);
    ink_box(6,17,108,1,S_EDGE);
    ink_box(6,30,108,1,S_INK);
    int first_label=am_band?15:12;
    int interval=SCALE_PITCH*(am_band?9:6);
    for(int x=SCALE_FIRST;x<=SCALE_LAST;x+=SCALE_PITCH) {
        int major=(x-first_label)%interval==0;
        int len=major?4:2;
        ink_box(x,30-len,1,len,S_INK);
        ink_box(x,103-len,1,len,S_EDGE);
        if(major) {
            int index=(x-first_label)/interval;
            scale_number(x,20,am_band?600+300*index:88+4*index,0,S_INK);
        }
    }
    for(int i=0;i<6;i++) ink_box(6,35+11*i,108,1,S_RULE);
    ink_box(6,103,108,1,S_INK);
    static const unsigned char rows[2][RX_COUNT]={{3,1,4,0,5,2,4,1},{3,1,4,2}};
    for(unsigned i=0;i<station_count[am_band];i++) {
        int t=station_tick(am_band,i), x=station_x(t), y=35+11*rows[am_band][i];
        ink_box(x-3,y-1,7,3,S_INK);
        scale_number(x,y+3,am_band?t:t/2,!am_band,S_INK);
    }
    int x=station_x(dial);
    for(int y=18;y<=103;y++) {
        if(y<ay0 || y>=ay0+60) continue;
        int on_ink=cv_px[(y-ay0)*2*cv_w+2*x]==panel_ink[S_INK];
        ink_dot(x,y,on_ink ? A_RED : S_RUST);
    }
    for(int i=0;i<3;i++) ink_box(x-3+i,17+i,7-2*i,1,S_RUST);
    ink_box(x-1,103,3,2,S_RUST);
    receiver_status(106,S_EDGE,S_INK,S_RULE);
}

static void station_draw(void)
{
    for(int y=0;y<120;y+=60) {
        ax0=0; ay0=y;
        cv_begin(240,120,RGB(47,62,53));
        station_face();
        art_send();
    }
}


