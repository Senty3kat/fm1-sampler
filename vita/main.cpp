// Vita port of fm1-sampler engine. First stage: engine + audio + touch UI.
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/touch.h>
#include <vita2d.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../engine/app/SamplerApp.h"
#include "../engine/session/Session.h"
#include "../engine/ui/SamplerUI.h"

#define SCREEN_W 960
#define SCREEN_H 544
#define BLOCK 512

static volatile int g_running = 1;
static Session *g_session = nullptr;

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, BLOCK, 48000,
                                   SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return 0;
    static float fbuf[BLOCK * 2];
    static int16_t obuf[BLOCK * 2];
    while (g_running) {
        memset(fbuf, 0, sizeof(fbuf));
        g_session->process(fbuf, nullptr, BLOCK);
        for (int i = 0; i < BLOCK * 2; i++) {
            float v = fbuf[i];
            if (v > 1.0f) v = 1.0f;
            if (v < -1.0f) v = -1.0f;
            obuf[i] = (int16_t)(v * 32000.0f);
        }
        sceAudioOutOutput(port, obuf);
    }
    sceAudioOutReleasePort(port);
    return 0;
}

static void draw_ops(const std::vector<UiOp> &ops, vita2d_pgf *font) {
    for (const UiOp &o : ops) {
        const float *f = o.f;
        if (o.type == UiOp::RRECT) {
            vita2d_draw_rectangle(f[0], f[1], f[2], f[3], o.color);
        } else if (o.type == UiOp::STROKE) {
            float w = f[5] > 0 ? f[5] : 1.0f;
            vita2d_draw_rectangle(f[0], f[1], f[2], w, o.color);
            vita2d_draw_rectangle(f[0], f[1] + f[3] - w, f[2], w, o.color);
            vita2d_draw_rectangle(f[0], f[1], w, f[3], o.color);
            vita2d_draw_rectangle(f[0] + f[2] - w, f[1], w, f[3], o.color);
        } else if (o.type == UiOp::TEXT) {
            float scale = f[2] > 0 ? f[2] : 1.0f;
            int x = (int)f[0], y = (int)f[1];
            if (f[3] == 1.0f) x -= vita2d_pgf_text_width(font, scale, o.text.c_str()) / 2;
            else if (f[3] == 2.0f) x -= vita2d_pgf_text_width(font, scale, o.text.c_str());
            vita2d_pgf_draw_text(font, x, y, o.color, scale, o.text.c_str());
        } else if (o.type == UiOp::CIRCLE) {
            float r = f[2];
            vita2d_draw_rectangle(f[0] - r, f[1] - r, r * 2, r * 2, o.color);
        } else if (o.type == UiOp::LINE) {
            //第一批：线只在水平/垂直时画，复杂线条等下一版。
            if (fabsf(f[1] - f[3]) < 1.0f)
                vita2d_draw_rectangle(f[0], f[1], f[2] - f[0], f[5] > 0 ? f[5] : 1.0f, o.color);
            else if (fabsf(f[0] - f[2]) < 1.0f)
                vita2d_draw_rectangle(f[0], f[1], f[5] > 0 ? f[5] : 1.0f, f[3] - f[1], o.color);
        }
        // TRI / CLIP / ENDCLIP: 第一批跳过。
    }
}

static void load_default_samples(Session &session, SamplerApp &app) {
    session.loadSamplePath("app0:samples/Bass/Acoustic.wav", false, 0);
    session.loadSamplePath("app0:samples/Keys/Tape_Key.wav", false, 1);
    session.loadSamplePath("app0:samples/Pads/Light.wav", false, 2);
    session.loadSamplePath("app0:samples/Drums/TrapKit.wav", true, 3);
    session.setMode(3, 3);
    app.selectTrack(0);
}

int main(void) {
    vita2d_init_advanced(4 * 1024 * 1024);
    vita2d_set_clear_color(0xff141414);
    vita2d_pgf *font = vita2d_load_default_pgf();

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);

    Session session(48000);
    SamplerApp app(session, [](const uint8_t *, size_t) {});
    SamplerUI ui(app);
    ui.setSize(SCREEN_W, SCREEN_H, 0, 0);
    ui.setLink(true, false);
    g_session = &session;
    load_default_samples(session, app);
    session.play(true);

    SceUID th = sceKernelCreateThread("fm1_audio", audio_thread, 0x10000100 - 10, 0x10000, 0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);

    SceCtrlData pad, oldpad;
    memset(&oldpad, 0, sizeof(oldpad));
    SceTouchData touch;
    int tx[8] = {0}, ty[8] = {0};
    bool down[8] = {false};
    uint32_t last_tick = 0, last_ui = 0;
    bool editor = false;

    while (g_running) {
        uint32_t now = (uint32_t)(sceKernelGetProcessTimeWide() / 1000);
        sceCtrlPeekBufferPositive(0, &pad, 1);
        unsigned pressed = pad.buttons & ~oldpad.buttons;
        oldpad = pad;
        if (pressed & SCE_CTRL_START) g_running = 0;
        if (pressed & SCE_CTRL_SELECT) { editor = !editor; ui.setEditor(editor); }

        if (now - last_tick >= 33) { app.tick(now); last_tick = now; }
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1);
        for (int i = 0; i < 8; i++) { tx[i] = ty[i] = -1; }
        for (int r = 0; r < touch.reportNum && r < 8; r++) {
            int id = touch.report[r].id % 8;
            tx[id] = touch.report[r].x / 2;
            ty[id] = touch.report[r].y / 2;
        }
        for (int i = 0; i < 8; i++) {
            if (tx[i] < 0 && down[i]) { ui.touch(2, 0, 0, now); down[i] = false; }
            else if (tx[i] >= 0 && !down[i]) { ui.touch(0, (float)tx[i], (float)ty[i], now); down[i] = true; }
            else if (tx[i] >= 0 && down[i]) { ui.touch(1, (float)tx[i], (float)ty[i], now); }
        }
        if (now - last_ui >= 16) { ui.frame(now); last_ui = now; }

        vita2d_start_drawing();
        vita2d_clear_screen();
        draw_ops(ui.ops(), font);
        vita2d_end_drawing();
        vita2d_swap_buffers();
    }

    g_running = 0;
    if (th >= 0) { sceKernelWaitThreadEnd(th, NULL, NULL); sceKernelDeleteThread(th); }
    session.play(false);
    vita2d_free_pgf(font);
    vita2d_fini();
    sceKernelExitProcess(0);
    return 0;
}
