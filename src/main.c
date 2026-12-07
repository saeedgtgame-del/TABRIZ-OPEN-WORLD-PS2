#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <stdio.h>
#include <string.h>

#define SW 640
#define SH 448
#define WORLD_W 2400.0f
#define WORLD_H 2400.0f
#define ROAD_W 118.0f
#define BLOCK 480.0f
#define FONT_SCALE 2.0f

typedef enum { SCENE_LOADING, SCENE_MENU, SCENE_GAME } Scene;
static char pad_buffer[256] __attribute__((aligned(64)));
static GSGLOBAL *gs;
static Scene scene = SCENE_LOADING;
static float px = 1200.0f, py = 1200.0f, speed = 0.0f, heading = 0.0f;
static float camx = 1200.0f, camy = 1200.0f;
static unsigned int frame_no = 0, loading = 0, day_phase = 0;
static u16 old_buttons = 0xffff;
static int show_map = 1, driving = 1;
static int menu_choice = 0;

static const u8 font[36][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}
};

static u64 rgba(int r,int g,int b) { return GS_SETREG_RGBA(r,g,b,0x80); }
static void rect(u64 c,float x1,float y1,float x2,float y2) {
    if (x2 <= x1 || y2 <= y1) return;
    gsKit_prim_sprite(gs,c,x1,y1,x2,y2,2.0f,0);
}
static int glyph_index(char c) {
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='0'&&c<='9') return 26+c-'0';
    return -1;
}
static void text_draw(const char *s,float x,float y,float scale,u64 color) {
    float ox=x;
    while(*s) {
        int g=glyph_index(*s++);
        if(g<0) { ox += 4*scale; continue; }
        for(int row=0;row<7;row++)
            for(int col=0;col<5;col++)
                if(font[g][row] & (1<<(4-col)))
                    rect(color,ox+col*scale,y+row*scale,ox+(col+1)*scale,y+(row+1)*scale);
        ox += 6*scale;
    }
}
static int pressed(u16 buttons,u16 mask) {
    return (!(buttons & mask) && (old_buttons & mask));
}
static u16 read_pad(void) {
    struct padButtonStatus b;
    int state=padGetState(0,0);
    if(state!=PAD_STATE_STABLE && state!=PAD_STATE_FINDCTP1) return 0xffff;
    if(padRead(0,0,&b)==0) return 0xffff;
    return b.btns;
}
static void draw_loading(void) {
    float p=(float)loading/180.0f;
    rect(rgba(7,10,18),0,0,SW,SH);
    rect(rgba(14,22,36),0,0,SW,260);
    /* Stylized Tabriz skyline silhouette. */
    rect(rgba(24,38,53),0,205,SW,285);
    for(int i=0;i<9;i++) {
        float x=(float)i*78.0f;
        float h=55.0f+(float)((i*37)%85);
        rect(rgba(30+i*2,43+i*2,58+i*2),x,260-h,x+58,260);
        rect(rgba(190,44,48),x+8,270,x+50,274);
    }
    /* Mountain ridge. */
    rect(rgba(20,31,48),0,178,150,260);
    rect(rgba(20,31,48),100,150,260,260);
    rect(rgba(20,31,48),420,160,640,260);
    rect(rgba(11,15,24),0,285,SW,SH);
    text_draw("TABRIZ",190,105,7,rgba(242,242,235));
    text_draw("OPEN WORLD",185,165,3,rgba(218,65,68));
    text_draw("A FREE ROAM CITY",194,305,2,rgba(160,177,194));
    rect(rgba(54,65,80),110,365,530,379);
    rect(rgba(190,40,47),114,369,114+412.0f*p,375);
    text_draw("LOADING",112,390,2,rgba(235,235,235));
    {
        char pct[8]; int n=(int)(p*100.0f);
        pct[0]=(char)('0'+(n/100)%10); pct[1]=(char)('0'+(n/10)%10);
        pct[2]=(char)('0'+n%10); pct[3]='%'; pct[4]=0;
        text_draw(pct,490,390,2,rgba(235,235,235));
    }
}
static void draw_menu(void) {
    rect(rgba(8,12,20),0,0,SW,SH);
    rect(rgba(17,29,44),0,0,SW,300);
    rect(rgba(27,42,55),0,235,SW,300);
    for(int i=0;i<7;i++) {
        float x=(float)i*100.0f;
        rect(rgba(39,53,64),x,190-(float)((i*29)%65),x+72,270);
        rect(rgba(175,38,43),x+8,276,x+64,280);
    }
    rect(rgba(15,18,25),0,300,SW,SH);
    text_draw("TABRIZ",52,48,6,rgba(245,245,238));
    text_draw("OPEN WORLD",56,100,3,rgba(210,55,60));
    text_draw("NO MISSIONS JUST EXPLORE",58,155,2,rgba(183,195,205));
    rect(rgba(190,38,44),62,238,350,286);
    rect(rgba(30,39,51),68,244,344,280);
    text_draw("START GAME",95,253,2,rgba(250,250,245));
    text_draw("FREE ROAM",95,300,2,rgba(180,190,202));
    text_draw("D PAD SELECT  X START",62,380,2,rgba(155,170,185));
}
static void draw_building(float sx,float sy,float w,float h,int seed) {
    u64 wall=rgba(105+(seed%4)*12,91+(seed%3)*10,73+(seed%5)*7);
    rect(rgba(20,24,29),sx+5,sy+7,sx+w+5,sy+h+7);
    rect(wall,sx,sy,sx+w,sy+h);
    rect(rgba(145,119,91),sx,sy,sx+w,sy+8);
    for(float wy=sy+20;wy<sy+h-8;wy+=27)
        for(float wx=sx+14;wx<sx+w-8;wx+=27)
            rect(rgba(40,61,73),wx,wy,wx+11,wy+14);
}
static void draw_world(void) {
    float ox=camx-320.0f, oy=camy-224.0f;
    rect(rgba(81,103,79),0,0,SW,SH);
    /* City blocks, local roads, sidewalks. */
    for(int ix=-2;ix<5;ix++) for(int iy=-2;iy<5;iy++) {
        float wx=(float)ix*BLOCK, wy=(float)iy*BLOCK;
        float sx=wx-ox, sy=wy-oy;
        if(sx>SW||sy>SH||sx+BLOCK<0||sy+BLOCK<0) continue;
        rect(rgba(115,111,94),sx+ROAD_W,sy+ROAD_W,sx+BLOCK-8,sy+BLOCK-8);
        draw_building(sx+ROAD_W+24,sy+ROAD_W+22,112,118,ix*7+iy*3+2);
        draw_building(sx+ROAD_W+175,sy+ROAD_W+145,126,150,ix*5+iy*9+4);
        draw_building(sx+ROAD_W+325,sy+ROAD_W+32,35,90,ix*3+iy*2+1);
    }
    /* Road grid over blocks. */
    for(int ix=-2;ix<6;ix++) {
        float x=(float)ix*BLOCK-ox;
        rect(rgba(48,52,57),x,0,x+ROAD_W,SH);
        rect(rgba(158,149,127),x+ROAD_W-5,0,x+ROAD_W,SH);
        for(float y=20;y<SH;y+=68) rect(rgba(207,194,158),x+ROAD_W*0.52f,y,x+ROAD_W*0.52f+3,y+28);
    }
    for(int iy=-2;iy<6;iy++) {
        float y=(float)iy*BLOCK-oy;
        rect(rgba(48,52,57),0,y,SW,y+ROAD_W);
        rect(rgba(158,149,127),0,y+ROAD_W-5,SW,y+ROAD_W);
        for(float x=20;x<SW;x+=68) rect(rgba(207,194,158),x,y+ROAD_W*0.52f,x+28,y+ROAD_W*0.52f+3);
    }
}
static void draw_player(void) {
    float cx=320, cy=224;
    rect(rgba(10,12,15),cx-15,cy-24,cx+15,cy+24);
    rect(rgba(192,35,43),cx-12,cy-22,cx+12,cy+22);
    rect(rgba(45,69,82),cx-9,cy-12,cx+9,cy+7);
    rect(rgba(240,218,165),cx-8,cy-19,cx-3,cy-16);
    rect(rgba(240,218,165),cx+3,cy-19,cx+8,cy-16);
    rect(rgba(20,22,24),cx-16,cy-16,cx-12,cy-8);
    rect(rgba(20,22,24),cx+12,cy-16,cx+16,cy-8);
    rect(rgba(20,22,24),cx-16,cy+10,cx-12,cy+18);
    rect(rgba(20,22,24),cx+12,cy+10,cx+16,cy+18);
}
static void draw_minimap(void) {
    rect(rgba(8,12,17),510,12,628,118);
    rect(rgba(72,81,78),518,20,620,110);
    for(int i=0;i<4;i++) {
        float x=525+i*26.0f;
        rect(rgba(46,51,55),x,20,x+9,110);
    }
    for(int i=0;i<4;i++) {
        float y=27+i*24.0f;
        rect(rgba(46,51,55),518,y,620,y+8);
    }
    rect(rgba(255,215,75),565,59,573,67);
}
static void draw_hud(void) {
    rect(rgba(8,12,18),12,12,180,66);
    text_draw("TABRIZ CITY",23,22,2,rgba(240,240,235));
    text_draw("FREE ROAM",23,43,1,rgba(196,205,211));
    draw_minimap();
    rect(rgba(8,12,18),12,400,205,435);
    text_draw("SPEED",22,410,2,rgba(235,235,230));
    {
        int v=(int)(speed*3.0f); char s[5];
        s[0]=(char)('0'+(v/100)%10); s[1]=(char)('0'+(v/10)%10);
        s[2]=(char)('0'+v%10); s[3]=0;
        text_draw(s,104,410,2,rgba(245,210,90));
    }
    if(!driving) text_draw("ON FOOT",480,405,2,rgba(240,240,235));
}
static void update_game(u16 b) {
    if(pressed(b,PAD_START)) scene=SCENE_MENU;
    if(pressed(b,PAD_SELECT)) show_map=!show_map;
    if(pressed(b,PAD_CROSS)) driving=!driving;
    if(driving) {
        if(!(b&PAD_UP)) speed+=0.08f;
        else if(!(b&PAD_DOWN)) speed-=0.12f;
        else speed*=0.985f;
        if(speed>5.0f) speed=5.0f;
        if(speed<0.0f) speed=0.0f;
        if(!(b&PAD_LEFT)) heading-=0.035f;
        if(!(b&PAD_RIGHT)) heading+=0.035f;
        px+=speed*heading*1.7f;
        py-=speed;
    } else {
        if(!(b&PAD_LEFT)) px-=2.2f;
        if(!(b&PAD_RIGHT)) px+=2.2f;
        if(!(b&PAD_UP)) py-=2.2f;
        if(!(b&PAD_DOWN)) py+=2.2f;
    }
    if(px<80)px=80; if(px>WORLD_W-80)px=WORLD_W-80;
    if(py<80)py=80; if(py>WORLD_H-80)py=WORLD_H-80;
    camx+=(px-camx)*0.12f; camy+=(py-camy)*0.12f;
    day_phase=(day_phase+1)%36000;
}
int main(int argc,char *argv[]) {
    (void)argc; (void)argv;
    SifInitRpc(0);
    dmaKit_init(D_CTRL_RELE_OFF,D_CTRL_MFD_OFF,D_CTRL_STS_UNSPEC,D_CTRL_STD_OFF,D_CTRL_RCYC_8,1<<DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    padInit(0); padPortOpen(0,0,pad_buffer);
    gs=gsKit_init_global();
    gs->Mode=GS_MODE_NTSC; gs->Width=SW; gs->Height=SH;
    gs->PSM=GS_PSM_CT32; gs->PSMZ=GS_PSMZ_24;
    gsKit_init_screen(gs); gsKit_set_clamp(gs,GS_CMODE_CLAMP);

    while(1) {
        u16 b=read_pad();
        frame_no++;
        if(scene==SCENE_LOADING) {
            if(loading<180) loading++;
            else scene=SCENE_MENU;
            draw_loading();
        } else if(scene==SCENE_MENU) {
            if(pressed(b,PAD_UP)||pressed(b,PAD_DOWN)) menu_choice^=1;
            if(pressed(b,PAD_CROSS)||pressed(b,PAD_START)) scene=SCENE_GAME;
            draw_menu();
        } else {
            update_game(b);
            draw_world();
            draw_player();
            draw_hud();
        }
        old_buttons=b;
        gsKit_sync_flip(gs);
    }
    return 0;
}
