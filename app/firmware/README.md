# Firmware packages

These are unmodified copies of the upstream releases. Each one is checked against the upstream file (SHA-256).

| File | What it is | Licence | Source |
| --- | --- | --- | --- |
| `FM-1_015.fwsc` | M-VAVE FM-1 stock firmware V15 (the FM1 Open recovery image) | Apache-2.0, by M-VAVE (see `THIRD_PARTY-M-VAVE.md`, "Boot/update resources and recovery firmware") | [m-vave/fm1_open](https://github.com/m-vave/fm1_open/blob/4c7496daac04a95ff10d1afdcc8f9ead2dbabc41/sdk/firmware/FM-1_015.fwsc) `sdk/firmware/FM-1_015.fwsc` at 4c7496d |
| `fm1-dock-1.1.2.fwsc` | fm1-dock 1.1.2, Standard | GPL-3.0-only | [fm1-dock v1.1.2](https://github.com/joakimeriksson/fm1-dock/releases/tag/v1.1.2), source at tag `v1.1.2` |
| `fm1-dock-1.1.2-empty.fwsc` | fm1-dock 1.1.2, Empty dock | GPL-3.0-only | same |
| `fm1-dock-1.1.2-klingklang.fwsc` | fm1-dock 1.1.2, KLINGKLANG | GPL-3.0-only | same |

SHA-256:

```
db1642b2b6fa5c2cccb11ffd13878068bb28601678d3644049f99dc40e7edb8a  FM-1_015.fwsc
7f4e46c02a4b169dc4cfdab5b2956769c3a1ba9113d58e4ba931b2019e4f6d45  fm1-dock-1.1.2.fwsc
ec1b015350062f089c0452fdb562b69fff33196fa8d567df4b0770908d43fcd0  fm1-dock-1.1.2-empty.fwsc
a81fd3d60fd80149dbe403a53030498cab34749bcea29cca36d075445cc0394d  fm1-dock-1.1.2-klingklang.fwsc
```

`THIRD_PARTY-M-VAVE.md` is M-VAVE's own `THIRD_PARTY.md` from fm1_open at the same commit, unchanged. It holds the
full Apache-2.0 text and the notices M-VAVE asks redistributors to keep. "M-VAVE" and "FM-1" are M-VAVE's names;
Emuwave is not made or endorsed by M-VAVE.
