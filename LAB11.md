**Play your PS5 on a PC or Mac.** Lab 11 adds intermediate frames to a 30 fps Remote Play stream so camera pans look smoother. On a 120 Hz Windows display, try 4×. On Apple Silicon, start with 2×.

[**Download for Windows x64**](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/Framelace-Lab11-Windows-x64-setup.exe)  ·  [**Download for macOS Apple Silicon**](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/Framelace-Lab11-macOS-arm64.dmg)  ·  [SHA-256](https://github.com/supsailor/framelace-rtx/releases/download/v1.7.11-lab11/SHA256SUMS.txt)

### What's new in Lab 11

- **Fresher frames.** A shorter queue and a deadline for each generated frame let the player skip late frames after a hitch.
- **Automatic bitrate for local PS5 at 1080p.** Starts at a 30 Mbps request and learns from packet loss for the next connection. Manual bitrate is still available.
- **Windows Frame Generation Lab.** Press F10 during play to compare Original, Compute and Enhanced, change the multiplier and inspect frame pacing. Try FSRCNNX scaling with RTX Video Super Resolution disabled.
- **New app icon** and a Windows installer with Start menu shortcuts, an optional desktop icon and an uninstaller.

### First launch

Windows • Run the **Setup.exe** wizard and start Framelace Lab from the Start menu. The app is unsigned.  
macOS • Open the DMG and drag Framelace to Applications. Apple Silicon only. The build is ad-hoc signed and has no Apple notarization. Gatekeeper may block it.

Enable Remote Play on the console, pair it with Framelace and check **Settings → Stream → PS5 → Local → 1080p** before selecting Auto. [Setup and troubleshooting](https://github.com/supsailor/framelace-rtx/blob/v1.7.11-lab11/README.md)

**Preview limits** • Generated frames do not change game simulation or input frequency. Fast motion and HUD edges may show artifacts. The RTX controls are Windows-specific. The updater checks this fork for newer stable releases. Keep your previous build for rollback.

Based on [Framelace](https://github.com/SalihKocaturk/framelace) and [chiaki-ng](https://github.com/streetpea/chiaki-ng). Independent community project. AGPL-3.0 with the project's OpenSSL exception.