/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Inactive fixtures only. No live process or path is bound. */
static const wih_target wih_targets[2] = {
    {L"snow", L"", {0}, 0, 0ULL},
    {L"vbox", L"", {0}, 0, 0ULL}
};
#ifdef CLASSICK_TEST_VIEWER
static const wih_target wih_viewer = {L"viewer", L"", {0}, 0, 0ULL};
#define WH_VIEWER_TARGET (&wih_viewer)
#endif
