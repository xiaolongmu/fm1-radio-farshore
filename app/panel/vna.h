/* SPDX-License-Identifier: MPL-2.0
 * Simulated reflection coefficient, not measured RF data. No audio state
 * or programme randomness is consumed here. Chart uses native LCD pixels. */
enum { VNA_R=80, VNA_N=12 };
enum { VNA_GREEN=T_BRONZE+1, VNA_YELLOW };
static void vna_init(void)
{
    panel_ink[VNA_GREEN]=swap16(RGB(32,255,72));
    panel_ink[VNA_YELLOW]=swap16(RGB(255,240,0));
}
typedef struct { int x,y; } vna_point;

/* Thirteen equally spaced frequency anchors per band, in disk coordinates.
 * Positive screen y is negative reactance. */
static const int8_t vna_paths[2][2][VNA_N+1][2]={
    { /* FM: whip, loop */
      {{-24,17},{-22,6},{-16,-4},{-6,-9},{5,-7},{14,3},{14,16},
       {2,32},{-20,36},{-41,21},{-49,-9},{-30,-44},{27,-57}},
      {{-60,32},{-63,11},{-59,-12},{-51,-31},{-36,-46},{-15,-57},{10,-61},
       {34,-55},{51,-41},{65,-17},{66,8},{58,31},{43,49}} },
    { /* AM: whip, loop */
      {{53,-46},{64,-27},{68,-4},{64,19},{54,38},{37,54},{14,62},
       {-11,65},{-34,57},{-48,40},{-53,22},{-56,1},{-63,-22}},
      {{12,-4},{6,-10},{-3,-13},{-12,-11},{-19,-5},{-22,4},{-20,16},
       {0,44},{40,43},{59,2},{32,-48},{-27,-53},{-59,21}} }
};

static vna_point vna_q5(int index,int fraction)
{
    const int8_t (*path)[2]=vna_paths[am_band][antenna];
    int a=index>0?index-1:0, d=index+2>VNA_N?VNA_N:index+2;
    int v[2];
    /* Catmull-Rom interpolation in Q10. */
    for(int j=0;j<2;j++){
        int p=path[a][j],q=path[index][j],r=path[index+1][j],s=path[d][j];
        int k=(-p+3*q-3*r+s)*fraction+(2*p-5*q+4*r-s)*1024;
        k=k*fraction/1024+(r-p)*1024;
        k=k*fraction/1024+2*q*1024;
        v[j]=(k+(k<0?-32:32))/64;
    }
    return (vna_point){v[0],v[1]};
}

static vna_point vna_at(int index,int fraction)
{
    vna_point p=vna_q5(index,fraction);
    return (vna_point){(p.x+(p.x<0?-16:16))/32,(p.y+(p.y<0?-16:16))/32};
}

/* Rectangular S11 LOGMAG sweep. Ten frequency divisions, eight 4 dB
 * divisions from 0 to -32 dB. Sample before rounding to LCD coordinates. */
enum { SWEEP_LEFT=10, SWEEP_WIDTH=220, SWEEP_TOP=40, SWEEP_BOTTOM=200 };
static uint8_t sweep_y[SWEEP_WIDTH+1];

static int vna_log_y(vna_point p)
{
    /* Squared Q5 radius at each dB: (32*80)^2 * 10^(-n/10). */
    static const int power[]={
        6553600,5205710,4135042,3284581,2609035,2072430,1646190,1307615,1038676,825049,655360,520571,413504,328458,260904,207243,164619,130762,103868,82505,65536,52057,41350,32846,26090,20724,16462,13076,10387,8250,6554,5206,4135
    };
    int r=p.x*p.x+p.y*p.y;
    if(r>=power[0]) return SWEEP_TOP;
    for(int n=0;n<32;n++) {
        if(r<power[n+1]) continue;
        int part=20*(power[n]-r)/(power[n]-power[n+1]);
        return SWEEP_TOP+(20*n+part+2)/4;
    }
    return SWEEP_BOTTOM;
}

static void vna_sweep_prepare(void)
{
    static int cached=-1;
    int key=2*am_band+antenna;
    if(cached==key) return;
    for(int x=0;x<=SWEEP_WIDTH;x++){
        int t=x*VNA_N*1024/SWEEP_WIDTH;
        int i=x==SWEEP_WIDTH ? VNA_N-1 : t/1024;
        sweep_y[x]=vna_log_y(vna_q5(i,t-1024*i));
    }
    cached=key;
}

static void sweep_pixel(int x,int y,uint16_t color)
{
    unsigned row=y-2*ay0;
    if(row<cv_h) cv_px[row*cv_w+x]=color;
}

static void vna_rect_grid(void)
{
    uint16_t dim=swap16(RGB(25,43,48));
    for(int x=10;x<=230;x+=22)
        for(int y=40;y<=200;y++) sweep_pixel(x,y,dim);
    for(int y=40;y<=200;y+=20)
        for(int x=10;x<=230;x++) sweep_pixel(x,y,dim);
}

