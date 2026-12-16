/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 Dean Howell
 *
 * Development tool, not OS code. Windows 11 adapter for helper.c.
 *
 * test-targets.h (caller-generated, kept OUTSIDE Git, found via -I). It is included after
 * wih_target is defined here, and must contain exactly:
 *   static const wih_target wih_targets[2] = {
 *     { L"snow", L"C:\\abs\\path\\snow.exe", { 32 SHA-256 bytes }, PID_DWORD, CREATION_FILETIME_U64 },
 *     { L"vbox", L"C:\\abs\\path\\vbox.exe", { 32 SHA-256 bytes }, PID_DWORD, CREATION_FILETIME_U64 }
 *   };
 * Index 0 is role snow, index 1 is role vbox. PID 0 means inactive (live refused).
 * An admitted original SPEC-0098 viewer may additionally define WH_VIEWER_TARGET
 * as a pointer to one const wih_target with role L"viewer" in this same header.
 * It supports guarded input only; no placement or capture-inspection modes.
 * CREATION_FILETIME_U64 = (dwHighDateTime << 32) | dwLowDateTime. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <bcrypt.h>
#include "helper.h"
#include "capture.h"

/* Test seam: define WH_CAPTURE_QUERY(hwnd,pid,out) to substitute a pure result. */
#ifndef WH_CAPTURE_QUERY
#define WH_CAPTURE_QUERY(h, p, o) wh_capture_query((h), (p), (o))
#endif
static wh_capture g_cap = { 0, "not queried", 0 };

typedef struct {
  const wchar_t *role, *path;
  unsigned char sha256[32];
  DWORD pid;
  unsigned long long created;
} wih_target;
#include "test-targets.h"
#ifndef WH_TARGET_WINDOW
#define WH_TARGET_WINDOW ((UINT_PTR)0)
#endif

static HANDLE g_proc, g_file;
static const wih_target *g_t;
static HWND g_hwnd;
static int g_swap, g_physical_left, g_place, g_capture_inspect;
static ULONGLONG g_t0;

typedef struct { DWORD pid; int n; HWND h; } EW;

static unsigned long long ft(const FILETIME *f) {
  return ((unsigned long long)f->dwHighDateTime << 32) | f->dwLowDateTime;
}

static int alive(void) {
  FILETIME c, x, k, u;
  return WaitForSingleObject(g_proc, 0) == WAIT_TIMEOUT &&
         GetProcessTimes(g_proc, &c, &x, &k, &u) && ft(&c) == g_t->created;
}

static BOOL CALLBACK ew(HWND h, LPARAM l) {
  EW *e = (EW *)l;
  DWORD p = 0;
  if (WH_TARGET_WINDOW && (UINT_PTR)h != WH_TARGET_WINDOW) return TRUE;
  GetWindowThreadProcessId(h, &p);
  if (p == e->pid && IsWindowVisible(h)) {
    RECT rc;
    int has = GetClientRect(h, &rc);
    /* A zero-area utility cannot satisfy the client-area event guard. */
    if (has && rc.right > rc.left && rc.bottom > rc.top) { e->n++; e->h = h; }
    printf("{\"owned_window\":{\"handle\":\"%p\",\"client_read\":%s,\"width\":%ld,\"height\":%ld}}\n",
           (void *)h, has ? "true" : "false", has ? (long)(rc.right-rc.left) : 0L,
           has ? (long)(rc.bottom-rc.top) : 0L);
  }
  return TRUE;
}

static int fg_ok(void) {
  HWND f = GetForegroundWindow();
  return f && GetAncestor(f, GA_ROOT) == g_hwnd;
}

