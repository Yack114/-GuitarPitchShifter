# Guitar Pitch Shifter (VST3)

Low-latency pitch shifter for guitar: -12 to +12 semitones, plus +/-100 cents fine tune and a wet/dry mix.

## Get the plugin file (no coding needed)
1. Create a free GitHub account and a new repository, then upload every file in this folder (keep the folder structure, including `.github/workflows/build.yml`).
2. Open the **Actions** tab. The "Build VST3" workflow runs by itself (about 5-10 min). You can also click **Run workflow**.
3. Open the finished run and download the artifact for your system (Windows / macOS / Linux). Unzip it.
4. Copy `Guitar Pitch Shifter.vst3` to:
   - Windows: `C:\Program Files\Common Files\VST3`
   - macOS: `/Library/Audio/Plug-Ins/VST3` (or `~/Library/Audio/Plug-Ins/VST3`)
   - Linux: `~/.vst3`
5. Rescan plugins in your DAW. macOS only: if it is blocked as unsigned, run `xattr -cr "/Library/Audio/Plug-Ins/VST3/Guitar Pitch Shifter.vst3"` in Terminal.

## Building yourself
`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
(needs CMake 3.22+ and a C++ compiler; JUCE is downloaded automatically).

## Controls
- **Semitones / Fine**: pitch change. 
- **Target Window (ms)**: the latency/quality trade-off. Average latency is about half this value. Smaller = faster response but more warble; larger = smoother. The plugin tracks your note and snaps the actual window to a whole number of pitch periods, so very low notes may use a longer window than the target (low E needs about 24 ms, i.e. about 12 ms latency).
- **Mix**: 100% = fully shifted. The dry signal is not delayed.

## Tips for lowest total latency
Use your interface's ASIO (Windows) / Core Audio buffer at 64 or 128 samples, monitor through the DAW (mute direct monitoring when using 100% wet), and keep other plugins after this one to a minimum.
