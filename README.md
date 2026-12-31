<p align="center">
  <img src="icon.jpg" width="112" alt="OunceTV retro television">
</p>

<h1 align="center">OunceTV</h1>
<p align="center">
  IPTV and media player for Nintendo Switch 2 homebrew<br>
  <strong>Update 1.01 · cold ak jmutechnologies</strong>
</p>

**[Download OunceTV.nro](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.01/OunceTV.nro)** · [SD card ZIP](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.01/OunceTV-1.01.zip) · [Mac offline Ethernet guide](docs/offline-ethernet.md) · [Release notes](https://github.com/JMUtechnologies/OunceTV/releases/tag/v1.01)

**OunceTV** is for people with large IPTV libraries. Browse live groups, check the programme guide, pick up a series and see when an import hits a limit. Bring your own M3U playlist or Xtream account. No channels, subscriptions or account details are included.

Built on **[KaiVideo](https://github.com/mizuiroame/kaivideo)** by Mizuiro and contributors, with the M3U catalog parser and design inspiration from **[ProsperoTV](https://github.com/ThatGuyKalvin/ProsperoTV)** by BlackBearReloaded and contributors. [See exactly what came from each project](CREDITS.md).

![OunceTV Showcase with an example channel and now and next programmes](docs/screenshots/showcase_iptv_xtream_channel.png)

| Live guide | Film categories |
|:---:|:---:|
| ![Guide with a channel selected](docs/screenshots/live_iptv.png) | ![Film library filtered by category](docs/screenshots/iptv_films.png) |

*The desktop preview renderer uses fictional channels and films. Your library supplies its own titles and artwork.*

## Get started

1. [Download the prebuilt OunceTV.nro](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.01/OunceTV.nro). No compiler or Docker installation is required.
2. Copy it to `sdmc:/switch/OunceTV/OunceTV.nro` and launch it with a compatible Switch 2 homebrew launcher. Keep other players in separate folders. To update OunceTV, replace just the NRO.

   **Using mac2jb Offline Ethernet?** Follow the [Mac relay and OunceShell transfer guide](docs/offline-ethernet.md) before signing in. The Mac relay is optional.
3. Open **Settings → IPTV**. Choose **M3U** and enter the list address, or choose **Xtream** and fill in the server, username and password. Choose **Load the channels**.
4. Press **X** to switch to IPTV. Use **ZL / ZR** for tabs, **Y** for groups or categories, **A** to open an item and **R** to favorite a channel.

## Update 1.01

- **Home** brings together recommendations, 2026 movies and series, Continue Watching, Trending and sports by league. Sections appear when matching titles or channels are available. Trending uses local title matches against a bundled US Apple chart snapshot. Live status depends on guide and provider data.
- **Live TV** opens with quick lists and channel details. Press right for the guide and left at the current time to return. Press **Y** for groups or **L** for filters.
- **Movies and Series** display seven posters per row. Press **Y** for consolidated categories, click the left stick for sorting and filters, or move the right stick horizontally to jump by letter.
- **Upgrading from 1.00** only requires replacing the NRO in the existing OunceTV folder. Keep your config folder. The ZIP includes the optional restricted Mac relay. Live video previews, automatic chart refresh, remote control and Mac conversion require a separate compatible companion that is not bundled.

[Build and test](docs/building.md) · [Controls](docs/controls.md) · [IPTV setup](docs/iptv-and-addons.md) · [Playback](docs/playback.md) · [Privacy](SECURITY.md)

## What changes from KaiVideo 1.18.0?

| Configured limit | [KaiVideo 1.18.0](https://github.com/mizuiroame/kaivideo/tree/d65ea2d8f95b84103d800810feb9d942edde5d72) | OunceTV 1.01 |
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
- The included restricted relay does not transcode video. Multi-quality HLS playlists still use KaiVideo's variant selection, which can choose a lower-resolution stream.
- ProsperoTV's parser checks successful M3U imports up to 8 MiB. The KaiVideo-based player and Xtream importer still handle playback and browsing. The full PS5 interface, local IPTV recording and multiview remain outside the standalone app.
- The KaiVideo updater is disabled. Use the [OunceTV releases page](https://github.com/JMUtechnologies/OunceTV/releases) to check for updates. Keep your config folder private.

Use only sources you have permission to watch. For a bug report, include the app version, source type, codec and a short description of what happened. **Never post credentials, playlist URLs or raw logs.**

## Credits and licensing

OunceTV is an independent community project maintained by [JMUtechnologies](https://github.com/JMUtechnologies). The combined project is distributed under **[GPL-3.0-or-later](LICENSE)**. KaiVideo's [MIT notice](third_party/KaiVideo-MIT.txt) and the [ProsperoTV parser notices](CREDITS.md#prosperotv) are preserved. See [credits](CREDITS.md) and [third-party licenses](docs/legal.md).
