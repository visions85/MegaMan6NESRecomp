/* Native MM6 equipment, palette and CHR-RAM descriptors remain authoritative. */
#include "mm6_proto.h"
#include "mm6_world.h"
#include "mm6_wide.h"
#include "mm6_coop.h"
#include "mm6_charge.h"
#include "mm6_net.h"
#include "mm6_menu.h"
#include "mm6_crossover.h"
#include "mm6_select.h"
#include "mm6_weapons.h"
#include "mm6_wname.h"
#include "mm6_tanks.h"
#include "cyc_core.h"
#include "cyc_host_extras.h"
#include "cyc_host.h"
#include "cyc_tcp.h"
#ifdef CYC_WITH_RECOMP_UI
#include "recomp_runtime_ui.h"
#endif
#include "cyc_input.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include "logical_input.h"
#include "mod_runtime.h"
#include "cyc_widescreen.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include "mm6_save.h"
#include "mm6_music.h"
#include "mm6_options.h"
static void audio_mix(void *ctx,int16_t *s,size_t n){(void)ctx;mm6_music_mix(s,n);}
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define R(a) cyc_mod_peek((uint16_t)(a))
#define P(a,v) cyc_mod_poke((uint16_t)(a),(uint8_t)(v))
/* buster: the X button (CYC_GAME_X) holds the plain buster whatever weapon is
 * equipped. 1 wanted, 2 on (B is held for the player while X is), 3 X let go
 * (the game sees B released: a charged shot fires), 4 put the stashed weapon
 * back (dispatch, a frame later). slide: the Y button (CYC_GAME_Y) is Down +
 * a fresh A for one frame; with A already held, A is let go for a frame first
 * (slide = 1: press next frame). tank: the Z button (CYC_GAME_Z) was pressed, the
 * equipped tank is used at the next dispatch (mm6_tanks.c). Offline only: X, Y
 * and Z read 0 in a netplay room. */
