# NeuralNote <img align="right" src="NeuralNote/Assets/Logo/neuralnote-1024.png" width="100" />

NeuralNote is the audio plugin that brings **state-of-the-art audio-to-MIDI transcription** into your favorite Digital
Audio Workstation. See the [website](https://neuralnote.co/).

> [!NOTE]
> 🎉 **NeuralNote v2 is out!** Download it from the [website](https://neuralnote.co/#download) or the [releases page](https://github.com/DamRsn/NeuralNote/releases).
>
> Testing so far covers only a few machines and GPUs. Whether something breaks or works great on your hardware,
> please tell us in [GitHub issues](https://github.com/DamRsn/NeuralNote/issues) (see [Hardware](#models-and-performance)).

## What's new in v2

- **A new, much more capable transcription model.** v2 replaces Spotify's Basic Pitch with
  [MuScriptor](https://github.com/muscriptor/muscriptor), from Kyutai and Mirelo
  ([paper](https://arxiv.org/abs/2607.08168v1), [blog post](https://kyutai.org/blog/2026-07-10-muscriptor/),
  [checkpoints](https://huggingface.co/MuScriptor)). It is a transformer with 103M to 1.4B parameters, compared with
  fewer than 17K for Basic Pitch.
- **Multi-instrument transcription.** Transcribe full mixes, not just one instrument at a time, with notes
  grouped by instrument.
- **A built-in multi-instrument synth.** Listen to every transcribed instrument, with per-instrument gain, mute and
  solo.
- **A new, modern UI.**
- **Still fully local.** Transcription runs on your machine, on the GPU or the CPU, and your audio never leaves it.
  NeuralNote only goes online to download models and to check for updates.

![UI](NeuralNote_UI.png)

## Install

Download the latest release for your platform from the [website](https://neuralnote.co/#download) or 
[releases page](https://github.com/DamRsn/NeuralNote/releases).

- **macOS 11 or later:** `NeuralNote_Installer_Mac_arm64.pkg` for Apple Silicon, `NeuralNote_Installer_Mac_x64.pkg` for
  Intel Macs. Both install the Standalone app, VST3 and AU, and are signed and notarized.
- **Windows (x64):** `NeuralNote_Installer_Windows_x64.exe` installs the Standalone app and VST3. It is not code signed,
  so Windows may warn you before running it for the first time.
- **Linux (x64):** `NeuralNote_Linux_x64.tar.gz` contains the Standalone app and VST3. Extract it and run
  `./install.sh` in the extracted folder, which installs both for your user (`~/.local/bin`, `~/.vst3` and a menu
  entry). `--app` or `--vst3` installs only one of them, `sudo ./install.sh --system` installs them for every user in
  `/usr/local` instead, and `--uninstall` removes them. It needs glibc 2.35 or later (Ubuntu 22.04 or later, for example) and these libraries: `libcurl.so.4` (the
  OpenSSL build), `libasound.so.2`, `libfontconfig.so.1` and `libfreetype.so.6`. `install.sh` checks for them.

The transcription model is not included. Download it from within NeuralNote the first time you open it (see
[Models and performance](#models-and-performance)).

## Usage

NeuralNote is a simple AudioFX plugin (VST®3/AU/Standalone app) that you apply to the track you want to transcribe.

- Gather some audio:
  - Click record. This works both when recording live and when playing the track in your DAW.
  - Or drop an audio file on the plugin (.wav, .aiff, .flac, .mp3, .ogg (vorbis) and, on macOS, .m4a are supported).
- Select the instruments to transcribe in the left panel, or select `Automatic` to let the model detect them.
  - Transcriptions tend to be better when the model is given the correct set of instruments.
  - Dettato always detects the instruments itself, and has no selection.
- Click `Transcribe`. The transcription runs in the background, and a progress bar is shown while it runs. With
  MuScriptor, the MIDI fills into the piano roll as it is decoded. With Dettato, it appears when the transcription
  finishes.
  - With MuScriptor, pause it with the button next to the progress bar, and resume it later from where it stopped,
    even after closing and reopening the plugin or your DAW session. A Dettato transcription can be stopped with that
    button, but not resumed. The bin button discards the transcription.
- Click play to listen to the result. With MuScriptor, you don't have to wait for the transcription to finish: the
  part decoded so far plays.
  - Adjust the mix between the source audio and the synthesized transcription.
  - Adjust the level of each instrument.
- When you're happy with the result, drag and drop the MIDI from the plugin onto a MIDI track, or save the MIDI file
  to your computer.

## Models and performance

NeuralNote transcribes with one of two models:

- **MuScriptor** comes in three sizes, `small`, `medium` and `large`, which trade speed for quality.
- **Dettato**, from [KobiMusic](https://kobi.music) ([code](https://github.com/kobimusic/dettato),
  [checkpoints](https://huggingface.co/kobimusic/dettato-gguf)). Its four networks, 28M parameters in all, are a single
  74 MB download. It finds the instruments in the mix by itself, and it doesn't stream: its notes appear when the
  transcription finishes, and a stopped transcription starts over.

NeuralNote downloads them as GGUF files from Hugging Face: MuScriptor from
[`DamRsn/muscriptor-gguf`](https://huggingface.co/DamRsn/muscriptor-gguf), Dettato from
[`kobimusic/dettato-gguf`](https://huggingface.co/kobimusic/dettato-gguf). When no model is installed, all of them are
available to download. The Model button in the top bar lets you switch between installed models, download others, and
open the folder where they are stored.

| OS      | Models folder                 |
| ------- | ----------------------------- |
| macOS   | `~/Library/NeuralNote/models` |
| Windows | `%APPDATA%\NeuralNote\models` |
| Linux   | `~/.config/NeuralNote/models` |

The downloads are about 210 MB for `small`, 620 MB for `medium` and 2.7 GB for `large`, and 74 MB for Dettato.

You can also put a model file in that folder by hand. Use a file from `v1/` of
[`DamRsn/muscriptor-gguf`](https://huggingface.co/DamRsn/muscriptor-gguf), or `dettato-f16.gguf` from
[`kobimusic/dettato-gguf`](https://huggingface.co/kobimusic/dettato-gguf), unchanged and with its original name (e.g.
`muscriptor-medium-f16.gguf`). NeuralNote only picks up files whose name and size match the ones it downloads.

You can remove a model by deleting it from this folder, and re-download it at any time.

**Hardware.** Transcription speed depends mostly on the model size and on your hardware. The GPU is used when available,
through Metal on Apple Silicon Macs and Vulkan on Windows and Linux. On Intel Macs, NeuralNote runs on the CPU only,
because transcription on their GPUs gives wrong notes. A GPU is strongly recommended for the `medium` and `large` models.
On Linux, the GPU needs Vulkan: the Vulkan loader (`libvulkan.so.1`) and a Vulkan driver for your GPU. If
**Settings > Compute device** lists only the CPU, check that both are installed.
**Settings > Compute device** picks the device: Auto (the default, which names the device it chose), a specific GPU, or
the CPU. The choice applies from the next transcription, and GPUs added or removed later are listed after restarting
NeuralNote (or your DAW). Only a few GPUs have been tested so far. If transcription fails, gives wrong results or is
unexpectedly slow on your machine, please open an issue, either [here](https://github.com/DamRsn/NeuralNote/issues) or
in [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp/issues) or
[dettato.cpp](https://github.com/hidude562/dettato.cpp/issues) if the problem is in the engine itself. Please include
your OS, GPU and model.

Approximate real-time factors measured on an Apple M1 Pro (above 1× means faster than real time):

| Size     | GPU (Metal) | CPU             |
| -------- | ----------- | --------------- |
| `small`  | ~3.5×       | ~2×             |
| `medium` | ~1.5×       | ~0.7×           |
| `large`  | ~0.5×       | not recommended |

See [muscriptor.cpp's performance notes](https://github.com/DamRsn/muscriptor.cpp/blob/main/docs/PERFORMANCE.md) for
details.

Dettato has not been timed on a Mac yet. On Linux with an NVIDIA RTX 5060 (Vulkan), NeuralNote transcribes a 4 minute
song with Dettato in about 17 seconds (~14×), and with `small` in about 36 seconds (~7×).

## Build from source

Requirements:

- `git`
- [CMake](https://cmake.org/)
- A C++23 compiler, such as Clang, MSVC or GCC. Only Clang has been tested so far, on macOS, Windows and Linux.
- Python 3 (used at configure time to fetch and build the synth's soundfont)
- Internet access on the first configure. `ggml-static` fetches [ggml](https://github.com/ggml-org/ggml), and the
  soundfont's two sources (~55 MB) are downloaded.

**macOS** on Apple Silicon needs Xcode's Metal toolchain, which compiles the GPU shaders at build time:
`xcodebuild -downloadComponent MetalToolchain`. Configuring with `-DGGS_METAL_PRECOMPILED=OFF` builds without it
instead, and the shaders then compile when NeuralNote's window first opens in each app or DAW, and again after a macOS
update, which takes about 20 seconds.

**Windows GPU support** needs the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) at build time. Without it,
NeuralNote builds and transcribes on the CPU only. With it, configure from a Visual Studio developer prompt, or set
`CC`, `CXX` and `RC` in the environment: ggml builds its shader generator as a separate project that doesn't see
CMake's compiler settings.

**Linux** has been tested on Ubuntu 24.04 with Clang 20. Install the compiler, JUCE's
[Linux dependencies](https://github.com/juce-framework/JUCE/blob/master/docs/Linux%20Dependencies.md), and the Vulkan
headers and shader compiler:

```
sudo apt install clang-20 ninja-build pkg-config python3 \
    libasound2-dev libjack-jackd2-dev ladspa-sdk libcurl4-openssl-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev \
    libwebkit2gtk-4.1-dev libglu1-mesa-dev mesa-common-dev \
    libvulkan-dev glslc spirv-headers
```

Select the compiler through the environment when configuring, e.g. `CC=clang-20 CXX=clang++-20 cmake -B build -G Ninja
-DCMAKE_BUILD_TYPE=Release`.

[Ninja](https://ninja-build.org/) is optional but makes builds faster (`-G Ninja`).

Clone with submodules:

```
git clone --recurse-submodules https://github.com/DamRsn/NeuralNote
cd NeuralNote
```

If you already cloned without them, run `git submodule update --init --recursive`.

Configure and build:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The Standalone app and the plugins are written to `build/NeuralNote_artefacts/Release/`.

On macOS, a build contains only one architecture, the host's by default. To build for Intel Macs on Apple Silicon,
configure with `-DCMAKE_OSX_ARCHITECTURES=x86_64`. Such a build runs under Rosetta and on the CPU only, and its
plugins are not copied to `~/Library/Audio/Plug-Ins`.

On Windows, the Standalone app supports ASIO devices. Distributing a build with ASIO requires signing Steinberg's
[ASIO license agreement](https://www.steinberg.net/developers/prorietary-sdk/). To build without it, configure with
`-DNEURALNOTE_ASIO=OFF`.

## Reuse NeuralNote's transcription engines

MuScriptor's transcription engine is a separate, self-contained repo:
[muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp). It is a C++/ggml port of MuScriptor, included here as a
git submodule (`ThirdParty/muscriptor.cpp`) and linked as a static library. It takes 16 kHz mono float32 audio and
returns note events. See its [`docs/API.md`](https://github.com/DamRsn/muscriptor.cpp/blob/main/docs/API.md) for the
public API. The GGUF weights it loads are available on
[Hugging Face](https://huggingface.co/DamRsn/muscriptor-gguf) (see [License](#license)).

Dettato's is [dettato.cpp](https://github.com/hidude562/dettato.cpp), a C++/ggml port of Dettato with an API close to
muscriptor.cpp's, included the same way (`ThirdParty/dettato.cpp`) and built on the same ggml. It takes mono float32
audio at 16 kHz or more and returns notes grouped into instrument tracks. See its
[`docs/API.md`](https://github.com/hidude562/dettato.cpp/blob/main/docs/API.md). The GGUF weights it loads are on
[Hugging Face](https://huggingface.co/kobimusic/dettato-gguf).

## Roadmap

- MIDI out, with per-instrument channel selection
- CLI
- Performance optimizations

## Bug reports, feature requests and contributing

If you find a bug or have a suggestion, please file a [GitHub issue](https://github.com/DamRsn/NeuralNote/issues).
Contributions are most welcome. Feel free to open a PR!

## License

NeuralNote's code is published under the **Apache-2.0** license. See the [license file](LICENSE).

**The MuScriptor model weights are not open source.** They were released by Kyutai and Mirelo under the
[CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/) license, and are redistributed as GGUF files on
[Hugging Face](https://huggingface.co/DamRsn/muscriptor-gguf) under that same license. They may only be used
non-commercially. The Apache-2.0 license covers NeuralNote's code only, not the weights.

The Dettato model weights were released by KobiMusic under the Apache-2.0 license, and are downloaded from
[Hugging Face](https://huggingface.co/kobimusic/dettato-gguf).

#### Third-party libraries and assets

Their full license notices are in [`Installers/license.txt`](Installers/license.txt).

- [JUCE](https://juce.com/) (JUCE Starter)
- [VST3 SDK](https://github.com/steinbergmedia/vst3sdk) (MIT license, bundled with JUCE)
- ASIO SDK headers (Steinberg ASIO license, bundled with JUCE, Windows only)
- [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) (MIT license)
- [ggml-static](https://github.com/DamRsn/ggml-static) (MIT license)
- [ggml](https://github.com/ggml-org/ggml) (MIT license, fetched by ggml-static)
- [PFFFT](https://bitbucket.org/jpommier/pffft) (BSD-style license, bundled in muscriptor.cpp)
- [MuScriptor](https://github.com/muscriptor/muscriptor) model weights (CC BY-NC 4.0, see above)
- [dettato.cpp](https://github.com/hidude562/dettato.cpp) (Apache-2.0 license)
- [pocketfft](https://github.com/mreineck/pocketfft) (BSD-3-Clause license, bundled in dettato.cpp)
- [Dettato](https://github.com/kobimusic/dettato) model weights (Apache-2.0 license)
- [TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT license)
- [MuseScore_General](https://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/) soundfont (MIT license)
- [FluidR3Mono_GM](https://github.com/musescore/MuseScore/tree/v2.3.2/share/sound) soundfont (MIT license)
- [minimp3](https://github.com/lieff/minimp3) (CC0-1.0 license)
- [Inter](https://github.com/rsms/inter) (SIL Open Font License 1.1)
- [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) (SIL Open Font License 1.1)

VST is a registered trademark of Steinberg Media Technologies GmbH. ASIO is a registered trademark of Steinberg Media
Technologies GmbH.

## Credits

#### NeuralNote v2

Developed by [Damien Ronssin](https://github.com/DamRsn), with AI assistance.

#### NeuralNote v1

Developed by [Damien Ronssin](https://github.com/DamRsn) and [Tibor Vass](https://github.com/tiborvass). The plugin
user interface was designed by Perrine Morel.

Many thanks to the v1 contributors!

- [jatinchowdhury18](https://github.com/jatinchowdhury18): File browser.
- [trirpi](https://github.com/trirpi)
  - More scale options in `SCALE QUANTIZE`.
  - Horizontal zoom for the audio waveform and the piano roll.
- [polygon](https://github.com/polygon) and [SamuMazzi](https://github.com/SamuMazzi): Linux support.