static int hash_ok(void) {
  BCRYPT_ALG_HANDLE a = NULL;
  BCRYPT_HASH_HANDLE h = NULL;
  unsigned char buf[65536], d[32];
  DWORD n;
  int ok = 0, good = 1;
  g_file = CreateFileW(g_t->path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_FLAG_SEQUENTIAL_SCAN, NULL);
  if (g_file == INVALID_HANDLE_VALUE) { g_file = NULL; return 0; }
  if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0) return 0;
  if (BCryptCreateHash(a, &h, NULL, 0, NULL, 0, 0) >= 0) {
    for (;;) {
      if (!ReadFile(g_file, buf, sizeof buf, &n, NULL)) { good = 0; break; }
      if (!n) break;
      if (BCryptHashData(h, buf, n, 0) < 0) { good = 0; break; }
    }
    ok = good && BCryptFinishHash(h, d, 32, 0) >= 0 && !memcmp(d, g_t->sha256, 32);
    BCryptDestroyHash(h);
  }
  BCryptCloseAlgorithmProvider(a, 0);
  return ok;
}

static const char *g_why = "none";
static int g_swap_known;
static const char *g_place_out = "not attempted";

/* Read-only: the input desktop must be named Default. */
static int desktop_ok(void) {
  wchar_t nm[32];
  DWORD need = 0;
  HDESK d = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
  int ok;
  if (!d) return 0;
  ok = GetUserObjectInformationW(d, UOI_NAME, nm, sizeof nm, &need) && !wcscmp(nm, L"Default");
  CloseDesktop(d);
  return ok;
}

static int deny(const char *why) { g_why = why; return 0; }

static int base_ok(void) {
  DWORD q = 0;
  if (!alive()) return deny("process");
  if (!IsWindow(g_hwnd) || !IsWindowVisible(g_hwnd)) return deny("window");
  GetWindowThreadProcessId(g_hwnd, &q);
  if (q != g_t->pid) return deny("owner");
  if (!fg_ok()) return deny("foreground");
  if ((GetSystemMetrics(SM_SWAPBUTTON) != 0) != g_swap) return deny("mapping");
  if (!desktop_ok()) return deny("desktop");
  return 1;
}

static int guard(void *c) {
  DWORD p = 0;
  int phys;
  POINT pt;
  RECT rc;
  HWND w;
  (void)c;
  g_cap.verified=0;g_cap.stage="not queried";g_cap.hr=0;
  if (!alive()) return deny("process");
  if (!IsWindow(g_hwnd) || !IsWindowVisible(g_hwnd)) return deny("window");
  GetWindowThreadProcessId(g_hwnd, &p);
  if (p != g_t->pid) return deny("owner");
  if (!fg_ok()) return deny("foreground");
  if ((GetSystemMetrics(SM_SWAPBUTTON) != 0) != g_swap) return deny("mapping");
  if (!desktop_ok()) return deny("desktop");
  if (!GetCursorPos(&pt)) return deny("cursor");
  w = WindowFromPoint(pt);
  phys = w && GetAncestor(w, GA_ROOT) == g_hwnd &&
         ScreenToClient(g_hwnd, &pt) && GetClientRect(g_hwnd, &rc) &&
         pt.x >= rc.left && pt.x < rc.right && pt.y >= rc.top && pt.y < rc.bottom;
  if (!phys) {
    /* Capture metadata is read-only receipt data; it never grants input. */
    memset(&g_cap, 0, sizeof g_cap);
    WH_CAPTURE_QUERY((void *)g_hwnd, (unsigned long)g_t->pid, &g_cap);
    if (!base_ok()) return 0;
    return deny("client area");
  }
  printf("{\"guard_client\":[%ld,%ld],\"client_size\":[%ld,%ld]}\n",
         (long)pt.x,(long)pt.y,(long)(rc.right-rc.left),(long)(rc.bottom-rc.top));
  return 1;
}