enum {BUSTER_IDLE,BUSTER_WANT,BUSTER_ON,BUSTER_RELEASED,BUSTER_RESTORE};
typedef struct {char magic[4];uint8_t on,previous,pending,hurt;uint64_t changes;uint8_t buster,stash,slide,tank,tank_held,spare[3];} Controls;
#define CONTROLS_V3 16   /* "M6W3" states: no buster fields */
_Static_assert(sizeof(Controls)==24 && offsetof(Controls,buster)==CONTROLS_V3,"Controls layout");
static Controls s_players[2];
#define S (s_players[mm6_coop_seat()])
static int s_on;
static int s_proto_on,s_proto_mode=1,s_proto_start=1;
static int s_coop,s_roster,s_view_preference;
int mm6_host_view_preference(void){return s_view_preference;}
void mm6_host_view_set(int mode){s_view_preference=mode;mm6_coop_view_set(mode);}
static uint8_t *s_cart;
static size_t s_size;
static FILE *s_log;
static int s_wide,s_flicker;
static unsigned s_lines;
static char s_aspect[16]="fit";
static unsigned prg(unsigned bank,unsigned address) {
    size_t at=(size_t)bank*8192+(address&8191);
    return at<s_size?s_cart[at]:255;
}
unsigned mm6_controls_prg(unsigned bank,unsigned address){return prg(bank,address);}
static int graphics(unsigned id,int commit,uint8_t *decoded) {
    /* C95C: count in 16-byte units, destination in 16-byte units, a 9-bit
     * source offset in 16-byte units, and the physical source PRG bank. */
    unsigned descriptor=0x8000+4*id;
    unsigned count=prg(0x37,descriptor)*16,dest=prg(0x37,descriptor+1)*16;
    unsigned low=prg(0x37,descriptor+2),flags=prg(0x37,descriptor+3);
    dest|=(flags&128)<<5;
    size_t source=(size_t)((flags&126)>>1)*8192+(low|((flags&1)<<8))*16;
    if(!count || source+count>s_size || dest+count>8192)return 0;
    if(decoded){
        if(dest<0x1000 || dest+count>0x1800)return 0;
        memcpy(decoded+dest-0x1000,s_cart+source,count);
    }
    if(commit)for(unsigned i=0;i<count;i++)if(!cyc_mod_chr_poke((uint16_t)(dest+i),s_cart[source+i]))return 0;
    return 1;
}
static int palette(unsigned id,uint8_t out[32]) {
    /* C9EF: bit6 inserts the universal color, bit7 ends the packet. */
    unsigned pointer=prg(0x37,0x9000+id)|(prg(0x37,0x9100+id)<<8);
    if(pointer<0x8000 || pointer>=0xa000)return 0;
    unsigned at=prg(0x37,pointer);
    for(unsigned i=1;i<=65 && pointer+i<0xa000;i++) {
        unsigned value=prg(0x37,pointer+i);
        if(value&64){if(at>=32)return 0;out[at++]=15;}
        if(at>=32)return 0;
        out[at++]=(uint8_t)(value&63);
        if(value&128)return 1;
    }
    return 0;
}
int mm6_controls_restore_graphics(void) {
    /* Retail 95CC..95F5 reloads this same base/form and weapon packet.
     * The two native personal pools share one physical CHR-RAM window. */
    unsigned form=R(0x9B),weapon=R(0x699);
    if(!s_cart || form>2 || weapon>9)return 0;
    unsigned base=prg(0x38,0x96C7+form),extra=prg(0x3F,0xF708+weapon);
    if(!graphics(base,0,NULL) || (weapon && !graphics(extra,0,NULL)))return 0;
    return graphics(base,1,NULL) && (!weapon || graphics(extra,1,NULL));
}
int mm6_controls_read_graphics(uint8_t out[2048]) {
    unsigned form=R(0x9B),weapon=R(0x699);
    if(!s_cart || !out || form>2 || weapon>9)return 0;
    unsigned base=prg(0x38,0x96C7+form),extra=prg(0x3F,0xF708+weapon);
    return graphics(base,0,out) && (!weapon || graphics(extra,0,out));
}
int mm6_controls_palette_colors(int seat,int id,uint8_t out[8]){
    uint8_t colors[32];for(int i=0;i<32;i++)colors[i]=R(0x360+i);
    for(int i=0;i<8;i++)colors[16+i]=(uint8_t)mm6_coop_read(seat,0x370+i);
    if(!s_cart || id<0 || id>255 || !palette((unsigned)id,colors))return 0;
    memcpy(out,colors+16,8);return 1;
}
static int safe_for(int seat) {
    /* Native Start is evaluated here only in the live player loop. The
     * frozen bit marks the retail menu; nonzero 9B is a Rush adapter form. */
    if(mm6_coop_enabled() && (!mm6_coop_ready() || (R(0x3B7)&2)))return 0;
    return s_cart && mm6_coop_read(seat,0x3A0) && mm6_coop_read(seat,0x3E5)<28 && !s_players[seat].hurt &&
        !mm6_proto_swapping() && !mm6_coop_read(seat,0x9A) && !mm6_coop_read(seat,0x9B) && !(mm6_coop_read(seat,0x3B7)&2);
}
static int safe(void){return safe_for(mm6_coop_seat());}
int mm6_controls_hurt(void) {return S.hurt;}
int mm6_controls_restore_palette(void) {
    uint8_t colors[32];for(int i=0;i<32;i++)colors[i]=R(0x360+i);
    if(!palette(R(0xae),colors))return 0;
    for(int i=0;i<32;i++)P(0x360+i,colors[i]);P(0x46,R(0x46)+1);return 1;
}
static int hurt_begin(uint16_t address) {(void)address;S.hurt=1;S.pending=0;return 0;}
static int hurt_end(uint16_t address) {
    S.hurt=0;S.pending=0;
    if(address==0x802D){S.buster=BUSTER_IDLE;S.stash=0;mm6_coop_arrival();}
    return 0;
}
/* Equip $0699 value `next`: an MM6 weapon 0-9, or a crossover weapon (>9,
 * mm6_weapons.c), which runs on the buster's base graphics and palette.
 * cancel: native 9617/9624, the personal firing task and its actors (slots
 * 1-7, crossover shots included) go, as a menu change does. */
