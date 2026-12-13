![Framelace RTX • Windows x64 and macOS Apple Silicon](framelace-rtx-lab11.png)

# Framelace RTX · PS5 Remote Play with frame generation

Play a 30 fps PS5 game on your PC or Mac with smoother camera motion. Framelace RTX estimates motion between incoming frames and draws intermediate views locally. **2× targets 60 fps. On a high-refresh Windows display, 4× targets 120 fps.** Your PS5 still runs the game at its original frame rate.

[**Download for Windows x64**](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/Framelace-Lab11-Windows-x64-setup.exe)  ·  [**Download for macOS Apple Silicon**](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/Framelace-Lab11-macOS-arm64.dmg)  ·  [SHA-256](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/SHA256SUMS.txt)

[Release notes](https://github.com/supsailor/framelace-rtx/releases/tag/v1.7.11-lab11) · [Русская инструкция](#быстрый-старт) · [Report a problem](https://github.com/supsailor/framelace-rtx/issues)

## Lab 11 preview

| Platform | Start here | Package |
| --- | --- | --- |
| Windows x64 with NVIDIA RTX | Vulkan, Direct Mapping, Enhanced, contour protection. Use 4× at 120 Hz or 2× at 60 Hz. | Run the installer. Choose a folder and optional desktop shortcut. Unsigned. |
| macOS on Apple Silicon | Start with 2× and Balanced. Motion estimation uses compute shaders through MoltenVK. | Drag Framelace from the DMG to Applications. Ad-hoc signed, without Apple notarization. |

The in-app updater checks this fork for stable releases and verifies the download digest. Install subsequent previews manually. Windows or macOS may block the first launch. Verify the download against the linked SHA-256 file before opening. Keep your previous build. Intel Macs and Windows ARM are outside this release.

## From console to first stream

1. On PS5, enable **Settings → System → Remote Play → Enable Remote Play**. For the first connection, put the console and computer on the same local network.
2. Open Framelace RTX, select your console and follow the registration prompts. Use **Link Device** on the PS5 when prompted for the pairing code. Keep registration codes and account details private.
3. In **Settings → Stream**, choose **PS5**. Under **Local**, select **1080p**, then move **Bitrate** fully left to **Auto**. Choose H.265 if supported. Check the Local column again before connecting.
4. In **Video**, enable frame generation and choose a multiplier that fits your screen. Restart if prompted. Frame generation requests a 30 fps source. For a game that already runs at 60 fps, try native streaming first.
5. Pan the camera across a detailed scene. On Windows, press **F10** and compare modes in the same scene. If you see doubled edges, try contour protection or 2×. For the quickest input response, compare against frame generation off.

<p align="center"><img src="docs/images/30-vs-60.svg" width="720" alt="Illustration of the same motion sampled at 30 and 60 frames per second"></p>

*Illustration of 2× interpolation. Generated frames do not add input samples.*

## What changed in Lab 11

**Frame pacing.** Low latency is on by default. When rendering falls behind, the scheduler can discard expired intermediate frames instead of pushing the next real frame further into the future. Only the active interpolation phases get output textures.

**Auto bitrate.** Local PS5 streaming at 1080p starts with a 30 Mbps request. A clean minute can raise the next request by 2.5 Mbps. Repeated loss can lower it by 20%. The range is 15–50 Mbps. Changes apply on reconnect. Actual encoder throughput varies. Other profiles retain their existing presets.

**Upscaling on Windows.** Try FSRCNNX 16 first. F9 requests NVIDIA RTX Video Super Resolution on compatible setups. A request alone does not confirm driver activation. Check the driver status in the NVIDIA app. F10 opens the diagnostic panel on Windows.

### One Windows test, with context

In a local PS5 test on an RTX 5080, 1080p, 4×, VSync off, the Lab 11 alpha logged **117.7 image updates/s** and **30.0 ms mean client latency**. Lab 10 logged 117.9 and 34.0 ms over an equal 190-second sample. Average ten-second p99 image gaps rose from 18.9 to 20.1 ms. The longest gap fell from 294 to 85 ms.

These are client log measurements from two sessions. They do not measure controller-to-screen latency or guarantee display refresh, stable 120 fps or Mac performance. Fast camera cuts, particles and HUD edges can produce artifacts.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Soft or blocky image | Confirm **Local → 1080p** and reconnect. Look for `resolution: 1920x1080` in the session log. Upscaling cannot recover details lost in a 360p stream. |
| Uneven camera pans | Try 2×, compare VSync on and off, and verify the refresh rate of the display showing the stream. |
| Network freezes | Compare a wired connection and a fixed bitrate. Capture the timestamp, packet loss and any FEC or IDR events. |
| Missing RTX panel | F10 controls are Windows-specific. Confirm Vulkan, Direct Mapping and frame generation are active. |

When reporting an issue, include the build, OS, GPU, refresh rate, source resolution, multiplier and a short redacted log excerpt. Remove tokens, addresses and account identifiers.

## Быстрый старт

Скачайте установщик Windows или DMG для Mac с Apple Silicon по ссылкам в начале страницы. Включите Remote Play на PS5 и зарегистрируйте консоль. В **Settings → Stream → PS5 → Local** выберите **1080p** и сдвиньте битрейт до упора влево, пока не появится **Auto**. Переподключитесь к консоли.

Для монитора 60 Гц начните с 2×. На Windows с RTX и экраном 120 Гц попробуйте Enhanced 4×. Панель открывается по F10. Если после смены настроек картинка стала мутной, проверьте разрешение входящего потока.

## Build and attribution

See the [Windows and macOS build recipe](.github/workflows/release-lab11.yml) for pinned settings, dependencies and packaging. Clone with submodules using `git clone --recursive --branch v1.7.11-lab11 https://github.com/supsailor/framelace-rtx.git`. The source archives on GitHub do not bundle submodule contents.

This is an independent fork of [Framelace by SalihKocaturk](https://github.com/SalihKocaturk/framelace), based on [chiaki-ng](https://github.com/streetpea/chiaki-ng) and [Chiaki](https://git.sr.ht/~thestr4ng3r/chiaki). AGPL-3.0 with the project's OpenSSL exception. See [third-party notices](scripts/windows-framegen/THIRD-PARTY.txt). Geist, Geist Mono and Anton are distributed under SIL OFL 1.1.

Unaffiliated with Sony Interactive Entertainment, NVIDIA or Apple. All trademarks belong to their owners.
