# Ring Racers AP

<p align="center">
  <a href="https://www.kartkrew.org">
    <img src="docs/logo.png" width="404" style="image-rendering:pixelated" alt="Dr. Robotnik's Ring Racers logo">
  </a>
</p>

Dr. Robotnik's Ring Racers is a kart racing video game originally based on the 3D Sonic the Hedgehog fangame [Sonic Robo Blast 2](https://srb2.org/), itself based on a modified version of [Doom Legacy](http://doomlegacy.sourceforge.net/). This is a randomizer for that game, built using [Archipelago](https://archipelago.gg/) as the framework.

- Randomize all Challenge tiles & Spray Cans to give different rewards!
- Singleplayer, multiworld with multiple Ring Racers games, multiworld with *other* games ... y'know, Archipelago stuff!
- Full compatibility with vanilla v2.4, feel free to join netgames!

Ring Racers' source code is available to users under the GNU General Public License version 2.0 or higher.

# Guide

See here for a guide on how to install and use: [Dr. Robotnik's Ring Racers Randomizer Setup Guide](https://codeberg.org/TehRealSalt/RingRacersAP/src/branch/master/apworld/docs/setup_en.md)

## Links

- [Kart Krew Dev Website](https://www.kartkrew.org/)
- [Kart Krew Dev Discord](https://www.kartkrew.org/discord)
- [SRB2 Forums](https://mb.srb2.org/)

## Disclaimer

Dr. Robotnik's Ring Racers, as well as Ring Racers AP, are works of fan art made available for free without intent to profit or harm the intellectual property rights of the original works it is based on. Kart Krew Dev is in no way affiliated with SEGA Corporation. We do not claim ownership of any of SEGA's intellectual property used in Dr. Robotnik's Ring Racers.

# Development

## Building from Source

Ring Racers is built using a compatible C++ toolchain (GCC, MinGW, Clang and Apple Clang as of this writing), CMake, and Microsoft vcpkg. The compiler and runtime libraries must support the ISO C++17 standard and ISO C11 standard.

On Linux platforms, you will need the following libraries available on the system.

- libcurl
- zlib
- libpng
- libogg
- libvorbis
- libvpx
- libyuv
- SDL2
- libopus

On Windows and macOS, you will need to install [vcpkg] instead to build these dependencies alongside the game.

[vcpkg]: https://vcpkg.io/en/

To configure and build the game, there are [CMake presets] (declared in `CMakePresets.json`). These presets require the ninja build script tool in addition to cmake and your C++ toolchain. Here is a non-exhaustive list of them:

- ninja-debug: non-optimized, assertions enabled
- ninja-develop: optimized, assertions enabled
- ninja-release: optimized
- ninja-x86_mingw_static_vcpkg-debug
- ninja-x86_mingw_static_vcpkg-develop
- ninja-x86_mingw_static_vcpkg-release
- ninja-x64_osx_vcpkg-debug
- ninja-x64_osx_vcpkg-develop
- ninja-x64_osx_vcpkg-release
- ninja-arm64_osx_vcpkg-debug
- ninja-arm64_osx_vcpkg-develop
- ninja-arm64_osx_vcpkg-release

[CMake presets]: https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html

These presets depend on the `VCPKG_ROOT` environment variable being specified before the first run of the `cmake` command. Their build directories are pre-configured as subdirectories of `build/`.

After all prerequisites are set-up, configure and build using the following commands, adjusting according to your target system:

    cmake --preset ninja-x86_mingw_static_vcpkg-develop
    cmake --build --preset ninja-x86_mingw_static_vcpkg-develop

---

Ring Racers AP adds in the additional constraint of needing to also be able to run Archipelago itself from source. You should make sure that you have a copy that you are able to get working before attempting to build. See here for more information: [Archipelago Running From Source](https://github.com/ArchipelagoMW/Archipelago/blob/main/docs/running%20from%20source.md)

After that is set-up, CMake will need configured with `-DRRAP_ARCHIPELAGO_SOURCE_PATH=<path to Archipelago source code>`. This source will be modified in the process of generating the .apworld file, clone another copy of the Archipelago source if you aren't okay with this.

If you had to set up a specific Python version and Ring Racers AP isn't able to auto-detect it, then you may also need to set `-DRRAP_PYTHON_EXECUTABLE=<path to python>`.

## Contributing

I (TehRealSalt) am happy to welcome any external contributions! If you are planning on making a large feature you intend to contribute to the project, consider [opening an issue](https://codeberg.org/TehRealSalt/RingRacersAP/issues) so that we may discuss any finer details.

All contributions must be made available under the GPL General Public License version 2.0, or public domain. Integrations for third party code must be made to code which is compatibly licensed.
