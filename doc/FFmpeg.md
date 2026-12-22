# The FFmpeg libraries

FSO uses the LGPL FFmpeg shared libraries (avcodec, avformat, avutil, swresample, swscale) for movies and audio.
Vorbis and Theora are required; FFmpeg's own decoders cover them, so no external codec libraries are linked.

The current libraries are FFmpeg 6.1.7, built for every platform by `.github/workflows/build-ffmpeg.yaml`. Run it
from the Actions tab (workflow_dispatch). It downloads the release tarball from ffmpeg.org and checks it against the
SHA-256 in the workflow. Each job uploads its platform as a tar (`<platform>-ffmpeg-<version>`), and a last job joins
them into one artifact, `ffmpeg-<version>-all-platforms`, laid out like this repository (`mac/ffmpeg`,
`win64/ffmpeg`, and so on). They are tars because an artifact upload would turn the libraries' symlinks into copies.
To update FFmpeg, change `FFMPEG_VERSION` and `FFMPEG_SHA256` in the workflow (the tarball's signature can be checked
against https://ffmpeg.org/ffmpeg-devel.asc), run it, delete the six `<platform>/ffmpeg` folders, and extract the
all-platforms tar at the root of the repository.

## Options common to every platform

    --enable-shared --disable-static --disable-autodetect
    --disable-programs --disable-doc --disable-avdevice --disable-postproc --disable-avfilter
    --disable-network --disable-encoders --disable-hwaccels --disable-muxers --disable-debug

`--disable-autodetect` keeps whatever happens to be installed on the build machine out of the libraries, so they
depend only on the system's own libraries. On top of these:

## macOS

Universal dylibs (arm64 and x86_64), built on a macOS runner:
- Each architecture is cross-compiled with `--enable-cross-compile --target-os=darwin --arch=<arch> --cc="clang -arch <arch>"`,
  with a minimum macOS of 11.0 for arm64 and 10.15 for x86_64 (`-mmacosx-version-min` in `--extra-cflags` and
  `--extra-ldflags`).
- `--install-name-dir="@executable_path/../Frameworks"` so the libraries load from the app bundle, and `--enable-zlib`.
- The x86_64 build needs NASM (`brew install nasm`).
- The two builds are joined with `lipo`, and every library is signed ad hoc with `codesign -s - --force`, since the
  linker signs only the native slice.

The libraries depend only on libSystem, libz, CoreFoundation, CoreVideo, CoreMedia and each other. `--disable-autodetect`
deliberately leaves out AudioToolbox, AVFoundation, Security, AppKit, CoreImage, libiconv and libbz2,
which the old 3.4 libraries linked. That drops bz2-compressed Matroska tracks, subtitle charset conversion and the
AudioToolbox codecs, none of which FSO uses.

For a debug build, replace `--disable-debug` with `--disable-stripping --disable-optimizations --enable-debug=3`. To extract the debug symbols
into dSYM files for Xcode's debugger, run ``find . -name '*.dylib' | xargs -I {} dsymutil `basename {}` -o "{}.dSYM"``
in the install directory.

## Windows

DLLs for x86, x64 and ARM64, cross-compiled on Linux with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (the
msvcrt build, pinned by version and checksum in the workflow). Not its UCRT build: Windows 7 and 8.1 include `msvcrt.dll`
but get the Universal C Runtime only from an update, and nothing else in the released x86 and x64 builds of `fs2_open`
needs it. The workflow stops if a DLL imports it.

- `--enable-cross-compile --target-os=mingw32 --arch=<i686|x86_64|aarch64> --cross-prefix=<triple>-` with the
  llvm-mingw clang, `llvm-ar`, `llvm-nm`, `llvm-ranlib` and `llvm-strip`, and `--enable-w32threads`.
- Windows has no system zlib, so the workflow builds zlib (pinned by version and checksum) as a static library and
  passes `--enable-zlib`. The PNG and APNG decoders need it; FSO plays APNG files as movies.
- The MSVC import libraries (`bin/<name>.lib`) are made from FFmpeg's `.def` files with `llvm-dlltool`.

The DLLs depend only on KERNEL32, bcrypt, msvcrt and each other. FSO's `lib/FFmpeg.cmake` names the Windows
DLLs (`avcodec-60` and so on), so it has to change whenever an FFmpeg update changes a library's major version.

## Linux

Shared libraries for x86_64 and aarch64, built in the `manylinux2014` containers (CentOS 7, glibc 2.17; pinned by
digest in the workflow), so they run on any distribution with glibc 2.17 or later:
- `--arch=<x86_64|aarch64> --enable-pthreads --enable-zlib`.
- The x86_64 build needs NASM 2.13 or later, newer than CentOS 7's, so the workflow builds NASM 2.16.03 from source.
- The libraries are stripped with `strip --strip-unneeded`.

They depend only on libc, libm, libpthread, libz and each other.
