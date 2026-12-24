# Understanding the local diagnostics

[Back to OunceTV](../README.md)

OunceTV writes `config/diagnostics.csv` on the SD card. Each row holds a Unix timestamp, an event name and four integer fields. A flag is 1 for yes and 0 for no. A dash below marks an unused field.

| Event | First | Second | Third | Fourth |
|---|---|---|---|---|
| `catalog` | Live channels | Groups | Channel limit hit | Guide programmes |
| `live_limits` | Channel limit hit | Group limit hit | — | — |
| `vod` | Films | Series | Film groups | Series groups |
| `vod_limits` | Film limit hit | Series limit hit | Film group limit hit | Series group limit hit |
| `m3u_prospero` | Accepted | Duplicates | Skipped | Catalog full |
| `play_started` | IPTV or Xtream | Open time in ms | — | — |
| `play_dimensions` | Video width | Video height | — | — |
| `play_failed` | IPTV or Xtream | Canceled | — | — |
| `play_stall` | Playback position in seconds | Frames shown | Frames dropped | — |
| `play_summary` | Decoded frames | Frames shown | Frames dropped | Network waits |

For missing categories, compare the catalog counts with the relevant limit flags. For choppy playback, look at frame drops and network waits separately. A wait can reflect several causes. The counters alone cannot identify a faulty server or prove a decoder bottleneck.

When reporting a problem, copy only the numbers needed to describe it. Remove timestamps if you prefer. Keep the regular log and your settings private.
