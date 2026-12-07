#include <tamtypes.h>
#include <kernel.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <stdio.h>
#include <string.h>

#define SCREEN_W 640.0f
#define SCREEN_H 448.0f

static char pad_buffer[256] __attribute__((aligned(64)));
static float player_x = 320.0f;
static float player_y = 300.0f;
static int show_help = 1;

static void draw_rect(GSGLOBAL *gs, u64 color, float x1, float y1, float x2, float y2)
{
    gsKit_prim_sprite(gs, color, x1, y1, x2, y2, 2.0f, 0);
}

static void draw_city(GSGLOBAL *gs)
{
    /* Sky and distant Tabriz-inspired skyline. */
    draw_rect(gs, GS_SETREG_RGBA(105, 166, 205, 0x80), 0, 0, SCREEN_W, 230);
    draw_rect(gs, GS_SETREG_RGBA(91, 112, 91, 0x80), 0, 230, SCREEN_W, 448);

    /* Distant buildings. */
    draw_rect(gs, GS_SETREG_RGBA(174, 151, 126, 0x80), 28, 132, 112, 254);
    draw_rect(gs, GS_SETREG_RGBA(194, 174, 144, 0x80), 126, 106, 220, 254);
    draw_rect(gs, GS_SETREG_RGBA(157, 139, 120, 0x80), 232, 150, 302, 254);
    draw_rect(gs, GS_SETREG_RGBA(190, 163, 132, 0x80), 410, 116, 500, 254);
    draw_rect(gs, GS_SETREG_RGBA(170, 147, 125, 0x80), 516, 145, 612, 254);

    /* Main road and sidewalks. */
    draw_rect(gs, GS_SETREG_RGBA(54, 57, 61, 0x80), 0, 268, SCREEN_W, 448);
    draw_rect(gs, GS_SETREG_RGBA(158, 151, 133, 0x80), 0, 258, SCREEN_W, 270);
    draw_rect(gs, GS_SETREG_RGBA(158, 151, 133, 0x80), 0, 444, SCREEN_W, 448);

    /* Road markings. */
    draw_rect(gs, GS_SETREG_RGBA(230, 220, 180, 0x80), 60, 354, 128, 359);
    draw_rect(gs, GS_SETREG_RGBA(230, 220, 180, 0x80), 210, 354, 278, 359);
    draw_rect(gs, GS_SETREG_RGBA(230, 220, 180, 0x80), 360, 354, 428, 359);
    draw_rect(gs, GS_SETREG_RGBA(230, 220, 180, 0x80), 510, 354, 578, 359);

    /* Small traffic cars. */
    draw_rect(gs, GS_SETREG_RGBA(190, 35, 40, 0x80), 150, 300, 198, 326);
    draw_rect(gs, GS_SETREG_RGBA(210, 210, 215, 0x80), 430, 385, 484, 412);
}

static void draw_hud(GSGLOBAL *gs)
{
    draw_rect(gs, GS_SETREG_RGBA(15, 18, 24, 0x80), 12, 12, 230, 54);
    draw_rect(gs, GS_SETREG_RGBA(190, 35, 40, 0x80), 20, 20, 28, 46);
    /* Minimal status bars; text rendering will be added with the font system. */
    draw_rect(gs, GS_SETREG_RGBA(235, 235, 235, 0x80), 40, 22, 166, 27);
    draw_rect(gs, GS_SETREG_RGBA(80, 190, 120, 0x80), 40, 32, 132, 38);

    /* Player marker. */
    draw_rect(gs, GS_SETREG_RGBA(255, 210, 70, 0x80),
              player_x - 9, player_y - 15, player_x + 9, player_y + 15);

    /* Minimap frame and simple road grid. */
    draw_rect(gs, GS_SETREG_RGBA(12, 16, 20, 0x80), 526, 14, 626, 104);
    draw_rect(gs, GS_SETREG_RGBA(90, 98, 102, 0x80), 535, 22, 617, 96);
    draw_rect(gs, GS_SETREG_RGBA(205, 190, 160, 0x80), 572, 22, 579, 96);
    draw_rect(gs, GS_SETREG_RGBA(205, 190, 160, 0x80), 535, 55, 617, 62);
    draw_rect(gs, GS_SETREG_RGBA(255, 210, 70, 0x80), 573, 55, 580, 62);

    if (show_help) {
        draw_rect(gs, GS_SETREG_RGBA(10, 12, 16, 0x80), 150, 14, 490, 60);
        draw_rect(gs, GS_SETREG_RGBA(225, 225, 225, 0x80), 164, 27, 475, 31);
        draw_rect(gs, GS_SETREG_RGBA(190, 35, 40, 0x80), 164, 39, 320, 44);
    }
}

static void read_controller(void)
{
    struct padButtonStatus buttons;
    int state = padGetState(0, 0);

    if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1)
        return;

    if (padRead(0, 0, &buttons) == 0)
        return;

    if (!(buttons.btns & PAD_LEFT) && player_x > 24.0f) player_x -= 2.4f;
    if (!(buttons.btns & PAD_RIGHT) && player_x < SCREEN_W - 24.0f) player_x += 2.4f;
    if (!(buttons.btns & PAD_UP) && player_y > 90.0f) player_y -= 2.4f;
    if (!(buttons.btns & PAD_DOWN) && player_y < SCREEN_H - 24.0f) player_y += 2.4f;
    if (!(buttons.btns & PAD_START)) show_help = !show_help;
}

int main(int argc, char *argv[])
{
    GSGLOBAL *gsGlobal;

    (void)argc;
    (void)argv;

    SifInitRpc(0);
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC,
                D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    padInit(0);
    padPortOpen(0, 0, pad_buffer);

    gsGlobal = gsKit_init_global();
    gsGlobal->Mode = GS_MODE_NTSC;
    gsGlobal->Width = 640;
    gsGlobal->Height = 448;
    gsGlobal->PSM = GS_PSM_CT32;
    gsGlobal->PSMZ = GS_PSMZ_24;
    gsKit_init_screen(gsGlobal);
    gsKit_set_clamp(gsGlobal, GS_CMODE_CLAMP);

    while (1) {
        read_controller();
        gsKit_clear(gsGlobal, GS_SETREG_RGBA(20, 25, 30, 0x80));
        draw_city(gsGlobal);
        draw_hud(gsGlobal);
        gsKit_sync_flip(gsGlobal);
    }

    return 0;
}