static int equip(int next,int cancel) {
    int current=R(0x699),native=next>9?0:next;
    if(next==current)return 0;
    unsigned base_graphics=prg(0x38,0x96c7),weapon_graphics=prg(0x3f,0xf708+native);
    unsigned base_palette=prg(0x38,0x96ca),weapon_palette=prg(0x38,0x962f+native);
    uint8_t colors[32];for(int i=0;i<32;i++)colors[i]=R(0x360+i);
    if(!graphics(base_graphics,0,NULL) || (native && !graphics(weapon_graphics,0,NULL)) ||
        !palette(base_palette,colors) || (native && !palette(weapon_palette,colors)))return 0;
    if(!graphics(base_graphics,1,NULL) || (native && !graphics(weapon_graphics,1,NULL)))return 0;
    if(cancel){
        P(0xa5,255);P(0x9e,0);P(0x22,0);
        for(int slot=1;slot<=7;slot++)P(0x3a0+slot,0);
    }
    if(current>9)mm6_weapons_leave();
    P(0x699,native);
    for(int i=0;i<32;i++)P(0x360+i,colors[i]);
    P(0xae,native?weapon_palette:base_palette);P(0x46,R(0x46)+1);
    if(next>9)mm6_weapons_equip(next,cancel);
    S.changes++;return 1;
}
/* the menu name of a $0699 / mm6_weapons_cycle() value */
static const char *weapon_name(int v) {
    static const char *const mm6[10]={"M.BUSTER","Y.SPEAR","W.STORM","B.ATTACK","F.BLAST","PLANT.B","KNIGHT.C","SILVER.T","C.FLASH","BEAT"};
    if(v>=0 && v<=9)return mm6[v];
    int k=mm6_weapons_value_k(v);
    return k?mm6_weapons_name(k):NULL;
}
static int dispatch(uint16_t address) {
    (void)address;
    if(mm6_proto_dispatch()){S.pending=0;return 1;}
    unsigned fresh=S.pending,tank=S.tank;S.pending=0;S.tank=0;
    if(!s_on || !safe())return 0;
    if(tank){mm6_tanks_button(mm6_coop_seat());return 0;}
    if(S.buster==BUSTER_WANT){
        if(mm6_weapons_busy())return 0;
        /* MM5 weapons share $0699 = $3E: keep mm6_weapons_cycle()'s own value for this one */
        S.stash=(uint8_t)(R(0x699)>9?mm6_weapons_cycle(mm6_weapons_cycle(R(0x699),1),-1):R(0x699));
        mm6_wname_hide();
        if(S.stash)equip(0,1);
        S.buster=BUSTER_ON;return 0;
    }
    if(S.buster==BUSTER_RESTORE){
        if(mm6_weapons_busy())return 0;
        if(S.stash && !R(0x699))equip(S.stash,0);   /* the buster's shots stay out */
        S.buster=BUSTER_IDLE;S.stash=0;return 0;
    }
    if(S.buster || (fresh!=CYC_GAME_L && fresh!=CYC_GAME_R) || mm6_weapons_busy())return 0;
    int current=R(0x699),next=mm6_weapons_cycle(current,fresh==CYC_GAME_L?-1:1);
    if(next!=current && equip(next,1))mm6_wname_show(weapon_name(next));
    return 0;
}
void mm6_controls_refresh(void) {
    int active=s_on || mm6_proto_enabled() || mm6_coop_enabled();
    nes_mod_set_function_hook_enabled("mm6.player.inventory",active);
    nes_mod_set_function_hook_enabled("mm6.controls.hurt",active);
    nes_mod_set_function_hook_enabled("mm6.controls.hurt-end",active);
    nes_mod_set_function_hook_enabled("mm6.controls.arrival",active);
}
static void enabled(int on) {s_on=on!=0;mm6_wname_enable(s_on);for(int i=0;i<2;i++)s_players[i].previous=s_players[i].pending=0;mm6_controls_refresh();}
static void input(void *ctx,uint8_t buttons[2]) {
    (void)ctx;
    for(int i=0;i<2;i++){
        Controls *p=&s_players[i];
        unsigned game=i && !mm6_coop_enabled()?0:nes_input_game_buttons(i+1);
        unsigned held=game&(CYC_GAME_L|CYC_GAME_R),fresh=held&~p->previous,x=game&CYC_GAME_X,y=game&CYC_GAME_Y;
        unsigned slide=y && !(p->previous&CYC_GAME_Y);
        if(!s_on || held==(CYC_GAME_L|CYC_GAME_R) || !safe_for(i) || mm6_tanks_busy())p->pending=0;
        else if(fresh)p->pending=(uint8_t)fresh;
        p->previous=(uint8_t)(held|x|y);
        if(!s_on || !safe_for(i) || mm6_tanks_busy())p->tank=0;
        else if((game&CYC_GAME_Z) && !p->tank_held)p->tank=1;
        p->tank_held=(game&CYC_GAME_Z)?1:0;
        if(!s_on || !safe_for(i))p->slide=0;
        else if(p->slide){p->slide=0;buttons[i]|=0x84;}              /* Down + A */
        else if(slide && (buttons[i]&0x80)){p->slide=1;buttons[i]&=(uint8_t)~0x80u;}
        else if(slide)buttons[i]|=0x84;
        if(!s_on)p->buster=BUSTER_IDLE;
        else if(x){
            if(p->buster>=BUSTER_RELEASED)p->buster=BUSTER_ON;
            else if(p->buster==BUSTER_IDLE && safe_for(i))p->buster=BUSTER_WANT;
            if(p->buster==BUSTER_ON)buttons[i]|=0x40;           /* NES B */
        }
        else if(p->buster==BUSTER_WANT)p->buster=BUSTER_IDLE;
        else if(p->buster==BUSTER_ON)p->buster=BUSTER_RELEASED;
        else if(p->buster==BUSTER_RELEASED)p->buster=BUSTER_RESTORE;
    }
    mm6_menu_input(buttons);mm6_coop_input(buttons);
}
/* Mega Man NES Remix needs all six games: MM6 is the base cartridge (checked by the engine), MM1-MM5
 * come from --mm-rom-dir DIR or --mmN-rom FILE (matched by checksum). Without any one of them the game
 * does not start: the error goes to stderr and, in a window, to a message box. */
