Router firmware for Tuya ZTU/ZT3L LED strip controllers (TLSR8258), built by this repo's Release workflow from the tagged commit. See the README section "Tuya ZTU / ZT3L strip controllers" before installing.

| Board | Device | Image type |
|---|---|---|
| `ijczzg9h` | Giderwel C05Z RGB+CCT, `_TZ3210_ijczzg9h` | `0x039E` |
| `xwqng7ol` | Giderwel C02Z CCT, `_TZ3210_xwqng7ol` | `0x039F` |

Which file to serve from your OTA index (always filter the entry by `manufacturerName`):

- `*.tuya.zigbee`: converts a unit running **stock Tuya firmware** (`0x1141`/`0xD3A3`). The unit comes up factory-new and needs a permit-join window. Its Zigbee groups are lost, and its sleepy children must be woken afterward.
- `*.from0395.zigbee`: one-time step for a unit on an earlier build of this firmware that still used image type `0x0395` (builds 13 and older).
- `*.zigbee`: regular update for a unit already on its board's own image type.
- `*.bin`: raw image for flashing over SWS.

Verify downloads with `sha256sum -c SHA256SUMS`. Keep a full flash dump and an SWS programmer at hand: this is experimental firmware.
