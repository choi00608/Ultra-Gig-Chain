# Ultra Gig Chain

[한국어](README.md) · **English**

Ultra Gig Chain is a macOS guitar effects processor from **WhiteSnake Studios**. Plug your guitar into an audio interface and choose one of **31 factory rigs**, or build a signal chain from the first pedal to the mic preamp. Shape a drive pedal's clipping curve, load a NAM capture or move a virtual mic across the face of a speaker while you play.

**1.0.5** · macOS 12 or later · Universal 2 (Apple Silicon and Intel) · AU, VST3 and Standalone

[Download the latest release](https://github.com/choi00608/Ultra-Gig-Chain/releases/latest) · [Install](#installation) · [Dial in your first tone](#dial-in-your-first-tone) · [Load a NAM model](#load-a-nam-model)

![California Glass rig with the pedalboard, amp gain, tone stack and harmonic display](docs/images/rig-header.png)

## Installation

Choose **AU** for Logic Pro, **VST3** for a compatible Mac DAW or **Standalone** to play without a DAW. Since 1.0.2, both plug-ins appear under **WhiteSnake Studios**. The AU and VST3 identifiers remain unchanged so existing sessions can find them.

Save your work and quit the app and your DAW. Stick with one installation method when updating to avoid duplicate plug-ins.

### Install for your account

This command installs or updates all three formats from the [latest stable release](https://github.com/choi00608/Ultra-Gig-Chain/releases/latest) without administrator privileges. You can [inspect the installer](packaging/install.sh) before running it.

```sh
(f=$(mktemp) && trap 'rm -f "$f"' EXIT && curl -qfsSL --proto '=https' --proto-redir '=https' https://github.com/choi00608/Ultra-Gig-Chain/releases/latest/download/install.sh -o "$f" && /bin/bash "$f")
```

For subsequent updates, run the installed script. Your rigs and individual gear presets are preserved.

```sh
/bin/bash "$HOME/Library/Application Support/UltraGigChain/Installer/install.sh"
```

### Package and manual installation

- To install for **all users**, open the [1.0.5 macOS package](https://github.com/choi00608/Ultra-Gig-Chain/releases/download/v1.0.5/UltraGigChain-1.0.5-macOS-Universal-unsigned.pkg) and select the formats you want. The installer requires administrator approval.
- For **manual installation**, extract the [1.0.5 Universal ZIP](https://github.com/choi00608/Ultra-Gig-Chain/releases/download/v1.0.5/UltraGigChain-1.0.5-macOS-Universal.zip). Copy the `.component` to `~/Library/Audio/Plug-Ins/Components/`, the `.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and the `.app` to `~/Applications/`. GitHub's **Source code** archives contain the project files for developers.

The app and plug-ins have ad hoc signatures. The package is unsigned. These releases lack Developer ID signing and Apple notarization, so macOS may block them. See the [installation guide in Korean](docs/installation.md) for troubleshooting. Reopen your DAW after installation.

## Dial in your first tone

1. Connect your guitar to the instrument input on your audio interface. In Logic Pro, choose that input on an audio track, insert **Audio FX → Audio Units → WhiteSnake Studios → Ultra Gig Chain** and enable input monitoring. In the standalone app, select your interface and input under **Options**. Check the routing before unmuting the input.
2. Open **FACTORY RIGS** and select **California Glass**. Play a chord, then use the top arrows to switch to **Nashville Twang**. Listen to how each rig responds to a harder pick attack.
3. Select the amp and turn **Gain**. Signal flows from **IN** on the left to **OUT** on the right. Drag gear to reorder it. Use **ADD FX** after the last pedal to build a chain of up to **16 slots**. Scroll with the mouse wheel or the orange bar to reach the end of a long board.
4. Open **Advanced** or **Expert** for more controls. Every effect has a **HELP** page in English and Korean.
5. Choose **SAVE RIG** before loading another rig, which replaces the whole chain. To keep just one pedal's settings, choose **Save this gear...** in its preset menu.

## Explore the factory rigs

Search by rig name or gear. Try the same phrase through two rigs and listen for the differences below.

| Category | Rigs | Try | Listen for |
|---|---:|---|---|
| Clean | 7 | Funk Machine | The attack on short, muted chords |
| Edge of Breakup | 5 | Golden Touch | The transition from clean to overdriven as you dig in |
| Crunch & Rock | 6 | J-Rock Rhythm | Individual notes during quick chord changes |
| High Gain & Metal | 5 | Modern Chug | How the two gates shape the end of a palm mute |
| Lead | 4 | Singing Lead | The analog echo trailing a sustained note |
| Ambient | 4 | Celestial | Shimmer building on the tail of Cloud |

![Factory rig browser with category filters and a search field for rigs and gear](docs/images/rig-browser.png)

## 13 effects

| Role | Gear | What you can adjust |
|---|---|---|
| Dynamics and EQ | Gate / Expander, Compressor, EQ | Noise learning, pick attack and sustain, parallel compression and five graphic EQ bands |
| Gain and harmonics | Drive, Amp FX | Multiple waveshaping stages, a nine-point custom curve, headroom, even and odd harmonics and gain-dependent EQ |
| Captures | NAM | Model selection, input drive, dry/wet mix and output level |
| Speaker and recording | Cabinet, Mic Preamp, IR / WAV | 1×12 or 2×12 cabinets, two mic positions and angles, preamp saturation and a blend of two impulse responses |
| Modulation and echo | Phase Shifter, Delay | Chorus, Phaser and Flanger. Digital, Analog and Tape delays with stereo, ping-pong and four-tap options |
| Reverb | Reverb, Reverb+ | Room, Chamber, Hall, Ambient, Plate and Spring in Reverb. Cloud, Shimmer and Reverse in Reverb+ |

### Load a NAM model

Choose **ADD FX → NAM → LOAD NAM** and select a local `.nam` file. NAM is a separate pedal that you can move, duplicate or bypass independently of Amp FX. Models are supplied separately. An empty NAM slot passes the signal through.

- For an **amp head** capture, start with **Drive → NAM → Cabinet**. You can substitute a cabinet IR for Cabinet.
- For a **full rig** capture that includes the cabinet and mic, start with **Drive → NAM → Delay**. Bypass any existing Amp FX and Cabinet blocks to avoid processing the signal twice.
- Turn **INPUT** to drive the model, use **MIX** to blend in the dry signal and match the bypass level with **OUTPUT**.

Standard mono WaveNet, LSTM and Linear models are supported, subject to architecture limits. Files can be up to 8 MiB each. The left and right channels run independently. **SRC** indicates automatic sample rate conversion. A model with no sample rate metadata defaults to 48 kHz. See the [model requirements in Korean](docs/user-guide.md#nam-모델).

![NAM pedal showing the model information and Input, Mix and Output knobs](docs/images/nam.png)

### Position the microphones

Open **Cabinet → 3D mic placement**. Move a mic from the center of the speaker toward the edge, then use **SIDE** to adjust the distance. Add a second mic and compare polarity settings as you blend the two levels. All factory rigs work without external IR files.

![Cabinet view with two speakers and controls for microphone position, angle and distance](docs/images/detail-3d-mic-placement.png)

### Customize and save your gear

On a Drive preset, turning **Drive** can also change the clean blend and EQ. On an amp preset, **Gain** can change the balance between gain stages, the low end and sag. **Applied** shows the values currently in use while you edit the underlying settings. Equipment names identify tonal references for the waveshaping and filter designs.

- A `.ugc` rig stores the chain, individual settings and any loaded IRs and NAM models.
- A `.ugcp` preset stores one piece of gear for reuse in another slot of the same type.
- **IR / WAV** reads WAV files as impulse responses for convolution. Check redistribution rights before sharing presets containing third-party IRs or NAM models.

## Development and testing

All three formats share the same DSP and editor. The project uses JUCE 9.0.5, C++17 and CMake. The NAM runtime and its adapter build as a separate C++20 library. The development guide covers build steps, automated tests and the scope and limits of the recorded guitar DI measurements across all 31 rigs.

Further documentation is available in Korean.

[User guide](docs/user-guide.md) · [Controls by effect](docs/controls.md) · [Building and testing](docs/development.md) · [Changelog](CHANGELOG.md)

## License

- Original code and documentation — [MIT License](LICENSE). Copyright (c) 2026 choi00608.
- JUCE 9.0.5 — AGPLv3 or the commercial JUCE licence. [JUCE and third-party notices](THIRD_PARTY_NOTICES.md)
- [NeuralAmpModelerCore and nlohmann/json](THIRD_PARTY_NOTICES.md#neural-amp-modeler-core-and-json-for-modern-c) — MIT License. [Eigen](THIRD_PARTY_NOTICES.md#eigen) — MPL 2.0 and BSD notices.
- From 1.0.4, each bundle includes the [third-party licence texts](packaging/licenses/THIRD-PARTY-LICENSES.txt) and [AGPLv3](packaging/licenses/AGPL-3.0.txt) in `Contents/Resources/`.
