# IMPL-0139 - Original 286 preview media

2026-11-16; SRC-0608 / SRC-0610 / SPEC-0110. Original 286 assembly boot sector
and floppy installer, plus source-pinned media construction. Reuses the
unchanged qualified native window payload and original floppy transport.
No Apple/Microsoft firmware or new third-party implementation source used.
Self-reviewed; physical and independent human provenance review remain open.
See the [canonical receipt](../../docs/development/paired-preview-readiness-20261116.md).

On November 23 the installer gained a fifth bounded floppy read so that
its staging overhead fits alongside a full 59-sector native payload.
[Loader change and tests](../../docs/development/system-disk-dispatch-20261123.md).
