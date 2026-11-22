<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0177 - Native disk-startup PBMountVol

2026-11-22. SPEC-0147 / TEST-0238. Original Codex-assisted implementation.
`personality/system1/startup-mount.[ch]` uses the existing independently
authored MFS mount and translates its acquisition and validation results.
It serializes a guest VCB from decoded fields and guest addresses. Both
normal targets retain the mounted device, charge a real allocation to the
system heap, copy its map and master directory sector into guest RAM, and
publish the single-volume queue and default record.

The Macintosh disk-startup C and assembly entries keep the IWM provider
alive across the handoff and move the synchronous call to a reserved kernel
stack. The installed 286 uses its separately mounted floppy and guarded
banked interpreter hook. The ordinary trap directory takes precedence on
each platform. Source inputs were the published SRC-0630 interface facts
and existing original project sources and specifications. No protected media
or implementation code was examined. GPL-3.0-or-later. Human provenance
review remains open.
