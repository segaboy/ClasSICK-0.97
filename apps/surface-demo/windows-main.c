/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "presenter.h"
#include "arena.h"
#include "../native-drawing/workload.h"
#include "../product-scene/scene.h"
#include "../service-probe/probe.h"
#include "../../platform/windows/input.h"
#include "../../platform/windows/clock.h"
#include "../../core/input/mouse.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FRAME_WIDTH = 512, FRAME_HEIGHT = 342, INPUT_CAPACITY = 16 };
typedef struct {
    cs_arena arena;
    cs_qd_rect_port *drawing;
    cs_trap_gateway gateway;
    cs_native_draw_result result;
    uint32_t accepted_spaces;
    cs_mouse_button mouse;
    cs_input_queue input;
    cs_win_clock host_clock;
    cs_clock clock, fake_source;
    cs_time deadline;
    void *backing;
    cs_surface surfaces[2];
    uint8_t *storage[2], *scratch;
    size_t scratch_size;
    unsigned active, paints;
    unsigned consumed, clock_wakeups;
    unsigned native_space_presses, native_space_releases, native_escape_presses;
    uint32_t last_source, last_sequence;
    int failed, destroyed, fake_time, flash, timer_active;
} demo_state;

static size_t scene_stride(unsigned scene)
{
    return scene == 0 ? (size_t)FRAME_WIDTH * 4u + 8u
        : ((size_t)FRAME_WIDTH + 7u) / 8u + 5u;
}

static size_t buffer_budget(void)
{
    /* Fixed original demo geometry: this is not a Macintosh RAM budget. */
    size_t bytes = (scene_stride(0) + scene_stride(1) + (size_t)FRAME_WIDTH * 4u)
        * FRAME_HEIGHT;
    size_t alignment = _Alignof(cs_input_record);
    bytes += (alignment - bytes % alignment) % alignment
        + INPUT_CAPACITY * sizeof(cs_input_record);
    alignment=_Alignof(cs_qd_rect_port);
    return bytes+(alignment-bytes%alignment)%alignment+sizeof(cs_qd_rect_port);
}

static int init_buffers(demo_state *state, size_t capacity)
{
    cs_arena_span span;
    state->backing = malloc(capacity);
    if (state->backing == NULL || cs_arena_init(&state->arena, state->backing,
            capacity) != CS_ARENA_OK) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        size_t stride = scene_stride(i), size = stride * FRAME_HEIGHT;
        if (cs_arena_alloc(&state->arena, size, 1, &span) != CS_ARENA_OK) return 0;
        state->storage[i] = span.data;
        memset(span.data, 0, span.size);
        if (cs_surface_init(&state->surfaces[i], span.data, span.size,
                FRAME_WIDTH, FRAME_HEIGHT, stride,
                i == 0 ? CS_SURFACE_RGBA8 : CS_SURFACE_MONO1_MSB) != CS_SURFACE_OK)
            return 0;
    }
    state->scratch_size = (size_t)FRAME_WIDTH * FRAME_HEIGHT * 4u;
    if (cs_arena_alloc(&state->arena, state->scratch_size, 1, &span) != CS_ARENA_OK)
        return 0;
    state->scratch = span.data;
    if (cs_arena_alloc(&state->arena, INPUT_CAPACITY * sizeof(cs_input_record),
            _Alignof(cs_input_record), &span) != CS_ARENA_OK
            || cs_input_init(&state->input, (cs_input_record *)span.data,
                INPUT_CAPACITY) != CS_INPUT_OK) return 0;
    if(cs_arena_alloc(&state->arena,sizeof(cs_qd_rect_port),
            _Alignof(cs_qd_rect_port),&span)!=CS_ARENA_OK)return 0;
    state->drawing=(cs_qd_rect_port *)(void *)span.data;
    memset(span.data,0,span.size);
    return 1;
}

static int fill(cs_surface *surface, cs_rect rect, uint32_t color)
{
    return cs_surface_fill(surface, rect, color) == CS_SURFACE_OK;
}

static uint32_t shown_count(const demo_state *state)
{
    return state->mouse.presses > UINT32_MAX - state->accepted_spaces
        ? UINT32_MAX : state->accepted_spaces + state->mouse.presses;
}