/* Positioning only: no cursor containment is required, and no input is ever sent. */
static int position_ok(void) {
  DWORD q = 0;
  if (!alive()) return deny("process");
  if (!IsWindow(g_hwnd) || !IsWindowVisible(g_hwnd)) return deny("window");
  GetWindowThreadProcessId(g_hwnd, &q);
  if (q != g_t->pid) return deny("owner");
  if ((GetSystemMetrics(SM_SWAPBUTTON) != 0) != g_swap) return deny("mapping");
  if (!desktop_ok()) return deny("desktop");
  return 1;
}

static const char *place_window(void) {
  if (!position_ok()) return g_why;
  if (((short)GetAsyncKeyState(VK_LBUTTON) | (short)GetAsyncKeyState(VK_RBUTTON)) < 0)
    return "button held";
  if (g_place == 2) {
    /* Owned VBox window only: move, without activation/input, far enough to
       investigate whether the captured host cursor can remain in its client.
       Recheck the regular physical containment guard before any later input. */
    if (!SetWindowPos(g_hwnd, NULL, -100, -140, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING)) {
      g_place_out = "SetWindowPos failed"; return "SetWindowPos";
    }
  } else if (!MoveWindow(g_hwnd, 100, 100, 1024, 854, TRUE)) {
    g_place_out = "MoveWindow failed"; return "MoveWindow";
  }
  g_place_out = "moved";
  if (!position_ok()) { g_place_out = "moved; recheck failed"; return g_why; }
  if (g_place == 2) {
    RECT rc; POINT origin = {0,0}, probe = {2,2}; HWND hit; int origin_owned;
    if (!GetClientRect(g_hwnd, &rc) || !ClientToScreen(g_hwnd, &origin)) {
      g_place_out = "moved; geometry unavailable"; return "client geometry";
    }
    printf("{\"placement_client_screen\":[%ld,%ld,%ld,%ld]}\n",
      (long)origin.x,(long)origin.y,(long)(rc.right-rc.left),(long)(rc.bottom-rc.top));
    hit = WindowFromPoint(probe);
    origin_owned = hit && GetAncestor(hit, GA_ROOT) == g_hwnd &&
      ScreenToClient(g_hwnd, &probe) && probe.x >= rc.left && probe.x < rc.right &&
      probe.y >= rc.top && probe.y < rc.bottom;
    printf("{\"observed_origin_2_2_owned_client\":%s}\n",origin_owned ? "true" : "false");
    if (!position_ok()) { g_place_out = "moved; recheck failed"; return g_why; }
  }
  return NULL;
}

static int place_plan_ok(const wh_plan *p) {
  return p->count == 1 && p->rows[0].button == 'N' && !p->rows[0].dx && !p->rows[0].dy;
}

static DWORD button_flags(int b) {
  int right = g_swap && !g_physical_left;
  if (b == 'D') return right ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN;
  if (b == 'U') return right ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP;
  return 0;
}

static int send_ev(void *c, int dx, int dy, int b) {
  INPUT in;
  UINT n;
  DWORD err = 0, fp = 0;
  HWND f;
  (void)c;
  memset(&in, 0, sizeof in);
  in.type = INPUT_MOUSE;
  in.mi.dx = dx;
  in.mi.dy = dy;
  if (dx || dy) in.mi.dwFlags |= MOUSEEVENTF_MOVE;
  in.mi.dwFlags |= button_flags(b);
  n = SendInput(1, &in, sizeof in);
  if (n != 1) err = GetLastError();
  f = GetForegroundWindow();
  if (f) GetWindowThreadProcessId(f, &fp);
  printf("{\"ev\":{\"dx\":%d,\"dy\":%d,\"b\":\"%c\",\"ret\":%u,\"err\":%lu,\"ms\":%llu,\"fgpid\":%lu}}\n",
         dx, dy, b, (unsigned)n, (unsigned long)err,
         (unsigned long long)(GetTickCount64() - g_t0), (unsigned long)fp);
  return (int)n;
}

