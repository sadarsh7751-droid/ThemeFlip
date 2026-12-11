# ThemeFlip

ThemeFlip switches the signed-in user's Windows appearance between Light and Dark. Open the native control panel for a preview and an animated day-to-night transition, or use the quick-toggle shortcut to switch both preferences in one action.

| Light mode | Dark mode |
| --- | --- |
| ![ThemeFlip panel in Light mode with a sun above the Light and Dark buttons](docs/screenshots/light.png) | ![ThemeFlip panel in Dark mode with a crescent moon and stars](docs/screenshots/dark.png) |

*Windows 11 captures of the panel's client area at 125% scale.*

## Features

- Switch the Windows shell and supported apps together.
- Use the celestial banner to see the current appearance. The panel respects Windows animation and contrast settings.
- Use the optional desktop shortcut to switch appearance without opening the panel. After a successful switch, the quick toggle exits.
- Run locally with no account, ads, telemetry, or background service.

## Install or run without installing

ThemeFlip v1.0.0 was tested on **Windows 11 x64**. Windows 10 and ARM64 are unverified. **The installer and both executables are unsigned.** Windows may warn or block execution based on your security settings. Keep those protections enabled.

1. In this repository's **Releases** section, open **v1.0.0** and download one of the following files along with **SHA256SUMS.txt**.
2. Compare the download's SHA-256 hash with the matching line in the checksum file. In PowerShell, run the following from the download folder, using your actual filename.

   ```powershell
   Get-FileHash .\ThemeFlipSetup-1.0.0.exe -Algorithm SHA256
   ```

   Matching hashes check that the bytes match the release's published checksum. Authenticode signing is a separate publisher verification mechanism.

| Download | How to use it |
| --- | --- |
| **ThemeFlipSetup-1.0.0.exe** | Run the per-user installer. It adds **ThemeFlip** and **ThemeFlip Quick Toggle** to Start. Select the optional desktop shortcut during setup if you want it. |
| **ThemeFlip-1.0.0-Portable-x64.zip** | Extract the archive, then open **ThemeFlip.exe** for the panel or **ThemeFlipToggle.exe** to flip the theme. To make a shortcut, use Windows' shortcut creation options on the extracted toggle executable. |

Choose **Light**, **Dark**, or **Flip theme now** in the panel. Double-click the optional desktop shortcut to flip without opening the panel. In a mixed mode, the toggle reverses the apps preference and applies the result to both Windows and apps.

To remove the installed edition, open **Settings → Apps → Installed apps → ThemeFlip → Uninstall**. For the portable edition, delete the extracted files and any shortcuts you made. The selected Windows appearance is a Windows preference and stays in effect. Change it in **Settings → Personalization → Colors** whenever you like.

## Measured performance

These are samples from one Windows 11 x64 PC. Working set is the amount of RAM resident for the process, including shared pages.

| Test | Observed |
| --- | --- |
| Open panel, idle for 10.005 s | 19.03 MiB working set, 3.77 MiB private memory, 15.625 ms of CPU time (about 0.16% of one logical core) |
| Four desktop transitions at 125% scale | 651.18–652.54 ms per transition, 55.88–58.50 paints/s between first and last paints |
| Animated resource use | 23.50 MiB peak sampled working set. Mean CPU time was 93.75 ms per transition, about 14.4% of one logical core during motion. |
| Quick toggle after success | Windows 11 QA observed no remaining ThemeFlip process after the toggle exited and the panel was closed. |

The idle sample used the Release panel from the approved animation build. The transition measurements used a separate instrumented Release build with the same drawing and timing code. Paint rate measures frames produced by the app. The test did not measure monitor presentation rate.

## Build from source

Use Windows x64 with **Visual Studio 2026**, the **Desktop development with C++** workload, its Windows SDK, and CMake. Open **Developer PowerShell for VS 2026** at the project root.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

The two executables are in `build/Release`. For Debug, use `Debug` in both commands. The tests cover theme selection, animation interpolation, and concurrent and failed theme updates using a disposable registry key. To build the installer, copy the two Release executables into `dist` and compile `installer/ThemeFlip.iss` with Inno Setup. The tested installer was compiled with **Inno Setup 6.5.4**. Windows and the statically linked MSVC runtime supply the application dependencies. See [third-party notices](docs/THIRD_PARTY.md).

## Privacy and security

A theme action reads or writes `AppsUseLightTheme` and `SystemUsesLightTheme` under the current user's `Software\Microsoft\Windows\CurrentVersion\Themes\Personalize` key. The app broadcasts a local Windows setting-change message so other applications can refresh. ThemeFlip has no account, advertising, telemetry, network code, or startup task. The installer is offline and registers its own uninstaller for the current user.

## Known limitations

- Some apps may need reopening to pick up the new appearance. Windows policy or permissions can also prevent a change.
- When starting from a mixed mode, a toggle normalizes the two preferences. It does not save a mixed preference to restore later.
- ThemeFlip saves both registry values in one transaction and serializes its own simultaneous switches. If Windows blocks a switch, ThemeFlip reports the failure. Other apps can still change the Windows preferences independently.
- Clean-machine testing and Windows 10 compatibility are still unverified.

## Report a bug

Open the repository's **Issues** tab and select **New issue**. Include the ThemeFlip version, Windows version and build (from `winver`), installer or portable edition, steps to reproduce, and expected and actual behavior. For screenshots, crop out any unrelated information. For a suspected vulnerability, follow the [security policy](SECURITY.md).

## License

ThemeFlip is released under the [MIT License](LICENSE). Copyright (c) 2026 Adarsh Soni. The installer includes Inno Setup under its own license. See the [third-party notices](docs/THIRD_PARTY.md).