static void require_all_games(void) {
    static int checked;
    if(checked++)return;
    static const char *const names[5]={"Mega Man (USA)","Mega Man 2 (USA)","Mega Man 3 (USA)","Mega Man 4 (USA) (Rev 1 or Rev 0)","Mega Man 5 (USA)"};
    const int have[5]={mm6_crossover_has_mm1(),mm6_crossover_has_mm2(),mm6_crossover_has_mm3(),mm6_crossover_has_mm4(),mm6_crossover_has_mm5()};
    char text[1024];int n=snprintf(text,sizeof text,"Mega Man NES Remix needs all six Mega Man games (USA).\n\nMissing:\n");
    int missing=0;
    for(int i=0;i<5;i++)if(!have[i]){missing++;n+=snprintf(text+n,sizeof text-(size_t)n,"  %s\n",names[i]);}
    if(!missing)return;
    snprintf(text+n,sizeof text-(size_t)n,"\nPut the .nes files in one folder with Mega Man 6 and start the game with --mm-rom-dir FOLDER.");
    fprintf(stderr,"[remix] %s\n",text);
    if(!cyc_mod_headless())cyc_sdl_error_box("Mega Man NES Remix: games missing",text);
    exit(1);
}
static void power(void *ctx) {
    (void)ctx;require_all_games();memset(s_players,0,sizeof s_players);mm6_coop_power();mm6_proto_power();mm6_wide_power();free(s_cart);s_cart=NULL;
    mm6_crossover_power();
    mm6_select_power();
    s_size=cyc_mod_copy_cart_payload(NULL,0);
    if(s_size>=0x80000) {
        s_cart=malloc(s_size);
        if(s_cart && cyc_mod_copy_cart_payload(s_cart,s_size)!=s_size){free(s_cart);s_cart=NULL;}
    }
    if(!cyc_set_extra_scanlines(s_lines))fprintf(stderr,"[Mods] MM6 extra CPU budget is unavailable for this cartridge\n");
}
static void state_loaded(void *ctx){(void)ctx;cyc_set_extra_scanlines(s_lines);}
void mm6_title_frame(void);   /* mm6_title.c: START/A skips the copyright screen and CAPCOM logo */
void mm6_skip_frame(void);    /* mm6_skip.c: A held 3 s skips an ending */
static void end(void *ctx) {
    (void)ctx;mm6_title_frame();mm6_skip_frame();if(!safe())S.pending=0;mm6_proto_end();mm6_coop_end();mm6_charge_end();mm6_menu_frame();mm6_crossover_frame(cyc_ring_frame);mm6_music_frame();mm6_tanks_frame();mm6_options_frame_end();
    char fields[512],coop[2048],wide[256];mm6_proto_json(fields,sizeof fields);mm6_coop_json(coop,sizeof coop);mm6_wide_json(wide,sizeof wide);
    if(s_log)fprintf(s_log,"{\"frame\":%u,\"weapon\":%u,\"form\":%u,\"terrain\":%u,\"pose_kind\":%u,\"hurt\":%u,\"hp\":%u,\"charge\":%u,\"held\":%u,\"cpu_lines\":%u,\"changes\":%llu,\"tanks\":[%u,%u,%u],%s,%s,%s}\n",
        cyc_ring_frame,R(0x699),R(0x9b),R(0xa7),R(0x94),S.hurt,R(0x3e5),R(0x9e),S.previous,cyc_extra_scanlines(),(unsigned long long)S.changes,R(0x6A1),mm6_tanks_w(),mm6_tanks_m(),fields,coop,wide);
}
static bool option(void *ctx,const char *name,const char *value) {
    (void)ctx;
    if(mm6_net_locked() && strcmp(name,"--coop-view"))return false;
    mm6_net_note_option(name);
    if(!strcmp(name,"--mm6-coop-poke"))return mm6_coop_test_poke(value)!=0;
    if(!strcmp(name,"--coop-wait")){
        if(strcmp(value,"either") && strcmp(value,"both"))return false;
        mm6_coop_wait_set(!strcmp(value,"both"));return true;
    }
    if(!strcmp(name,"--coop-view")){
        int mode=!strcmp(value,"shared")?0:!strcmp(value,"split")?1:!strcmp(value,"player1")?2:!strcmp(value,"player2")?3:-1;
        if(mode<0 || !mm6_net_view_allowed(mode))return false;mm6_host_view_set(mode);return true;
    }
    if(!strcmp(name,"--coop") || !strcmp(name,"--coop-roster")) {
        if(!strcmp(name,"--coop")) {
            if(strcmp(value,"on") && strcmp(value,"off"))return false;
            s_coop=!strcmp(value,"on");
        }else{
            if(strcmp(value,"megaman-protoman") && strcmp(value,"protoman-megaman"))return false;
            s_roster=!strcmp(value,"protoman-megaman");
        }
        if(!mm6_proto_set(s_proto_on || s_coop,s_proto_mode,s_proto_start))return false;
        mm6_coop_set(s_coop,s_roster);mm6_controls_refresh();return true;
    }
    if(!strcmp(name,"--mm6-controls-log")){if(s_log)fclose(s_log);s_log=fopen(value,"w");return s_log!=NULL;}
    if(!strcmp(name,"--mm2-rom")){mm6_select_add_rom(value,2);return mm6_crossover_set_mm2_rom(value);}
    if(!strcmp(name,"--mm1-rom")){mm6_select_add_rom(value,1);return mm6_crossover_set_mm1_rom(value);}
    if(!strcmp(name,"--mm3-rom")){mm6_select_add_rom(value,3);return mm6_crossover_set_mm3_rom(value);}
    if(!strcmp(name,"--mm4-rom")){mm6_select_add_rom(value,4);return mm6_crossover_set_mm4_rom(value);}
    if(!strcmp(name,"--mm5-rom")){mm6_select_add_rom(value,5);return mm6_crossover_set_mm5_rom(value);}
    if(!strcmp(name,"--mm-rom-dir"))return mm6_select_add_dir(value);
    if(!strcmp(name,"--progress-file"))return mm6_save_set_path(value);
    if(!strcmp(name,"--mm2-stage"))return mm6_crossover_set_stage(value);
    if(!strcmp(name,"--mm2-dump"))return mm6_crossover_set_dump(value);
    if(!strcmp(name,"--mm2-checkpoint"))return mm6_crossover_set_checkpoint(value);
    if(!strcmp(name,"--world-audit"))return mm6_world_audit_file(value)!=0;
    if(!strcmp(name,"--wide")){
        if(strcmp(value,"on") && strcmp(value,"off"))return false;
        s_wide=!strcmp(value,"on");mm6_view_wide(s_wide,s_aspect);return true;
    }
    if(!strcmp(name,"--aspect")){
        if(strcmp(value,"fit") && strcmp(value,"stock") && strcmp(value,"16-9") && strcmp(value,"21-9") && strcmp(value,"32-9"))return false;
        snprintf(s_aspect,sizeof s_aspect,"%s",value);mm6_view_wide(s_wide,s_aspect);return true;
    }
    if(!strcmp(name,"--no-flicker")){
        if(strcmp(value,"on") && strcmp(value,"off"))return false;
        s_flicker=!strcmp(value,"on");mm6_view_no_flicker(s_flicker);return true;
    }
    if(!strcmp(name,"--slowdown-reduction")){
        if(strcmp(value,"on") && strcmp(value,"off"))return false;
        s_lines=!strcmp(value,"on")?262:0;cyc_set_extra_scanlines(s_lines);return true;
    }
    if(!strcmp(name,"--protoman")) {
        if(strcmp(value,"on") && strcmp(value,"off"))return false;
        s_proto_on=!strcmp(value,"on");return mm6_proto_set(s_proto_on || s_coop,s_proto_mode,s_proto_start);
    }
    if(!strcmp(name,"--proto-mode") || !strcmp(name,"--proto-start")) {
        if(strcmp(value,"megaman") && strcmp(value,"protoman"))return false;
        if(!strcmp(name,"--proto-mode"))s_proto_mode=!strcmp(value,"protoman");else s_proto_start=!strcmp(value,"protoman");
        return mm6_proto_set(s_proto_on || s_coop,s_proto_mode,s_proto_start);
    }
    if(strcmp(name,"--weapon-cycle") || (strcmp(value,"on") && strcmp(value,"off")))return false;
    enabled(!strcmp(value,"on"));return true;
}
static int get(uint8_t *out,int capacity) {
    if(capacity<sizeof s_players)return -1;
    for(int i=0;i<2;i++){memcpy(s_players[i].magic,"M6W4",4);s_players[i].on=(uint8_t)s_on;}
    memcpy(out,s_players,sizeof s_players);return sizeof s_players;
}
static int valid(const uint8_t *in,int len) {
    if(!len)return !s_on;
    int old=len==2*CONTROLS_V3;
    if(!in || (len!=sizeof s_players && !old))return 0;
    Controls p[2];memset(p,0,sizeof p);
    for(int i=0;i<2;i++)memcpy(&p[i],in+i*(old?CONTROLS_V3:(int)sizeof(Controls)),old?CONTROLS_V3:sizeof(Controls));
    for(int i=0;i<2;i++)if(memcmp(p[i].magic,old?"M6W3":"M6W4",4) || p[i].on!=s_on || p[i].previous>15 || p[i].slide>1 || p[i].pending>3 ||
        p[i].hurt>1 || p[i].buster>BUSTER_RESTORE || p[i].tank>1 || p[i].tank_held>1)return 0;
    return 1;
}
static int set(const uint8_t *in,int len) {
    if(!valid(in,len))return 0;
    memset(s_players,0,sizeof s_players);
    int old=len==2*CONTROLS_V3;
    for(int i=0;i<2 && len;i++)memcpy(&s_players[i],in+i*(old?CONTROLS_V3:(int)sizeof(Controls)),old?CONTROLS_V3:sizeof(Controls));
    return 1;
}
static void reset(void){if(mm6_net_locked())return;enabled(0);s_coop=0;mm6_coop_set(0,s_roster);mm6_coop_wait_set(0);s_proto_on=0;mm6_proto_set(0,s_proto_mode,s_proto_start);s_flicker=0;mm6_view_no_flicker(0);s_lines=0;cyc_set_extra_scanlines(0);s_wide=0;mm6_view_wide(0,s_aspect);}
static void activate(void){enabled(1);}
static void no_flicker(void){if(mm6_net_locked())return;s_flicker=1;mm6_view_no_flicker(1);}
static int option_value(const char *package,const char *feature,const char *key,const char *wanted,const char *fallback){
    char value[32];if(!nes_mod_option_value(package,feature,key,value,sizeof value))snprintf(value,sizeof value,"%s",fallback);return !strcmp(value,wanted);
}
static void proto_activate(void){
    if(mm6_net_locked())return;
    const char *id="mega-man-6-usa.character.protoman";
    s_proto_on=1;s_proto_mode=option_value(id,"protoman","mode","protoman","protoman");
    s_proto_start=option_value(id,"protoman","start","protoman","protoman");
    mm6_proto_set(1,s_proto_mode,s_proto_start);
}
static void coop_activate(void){
    if(mm6_net_locked())return;const char *id="mega-man-6-usa.coop";
    s_coop=1;s_roster=option_value(id,"coop","player-one","protoman","megaman");
    mm6_coop_wait_set(option_value(id,"coop","wait-for-both","both","either"));
    mm6_proto_set(1,s_proto_mode,s_proto_start);mm6_coop_set(1,s_roster);
    int view=option_value(id,"coop","coop-view","split","shared")?1:option_value(id,"coop","coop-view","p1","shared")?2:option_value(id,"coop","coop-view","p2","shared")?3:0;
    mm6_host_view_set(view);mm6_controls_refresh();
}
/* Mega Man 6's projection on the engine's Widescreen mod (cyc_widescreen.h). */
static void engine_widescreen(void *ctx,bool on,const char *aspect){
    (void)ctx;if(mm6_net_locked())return;
    if(!on){s_wide=0;mm6_view_wide(0,s_aspect);return;}
    snprintf(s_aspect,sizeof s_aspect,"%s",aspect?aspect:"fit");s_wide=1;mm6_view_wide(1,s_aspect);
}
static const CycWidescreen s_engine_widescreen={engine_widescreen,NULL};
static void slowdown_activate(void){if(mm6_net_locked())return;s_lines=262;cyc_set_extra_scanlines(s_lines);}
Mm6Settings mm6_host_settings(void){
    Mm6Settings c={s_coop,mm6_coop_independent(),s_roster,s_proto_on,s_proto_mode,s_proto_start,s_on,s_wide,s_flicker,(int)s_lines,mm6_coop_wait_both()};return c;
}
int mm6_host_apply_settings(Mm6Settings c,int seat){
    int view=s_view_preference;const char *layout=c.independent?(view?view==1?"split":view==2?"player1":"player2":seat==1?"player2":"player1"):"shared";
    return option(NULL,"--coop",c.coop?"on":"off") && option(NULL,"--coop-roster",c.roster?"protoman-megaman":"megaman-protoman") &&
        option(NULL,"--coop-view",layout) && option(NULL,"--coop-wait",c.wait?"both":"either") && option(NULL,"--protoman",c.proto?"on":"off") &&
        option(NULL,"--proto-mode",c.mode?"protoman":"megaman") && option(NULL,"--proto-start",c.start?"protoman":"megaman") &&
        option(NULL,"--weapon-cycle",c.weapons?"on":"off") && option(NULL,"--wide",c.wide?"on":"off") &&
        option(NULL,"--no-flicker",c.flicker?"on":"off") && option(NULL,"--slowdown-reduction",c.lines?"on":"off");
}
NES_MOD_CONSTRUCTOR(register_mm6_controls) {
    mm6_proto_register();
    mm6_coop_register();
    mm6_wide_register();
    mm6_crossover_register();
    mm6_select_register();
    nes_mod_register_function_entry_plugin("mm6.player.inventory",0x924d,dispatch);
    nes_mod_register_function_entry_plugin("mm6.controls.hurt",0x84b0,hurt_begin);
    nes_mod_register_function_entry_plugin("mm6.controls.hurt-end",0x851a,hurt_end);
    nes_mod_register_function_entry_plugin("mm6.controls.arrival",0x802d,hurt_end);
    nes_mod_register_savestate_hook("mm6.controls",get,set);nes_mod_register_savestate_validator("mm6.controls",valid);
    nes_mod_register_reset_callback(reset);nes_mod_register_activation_plugin("mega-man-6-usa.weapons",activate);
    nes_mod_register_activation_plugin("mega-man-6-usa.noflicker",no_flicker);
    nes_mod_register_activation_plugin("mm6.protoman",proto_activate);nes_mod_register_activation_plugin("mm6.coop",coop_activate);
    cyc_widescreen_register(&s_engine_widescreen);nes_mod_register_activation_plugin("mm6.slowdown",slowdown_activate);
}
static void tcp_state(int id,const char *line){
    char view[16];if(cyc_tcp_str(line,"view",view,sizeof view)){
        int mode=!strcmp(view,"shared")?0:!strcmp(view,"split")?1:!strcmp(view,"player1")?2:!strcmp(view,"player2")?3:-1;
        if(mode<0 || !mm6_coop_enabled() || !mm6_net_view_allowed(mode)){cyc_tcp_err(id,"view needs active co-op and an allowed shared|split|player1|player2 layout");return;}
        mm6_host_view_set(mode);
    }
    char fields[2048];int n=snprintf(fields,sizeof fields,"\"view\":%d,",mm6_coop_view_mode());
    mm6_coop_json(fields+n,sizeof fields-n);cyc_tcp_ok(id,fields);
}
static void tcp_crossover(int id,const char *line){(void)line;char f[768];int n=mm6_crossover_json(f,sizeof f);
    f[n++]=',';mm6_select_json(f+n,sizeof f-(unsigned long)n);cyc_tcp_ok(id,f);}
