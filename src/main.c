#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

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
static float camx = 1200.0f, camy = 1200.0f, camera_yaw = 0.0f;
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
    gsKit_prim_sprite(gs,x1,y1,x2,y2,2,c);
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
    if(state!=PAD_STATE_STABLE) return 0xffff;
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
    if(menu_choice==0) {
        rect(rgba(190,38,44),62,238,350,286);
        rect(rgba(30,39,51),68,244,344,280);
        text_draw("START GAME",95,253,2,rgba(250,250,245));
        text_draw("FREE ROAM",95,300,2,rgba(180,190,202));
    } else {
        rect(rgba(30,39,51),62,238,350,286);
        rect(rgba(190,38,44),62,290,350,330);
        text_draw("START GAME",95,253,2,rgba(180,190,202));
        text_draw("FREE ROAM",95,302,2,rgba(250,250,245));
    }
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

typedef struct { float x,y,z; } V3;
typedef struct { float x,y,depth; int visible; } P3;
static P3 project3d(V3 v) {
    float dx=v.x-camx, dy=v.y-camy;
    float sn=sinf(camera_yaw), cs=cosf(camera_yaw);
    float right=dx*cs+dy*sn;
    float forward=dx*sn-dy*cs;
    P3 p; p.depth=forward; p.visible=(forward>35.0f);
    if(!p.visible) { p.x=0; p.y=0; return p; }
    p.x=320.0f+(right*300.0f/forward);
    p.y=225.0f-((v.z-105.0f)*300.0f/forward);
    if(p.x < -1200 || p.x > 1840 || p.y < -1000 || p.y > 1500) p.visible=0;
    return p;
}
static void tri3(V3 a,V3 b,V3 c,u64 color) {
    P3 pa=project3d(a), pb=project3d(b), pc=project3d(c);
    if(!pa.visible||!pb.visible||!pc.visible) return;
    gsKit_prim_triangle_3d(gs,pa.x,pa.y,1,pb.x,pb.y,1,pc.x,pc.y,1,color);
}
static void quad3(V3 a,V3 b,V3 c,V3 d,u64 color) {
    tri3(a,b,c,color); tri3(a,c,d,color);
}
static void box3(float x,float y,float w,float d,float h,u64 top,u64 side1,u64 side2) {
    V3 p[8];
    p[0]=(V3){x,y,0}; p[1]=(V3){x+w,y,0}; p[2]=(V3){x+w,y+d,0}; p[3]=(V3){x,y+d,0};
    p[4]=(V3){x,y,h}; p[5]=(V3){x+w,y,h}; p[6]=(V3){x+w,y+d,h}; p[7]=(V3){x,y+d,h};
    quad3(p[4],p[5],p[6],p[7],top);
    quad3(p[0],p[1],p[5],p[4],side1);
    quad3(p[1],p[2],p[6],p[5],side2);
    quad3(p[2],p[3],p[7],p[6],side1);
    quad3(p[3],p[0],p[4],p[7],side2);
}
static void draw_world(void) {
    /* Real perspective-projected 3D ground and city blocks. */
    quad3((V3){-1800,-1800,0},(V3){4200,-1800,0},(V3){4200,4200,0},(V3){-1800,4200,0},rgba(72,91,67));
    for(int i=-3;i<=3;i++) {
        float road=(float)i*BLOCK;
        quad3((V3){road-ROAD_W*0.5f,-1800,1},(V3){road+ROAD_W*0.5f,-1800,1},
              (V3){road+ROAD_W*0.5f,4200,1},(V3){road-ROAD_W*0.5f,4200,1},rgba(49,53,58));
        quad3((V3){-1800,road-ROAD_W*0.5f,1},(V3){4200,road-ROAD_W*0.5f,1},
              (V3){4200,road+ROAD_W*0.5f,1},(V3){-1800,road+ROAD_W*0.5f,1},rgba(49,53,58));
        for(int k=-3;k<=3;k++) {
            float lane=(float)k*BLOCK;
            box3(road-ROAD_W*0.5f-7,lane-5,7,48,1,rgba(190,178,143),rgba(190,178,143),rgba(190,178,143));
            box3(lane-5,road-ROAD_W*0.5f-7,48,7,1,rgba(190,178,143),rgba(190,178,143),rgba(190,178,143));
        }
    }
    for(int ix=-1;ix<=1;ix++) for(int iy=-1;iy<=1;iy++) {
        float bx=(float)ix*BLOCK, by=(float)iy*BLOCK;
        if(ix==0 && iy==0) continue;
        box3(bx+105,by+105,145,145,75+(float)((ix*iy+8)%4)*22,
             rgba(125,111,88),rgba(91,79,67),rgba(110,95,76));
        box3(bx+285,by+245,105,125,105+(float)((ix-iy+8)%3)*28,
             rgba(139,121,94),rgba(100,84,68),rgba(119,100,78));
    }
    /* A taller landmark tower in the distant skyline. */
    box3(1330,760,58,58,255,rgba(174,157,126),rgba(119,105,88),rgba(144,125,100));
    box3(1344,774,30,30,300,rgba(190,48,49),rgba(135,36,39),rgba(158,40,43));
}
static void draw_player(void) {
    float sn=sinf(heading), cs=cosf(heading);
    V3 p[8];
    float lx[8]={-13,13,13,-13,-13,13,13,-13};
    float ly[8]={-24,-24,24,24,-24,-24,24,24};
    float lz[8]={2,2,2,2,13,13,13,13};
    for(int i=0;i<8;i++) p[i]=(V3){px+lx[i]*cs+ly[i]*sn,py-lx[i]*sn+ly[i]*cs,lz[i]};
    quad3(p[4],p[5],p[6],p[7],rgba(198,32,42));
    quad3(p[0],p[1],p[5],p[4],rgba(170,25,34));
    quad3(p[1],p[2],p[6],p[5],rgba(215,39,47));
    quad3(p[2],p[3],p[7],p[6],rgba(170,25,34));
    quad3(p[3],p[0],p[4],p[7],rgba(185,30,40));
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
    if(show_map) draw_minimap();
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
        px+=sinf(heading)*speed;
        py-=cosf(heading)*speed;
    } else {
        if(!(b&PAD_LEFT)) px-=2.2f;
        if(!(b&PAD_RIGHT)) px+=2.2f;
        if(!(b&PAD_UP)) py-=2.2f;
        if(!(b&PAD_DOWN)) py+=2.2f;
    }
    if(px<80)px=80; if(px>WORLD_W-80)px=WORLD_W-80;
    if(py<80)py=80; if(py>WORLD_H-80)py=WORLD_H-80;
    camx+=(px-sinf(heading)*250.0f-camx)*0.12f;
    camy+=(py+cosf(heading)*250.0f-camy)*0.12f;
    camera_yaw+=(heading-camera_yaw)*0.12f;
    day_phase=(day_phase+1)%36000;
}
int main(int argc,char *argv[]) {
    (void)argc; (void)argv;
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    dmaKit_init(D_CTRL_RELE_OFF,D_CTRL_MFD_OFF,D_CTRL_STS_UNSPEC,D_CTRL_STD_OFF,D_CTRL_RCYC_8,1<<DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    padInit(0);
    padPortOpen(0,0,pad_buffer);
    /* Let the controller finish its connection handshake before gameplay. */
    for(int wait=0; wait<120; wait++) {
        if(padGetState(0,0)==PAD_STATE_STABLE) break;
        for(volatile int spin=0; spin<10000; spin++) { }
    }
    gs=gsKit_init_global();
    gs->Mode=GS_MODE_NTSC; gs->Width=SW; gs->Height=SH;
    gs->PSM=GS_PSM_CT32; gs->PSMZ=GS_PSMZ_24;
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);
    gsKit_set_clamp(gs,GS_CMODE_CLAMP);
    gsKit_set_test(gs, GS_ZTEST_OFF);

    while(1) {
        u16 b=read_pad();
        frame_no++;
        /* Clear the back buffer every frame to prevent old geometry/trails. */
        gsKit_clear(gs, rgba(7,10,16));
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
        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
