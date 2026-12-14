<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0170 - FlushEvents (`A032`) for the Mac startup profile

2026-12-13; SRC-0652 / IMPL-0202 / TEST-0264. `_FlushEvents` is the first Toolbox request the
selected disk's Finder makes after `_Launch`. D0 holds the event mask in its low word and a stop mask
in its high word. The profile has no event source: nothing posts a mouse, keyboard, disk or update
event, so the queue is empty by construction. The published reference says an event not matching
the mask is not removed and the call returns 0 in D0's low word when all matching events were removed;
with nothing queued that is 0, and the call is a plain return (`clr.w %d0; rts`).

| Situation | Effect |
| --- | --- |
| Word `A032` on the Mac profile | D0's low word becomes 0; D0's high word, every other register and every memory word are unchanged |
| Any other word reaching the entry | refused through the existing stop |
| The 286 | not served (its refusal is unchanged) |

Open decision F6: the published text does not say what D0's high word holds on exit, so it is
left as it was. This service must be revisited when an event source is added (mouse and keyboard
through BootHush's scheduled guest input), because a queue that can hold events makes the result
and the removal real. The [receipt](../development/system-disk-launch-20261213.md) lists the
authored check (D0 `1234FF7F` returns `12340000`) and the selected-disk observation.
