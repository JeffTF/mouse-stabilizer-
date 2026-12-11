# Mouse Stabilizer (Windows prototype)

Mouse Stabilizer is a native Win32 application that filters only user-generated physical mouse movement. It is a precision/accessibility prototype, not an aimbot: it contains no target detection, screen capture, game-memory access, recoil correction, clicking, or anti-cheat evasion.

## Features

- System-wide `WH_MOUSE_LL` capture and `SendInput` output, with injected events explicitly ignored to prevent recursive processing.
- Adaptive One Euro-style low-pass filtering: lower-speed motion is stabilized more strongly and fast motion has a higher cutoff.
- Soft micro-jitter attenuation, fractional sub-pixel accumulation, configurable sliders, hotkey, tray menu, startup option, and persisted settings profile.
- Ctrl+F8 is the default emergency toggle. Disabling it or exiting always unhooks the listener; Windows then receives normal physical movement directly.

## Build

Install Visual Studio 2022 Build Tools with **Desktop development with C++**, then from an x64 Native Tools Command Prompt:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
./build/Release/StabilizerBench.exe
./build/Release/MouseStabilizer.exe
```

`MouseStabilizer.exe` is standalone except for normal Windows system DLLs. Copy `config/default-profile.ini` to `%APPDATA%\MouseStabilizer\settings.ini` before first launch to preseed it; otherwise the same defaults are used.

## Test harness

`StabilizerBench` exercises synthetic slow tracking at 125, 500, 1000, 4000, and 8000 Hz. It writes `stabilizer_results.csv`, prints the jitter/displacement results for each rate, and creates `stabilizer_graph.svg`, a ready-to-open comparison graph for the 1000 Hz trace.

For real-device validation, repeat controlled straight-line slow/fast traces at 125, 500, 1000, 4000, and 8000 Hz where the device and Windows stack expose those rates. Record CPU/memory with Task Manager or WPA, and timestamp movement at the test app versus output to estimate added latency. Hardware figures are intentionally not claimed in this repository.

## Compatibility and limitations

This prototype changes the normal OS pointer stream, not Raw Input (`WM_INPUT`) data. Applications that read raw HID input directly, including some games and creative tools, may see unfiltered input or ignore the injected pointer movement. Elevated applications can also require this application to run at the same integrity level. It does not support exclusive/full-screen or anti-cheat-sensitive applications as a guaranteed use case.

`WH_MOUSE_LL` runs on the UI thread. Keep the program running normally; do not suspend it while stabilization is enabled. The filter is deliberately conservative, but extreme settings can introduce visible smoothing/lag. Test in desktop applications first. Mouse buttons, wheel input, and keyboard input are passed through untouched.

## Safety behavior

The hook only intercepts `WM_MOUSEMOVE`; all other input passes through. Injected moves carry `LLMHF_INJECTED` and are never re-filtered. The hook is removed during normal shutdown; Windows automatically removes process hooks after a crash, returning the mouse to ordinary behavior. If the pointer feels wrong, press the emergency hotkey or exit from the tray menu.