static void tcp(void *ctx){(void)ctx;cyc_tcp_register("mm6_state","MM6 co-op state and local view selection",tcp_state);
    cyc_tcp_register("mm6_crossover","Expanded cartridge size and Mega Man 2 data presence",tcp_crossover);}
#ifdef CYC_WITH_RECOMP_UI
static int menu_get(void *ctx,const RecompRuntimeUiItem *item,int *out){
    (void)ctx;if(!strcmp(item->key,"mm6.coop_wait")){*out=mm6_coop_wait_both();return 1;}
    if(strcmp(item->key,"mm6.coop_view"))return 0;*out=mm6_coop_view_mode();return 1;
}
static int menu_set(void *ctx,const RecompRuntimeUiItem *item,int value){
    (void)ctx;if(!strcmp(item->key,"mm6.coop_wait")){
        if(!mm6_coop_enabled() || mm6_net_locked() || value<0 || value>1)return 0;
        mm6_coop_wait_set(value);return 1;
    }
    if(strcmp(item->key,"mm6.coop_view") || !mm6_coop_enabled() || value<0 || value>3 || !mm6_net_view_allowed(value))return 0;
    mm6_host_view_set(value);return mm6_coop_view_mode()==value;
}
static int menu_enabled(void *ctx,const RecompRuntimeUiItem *item){
    (void)ctx;if(!strcmp(item->key,"mm6.coop_wait"))return mm6_coop_enabled() && !mm6_net_locked();
    return !strcmp(item->key,"mm6.coop_view") && mm6_coop_enabled() && (!mm6_net_locked() || mm6_coop_independent());
}
static bool menu_netplay_allowed(void *ctx,const RecompRuntimeUiItem *item,int value){
    (void)ctx;return item && !strcmp(item->key,"mm6.coop_view") && value>=1 && value<=3 && mm6_coop_enabled() && mm6_coop_independent();
}
static const char *const view_choices[]={"Shared screen","Split screen","Player one","Player two"};
static const char *const wait_choices[]={"Either player can lead","Wait for both players"};
static const RecompRuntimeUiItem menu_items[]={
    {.key="mm6.coop_view",.section="Display",.label="Two-player view",
     .description="Choose a shared screen, split screen, or either player.",
     .type=RECOMP_RUNTIME_UI_CHOICE,.minimum=0,.maximum=3,.step=1,.choices=view_choices,.choice_count=4},
    {.key="mm6.coop_wait",.section="Gameplay",.label="Room transitions",
     .description="Choose whether either player can lead or both must approach an exit.",
     .type=RECOMP_RUNTIME_UI_CHOICE,.minimum=0,.maximum=1,.step=1,.choices=wait_choices,.choice_count=2}
};
static const RecompRuntimeUiCallbacks menu_callbacks={.get_value=menu_get,.set_value=menu_set,.is_enabled=menu_enabled};
#endif
const CycHostExtras *cyc_host_extras(void) {
    static const CycInputProfile profile={.id="megaman-weapons-1",.game_label={"Previous weapon (L)","Next weapon (R)","Mega Buster (X)","Slide (Y)","Use tank (Z)"},
        .game_key={"a","s","c","v","f"},.game_pad={"leftshoulder","rightshoulder","y","b","lefttrigger+"},.shortcut_pad={"none","leftstick+rightstick",NULL,NULL,NULL,NULL,NULL}};
    static const CycHostOption options[]={{"--weapon-cycle",true,"on|off: L/R cycle every owned weapon, X fires the Mega Buster, Y slides"},
        {"--mm6-controls-log",true,"FILE: native equipment state for QA"},
        {"--protoman",true,"on|off: development solo character and swapping"},
        {"--proto-mode",true,"protoman|megaman: character traits or reskin"},
        {"--proto-start",true,"protoman|megaman: starting character"},
        {"--coop",true,"on|off: development native coroutine controls prototype"},
        {"--coop-roster",true,"megaman-protoman|protoman-megaman: development roster"},
        {"--coop-wait",true,"either|both: room exit admission policy"},
        {"--no-flicker",true,"on|off: complete native sprite presentation"},
        {"--slowdown-reduction",true,"on|off: extra native CPU time to reduce slowdown"},
        {"--mm2-rom",true,"FILE: Mega Man 2 (USA) for the crossover banks"},
        {"--mm1-rom",true,"FILE: Mega Man (USA) for the crossover banks and the stage select"},
        {"--mm3-rom",true,"FILE: Mega Man 3 (USA) for the crossover banks"},
        {"--mm4-rom",true,"FILE: Mega Man 4 (USA) (Rev 1 or Rev 0) for the crossover banks"},
        {"--mm5-rom",true,"FILE: Mega Man 5 (USA) for the crossover banks and the stage select"},
        {"--mm-rom-dir",true,"DIR: find Mega Man 1-5 (USA) ROMs in DIR by checksum"},
        {"--progress-file",true,"FILE: crossover progress save (headless runs save only with this)"},
        {"--mm2-dump",true,"FILE: QA, write the patched PRG (holds ROM data; keep local)"},
        {"--mm2-checkpoint",true,"FRAME:PAGE: QA, respawn page after the next death"},
        {"--mm2-stage",true,"NAME: test a crossover stage in the Blizzard Man slot (MM2 heat..crash, MM3 needle..shadow, MM4 bright..skull, MM5 gravity..crystal, MM1 cut ice bomb fire elec guts, MM2 Wily wily1..wily6)"},
        {"--world-audit",true,"FILE: native horizontal terrain conformance for QA"},
        {"--wide",true,"on|off: development authored horizontal terrain"},
        {"--aspect",true,"fit|stock|16-9|21-9|32-9: development terrain aspect"},
        {"--coop-view",true,"shared|split|player1|player2: local co-op presentation"},
        {"--mm6-coop-poke",true,"FRAME:SEAT:HEX_ADDRESS:HEX_VALUE: personal QA prerequisite"}};
    static const CycHostExtras extras={.power_on=power,.input=input,.frame_end=end,.audio_mix=audio_mix,.state_loaded=state_loaded,.option=option,.tcp_setup=tcp,
        .options=options,.option_count=sizeof options/sizeof *options,.input_profile=&profile,
#ifdef CYC_WITH_RECOMP_UI
        .menu_items=menu_items,.menu_item_count=sizeof menu_items/sizeof *menu_items,.menu_callbacks=&menu_callbacks,
#ifdef CYC_HOST_EXTRAS_HAS_NETPLAY_VALUE_POLICY
        .menu_netplay_value_allowed=menu_netplay_allowed,
#endif
#endif
    };
    return &extras;
}
