# OunceTV 1.01 build sources

[Build the player](building.md) · [Credits](../CREDITS.md) · [Licenses](legal.md)

For the source that goes with the prebuilt `OunceTV.nro`, download **`OunceTV-1.01-source.tar.gz`** from the same [GitHub release](https://github.com/JMUtechnologies/OunceTV/releases). This release asset includes the OunceTV source, [Makefile](../Makefile), [build script](../build-ouncetv.sh), and a `dependencies/` directory containing the FFmpeg, libsmb2 and FriBidi source archives and the FriBidi package recipe. GitHub's automatic source snapshots contain only files tracked in Git.

## Libraries built for this player

| Upstream source | Build recipe and local changes |
| --- | --- |
| [FFmpeg 7.1](https://ffmpeg.org/releases/ffmpeg-7.1.tar.xz) | [Dockerfile](../ffmpeg/Dockerfile) and [Horizon patch](../ffmpeg/horizon.patch). The recipe selects the codecs, filters, demuxers and muxer. |
| [libsmb2 6.0.0](https://github.com/sahlberg/libsmb2/archive/refs/tags/v6.0.0.tar.gz) | [Dockerfile](../smb/Dockerfile) builds the static client library with CMake. |

Both Dockerfiles verify the downloaded archives against their SHA-256 values before unpacking. FriBidi comes from the devkitPro package below. Its recipe removes the command-line tools from the build and regenerates the build system.

## Switch port libraries

The first column links to upstream source archives. The last column links to devkitPro's versioned build recipes and any separate patches. Keep the patch files alongside their `PKGBUILD`. The package version includes the devkitPro packaging revision.

| Source archive | Package version | Recipe and patches |
| --- | --- | --- |
| [FriBidi](https://github.com/fribidi/fribidi/releases/download/v1.0.12/fribidi-1.0.12.tar.xz) | 1.0.12-1 | [switch-libfribidi](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/libfribidi/PKGBUILD) |
| [libass](https://github.com/libass/libass/releases/download/0.17.3/libass-0.17.3.tar.gz) | 0.17.3-1 | [switch-libass](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/libass/PKGBUILD) |
| [FreeType](https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz) | 2.13.3-1 | [switch-freetype](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/freetype/PKGBUILD) |
| [HarfBuzz](https://github.com/harfbuzz/harfbuzz/releases/download/10.0.1/harfbuzz-10.0.1.tar.xz) | 10.0.1-1 | [switch-harfbuzz](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/harfbuzz/PKGBUILD) |
| [libpng](https://download.sourceforge.net/libpng/libpng-1.6.48.tar.xz) | 1.6.48-1 | [switch-libpng](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/libpng/PKGBUILD) |
| [bzip2](https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz) | 1.0.8-1 | [switch-bzip2](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/bzip2/PKGBUILD) |
| [zlib](https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.xz) | 1.3.1-1 | [switch-zlib](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/zlib/PKGBUILD) |
| [libssh2](https://github.com/libssh2/libssh2/releases/download/libssh2-1.10.0/libssh2-1.10.0.tar.gz) | 1.10.0-2 | [switch-libssh2](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/libssh2/PKGBUILD) · [disable-tests.patch](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/libssh2/disable-tests.patch) |
| [curl](https://curl.se/download/curl-7.69.1.tar.xz) | 7.69.1-5 | [switch-curl](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/curl/PKGBUILD) · [switch-curl.patch](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/curl/switch-curl.patch) |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-2.28.10/mbedtls-2.28.10.tar.bz2) | 2.28.10-1 | [switch-mbedtls](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/mbedtls/PKGBUILD) · [mbedtls-2.28.10.patch](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/mbedtls/mbedtls-2.28.10.patch) |
| [Jansson](https://digip.org/jansson/releases/jansson-2.11.tar.gz) | 2.11-3 | [switch-jansson](https://github.com/devkitPro/pacman-packages/blob/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/switch/jansson/PKGBUILD) |

## Toolchain and platform

The [ounce-devkit Dockerfile](https://github.com/ouncebrew/ounce-devkit/blob/707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b/Dockerfile) starts from `devkitpro/devkita64:20260219`. Its [installer](https://github.com/ouncebrew/ounce-devkit/blob/707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b/install.sh) installs the platform packages. The release build used these versions.

| Package | Version | Source or recipe |
| --- | --- | --- |
| devkitA64 | r30-1 | [Metapackage](https://github.com/devkitPro/pacman-packages/blob/f103fe88e37180ecd0b7a9173b52b7580a54f71a/devkita64/devkitA64/PKGBUILD) · [Compiler and runtime recipes](https://github.com/devkitPro/pacman-packages/tree/f103fe88e37180ecd0b7a9173b52b7580a54f71a/devkita64) |
| libounce | 20261127-1 | [System and video library](https://github.com/ouncebrew/libounce/tree/20261127) |
| ouncevk | 20261123.1-1 | [OunceVK graphics stack](https://github.com/ouncebrew/ouncevk/tree/20261123.1) |
| libkaihen | 20261201.1-1 | [Devkit component](https://github.com/ouncebrew/kaihen/tree/20261201.1) |

The base recipe installs packages from live repositories. A fresh build can resolve newer versions. To compare your installed packages with this list, run `docker run --rm ouncetv-devkit:player dkp-pacman -Q` after the initial build.

## Rebuild and relink

1. Extract the release source archive and enter the directory containing `build-ouncetv.sh`. Run `./build-ouncetv.sh` for the standard build. It downloads build dependencies by default, even if the source archives are present in `dependencies/`.
2. To modify FFmpeg or libsmb2, put your patch in `ffmpeg/` or `smb/`. In the corresponding Dockerfile, copy the patch into the image and apply it after source extraction and before configuration. To use a bundled archive, copy it into that same build context and replace the download step with a Docker `COPY` to `ffmpeg.tar.xz` or `libsmb2.tar.gz` in the existing working directory. Keep the checksum check for the original archive.
3. To change FriBidi or another port library, rebuild its static archive and headers using its recipe. Install them into the matching devkitPro prefix in a custom base image. Rebuild any dependent libraries if the interface changed.
4. Run the commands below from the source root. Set `base` to your custom image tag if you changed the base. The last command builds the application in a fresh directory and links it against the libraries in the selected image.

```sh
base=ouncetv-devkit:base
docker build --build-arg DEVKIT_IMAGE="$base" -t ouncetv-local:ffmpeg ffmpeg
docker build --build-arg DEVKIT_IMAGE=ouncetv-local:ffmpeg -t ouncetv-local:player smb
OUNCETV_BUILD_IMAGE=ouncetv-local:player ./build-ouncetv.sh
```

The resulting `OunceTV.nro` is in the source root. Keep a copy of the original release binary elsewhere if you want to compare builds.