static int scenes(demo_state *state)
{
    cs_service_probe_result service;
    if(!cs_service_probe(&state->gateway,&service) ||
        !cs_native_draw(state->drawing,&state->result))return 0;
    cs_product_state scene;
    scene.value=state->result.value;scene.inputs=shown_count(state);scene.progress=0;
    scene.phases=state->result.phase;scene.success=state->result.success;
    scene.pixels=state->drawing->pixels;
    return cs_product_scene(&state->surfaces[0],FRAME_WIDTH,FRAME_HEIGHT,0,&scene) &&
        cs_product_scene(&state->surfaces[1],FRAME_WIDTH,FRAME_HEIGHT,0,&scene);
}

static void title(HWND window, unsigned active)
{
    SetWindowTextW(window, active == 0
        ? L"ClasSICK 0.97 - Monochrome RGBA | Click: count | Space: count/switch format | Esc: close"
        : L"ClasSICK 0.97 - Monochrome 1-bit | Click: count | Space: count/switch format | Esc: close");
}

static void paint(HWND window, HDC dc, demo_state *state)
{
    RECT client;
    if (!GetClientRect(window, &client)
            || cs_win_present(dc, &state->surfaces[state->active], state->scratch,
                state->scratch_size, client.right, client.bottom) != CS_WIN_OK) {
        state->failed = 1;
        PostMessageW(window, WM_CLOSE, 0, 0);
    }
    ++state->paints;
}

static int flash(demo_state *state, int on)
{
    const cs_rect strip={12,314,501,319};
    if (!fill(&state->surfaces[0],strip,on ? 0x000000FFu : 0xFFFFFFFFu)
            || !fill(&state->surfaces[1],strip,on ? 1u : 0u)) return 0;
    state->flash=on;
    return 1;
}

static int sample_time(HWND window, demo_state *state)
{
    cs_time now;
    int reached=0;
    if (state->fake_time) now=state->fake_source.last;
    else if (cs_win_clock_read(&state->host_clock,&now)!=CS_WIN_TIME_OK) return 0;
    if (cs_clock_observe(&state->clock,now)!=CS_TIME_OK) return 0;
    if (state->flash) {
        if (cs_time_reached(now,state->deadline,&reached)!=CS_TIME_OK) return 0;
        if (reached) {
            if (!flash(state,0)) return 0;
            InvalidateRect(window,NULL,FALSE);
        }
    }
    return 1;
}

static int consume_input(HWND window, demo_state *state)
{
    cs_input_record record;
    cs_input_result result;
    while ((result = cs_input_pop(&state->input, &record)) == CS_INPUT_OK) {
        ++state->consumed;
        state->last_source = record.event.source;
        state->last_sequence = record.sequence;
        if (record.event.action != CS_KEY_PRESS || record.event.repeat != 0) continue;
        if (record.event.key == CS_KEY_SPACE) {
            if (cs_time_add(state->clock.last,(cs_time){0,250000000},&state->deadline)
                    !=CS_TIME_OK || !flash(state,1)) return 0;
            if(state->accepted_spaces!=UINT32_MAX)++state->accepted_spaces;
            if(!cs_product_scene_input(&state->surfaces[0],shown_count(state)) ||
                !cs_product_scene_input(&state->surfaces[1],shown_count(state)))return 0;
            state->active ^= 1u;
            title(window, state->active);
            InvalidateRect(window, NULL, FALSE);
        } else if (record.event.key == CS_KEY_ESCAPE) {
            DestroyWindow(window);
            return 1;
        }
    }
    return result == CS_INPUT_ERR_EMPTY;
}

static int submit_input(HWND window, demo_state *state, const cs_input_event *event)
{
    if (!sample_time(window,state) || cs_input_push(&state->input, event) != CS_INPUT_OK
            || !consume_input(window, state)) {
        state->failed = 1;
        return 0;
    }
    return 1;
}

