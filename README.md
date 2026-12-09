# Audio Switcher — AIMP Plugin for Windows 11

Native C++ AIMP plugin for Windows 11 that adds two global hotkeys (working even when AIMP is unfocused or minimized) with independent Windows and AIMP internal safe volume control:

1. **Toggle AIMP-Only Output** — Switches audio output for **only AIMP** between your Headphones and Bluetooth Speaker using Windows 11's per-app audio routing (`Windows.Media.Internal.AudioPolicyConfig`).
2. **Toggle System Output (Excluding AIMP)** — Switches **all other Windows system audio** between your Headphones and Bluetooth Speaker (`IPolicyConfig::SetDefaultEndpoint`) while keeping AIMP's current playing output device untouched.
3. **Ear-Safe Volume Protection (Windows + AIMP)** — Applies your configured Windows device master volume and dedicated AIMP internal player volume (separate Headphones and Bluetooth Speaker sliders, applied on both hotkeys) **before** switching output.
4. **AIMP-Matched Settings UI** — Automatically detects AIMP's Preferences background color and dark/light theme with DPI scaling and theme-aware custom hotkey boxes.

---

## Building with GitHub Actions (No Local Visual Studio Needed)

This repository includes `.github/workflows/build.yml`, which automatically compiles both **x64** and **x86** Release DLLs on `windows-latest`.

1. Create a new GitHub repository and push the contents of this folder to `main`.
2. Provide the official AIMP SDK C++ headers in one of two ways:
   - **Recommended:** Download the [AIMP SDK](https://aimp.ru/?do=download&os=windows&cat=sdk) and commit the header files from `Sources\Cpp\` into the repo's `sdk\` folder.
   - **Alternative:** Leave `sdk\` empty — the workflow will try to auto-fetch the SDK from `aimp.ru`, or you can pass a direct `.zip` URL via the `AIMP_SDK_URL` repository variable or the **Run workflow** (`aimp_sdk_url`) input.
3. Open the **Actions** tab → **Build AIMP Audio Switcher** → download `aimp_audio_switcher-x64` (for 64-bit AIMP) or `aimp_audio_switcher-x86` (for 32-bit AIMP) from the run's **Artifacts**.
4. Pushing a version tag (e.g., `git tag v1.0.0 && git push --tags`) automatically creates a **GitHub Release** with both `.zip` packages attached.

---

## Local Build Instructions (Optional)

- Windows 11 + [Visual Studio 2022](https://visualstudio.microsoft.com/downloads/) (Desktop development with C++) + CMake 3.16+
- Download the [Official AIMP SDK](https://aimp.ru/?do=download&os=windows&cat=sdk) and copy `Sources\Cpp\*` into `sdk\`.
- Open **Developer Command Prompt for VS 2022** in the project folder and run:
  ```bat
  build.bat x64
  ```
  (or `build.bat x86` for 32-bit AIMP).

---

## Installation & Setup in AIMP

1. Extract the `aimp_audio_switcher` folder (containing `aimp_audio_switcher.dll`) into your AIMP Plugins directory:
   - Typically `C:\Program Files\AIMP\Plugins\aimp_audio_switcher\aimp_audio_switcher.dll` (or `%APPDATA%\AIMP\Plugins\aimp_audio_switcher\aimp_audio_switcher.dll`).
2. Restart AIMP and enable **Audio Switcher** in **Preferences → Plugins** if not already checked.
3. **Important for AIMP-only switching**: In **Preferences → Playback**, keep AIMP's output device set to **WASAPI: Windows Default** (the default on Windows 11). If AIMP is hardcoded to a specific hardware device, Windows per-app routing cannot redirect it.
4. Open **Preferences → Plugins → Audio Switcher**:
   - Select your **Headphones (Device A)** and **Bluetooth Speaker (Device B)**.
   - Set your Windows master safe volume levels and your dedicated AIMP internal player volume levels for Headphones and Bluetooth Speaker.
   - Under **Global Hotkeys (Works Anywhere)**, click each hotkey box and press your preferred key combo (e.g., `Ctrl+Alt+1` and `Ctrl+Alt+2`). These use native Windows `RegisterHotKey` so they work even when AIMP is unfocused or minimized.
   - Click **Apply**.
   - *(Optional)* You can also bind them in **Preferences → Hotkeys → Audio Switcher** — if you use AIMP's Hotkeys table instead, be sure to assign them in the **Global** column rather than **Local** (and clear the built-in hotkey boxes above to avoid double-triggering).
