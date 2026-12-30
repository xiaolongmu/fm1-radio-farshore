/* SPDX-License-Identifier: MPL-2.0
 * Front elevation of the antenna deck. The receiver owns selection and matching. */
#define ANT_BG RGB(6,46,56)
enum { T_BG=S_EDGE+1,T_EDGE,T_PLATE,T_SIDE,T_DARK,T_METAL,T_LIGHT,T_SHINE,
       T_MINT,T_SHADE,T_GOLD,T_BRONZE };
static void antenna_init(void)
{
    static const uint16_t palette[]={
        ANT_BG,RGB(66,112,118),RGB(61,101,110),RGB(30,67,78),
        RGB(5,29,37),RGB(119,163,159),RGB(183,214,201),RGB(243,244,212),
        RGB(133,237,200),RGB(70,117,125),RGB(232,184,108),RGB(153,108,59)
    };
    for(int i=0;i<12;i++) panel_ink[T_BG+i]=swap16(palette[i]);
}

/* Five by seven engraved lettering, including the socket impedance symbol. */
static void ant_label(int x,int y,const char *text,int color)
{
    static const char letters[]="ACDEHILNOPSTUVZ50-@iBFGJKMQRWXY";
    static const uint8_t rows[][7]={
        {14,17,17,31,17,17,17},{14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},
        {17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
        {16,16,16,16,16,16,31},{17,25,25,21,19,19,17},
        {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
        {31,1,2,4,8,16,31},{31,16,16,30,1,1,30},
        {14,17,17,17,17,17,14},{0,0,0,31,0,0,0},
        {14,17,17,17,17,10,27},{4,0,12,4,4,4,14},
        {30,17,17,30,17,17,30},{31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15},{7,2,2,2,2,18,12},
        {17,18,20,24,20,18,17},{17,27,21,21,17,17,17},
        {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}
    };
    for(;*text;text++,x+=6) {
        unsigned n=0;
        while(letters[n] && letters[n]!=*text) n++;
        if(!letters[n]) continue;
        for(int j=0;j<7;j++) for(int i=0;i<5;i++)
            if(rows[n][j]&(16>>i)) ink_dot(x+i,y+j,color);
    }
}

/* Use the same two axes for sockets, attachments and legends on both pages. */
enum { ANT_LEFT=32, ANT_RIGHT=87, ANT_DECK=96 };

static void ant_socket(int x,int connected)
{
    int y=ANT_DECK;
    /* The mounting nut rests entirely above the uninterrupted deck edge. */
    ink_box(x-8,y-5,17,5,T_DARK);
    ink_box(x-7,y-4,15,4,T_SIDE);
    ink_box(x-7,y-4,11,4,T_PLATE);
    ink_box(x-7,y-4,10,1,T_LIGHT);
    ink_box(x-3,y-4,1,4,T_METAL);
    ink_dot(x-3,y-4,T_SHINE);
    ink_box(x+4,y-4,1,4,T_DARK);
    ink_box(x+5,y-4,3,1,T_SHADE);
    int w=connected?6:5, top=connected?80:83;
    ink_box(x-w-1,top,2*w+3,y-5-top,T_DARK);
    for(int row=top+1;row<y-5;row+=3) {
        if(row+1<y-5) ink_box(x-w,row+1,2*w+1,1,connected?T_SIDE:T_SHADE);
        ink_box(x-w,row,2*w+1,1,connected?T_MINT:T_LIGHT);
        ink_box(x-w+1,row,3,1,T_SHINE);
        if(row+1<y-5) ink_box(x-w+1,row+1,3,1,T_METAL);
    }
    ink_box(x-4,top-4,9,4,T_DARK);
    ink_box(x-3,top-3,7,3,T_BRONZE);
    ink_box(x-3,top-3,6,2,T_GOLD);
    ink_box(x-3,top-3,4,1,T_SHINE);
}

static void ant_loop(int x)
{
    ink_box(x-3,69,7,8,T_DARK);
    ink_box(x-2,69,5,8,T_METAL);
    ink_box(x-2,70,2,7,T_LIGHT);
    ink_box(x-2,72,1,5,T_SHINE);
    /* Circular silhouette with highlights from the upper left. */
    for(int j=-25;j<=25;j++) for(int i=-25;i<=25;i++) {
        int r=i*i+j*j;
        if(r<17*17 || r>=25*25) continue;
        int light=2*i+3*j;
        int c=light<-28?T_LIGHT:light<43?T_METAL:T_SHADE;
        if(r<19*19) c=light<0?T_SHADE:T_LIGHT;
        if(r>=23*23) c=light<-26?T_SHINE:light<36?T_METAL:T_SIDE;
        if(r<18*18 || r>=24*24) c=T_DARK;
        ink_dot(x+i,47+j,c);
    }
}

static void ant_rod(int x)
{
    /* Flush telescoping sections. No raised collars at the two seams. */
    for(int y=23;y<77;y++) {
        int w=y<41?1:y<59?2:3;
        ink_box(x-w-1,y,2*w+3,1,T_DARK);
        if(y==40 || y==58) continue;
        ink_box(x-w,y,2*w+1,1,T_METAL);
        ink_box(x-w,y,w+1,1,T_LIGHT);
        ink_dot(x-w,y,T_SHINE);
        if(w>1) ink_dot(x+w,y,T_SHADE);
    }
    ink_box(x-3,19,7,5,T_DARK);
    ink_box(x-2,18,5,7,T_DARK);
    ink_box(x-2,19,5,4,T_METAL);
    ink_box(x-1,18,3,6,T_LIGHT);
    ink_box(x-2,19,3,3,T_LIGHT);
    ink_box(x-1,18,3,1,T_SHINE);
    ink_box(x-2,19,1,2,T_SHINE);
}

static void antenna_header(int analyzer)
{
    ant_label(6,5,antenna==RX_DONUT?"DONUT":"TELESCOPIC",T_MINT);
    ant_label(97,5,analyzer?"VNA":"ANT",T_LIGHT);
    ink_box(6,15,108,1,T_EDGE);
}

static void antenna_draw(void)
{
    int loop=antenna==RX_DONUT;
    for(int y=0;y<120;y+=60) {
        ax0=0; ay0=y;
        cv_begin(240,120,ANT_BG);
        if(!y) antenna_header(0);
        if(loop) ant_loop(ANT_RIGHT); else ant_rod(ANT_LEFT);
        if(y) {
            ant_socket(ANT_LEFT,!loop);
            ant_socket(ANT_RIGHT,loop);
            ink_box(6,ANT_DECK,108,7,T_PLATE);
            ink_box(6,ANT_DECK,108,1,T_LIGHT);
            ant_label(ANT_LEFT-11,106,"50 @",loop?T_LIGHT:T_MINT);
            ant_label(ANT_RIGHT-11,106,"Hi-Z",loop?T_MINT:T_LIGHT);
        }
        art_send();
    }
}
