/* SPDX-License-Identifier: MPL-2.0
 * Nine station playlists. Music-box C preset, matching music/decay.py. */
#define MUSIC_BOX
#define MUSIC_TRIANGLE
#define MUSIC_BASS_SCALE .5f
#define MUSIC_ROOM_RETURN .36f
#define MUSIC_FEEDBACK .96177296f,.95661450f,.95217949f,.94781452f
#include "music/music.h"
typedef struct { const MusicNote *data; unsigned count; } Track;
#define TRACK(x) {x, sizeof(x)/sizeof(x[0])}
#include "music/station_scores.h"
#include "music/pixel.h"
#include "music/pixel_scores.h"
#undef TRACK

typedef struct { const Track *tracks; unsigned count; } Playlist;
#define LIST(x) {x, sizeof(x)/sizeof(x[0])}
static const Playlist lists[2][RX_COUNT] = {
    {[1]=LIST(P02), [2]=LIST(P03), [3]=LIST(P04), [4]=LIST(P05), [5]=LIST(P06), [6]=LIST(P07), [7]=LIST(P08)},
    {[1]=LIST(A02), [2]=LIST(A03)}
};
#undef LIST
static unsigned next_track[2][RX_COUNT];
static Music show_player PLAT_POOL;
static unsigned show_lines, show_entry;
static uint32_t show_end;
static float show_fade;
static PixelState pixel_state;
static float pixel_level; /* zero selects the standard music box */

/* Keep an independent cursor per preset; advance only when a song starts. */
static int begin_music(unsigned band,unsigned slot,int spoken)
{
    if(slot>=RX_COUNT) return 0;
    const Playlist *list=&lists[band][slot];
    if(!list->count) return 0;
    if(spoken && show_entry && !pick(2)) {
        show_entry=0;
        show_lines=2+pick(2);
    }
    if(show_lines) {
        --show_lines;
        return 0;
    }
    unsigned id=next_track[band][slot];
    next_track[band][slot]=(id+1==list->count) ? 0 : id+1;
    const MusicNote *events=list->tracks[id].data;
    unsigned count=list->tracks[id].count;
    int pixel=list->tracks==P06;
    pixel_level=pixel?pixel_mix[id].gain:0.f;
    uint32_t end=pixel?pixel_mix[id].frames-VM_FS:0;
    if(!pixel) for (unsigned i=0;i<count;i++) {
        uint32_t off=events[i].start+events[i].ms*441u/10u;
        if (off>end) end=off;
    }
    /* Join an ongoing broadcast in its middle 60%. Subsequent songs start whole. */
    unsigned offset=show_entry ? end/5+pick(end*3/5) : 0;
    music_init(&show_player,events,count);
    if(pixel) pixel_seek(&show_player,&pixel_state,offset);
    else music_seek(&show_player,offset);
    show_fade=0;
    show_end=pixel?pixel_mix[id].frames:end+66150u;
    show_entry=0;
    show_lines=spoken ? 2+pick(2) : 0;
#ifdef PLAT_HOST
    fprintf(stderr,"%u %s MUSIC track=%u offset_ms=%u duration_ms=%u\n",
            plat_ms(),spoken ? styles[programme(band,slot)->voice].name : pixel?"PIXEL":(band?(slot==2?"SICILIA":"KZ"):"CLASSIC"),id,offset*10/441,(show_end-offset)*10/441);
#endif
    return 1;
}

static inline float show_audio(void)
{
    if (show_player.frame>=show_end) return 0;
    if (show_fade<1.f) show_fade+=.0005f;
    float gain=show_fade;
    unsigned remaining=show_end-show_player.frame;
    if(pixel_level>0.f){
        if(remaining<22050) gain*=remaining*(1.f/22050.f);
        return pixel_sample(&show_player,&pixel_state)*pixel_level*gain;
    }
    if (remaining<17640) gain*=remaining*(1.f/17640.f);
    return music_sample(&show_player)*gain;
}
