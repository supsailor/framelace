# Framelace RTX Lab 13.1 Alpha

Windows version 13.1.0. Lab 13 clock, input handling and automatic bitrate remain unchanged.

F10 → RTX Video Super Resolution → Detail. Original bypasses the new filter. Detail (default) and Detail+ apply a bounded local luma adjustment after SDR video processing. VSR is a driver request. Check actual activation in NVIDIA App. F9 toggles between this path and the configured base scaler. Select CNN 16 with VSR off for the reference. Log vp_filter values 4, 13, 14 and 15 mean VP alone, Detail, Detail+, and FSRCNNX 16 after a rejected VP operation.

## Windows Lab updates

The one-time migration from Lab 13 uses the same per-user installer AppId. Subsequent versions are offered in the console view and Settings → configuration next to About. The application reads the newest 50 public GitHub releases on startup and every six hours when idle. Only Lab releases, including previews, with a higher numeric version and a matching Windows installer are eligible. Private Actions artifacts do not trigger an offer.

For release maintainers, after the Windows build and update tests pass, download and extract the Setup artifact from the same commit, check its .sha256, then publish the EXE as a release asset in supsailor/framelace-rtx. For 13.1.0 use tag lab-v13.1.0 and asset Framelace-RTX-Lab-13.1.0-Windows-x64-setup.exe. Use the first level-three heading for the short change summary. Bump all three version components consistently in the app, packaging and tests before the next release. Releases without a GitHub SHA-256 digest are skipped. The digest checks integrity and is not an Authenticode signature.

Verify a real upgrade on a spare Windows account with a lower installed Lab build. Check preservation of profiles, automatic reopening, version in About and no repeated offer. A stream active when the download finishes cancels installation. Use a single running instance.
