#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <stdlib.h>
#include <string.h>

PSP_MODULE_INFO("Teste2D", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define W 480
#define H 272
#define STRIDE 512
#define RGB(r,g,b) (0xFF000000u | ((b)<<16) | ((g)<<8) | (r))
#define NE 5
#define NS 40

static u32 back[W*H];

static int exit_cb(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int cb_thread(SceSize s, void *p) {
    int id = sceKernelCreateCallback("exit", exit_cb, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int t = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
}

static void rect(int x, int y, int w, int h, u32 c) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > W ? W : x + w, y1 = y + h > H ? H : y + h;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) back[j * W + i] = c;
}

typedef struct { float x, y, vx, vy; } Ent;
static Ent en[NE];
static float sx[NS], sy[NS], ss[NS];
static float px, py;
static int cx, cy, score, lives, over;

static void place_coin(void) { cx = 20 + rand() % (W - 40); cy = 20 + rand() % (H - 40); }

static void reset(void) {
    px = W / 2; py = H / 2; score = 0; lives = 3; over = 0;
    for (int i = 0; i < NE; i++) {
        en[i].x = rand() % (W - 20); en[i].y = rand() % (H - 20);
        en[i].vx = (rand() % 2 ? 1 : -1) * (1.0f + (rand() % 20) / 10.0f);
        en[i].vy = (rand() % 2 ? 1 : -1) * (1.0f + (rand() % 20) / 10.0f);
    }
    place_coin();
}

int main(void) {
    SceCtrlData pad;
    setup_callbacks();
    pspDebugScreenInit();
    pspDebugScreenEnableBackColor(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    for (int i = 0; i < NS; i++) { sx[i] = rand() % W; sy[i] = rand() % H; ss[i] = 0.3f + (rand() % 10) / 6.0f; }
    reset();
    int inv = 0;
    u32 *vram = (u32 *)0x44000000;

    while (1) {
        sceCtrlPeekBufferPositive(&pad, 1);
        if (over) {
            if (pad.Buttons & PSP_CTRL_START) reset();
        } else {
            float dx = 0, dy = 0;
            if (pad.Buttons & PSP_CTRL_LEFT) dx -= 1;
            if (pad.Buttons & PSP_CTRL_RIGHT) dx += 1;
            if (pad.Buttons & PSP_CTRL_UP) dy -= 1;
            if (pad.Buttons & PSP_CTRL_DOWN) dy += 1;
            int ax = pad.Lx - 128, ay = pad.Ly - 128;
            if (abs(ax) > 30) dx = ax / 128.0f;
            if (abs(ay) > 30) dy = ay / 128.0f;
            float sp = (pad.Buttons & PSP_CTRL_CROSS) ? 5.0f : 3.0f;
            px += dx * sp; py += dy * sp;
            if (px < 0) px = 0; if (px > W - 16) px = W - 16;
            if (py < 0) py = 0; if (py > H - 16) py = H - 16;

            if (px < cx + 10 && px + 16 > cx && py < cy + 10 && py + 16 > cy) { score++; place_coin(); }
            if (inv > 0) inv--;
            for (int i = 0; i < NE; i++) {
                en[i].x += en[i].vx; en[i].y += en[i].vy;
                if (en[i].x < 0 || en[i].x > W - 18) en[i].vx = -en[i].vx;
                if (en[i].y < 0 || en[i].y > H - 18) en[i].vy = -en[i].vy;
                if (!inv && px < en[i].x + 18 && px + 16 > en[i].x && py < en[i].y + 18 && py + 16 > en[i].y) {
                    lives--; inv = 90;
                    if (lives <= 0) over = 1;
                }
            }
        }

        /* desenho */
        for (int i = 0; i < W * H; i++) back[i] = RGB(10, 10, 40);
        for (int i = 0; i < NS; i++) {
            sx[i] -= ss[i]; if (sx[i] < 0) { sx[i] = W; sy[i] = rand() % H; }
            int c = 100 + (int)(ss[i] * 70); if (c > 255) c = 255;
            rect((int)sx[i], (int)sy[i], 2, 2, RGB(c, c, c));
        }
        rect(cx, cy, 10, 10, RGB(255, 215, 0));
        for (int i = 0; i < NE; i++) rect((int)en[i].x, (int)en[i].y, 18, 18, RGB(220, 40, 40));
        if (!(inv % 8 >= 4)) rect((int)px, (int)py, 16, 16, RGB(60, 220, 120));

        sceDisplayWaitVblankStart();
        for (int j = 0; j < H; j++) memcpy(&vram[j * STRIDE], &back[j * W], W * 4);
        pspDebugScreenSetXY(1, 1);
        pspDebugScreenPrintf("Moedas: %d   Vidas: %d", score, lives);
        if (over) {
            pspDebugScreenSetXY(24, 16);
            pspDebugScreenPrintf("FIM DE JOGO - START reinicia");
        } else {
            pspDebugScreenSetXY(1, 32);
            pspDebugScreenPrintf("Analogico/direcional move | X corre");
        }
    }
    return 0;
}
