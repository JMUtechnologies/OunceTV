<p align="center">
  <img src="icon.jpg" width="112" alt="OunceTV retro television">
</p>

<h1 align="center">OunceTV</h1>
<p align="center">
  IPTV and media player for Nintendo Switch 2 homebrew<br>
  <strong>1.00 · Development preview · Build from source</strong>
</p>

**OunceTV** is for people with large IPTV libraries. Browse live groups, check the programme guide, pick up a series and see when an import hits a limit. Bring your own M3U playlist or Xtream account. No channels, subscriptions or account details are included.

Built on **[KaiVideo](https://github.com/mizuiroame/kaivideo)** by Mizuiro and contributors, with the M3U catalog parser and design inspiration from **[ProsperoTV](https://github.com/ThatGuyKalvin/ProsperoTV)** by BlackBearReloaded and contributors. [See exactly what came from each project](CREDITS.md).

![OunceTV Showcase with an example channel and now and next programmes](docs/screenshots/showcase_iptv_xtream_channel.png)

| Live guide | Film categories |
|:---:|:---:|
| ![Guide with a channel selected](docs/screenshots/live_iptv.png) | ![Film library filtered by category](docs/screenshots/iptv_films.png) |

*The desktop preview renderer uses fictional channels and films. Your library supplies its own titles and artwork.*

## Get started

1. With Git and Docker installed, build the player on your computer.

   ```sh
   git clone https://github.com/JMUtechnologies/OunceTV.git
   cd OunceTV
   ./build-ouncetv.sh
   ```

2. Copy the resulting `OunceTV.nro` to `sdmc:/switch/OunceTV/OunceTV.nro` and launch it on a Switch 2 already set up for compatible homebrew. Use a separate folder to keep other players' settings intact.
3. Open **Settings → IPTV**. Choose **M3U** and enter the list address, or choose **Xtream** and fill in the server, username and password. Choose **Load the channels**.
4. Press **X** to switch to IPTV. Use **ZL / ZR** for tabs, **Y** for groups or categories, **A** to open an item and **R** to favorite a channel.

Home previews up to 60 channels per group. Open **Live TV → Y** to browse the full imported group. For movies or series, use **Y** on the corresponding tab.

[Build and test](docs/building.md) · [Controls](docs/controls.md) · [IPTV setup](docs/iptv-and-addons.md) · [Playback](docs/playback.md) · [Privacy](SECURITY.md)

## What changes from KaiVideo 1.18.0?

| Configured limit | [KaiVideo 1.18.0](https://github.com/mizuiroame/kaivideo/tree/d65ea2d8f95b84103d800810feb9d942edde5d72) | OunceTV 1.00 |
|---|---:|---:|
| Live channels | 2,000 | **60,000** |
| IPTV groups per list | 300 | **600** |
| Xtream films | 30,000 | **100,000** |
| Xtream series | 10,000 | **50,000** |
| Downloaded list or API response | 32 MiB | **64 MiB** |

The [large-catalog test](tests/test_iptvshow.c) imports **41,000 synthetic channels in 350 groups** and checks the last group. Actual capacity depends on available memory, response size and provider data. A 30× higher live-channel limit says nothing about frames per second.

- The guide allocates programme storage as needed. The library uses a stable merge sort for recent titles.
- The IPTV interface adds group counts, selected-channel artwork and a warm color palette. Catalog warnings flag truncated imports.
- Numeric [diagnostics](docs/diagnostics.md) record catalog counts, opening time, stalls, dropped frames and network waits locally.

## What still needs work

- Some live channels can fail to open. 4K HEVC uses software decoding and can stutter or buffer. No playback speed improvement has been established against KaiVideo.
- This build has no Mac conversion service. Multi-quality HLS playlists still use KaiVideo's variant selection, which can choose a lower-resolution stream.
- ProsperoTV's parser checks successful M3U imports up to 8 MiB. The KaiVideo-based player and Xtream importer still handle playback and browsing. The full PS5 interface, local IPTV recording and multiview remain outside this preview.
- The KaiVideo updater is disabled. Build a newer revision and replace the NRO to update. Keep your config folder private.

Use only sources you have permission to watch. For a bug report, include the app version, source type, codec and a short description of what happened. **Never post credentials, playlist URLs or raw logs.**

## Credits and licensing

OunceTV is an independent community project maintained by [JMUtechnologies](https://github.com/JMUtechnologies). The combined project is distributed under **[GPL-3.0-or-later](LICENSE)**. KaiVideo's [MIT notice](third_party/KaiVideo-MIT.txt) and the [ProsperoTV parser notices](CREDITS.md#prosperotv) are preserved. See [credits](CREDITS.md) and [third-party licenses](docs/legal.md).
