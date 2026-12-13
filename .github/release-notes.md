Router firmware for Tuya ZTU/ZT3L LED strip controllers (TLSR8258), built by this repo's Release workflow from the tagged commit. See the README section "Tuya ZTU / ZT3L strip controllers" before installing.

| Board | Device | Image type |
|---|---|---|
| `ijczzg9h` | Giderwel C05Z RGB+CCT, `_TZ3210_ijczzg9h` | `0x039E` |
| `xwqng7ol` | Giderwel C02Z CCT, `_TZ3210_xwqng7ol` | `0x039F` |

## Changes in build 17

Builds 15 and 16 were test images that never shipped, so this follows build 14.

- **Light-show settings survive a power cut.** Speed, hue, saturation, show level, takeover, density, phase and spread were reset to their defaults on every boot. A unicast datapoint frame that changes any of them now stores them in NV, and boot restores them. The write happens 2 s after the last change, so dragging a slider costs one flash write, and it is skipped if nothing changed. Group frames and cue lists never write it. The running effect itself is not stored: a unit still powers up with no show running.
- **The color mode survives a power cut.** The SDK's color record keeps hue/saturation and color temperature but not the mode, so every boot came up in color temperature: an RGB unit left on a color came back white. The mode and `currentX`/`currentY` are now restored at boot.
- **Test images no longer use up build numbers.** `MOES_APP_TEST_OVERRIDE=k` makes test image k of build N report version `0x11 N (0x30+k) 03`. That is above release N and below release N+1, so release numbers stay consecutive. Releases are unaffected.

Both settings live in new private NV items (`0x79` and `0x7A`); existing NV records keep their layout. Older builds ignore the new items, so going back to build 14 is safe; it just forgets them again.

Which file to serve from your OTA index (always filter the entry by `manufacturerName`):

- `*.tuya.zigbee`: converts a unit running **stock Tuya firmware** (`0x1141`/`0xD3A3`). The unit comes up factory-new and needs a permit-join window. Its Zigbee groups are lost, and its sleepy children must be woken afterward.
- `*.from0395.zigbee`: one-time step for a unit on an earlier build of this firmware that still used image type `0x0395` (builds 13 and older).
- `*.zigbee`: regular update for a unit already on its board's own image type.
- `*.bin`: raw image for flashing over SWS.

Verify downloads with `sha256sum -c SHA256SUMS`. Keep a full flash dump and an SWS programmer at hand: this is experimental firmware.