static int mouse_sample(HWND window, demo_state *state, uint32_t down)
{
    /* Held state changes before any capture call, so re-entrant
     * WM_CAPTURECHANGED observes down=0 and is a no-op. */
    uint32_t before = shown_count(state);
    if (cs_mouse_button_sample(&state->mouse, down) > CS_MOUSE_CHANGED) {
        state->failed = 1;
        return 0;
    }
    if (shown_count(state) == before) return 1;
    if (!cs_product_scene_input(&state->surfaces[0], shown_count(state))
            || !cs_product_scene_input(&state->surfaces[1], shown_count(state))) {
        state->failed = 1;
        return 0;
    }
    InvalidateRect(window, NULL, FALSE);
    return 1;
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    demo_state *state = (demo_state *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        const CREATESTRUCTW *create = (const CREATESTRUCTW *)lparam;
        state = (demo_state *)create->lpCreateParams;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)state);
        return TRUE;
    }
    if (state == NULL) return DefWindowProcW(window, message, wparam, lparam);
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT ps = {0};
        HDC dc = BeginPaint(window, &ps);
        paint(window, dc, state);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        paint(window, (HDC)wparam, state);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER:
        if (wparam!=1 || !state->timer_active || state->destroyed) return 0;
        ++state->clock_wakeups;
        if (!sample_time(window,state)) {
            state->failed=1;
            PostMessageW(window,WM_CLOSE,0,0);
        }
        return 0;
    case WM_SIZE:
        InvalidateRect(window, NULL, FALSE);
        return 0;
    case WM_DPICHANGED: {
        const RECT *suggested = (const RECT *)lparam;
        if (!SetWindowPos(window, NULL, suggested->left, suggested->top,
                suggested->right - suggested->left, suggested->bottom - suggested->top,
                SWP_NOZORDER|SWP_NOACTIVATE)) state->failed = 1;
        return 0;
    }
    case WM_KEYDOWN:
    case WM_KEYUP: {
        cs_input_event event;
        int mapped = cs_win_key_event(message, wparam, lparam, 2, &event);
        if (mapped == CS_WIN_INPUT_MAPPED) {
            if (event.key == CS_KEY_SPACE && event.repeat == 0) {
                if (event.action == CS_KEY_PRESS) ++state->native_space_presses;
                else ++state->native_space_releases;
            }
            if (event.key == CS_KEY_ESCAPE && event.action == CS_KEY_PRESS
                    && event.repeat == 0) ++state->native_escape_presses;
            if (!submit_input(window, state, &event)) PostMessageW(window, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        int down = message == WM_LBUTTONDOWN;
        if (!mouse_sample(window, state, down ? 1u : 0u)) PostMessageW(window, WM_CLOSE, 0, 0);
        else if (down && GetCapture() != window) SetCapture(window);
        else if (!down && GetCapture() == window) ReleaseCapture();
        return 0;
    }
    case WM_CAPTURECHANGED:
        if ((HWND)lparam != window && !mouse_sample(window, state, 0))
            PostMessageW(window, WM_CLOSE, 0, 0);
        return 0;
    case WM_CANCELMODE:
    case WM_KILLFOCUS:
        if (!mouse_sample(window, state, 0)) PostMessageW(window, WM_CLOSE, 0, 0);
        if (GetCapture() == window) ReleaseCapture();
        return 0;
    case WM_DESTROY:
        if (state->timer_active) {
            if (!KillTimer(window,1)) state->failed=1;
            state->timer_active=0;
        }
        state->destroyed = 1;
        PostQuitMessage(0);
        return 0;
    case WM_NCDESTROY:
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        break;
    default: break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static int verify_print(HWND window, demo_state *state, int scale)
{
    BITMAPINFO info = {0};
    RECT client;
    HDC dc = CreateCompatibleDC(NULL);
    void *bytes = NULL;
    HBITMAP bitmap = NULL, previous = NULL;
    int passed = 0;
    if (dc == NULL || !GetClientRect(window, &client)
            || client.right != FRAME_WIDTH * scale || client.bottom != FRAME_HEIGHT * scale)
        goto cleanup;
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = client.right; info.bmiHeader.biHeight = -client.bottom;
    info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bytes, NULL, 0);
    if (bitmap == NULL || bytes == NULL) goto cleanup;
    previous = (HBITMAP)SelectObject(dc, bitmap);
    /* The test suite checks this pointer-width value against HGDI_ERROR. */
    if (previous == NULL || previous == (HBITMAP)(intptr_t)-1) goto cleanup;
    SendMessageW(window, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT);
    passed = !state->failed && state->paints != 0
        && GetPixel(dc,2*scale,2*scale)==RGB(255,255,255)
        && GetPixel(dc,8*scale,8*scale)==RGB(0,0,0)
        && GetPixel(dc,40*scale,28*scale)==RGB(0,0,0)
        && GetPixel(dc,12*scale,316*scale)==(state->flash?RGB(0,0,0):RGB(255,255,255));
cleanup:
    if (previous != NULL && previous != (HBITMAP)(intptr_t)-1) SelectObject(dc, previous);
    if (bitmap != NULL) DeleteObject(bitmap);
    if (dc != NULL) DeleteDC(dc);
    return passed;
}

static int resize_client(HWND window, int scale)
{
    RECT rect = {0,0,FRAME_WIDTH*scale,FRAME_HEIGHT*scale};
    UINT dpi = GetDpiForWindow(window);
    return dpi != 0 && AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi)
        && SetWindowPos(window, NULL, 0, 0, rect.right - rect.left,
            rect.bottom - rect.top, SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
}

static int verify_input(HWND window, demo_state *state)
{
    const cs_input_event press = {1,CS_KEY_SPACE,CS_KEY_PRESS,0};
    const cs_input_event release = {1,CS_KEY_SPACE,CS_KEY_RELEASE,0};
    const cs_input_event repeat = {1,CS_KEY_SPACE,CS_KEY_PRESS,1};
    const cs_input_event escape = {1,CS_KEY_ESCAPE,CS_KEY_PRESS,0};
    cs_input_record before[INPUT_CAPACITY];
    if (!submit_input(window, state, &press) || state->active != 1
            || !submit_input(window, state, &release)
            || !submit_input(window, state, &repeat) || state->active != 1) return 0;
    SendMessageW(window, WM_KEYUP, VK_SPACE, (LPARAM)INT32_MIN);
    SendMessageW(window, WM_KEYDOWN, VK_SPACE, 0);
    if (state->active != 0 || state->consumed != 5 || state->last_source != 2
            || state->last_sequence != 5 || state->input.count != 0) return 0;
    SendMessageW(window, WM_KEYDOWN, 'A', 0);
    if (state->consumed != 5 || !verify_print(window, state, 1)) return 0;
    if (cs_input_reset(&state->input) != CS_INPUT_OK) return 0;
    for (unsigned i = 0; i < INPUT_CAPACITY; ++i)
        if (cs_input_push(&state->input, &repeat) != CS_INPUT_OK) return 0;
    memcpy(before, state->input.storage, sizeof(before));
    if (submit_input(window, state, &press) || !state->failed
            || state->input.count != INPUT_CAPACITY || state->input.next_sequence != 17
            || memcmp(before, state->input.storage, sizeof(before)) != 0) return 0;
    state->failed = 0;
    if (!consume_input(window, state) || state->input.count != 0 || state->active != 0
            || state->last_sequence != 16 || state->last_source != 1) return 0;
    if (!submit_input(window, state, &escape) || !state->destroyed || IsWindow(window)) return 0;
    puts("SPEC-0004 hidden viewer synthetic/native FIFO, repeat, overflow/recovery, close: PASS");
    return 1;
}

static int verify_clock(HWND window,demo_state *state)
{
    const cs_input_event press={1,CS_KEY_SPACE,CS_KEY_PRESS,0};
    const cs_input_event repeat={1,CS_KEY_SPACE,CS_KEY_PRESS,1};
    if (!submit_input(window,state,&press) || !state->flash || !verify_print(window,state,1)) return 0;
    if (cs_clock_advance(&state->fake_source,(cs_time){0,249999999})!=CS_TIME_OK) return 0;
    SendMessageW(window,WM_TIMER,1,0);
    if (!state->flash || !verify_print(window,state,1) || !submit_input(window,state,&repeat)
            || state->deadline.seconds!=0 || state->deadline.nanoseconds!=250000000) return 0;
    if (cs_clock_advance(&state->fake_source,(cs_time){0,1})!=CS_TIME_OK) return 0;
    SendMessageW(window,WM_TIMER,1,0);
    if (state->flash || !verify_print(window,state,1)) return 0;
    SendMessageW(window,WM_KEYDOWN,VK_SPACE,0);
    if (!state->flash || state->active!=0 || !verify_print(window,state,1)) return 0;
    if (cs_clock_advance(&state->fake_source,(cs_time){7,0})!=CS_TIME_OK) return 0;
    SendMessageW(window,WM_TIMER,1,0);
    if (state->flash || !verify_print(window,state,1) || state->failed) return 0;
    SendMessageW(window,WM_CLOSE,0,0);
    if (!state->destroyed || state->timer_active || IsWindow(window)) return 0;
    puts("SPEC-0005 hidden viewer fake/native-input deadline pixels and timer lifecycle: PASS");
    return 1;
}

static int verify_live_clock(HWND window,demo_state *state)
{
    MSG message;
    SendMessageW(window,WM_KEYDOWN,VK_SPACE,0);
    while (state->clock_wakeups==0) {
        BOOL received=GetMessageW(&message,NULL,0,0);
        if (received<=0) return 0;
        TranslateMessage(&message); DispatchMessageW(&message);
    }
    if (state->failed || (state->clock.last.seconds==0 && state->clock.last.nanoseconds==0)
            || !verify_print(window,state,1)) return 0;
    SendMessageW(window,WM_CLOSE,0,0);
    if (!state->destroyed || state->timer_active || IsWindow(window)) return 0;
    puts("SPEC-0005 hidden viewer live QPC and delivered Windows timer: PASS");
    return 1;
}

/* message 0 means a real ReleaseCapture(), delivering WM_CAPTURECHANGED. */
static int mouse_step(HWND window, demo_state *state, uint8_t *const before[2],
    UINT message, LPARAM lparam, uint32_t presses, uint32_t down, int owned)
{
    unsigned active = state->active;
    int lit = state->flash;
    uint32_t shown = shown_count(state);
    for (unsigned i = 0; i < 2; ++i)
        memcpy(before[i], state->storage[i], scene_stride(i) * FRAME_HEIGHT);
    if (message == 0) ReleaseCapture();
    else SendMessageW(window, message, 0, lparam);
    if (state->failed || state->mouse.presses != presses || state->mouse.down != down
            || (GetCapture() == window) != owned || state->active != active
            || state->flash != lit) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        size_t size = scene_stride(i) * FRAME_HEIGHT;
        cs_surface expected;
        int same = memcmp(before[i], state->storage[i], size) == 0;
        /* Independent fixed-layout bound: no byte outside the documented
         * 80x20 counter cell (including row padding) may change. */
        size_t first = i == 0 ? 352u * 4u : 44u;
        size_t last = i == 0 ? 432u * 4u : 54u;
        for (size_t y = 0; y < FRAME_HEIGHT; ++y)
            for (size_t x = 0; x < scene_stride(i); ++x)
                if (!(y >= 286u && y < 306u && x >= first && x < last)
                        && before[i][y * scene_stride(i) + x]
                        != state->storage[i][y * scene_stride(i) + x]) return 0;
        if (shown_count(state) == shown) { if (!same) return 0; continue; }
        /* Counter pixels change; every other byte matches the prior frame. */
        if (same || cs_surface_init(&expected, before[i], size, FRAME_WIDTH, FRAME_HEIGHT,
                scene_stride(i), i == 0 ? CS_SURFACE_RGBA8 : CS_SURFACE_MONO1_MSB) != CS_SURFACE_OK
                || !cs_product_scene_input(&expected, shown_count(state))
                || memcmp(before[i], state->storage[i], size) != 0) return 0;
    }
    return verify_print(window, state, 1);
}

