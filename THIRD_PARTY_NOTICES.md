# Third-party notices

## JUCE 9.0.5

Ultra Gig Chain uses JUCE by Raw Material Software Limited. The JUCE framework modules are available under the [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) or the [JUCE 9 commercial licence](https://juce.com/legal/juce-9-licence/). The project's [MIT License](LICENSE) applies to its original code and documentation. JUCE and the components it bundles retain their own licences.

- [Framework licence and notices at tag 9.0.5](https://github.com/juce-framework/JUCE/blob/9.0.5/LICENSE.md)
- [Dependencies and licences in the JUCE SPDX inventory](https://github.com/juce-framework/JUCE/blob/9.0.5/JUCE.spdx.json)
- [Source archive used by the build](https://github.com/juce-framework/JUCE/archive/refs/tags/9.0.5.tar.gz)
- Archive SHA-256 `d92207f51ba728d3d195b6d5e93ecd049717a915fc250ff6844c32ea7272315a`

The [build script](https://github.com/choi00608/Ultra-Gig-Chain/blob/main/scripts/build.py) restores JUCE under `vendor/JUCE-9.0.5/`. The repository excludes that local copy. The macOS AU, VST3 and standalone bundles include the project LICENSE, this index, JUCE-LICENSE.md, JUCE.spdx.json, Eigen-MPL2.txt, Eigen-BSD.txt, [AGPL-3.0.txt](packaging/licenses/AGPL-3.0.txt) and [THIRD-PARTY-LICENSES.txt](packaging/licenses/THIRD-PARTY-LICENSES.txt) in `Contents/Resources/`. The two text files are also at the root of the extracted ZIP. The AGPL text is provided for reference. Distributors must meet the terms of their applicable JUCE licensing option.

## Dependencies in the macOS build

The combined licence file includes copyright, permission and disclaimer notices for the following components. JUCE.spdx.json describes the entire SDK. The table covers the dependencies identified in the product build, including sources that may be removed by the linker.

| Use | Component | Licence |
|---|---|---|
| VST3 | Steinberg VST3 SDK 3.8.0, PreSonus extensions | MIT, public domain |
| AU | Apple AudioUnitSDK 1.1.0 | Apache-2.0 |
| Compression | zlib 1.3.2 | Zlib |
| Text | HarfBuzz 15.0.0, SheenBidi 2.9.0 | MIT variant, Apache-2.0 |
| Graphics | LunaSVG 3.5.0, PlutoVG 1.3.2 | MIT |
| Images | libpng 1.6.58, IJG jpeglib 10.0, libwebp 1.6.0 | libpng-2.0, IJG, BSD |
| Audio | FLAC 1.5.0, libogg 1.3.6, libvorbis 1.3.7 | BSD |
| Audio | Opus 1.6.1, opusfile 0.12-59-g6dfd29e, libopusenc 0.3 | BSD family |

This software is based in part on the work of the Independent JPEG Group.

Portions of this software are copyright © 1996–2020 The FreeType Project (https://freetype.org). All rights reserved.

The combined file also includes the notices for Unicode data, HarfBuzz contributors, FreeType portions of PlutoVG, stb, sheredom/json.h, LPC and file-specific codec contributions. The Apache licence text is shared across components.

## Neural Amp Modeler Core and JSON for Modern C++

- [NeuralAmpModelerCore 0.6.2](https://github.com/sdatkinson/NeuralAmpModelerCore/tree/v0.6.2)
- [nlohmann/json 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0), bundled with the core

Both components are distributed under the MIT License. The combined licence file includes the notices for Hedley, the adapted Grisu2 and UTF-8 decoder routines and Abseil code in nlohmann/json. No third-party model files are supplied with the product.

MIT License

Copyright (c) 2023 Steven Atkinson

Copyright (c) 2013-2025 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Eigen

Ultra Gig Chain uses [Eigen at commit bc3b39870ecb690a623a3f49149a358b95c5781d](https://gitlab.com/libeigen/eigen/-/tree/bc3b39870ecb690a623a3f49149a358b95c5781d) unmodified with `EIGEN_MPL2_ONLY`. Each bundle includes the Mozilla Public License 2.0 and BSD notices in `Contents/Resources/Eigen-MPL2.txt` and `Contents/Resources/Eigen-BSD.txt`.

[Download the exact unmodified Eigen source under MPL 2.0](https://gitlab.com/libeigen/eigen/-/archive/bc3b39870ecb690a623a3f49149a358b95c5781d/eigen-bc3b39870ecb690a623a3f49149a358b95c5781d.tar.gz). The combined licence file includes the BSD notices for Half.h and AlignedBox.h and the Apache-2.0 attribution for BFloat16.h.

The [NAM build configuration](https://github.com/choi00608/Ultra-Gig-Chain/blob/main/cmake/NAM.cmake) pins the source archives and SHA-256 checksums for NeuralAmpModelerCore and Eigen.

## Product references

Ultra Gig Chain is an independent WhiteSnake Studios project. Names of pedals, amplifiers, cabinets, microphones and preamps identify tonal references. Plug-in formats and host applications are named to describe compatibility or testing. All names and trademarks belong to their respective owners.
