"""Check the audited third-party texts against the local SDK and upstream notices."""
from pathlib import Path
import hashlib
import json

root = Path(__file__).resolve().parents[1]
resources = root / "packaging/licenses"
text = " ".join((resources / "THIRD-PARTY-LICENSES.txt").read_text().split())


def require(value):
    if not value.strip() or " ".join(value.split()) not in text:
        raise ValueError(f"Missing licence or acknowledgement: {value[:75]}")


def check_file(path):
    require(path.read_text())


if hashlib.sha256((resources / "AGPL-3.0.txt").read_bytes()).hexdigest() != (
        "0d96a4ff68ad6d4b6f1f30f713b18d5184912ba8dd389f86aa7710db079abcb0"):
    raise ValueError("AGPL-3.0.txt differs from the GNU text")

sdk = root / "vendor/JUCE-9.0.5"
modules = sdk / "modules"
inventory = json.loads((sdk / "JUCE.spdx.json").read_text())["packages"]
for name in ("VST3 SDK", "AudioUnitSDK", "pslextensions", "zlib", "HarfBuzz", "SheenBidi",
             "LunaSVG", "PlutoVG", "libpng", "jpeglib", "libwebp", "FLAC", "libogg",
             "libvorbis", "Opus", "libopusenc", "opusfile"):
    entry, = [p for p in inventory if p["name"] == name]
    version = entry["versionInfo"]
    require(name if version == "NOASSERTION" else f"{name} {version}")
check_file(root / "vendor/NeuralAmpModelerCore-0.6.2/LICENSE")
for path in ("juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt",
             "juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt",
             "juce_core/zip/zlib/LICENSE", "juce_graphics/fonts/harfbuzz/COPYING",
             "juce_graphics/unicode/sheenbidi/LICENSE", "juce_graphics/image_formats/pnglib/LICENSE",
             "juce_graphics/drawables/lunasvg/LICENSE", "juce_graphics/drawables/lunasvg/plutovg/LICENSE",
             "juce_graphics/image_formats/libwebp/COPYING", "juce_graphics/image_formats/libwebp/PATENTS",
             "juce_audio_formats/codecs/ogg/COPYING", "juce_audio_formats/codecs/vorbis/COPYING",
             "juce_audio_formats/codecs/opus/opus/COPYING", "juce_audio_formats/codecs/opus/opusfile/COPYING",
             "juce_audio_formats/codecs/opus/libopusenc/COPYING", "juce_audio_formats/codecs/opus/opus/LICENSE_PLEASE_READ.txt"):
    check_file(modules / path)
for phrase in ("This software is based in part on the work of the Independent JPEG Group.",
               "UNICODE LICENSE V3", "Zilong Tan", "Grigori Goronzy", "PreSonus Software Ltd.",
               "sheredom/json.h", "Jutta Degener and Carsten Bormann", "Josh Coalson",
               "--- end of FTL.TXT ---", "Sean Barrett", "Niels Lohmann", "The Abseil Authors",
               "Evan Nemerson", "Florian Loitsch", "Bjoern Hoehrmann", "The TensorFlow Authors",
               "Fabian Giesen", "Willow Garage", "Open Source Robotics Foundation"):
    require(phrase)
print("PASS: JUCE 9.0.5, NAM, JSON, Eigen and nested licence texts")
