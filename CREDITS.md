# Credits and source history

OunceTV 1.01 is an independent Switch 2 project maintained by [JMUtechnologies](https://github.com/JMUtechnologies). Thank you to the authors who made this work possible.

## KaiVideo

**Mizuiro and the [KaiVideo contributors](https://github.com/mizuiroame/kaivideo/graphs/contributors)** built the Switch 2 player that forms the base of OunceTV. The media engine, rendering, audio, controller support, IPTV and Xtream handling, programme guide, media libraries, network sources, translations, build system, documentation and test infrastructure all build on their work.

- [KaiVideo 1.18.0 source at d65ea2d](https://github.com/mizuiroame/kaivideo/tree/d65ea2d8f95b84103d800810feb9d942edde5d72)
- Copyright © 2026 Mizuiro. [Original MIT license](third_party/KaiVideo-MIT.txt).

## ProsperoTV

**BlackBearReloaded and the [ProsperoTV contributors](https://github.com/ThatGuyKalvin/ProsperoTV/graphs/contributors)** built the PS5 IPTV project that supplied the compact M3U catalog parser and inspired the warm theme and channel presentation. Its source headers acknowledge ps5-native-app-boilerplate.

Both imported files match [revision 5e39d6d](https://github.com/ThatGuyKalvin/ProsperoTV/tree/5e39d6db3f1dbb473f37549ef72a9a12f7ad4eb8) byte for byte.

| ProsperoTV | OunceTV |
|---|---|
| [include/iptv_catalog.h](https://github.com/ThatGuyKalvin/ProsperoTV/blob/5e39d6db3f1dbb473f37549ef72a9a12f7ad4eb8/include/iptv_catalog.h) | [source/iptv_catalog.h](source/iptv_catalog.h) |
| [src/iptv_catalog.cpp](https://github.com/ThatGuyKalvin/ProsperoTV/blob/5e39d6db3f1dbb473f37549ef72a9a12f7ad4eb8/src/iptv_catalog.cpp) | [source/prospero_catalog.cpp](source/prospero_catalog.cpp) |

Copyright © 2026 BlackBearReloaded. The files carry **GPL-3.0-or-later** notices. [License text](third_party/ProsperoTV-GPL-3.0.txt).

OunceTV's [C++ adapter](source/prospero_audit.cpp) runs the parser as a second check on successful M3U imports up to 8 MiB. It reports accepted, duplicate and skipped entries. The PS5 playback back end is absent from this project.

## OunceTV changes

The 24 December 2026 development snapshot adapts the KaiVideo base for large IPTV catalogs. It expands limits, changes group indexing and guide allocation, replaces recent-title sorting, adds catalog and playback diagnostics, integrates the parser check, revises the IPTV interface and branding, and disables KaiVideo updates. The public build keeps its own configuration and excludes private relay experiments.

The combined OunceTV project is available under the [GNU General Public License, version 3 or later](LICENSE). The individual upstream files retain their original notices. Other libraries and fonts are listed in the [dependency credits](docs/legal.md), including [FFmpeg](https://ffmpeg.org/), [libounce](https://github.com/ouncebrew/libounce) and [OunceVK](https://github.com/ouncebrew/OunceVK). Thanks also to [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) and [kaiHEN](https://github.com/ouncebrew/kaihen).

OunceTV does not represent the upstream projects or Nintendo.

## Update 1.01

App author credit — cold ak jmutechnologies.

The bundled US charts use Apple’s [movie](https://itunes.apple.com/us/rss/topmovies/limit=100/json) and [TV season](https://itunes.apple.com/us/rss/toptvseasons/limit=100/json) feeds. Service and channel marks identify their respective brands. They belong to their owners and are excluded from the source code license. [Discovery+](https://commons.wikimedia.org/wiki/File:Discovery%2B.png) and [DreamWorks](https://commons.wikimedia.org/wiki/File:DreamWorks2016.svg) marks were sourced through Wikimedia Commons.
