# TEST-0091 - Host input instrumentation verification

IMPL-0078/SRC-0458..0461. Four focused CTests pass in three local profiles;
native compile/link/dry/inactive and faulty controls pass.87 oracle assertions,
30 fake-native guard assertions,11 fake observer methods overlap author coverage.
Windows injected events produced no guest motion;physical check not performed.
PC device control is diagnostic E2 only. Active-time bound exceeded,so no release
qualification. [Receipt](../../docs/development/windows-input-helper-evidence.json).

SRC-0492:31 injected guard assertions plus independently frozen30-assertion
oracle pass. Both detect a compiled restored-bypass control. Four helper CTests
pass in each of four host profiles;inactive native helper dry-run passes and live
refuses with zero input. These are host safety checks,not guest input passes.

SRC-0504..0507:physical-left selector,owned-window positioning without input and exact fullscreen-root binding.83 fake assertions/four CTests/four profiles,five compiled defects/16 CLI controls pass;actual guest motion/drag remains unqualified. [Current evidence](../../docs/development/owned-window-input-evidence.md).

2026-11-06, SRC-0600: native fake guards execute105 assertions with the default role set and114 with an inactive optional viewer binding, each under GCC and Clang ASAN/UBSAN. New cases refuse the absent selector, viewer placement/inspection and an inactive live binding with zero native input. Existing physical containment, ownership, mapping and cleanup cases remain. Six focused viewer/helper CTests pass per compiler profile. Live sustained host gestures remain separately classified in the [dated receipt](../../docs/development/release-input-20261105.md#2026-11-06-viewer-startup-and-sustained-host-input).
