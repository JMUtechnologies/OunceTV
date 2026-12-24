# Legal notice and licenses

[Back to OunceTV](../README.md) · [Source history and credits](../CREDITS.md)

OunceTV is an independent homebrew project. It has no affiliation with Nintendo or the services mentioned in the documentation. Product names and trademarks belong to their respective owners. Bring your own media and use only sources you have permission to access. This source distribution contains no subscription, stream list, console keys or firmware.

The combined project is distributed under the [GNU General Public License, version 3 or later](../LICENSE), without warranty. The KaiVideo base retains [Mizuiro's MIT license](../third_party/KaiVideo-MIT.txt). The [ProsperoTV parser](../CREDITS.md#prosperotv) by BlackBearReloaded carries [GPL-3.0-or-later](../third_party/ProsperoTV-GPL-3.0.txt) notices.

## Dependency notices

This table comes from the KaiVideo project. The [build instructions](building.md) describe how to compile and relink the player with its dependencies.

| Part | What it does | License |
|------|--------------|---------|
| [FFmpeg](https://ffmpeg.org/) | Demuxing, decoding, sound | [LGPL 2.1](../third_party/FFmpeg-LGPL-2.1.txt) |
| [libsmb2](https://github.com/sahlberg/libsmb2) | Network folders over SMB | [LGPL 2.1](../third_party/libsmb2-LGPL-2.1.txt) ([its notice](../third_party/libsmb2-COPYING.txt)) |
| [curl](https://curl.se/) | The network, servers, WebDAV and FTP | [curl](../third_party/curl-LICENSE.txt) |
| [libssh2](https://libssh2.org/) | Network folders over SFTP | [BSD 3-Clause](../third_party/libssh2-BSD-3-Clause.txt) |
| [Mbed TLS](https://www.trustedfirmware.org/projects/mbed-tls/) | libssh2's encryption | [Apache 2.0](../third_party/MbedTLS-Apache-2.0.txt) |
| [Jansson](https://github.com/akheron/jansson) | Servers' answers | [MIT](../third_party/Jansson-MIT.txt) |
| [libass](https://github.com/libass/libass) | Styled subtitles | [ISC](../third_party/libass-ISC.txt) |
| [FreeType](https://freetype.org/) | Fonts | [FTL](../third_party/FreeType-FTL.txt) |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | Text shaping | [MIT](../third_party/HarfBuzz-MIT.txt) |
| [FriBidi](https://github.com/fribidi/fribidi) | Right-to-left text | [LGPL 2.1](../third_party/FriBidi-LGPL-2.1.txt) |
| [stb](https://github.com/nothings/stb) | Images and thumbnails | Public domain |
| libpng, bzip2, zlib | Compression and images | [libpng](../third_party/libpng-LICENSE.txt), [bzip2](../third_party/bzip2-LICENSE.txt), [zlib](../third_party/zlib-LICENSE.txt) |
| [libounce](https://github.com/ouncebrew/libounce) (a libnx fork, with mimalloc) | The Switch 2 system library, and the console's video decoder | ISC: [libounce](../third_party/libounce-ISC.txt), [libnx](../third_party/libnx-ISC.txt); [MIT](../third_party/mimalloc-MIT.txt) (mimalloc) |
| [Mesa](https://mesa3d.org/) (OunceVK) | Drawing on the GPU (OpenGL ES) | [MIT](../third_party/Mesa-MIT.txt) ([its notes](../third_party/Mesa-license.rst)) |
| Noto Sans | Interface font | [OFL](../third_party/NotoSans-OFL.txt) |
| Atkinson Hyperlegible, Fira Sans, Lato, PT Serif, Comic Neue | Fonts for subtitles | OFL: [Atkinson Hyperlegible](../third_party/AtkinsonHyperlegible-OFL.txt), [Fira Sans](../third_party/FiraSans-OFL.txt), [Lato](../third_party/Lato-OFL.txt), [PT Serif](../third_party/PTSerif-OFL.txt), [Comic Neue](../third_party/ComicNeue-OFL.txt) |

Portions of this software are copyright The FreeType Project, all rights
reserved.