static unsigned long long now_ms(void *c) { (void)c; return GetTickCount64(); }
static void sleep_ms(void *c, unsigned ms) { (void)c; Sleep(ms); }
static const char *mode_name(void) {
  return g_place == 2 ? "place-capture-origin" : g_place ? "place-window" :
    g_capture_inspect ? "inspect-capture" : "input";
}

/* Read-only status: capture metadata is never an input authorization. */
static const char *inspect_capture(void) {
  if (!base_ok()) return g_why;
  memset(&g_cap, 0, sizeof g_cap);
  WH_CAPTURE_QUERY((void *)g_hwnd, (unsigned long)g_t->pid, &g_cap);
  return base_ok() ? NULL : g_why;
}

static const char *preflight(void) {
  static wchar_t img[32768];
  DWORD sz = 32768;
  EW e;
  g_proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, g_t->pid);
  if (!g_proc) return "open process";
  if (!alive()) return "process identity";
  if (!QueryFullProcessImageNameW(g_proc, 0, img, &sz) || _wcsicmp(img, g_t->path))
    return "image path";
  if (!hash_ok()) return "image hash";
  e.pid = g_t->pid; e.n = 0; e.h = NULL;
  if (!EnumWindows(ew, (LPARAM)&e)) return "window enumeration";
  if (e.n != 1) return "window count";
  g_hwnd = e.h;
  if (((short)GetAsyncKeyState(VK_LBUTTON) | (short)GetAsyncKeyState(VK_RBUTTON)) < 0)
    return "button held";
  g_swap = GetSystemMetrics(SM_SWAPBUTTON) != 0;
  g_swap_known = 1;
  if (!desktop_ok()) return "desktop";
  if (g_place) return place_window();
  if (!fg_ok()) { SetForegroundWindow(g_hwnd); Sleep(150); }
  return guard(NULL) ? NULL : g_why;
}

/* Foreground and cursor values are read-only metadata taken at receipt time. */
static void receipt(int live, const wh_result *r) {
  DWORD fp = 0;
  HWND f = GetForegroundWindow();
  POINT pt;
  char cur[48] = "null";
  if (f) GetWindowThreadProcessId(f, &fp);
  if (GetCursorPos(&pt)) snprintf(cur, sizeof cur, "[%ld,%ld]", (long)pt.x, (long)pt.y);
  printf("{\"live\":%s,\"mode\":\"%s\",\"placement\":\"%s\",\"button_mode\":\"%s\",\"state\":\"%s\",\"reason\":\"%s\",\"guard_detail\":\"%s\","
         "\"foreground_pid\":%lu,\"expected_pid\":%lu,\"mapping_known\":%s,\"swap_buttons\":%s,"
         "\"cursor\":%s,\"rows_done\":%u,\"attempted\":%u,"
         "\"delivered\":%u,\"cleanup_tried\":%u,\"release_owed\":%d,"
         "\"capture_verified\":%s,\"capture_stage\":\"%s\",\"capture_hresult\":%ld,"
         "\"guest_accepted\":false}\n",
         live ? "true" : "false", mode_name(), g_place_out,
         g_physical_left ? "physical-left" : "primary",
         wh_status_name(r->state), r->reason, g_why,
         (unsigned long)fp, (unsigned long)(g_t ? g_t->pid : 0),
         g_swap_known ? "true" : "false",
         g_swap_known ? (g_swap ? "true" : "false") : "null", cur, r->rows_done,
         r->attempted, r->delivered, r->cleanup_tried, r->release_owed,
         g_cap.verified ? "true" : "false", g_cap.stage, g_cap.hr);
}

static int refuse(const char *m) { fprintf(stderr, "refused: %s\n", m); return 2; }