static void vna_sweep(int cursor)
{
    for(int y=40;y<=200;y+=4) sweep_pixel(cursor+SWEEP_LEFT,y,panel_ink[T_SHADE]);
    for(int x=0;x<=SWEEP_WIDTH;x++){
        int y=sweep_y[x],end=x<SWEEP_WIDTH?sweep_y[x+1]:y;
        int step=y>end?-1:1;
        do {
            sweep_pixel(x+SWEEP_LEFT,y,panel_ink[VNA_YELLOW]);
            y+=step;
        } while(step>0 ? y<end : y>end);
    }
}

static void vna_diamond(int cursor)
{
    for(int j=-4;j<=4;j++){
        int width=4-(j<0?-j:j);
        for(int i=-width;i<=width;i++)
            sweep_pixel(cursor+SWEEP_LEFT+i,sweep_y[cursor]+j,
                        (i==-width || i==width)?0:panel_ink[VNA_YELLOW]);
    }
}

static void vna_pixel(int x,int y,int ink)
{
    unsigned row=y+120-2*ay0;
    if(row<cv_h && x*x+y*y<=(VNA_R+1)*(VNA_R+1))
        cv_px[row*cv_w+120+x]=panel_ink[ink];
}

static void vna_circle(int cx,int cy,int r,int ink)
{
    int x=r,y=0,err=1-r;
    while(x>=y) {
        vna_pixel(cx+x,cy+y,ink); vna_pixel(cx+x,cy-y,ink);
        vna_pixel(cx-x,cy+y,ink); vna_pixel(cx-x,cy-y,ink);
        vna_pixel(cx+y,cy+x,ink); vna_pixel(cx+y,cy-x,ink);
        vna_pixel(cx-y,cy+x,ink); vna_pixel(cx-y,cy-x,ink);
        ++y;
        if(err<0) err+=2*y+1;
        else { --x; err+=2*(y-x)+1; }
    }
}

static void vna_grid(void)
{
    /* Resistance circles touch the right pole. Reactance arcs are
     * centered on its tangent and clipped to the unit disk. */
    static const int resistance[]={67,53,40,27,13};
    static const int reactance[]={400,160,80,40,16};
    for(int i=0;i<5;i++) {
        int r=resistance[i], x=reactance[i];
        vna_circle(VNA_R-r,0,r,T_EDGE);
        vna_circle(VNA_R,x,x,T_EDGE);
        vna_circle(VNA_R,-x,x,T_EDGE);
    }
    for(int x=-VNA_R;x<=VNA_R;x++) vna_pixel(x,0,T_METAL);
    vna_circle(0,0,VNA_R,T_LIGHT);
}

static void vna_disc(vna_point p,int radius,int ink)
{
    for(int y=-radius;y<=radius;y++) for(int x=-radius;x<=radius;x++)
        if(x*x+y*y<=radius*radius+radius/2) vna_pixel(p.x+x,p.y+y,ink);
}

static void vna_trace(void)
{
    vna_point a=vna_at(0,0);
    for(int i=0;i<VNA_N;i++) for(int j=1;j<=16;j++) {
        vna_point b=vna_at(i,j*64);
        int dx=b.x-a.x,dy=b.y-a.y;
        int n=dx<0?-dx:dx;
        if(dy>n) n=dy;
        if(-dy>n) n=-dy;
        for(int k=0;k<n;k++)
            vna_pixel(a.x+(dx*k+(dx<0?-n:n)/2)/n,
                      a.y+(dy*k+(dy<0?-n:n)/2)/n,VNA_GREEN);
        a=b;
    }
    vna_pixel(a.x,a.y,VNA_GREEN);
}

static int vna_tick;

static void vna_footer(vna_point p)
{
    /* Compute simulated SWR from the same radius as the plotted marker. */
    int square=p.x*p.x+p.y*p.y,r=0;
    while(r<VNA_R-1 && r*r+r<square) ++r;
    int swr=(10*(VNA_R+r)+(VNA_R-r)/2)/(VNA_R-r);
    ink_box(6,104,108,1,T_EDGE);
    d_text(6,109,am_band?"AM":"FM",T_MINT);
    unsigned band=am_band;
    scale_number(26,109,band?vna_tick:5*vna_tick,band?0:2,T_SHINE);
    d_text(39,109,am_band?"KHZ":"MHZ",T_LIGHT);
    d_text(65,109,"SIM",T_METAL);
    d_text(81,109,"SWR",T_LIGHT);
    scale_number(104,109,swr,1,D_GOLD);
}

static void vna_draw(void)
{
    int span=am_band?1071:410;
    int t=(vna_tick-(am_band?531:1750))*VNA_N*1024/span;
    int i=t==VNA_N*1024?VNA_N-1:t/1024;
    vna_point marker=vna_at(i,t-i*1024);
    int cursor=((vna_tick-(am_band?531:1750))*SWEEP_WIDTH+span/2)/span;
    vna_sweep_prepare();
    for(int y=0;y<120;y+=60){
        ax0=0; ay0=y;
        cv_begin(240,120,C_BLACK);
        if(!y) antenna_header(1);
        vna_rect_grid();
        vna_grid();
        vna_sweep(cursor);
        vna_trace();
        vna_diamond(cursor);
        vna_disc(marker,3,T_DARK);
        vna_disc(marker,2,VNA_GREEN);
        if(y) vna_footer(marker);
        art_send();
    }
}

