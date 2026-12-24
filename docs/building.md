# Building OunceTV

[Back to OunceTV](../README.md)

If you just want to play videos, [download the built NRO](https://github.com/JMUtechnologies/OunceTV/releases/download/v1.00-preview.1/OunceTV.nro). The following steps are for developers. See the [library versions and source locations](build-sources.md) for the packaged build.

## Compile the Switch 2 player

Start Docker with Linux container support. The first build downloads the development environment and compiles the libraries. Run these commands in a terminal with Git and a POSIX shell.

```sh
git clone https://github.com/JMUtechnologies/OunceTV.git
cd OunceTV
./build-ouncetv.sh
```

The script produces `OunceTV.nro` in the repository root. Copy it into its own `switch/OunceTV/` folder on the SD card. Keep any existing configuration private. The project assumes the console already runs compatible homebrew.

The script uses the [ounce-devkit Docker recipe](https://github.com/ouncebrew/ounce-devkit/tree/707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b), then builds [FFmpeg 7.1](../ffmpeg/Dockerfile) and [libsmb2 6.0.0](../smb/Dockerfile) with archive checksum verification. The devkit installs packages from upstream repositories, so package versions may change. The public source was compiled locally with libounce 20261127-1 and OunceVK 20261123.1-1.

The final compile runs without network access and uses a fresh build directory. To rebuild with an existing compatible Switch 2 image that includes the libraries, set `OUNCETV_BUILD_IMAGE` to its Docker tag. After a successful initial build you can use the cached image again.

```sh
OUNCETV_BUILD_IMAGE=ouncetv-devkit:player ./build-ouncetv.sh
```

The Dockerfiles allow a different base via the `DEVKIT_IMAGE` build argument. To relink after changing a dependency, rebuild the images with your modified Dockerfiles and run the player build again. The GPU renderer uses OpenGL ES. The decoder selection lives in [swframe.c](../source/swframe.c) and [video.c](../source/video.c).

## Run the host tests

```sh
docker build -t ouncetv-host tests
docker run --rm --security-opt seccomp=unconfined -v "$PWD:/w" -w /w/tests ouncetv-host make run
```

The [test Makefile](../tests/Makefile) runs the C suite and a separate C++ ProsperoTV parser test under AddressSanitizer and UndefinedBehaviorSanitizer. It uses `setarch -R` to avoid sanitizer startup collisions on some Linux hosts. The command above relaxes Docker's default syscall filter for that test container. Only run code you trust.

## Preview the interface

```sh
docker run --rm -v "$PWD:/w" -w /w/tests/preview ouncetv-host sh -ec 'make build/preview && ./build/preview build'
```

The English preview writes PPM images under `tests/preview/build/`. Run `make run` in the same directory in the container to render the other languages. The preview uses made-up media and checks tap targets. It cannot measure Switch playback performance.