int main(int argc, char **argv) {
  static char buf[WH_MAX_BYTES + 1];
  const char *tn = NULL, *pf = NULL, *why;
  int live = 0, i, ti, st;
  size_t n;
  FILE *f;
  wh_plan pl;
  wh_result r;
  wh_backend be;
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--live") && !live) live = 1;
    else if (!strcmp(argv[i], "--physical-left") && !g_physical_left) g_physical_left = 1;
    else if (!strcmp(argv[i], "--place-window") && !g_place) g_place = 1;
    else if (!strcmp(argv[i], "--place-capture-origin") && !g_place) g_place = 2;
    else if (!strcmp(argv[i], "--inspect-capture") && !g_capture_inspect) g_capture_inspect = 1;
    else if (!strcmp(argv[i], "--target") && !tn && i + 1 < argc) tn = argv[++i];
    else if (!strcmp(argv[i], "--plan") && !pf && i + 1 < argc) pf = argv[++i];
    else return refuse("arguments");
  }
  if (!tn || !pf) return refuse("missing flag");
  ti = !strcmp(tn, "snow") ? 0 : !strcmp(tn, "vbox") ? 1 : -1;
#ifdef WH_VIEWER_TARGET
  if (!strcmp(tn, "viewer")) ti = 2;
#endif
  if (ti < 0) return refuse("unknown target");
  if (g_place == 2 && ti != 1) return refuse("origin placement requires vbox");
  if (wcscmp(wih_targets[0].role, L"snow") || wcscmp(wih_targets[1].role, L"vbox"))
    return refuse("target header roles");
#ifdef WH_VIEWER_TARGET
  if (ti == 2) {
    g_t = WH_VIEWER_TARGET;
    if (!g_t || wcscmp(g_t->role, L"viewer")) return refuse("viewer header role");
    if (g_place || g_capture_inspect) return refuse("viewer supports input only");
  } else
#endif
    g_t = &wih_targets[ti];
  f = fopen(pf, "rb");
  if (!f) return refuse("plan unreadable");
  n = fread(buf, 1, sizeof buf, f);
  if (ferror(f)) { fclose(f); return refuse("plan read error"); }
  fclose(f);
  st = wh_parse(buf, n, &pl);
  if (st) { fprintf(stderr, "refused: plan %s\n", wh_status_name(st)); return 2; }
  if (g_place && g_capture_inspect) return refuse("incompatible modes");
  if ((g_place || g_capture_inspect) && !place_plan_ok(&pl)) return refuse("inspection/placement plan");
  be.ctx = NULL; be.now_ms = now_ms; be.sleep_ms = sleep_ms; be.guard = guard; be.send = send_ev;
  if (!live) {
    wh_run(&pl, &be, 1, &r);
    printf("{\"live\":false,\"valid\":true,\"mode\":\"%s\",\"placement\":\"not attempted\",\"button_mode\":\"%s\",\"rows\":%u,\"total_ms\":%u,\"plan\":[", mode_name(), g_physical_left ? "physical-left" : "primary", pl.count, pl.total_ms);
    for (i = 0; i < (int)pl.count; i++)
      printf("%s[%d,%d,%u,\"%c\"]", i ? "," : "", pl.rows[i].dx, pl.rows[i].dy,
             pl.rows[i].delay, pl.rows[i].button);
    printf("]}\n");
    return 0;
  }
  memset(&r, 0, sizeof r);
  if (!g_t->pid) why = "inactive target";
  else why = preflight();
  if (why) {
    r.state = WH_E_TARGET; r.reason = why;
    receipt(1, &r);
    st = 3;
  } else {
    g_t0 = GetTickCount64();
    if (g_place) { r.state = WH_OK; r.reason = "window positioned"; st = 0; }
    else if (g_capture_inspect) {
      why = inspect_capture();
      r.state = why ? WH_E_TARGET : WH_OK;
      r.reason = why ? why : "capture inspected";
      st = why ? 3 : 0;
    }
    else st = wh_run(&pl, &be, 0, &r);
    receipt(1, &r);
  }
  if (g_file) CloseHandle(g_file);
  if (g_proc) CloseHandle(g_proc);
  return st ? 3 : 0;
}