static int verify_mouse(HWND window, demo_state *state)
{
    const LPARAM in = MAKELPARAM(20, 20), out = MAKELPARAM((WORD)-30, (WORD)-30);
    uint8_t *before[2] = {malloc(scene_stride(0) * FRAME_HEIGHT),
        malloc(scene_stride(1) * FRAME_HEIGHT)};
    int passed = before[0] != NULL && before[1] != NULL
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 1, 1, 1)
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 1, 1, 1)
        && mouse_step(window, state, before, WM_LBUTTONUP, in, 1, 0, 0)
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 2, 1, 1)
        && mouse_step(window, state, before, WM_LBUTTONUP, out, 2, 0, 0)
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 3, 1, 1)
        && mouse_step(window, state, before, 0, 0, 3, 0, 0)
        && mouse_step(window, state, before, WM_LBUTTONUP, in, 3, 0, 0)
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 4, 1, 1)
        && mouse_step(window, state, before, WM_CANCELMODE, 0, 4, 0, 0)
        && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 5, 1, 1)
        && mouse_step(window, state, before, WM_KILLFOCUS, 0, 5, 0, 0);
    if (passed) {
        SendMessageW(window, WM_KEYDOWN, VK_SPACE, 0);
        passed = state->accepted_spaces == 1 && state->active == 1 && state->flash
            && shown_count(state) == 6 && verify_print(window, state, 1)
            && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 6, 1, 1)
            && shown_count(state) == 7
            && mouse_step(window, state, before, WM_LBUTTONUP, in, 6, 0, 0);
    }
    if (passed) {
        state->accepted_spaces = UINT32_MAX - 7u;
        passed = mouse_step(window, state, before, WM_LBUTTONDOWN, in, 7, 1, 1)
            && shown_count(state) == UINT32_MAX
            && mouse_step(window, state, before, WM_LBUTTONUP, in, 7, 0, 0)
            && mouse_step(window, state, before, WM_LBUTTONDOWN, in, 8, 1, 1)
            && mouse_step(window, state, before, WM_LBUTTONUP, in, 8, 0, 0);
    }
    free(before[0]);
    free(before[1]);
    if (!passed) return 0;
    SendMessageW(window, WM_CLOSE, 0, 0);
    if (!state->destroyed || IsWindow(window)) return 0;
    puts("SPEC-0039 hidden viewer dispatched mouse messages/capture/Space sum (no platform or human input): PASS");
    return 1;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command, int show)
{
    WNDCLASSW klass = {0};
    HWND window = NULL;
    RECT rectangle = {0,0,FRAME_WIDTH,FRAME_HEIGHT};
    demo_state state = {0};
    int result = 1, registered = 0, start_stage = 0;
    /* The host runtime parses quoting/whitespace; LLDB adds a trailing delimiter. */
    const char *option = __argc == 2 ? __argv[1] : "";
    int verify = strcmp(option, "--verify") == 0;
    int verify_memory = strcmp(option, "--verify-memory") == 0;
    int verify_keys = strcmp(option, "--verify-input") == 0;
    int verify_key_memory = strcmp(option, "--verify-input-memory") == 0;
    int verify_time=strcmp(option,"--verify-clock")==0;
    int verify_live=strcmp(option,"--verify-clock-live")==0;
    int incomplete_start=strcmp(option,"--verify-start-incomplete")==0;
    int verify_start=strcmp(option,"--verify-start")==0 || incomplete_start;
    int validate_start=strcmp(option,"--validate-start")==0;
    int verify_clicks=strcmp(option,"--verify-mouse")==0;
    (void)previous;
    (void)command;
    if (__argc != 1 && (__argc != 2 || (!verify && !verify_memory && !verify_keys
            && !verify_key_memory && !verify_time && !verify_live
            && !verify_start && !validate_start && !verify_clicks))) return 2;
    if (verify_key_memory) {
        if (buffer_budget() != 1427488u+sizeof(cs_qd_rect_port) || init_buffers(&state,1427487u)
                || state.backing == NULL || state.arena.used != 1427166u
                || state.scratch == NULL || state.input.storage != NULL) goto cleanup;
        puts("SPEC-0004 viewer one-byte-short input storage: PASS");
        result = 0;
        goto cleanup;
    }
    if (verify_memory) {
        /* Independent literal lengths for the fixed color/mono/scratch scene. */
        if (buffer_budget() != 1427488u+sizeof(cs_qd_rect_port) || init_buffers(&state,1427165u)
                || state.backing == NULL || state.arena.used != 726750u
                || state.scratch != NULL) goto cleanup;
        puts("SPEC-0003 viewer undersized backing pool: PASS");
        result = 0;
        goto cleanup;
    }
    /* Set before any UI: keep frame pixels sharp at non-integer desktop scaling. */
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        goto cleanup;
    state.fake_time=verify_time;
    if (cs_clock_init(&state.clock,(cs_time){0,0})!=CS_TIME_OK
            || cs_clock_init(&state.fake_source,(cs_time){0,0})!=CS_TIME_OK
            || (!state.fake_time && cs_win_clock_init(&state.host_clock)!=CS_WIN_TIME_OK)
            || cs_mouse_button_begin(&state.mouse,0)!=CS_MOUSE_OK) goto cleanup;
    if (!init_buffers(&state, buffer_budget()) || !scenes(&state)) goto cleanup;
    klass.lpfnWndProc = window_proc; klass.hInstance = instance;
    klass.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    if (klass.hCursor == NULL) goto cleanup;
    klass.lpszClassName = L"ClasSICK097OriginalSurfaceViewer";
    if (RegisterClassW(&klass) == 0) goto cleanup;
    registered = 1;
    if (!verify && !verify_keys && !verify_time && !verify_live && !verify_start && !verify_clicks) { rectangle.right *= 2; rectangle.bottom *= 2; }
    if (!AdjustWindowRect(&rectangle, WS_OVERLAPPEDWINDOW, FALSE)) goto cleanup;
    window = CreateWindowExW(0, klass.lpszClassName, L"ClasSICK 0.97",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        rectangle.right - rectangle.left, rectangle.bottom - rectangle.top,
        NULL, NULL, instance, &state);
    if (window == NULL || !resize_client(window, verify || verify_keys || verify_time || verify_live || verify_start || verify_clicks ? 1 : 2)) goto cleanup;
    title(window, 0);
    if (verify_time || verify_live || (!verify && !verify_keys && !verify_clicks)) {
        if (SetTimer(window,1,25,NULL)==0) goto cleanup;
        state.timer_active=1;
    }
    if (verify_live) {
        if (!verify_live_clock(window,&state)) goto cleanup;
        result=0;
    } else if (verify_time) {
        if (!verify_clock(window,&state)) goto cleanup;
        result=0;
    } else if (verify_clicks) {
        if (!verify_mouse(window, &state)) goto cleanup;
        result = 0;
    } else if (verify_keys) {
        if (!verify_input(window, &state)) goto cleanup;
        result = 0;
    } else if (verify) {
        if (state.arena.capacity != 1427488u+sizeof(cs_qd_rect_port) || state.arena.used != 1427488u+sizeof(cs_qd_rect_port)
                || state.storage[0] != state.arena.storage
                || state.storage[1] != state.arena.storage + 703152u
                || state.scratch != state.arena.storage + 726750u
                || (unsigned char *)state.input.storage != state.arena.storage + 1427168u)
            goto cleanup;
        if (!verify_print(window, &state, 1)) goto cleanup;
        if (GetAwarenessFromDpiAwarenessContext(GetThreadDpiAwarenessContext())
                    != DPI_AWARENESS_PER_MONITOR_AWARE
                || !resize_client(window, 2)
                || !verify_print(window, &state, 2)) goto cleanup;
        SendMessageW(window, WM_KEYDOWN, VK_SPACE, 0);
        if (state.active != 1 || !verify_print(window, &state, 2)) goto cleanup;
        SendMessageW(window, WM_KEYDOWN, VK_SPACE, (LPARAM)1 << 30);
        if (state.active != 1) goto cleanup;
        SendMessageW(window, WM_CLOSE, 0, 0);
        if (!state.destroyed || IsWindow(window)) goto cleanup;
        puts("SPEC-0002 hidden window create/resize/paint/switch/close: PASS");
        result = 0;
    } else {
        MSG message;
        if (verify_start || validate_start) {
            if (state.arena.capacity != 1427488u+sizeof(cs_qd_rect_port) || state.arena.used != 1427488u+sizeof(cs_qd_rect_port)
                    || !verify_print(window,&state,verify_start ? 1 : 2)) {
                fputs("B1 initial arena/scene check failed.\n",stderr);
                goto cleanup;
            }
        }
        if (verify_start) {
            const cs_input_event synthetic={1,CS_KEY_SPACE,CS_KEY_PRESS,0};
            if (incomplete_start) {
                if (!PostMessageW(window,WM_KEYDOWN,VK_ESCAPE,1)) goto cleanup;
            } else if (!submit_input(window,&state,&synthetic) || state.active!=1
                    || !verify_print(window,&state,1)
                    || !PostMessageW(window,WM_KEYDOWN,VK_SPACE,1)
                    || !PostMessageW(window,WM_KEYDOWN,VK_SPACE,((LPARAM)1<<30)|1)
                    || !PostMessageW(window,WM_KEYUP,VK_SPACE,
                        (LPARAM)((uint32_t)1<<31)|((LPARAM)1<<30)|1)
                    || !PostMessageW(window,WM_APP+1,0,0)) goto cleanup;
        } else {
            if (validate_start) {
                SetWindowTextW(window,L"ClasSICK 0.97 validation | Tap Space twice, wait for strip to clear, then Esc");
                puts("B1 live validation: tap Space twice; confirm color/mono/color and brief bottom strip; then Esc.");
                fflush(stdout);
            }
            ShowWindow(window, show);
        }
        UpdateWindow(window);
        for (;;) {
            BOOL received = GetMessageW(&message, NULL, 0, 0);
            if (received == -1) goto cleanup;
            if (received == 0) break;
            TranslateMessage(&message); DispatchMessageW(&message);
            if (verify_start) {
                if (message.message==WM_APP+1) {
                    if (start_stage!=0 || state.consumed!=4 || state.active!=0
                            || state.last_source!=2 || state.last_sequence!=4
                            || state.input.count!=0 || state.native_space_presses!=1
                            || state.native_space_releases!=1
                            || !verify_print(window,&state,1)) goto cleanup;
                    start_stage=1;
                }
                if (start_stage==1 && message.message==WM_TIMER && !state.flash) {
                    if (!verify_print(window,&state,1)
                            || !PostMessageW(window,WM_KEYDOWN,VK_ESCAPE,1)) goto cleanup;
                    start_stage=2;
                }
                if (state.failed || state.clock.last.seconds>=5) goto cleanup;
            }
        }
        result = state.failed ? 1 : 0;
        if (verify_start || validate_start) {
            if (!state.destroyed || state.timer_active || IsWindow(window)
                    || state.clock_wakeups==0 || state.paints==0 || state.flash
                    || state.active!=0 || state.native_escape_presses!=1
                    || state.last_source!=2 || state.last_sequence!=state.consumed
                    || state.input.count!=0 || state.arena.used!=1427488u+sizeof(cs_qd_rect_port)
                    || state.native_space_presses!=(verify_start ? 1u : 2u)
                    || state.native_space_releases!=(verify_start ? 1u : 2u)
                    || (verify_start && (start_stage!=2 || state.consumed!=5))) result=1;
        }
    }
cleanup:
    if (window != NULL && IsWindow(window)) DestroyWindow(window);
    if (registered && !UnregisterClassW(klass.lpszClassName, instance)) result=1;
    /* Window callbacks have ended; every span is retired before pool release. */
    {
        cs_input_result input_reset=cs_input_reset(&state.input);
        cs_arena_result arena_reset=cs_arena_reset(&state.arena);
        if ((verify_start || validate_start) && (state.failed
                || input_reset!=CS_INPUT_OK || arena_reset!=CS_ARENA_OK
                || state.input.count!=0 || state.arena.used!=0)) result=1;
    }
    free(state.backing);
    state.backing=NULL;
    if (verify_start || validate_start) {
        printf("B1 %s: %s; presses=%u releases=%u escape=%u consumed=%u timer=%u destroyed=%d retired=%zu\n",
            verify_start ? "queued-message integration" : "operator keyboard session",
            result==0 ? "PASS" : "INCOMPLETE/FAIL",state.native_space_presses,
            state.native_space_releases,state.native_escape_presses,state.consumed,
            state.clock_wakeups,state.destroyed,state.arena.used);
    }
    if (result != 0) fputs(verify_start || validate_start
        ? "ClasSICK 0.97 hosted start incomplete; see hosted-start-audit.md.\n"
        : "ClasSICK 0.97 viewer failed; see SPEC-0002.\n", stderr);
    return result;
}
