# Upstream application code

These files are copied from `firmware/dpp_fw/main` (upstream firmware 3.3.5)
and build unchanged against the ESP-IDF compatibility layer in `../compat`.
Keeping them close to upstream means a new upstream release can be merged by
copying the files over again and re-applying the edits below.

Local edits (search for `RP2350`):

| File | Change | Why |
|---|---|---|
| `hid_task.c` | USB serial-number strings are `(char[]){"..."}` instead of string literals | The code `sprintf`s into them; on RP2350 string literals live in read-only flash |

Not copied, because they are hardware-specific and rewritten in `../port`:
`input_task.c` (active-low matrix with a sixth row for the aux buttons),
`sd_task.c` (SD over SPI with FatFs), `bluetooth_task.c` and `esp_hid_gap.c`
(rewritten on BTstack in `../bt/`, or stubbed in version 1).
