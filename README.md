# Blanc Forge

A 12-piece metal kit for [Ayaori Studio](https://github.com/Nyan33/ayaori), built from resonators rather than recorded hits. Strike the kick twice on alternating pedals, let an open hi-hat ring, then close it with a pedal note. The second strike acts on the still-moving instrument.

![Blanc Forge's playable editor under Linux](docs/Blanc-Forge.png)

## Download

See the [GitHub release](https://github.com/Nyan33/ayaori-blanc-forge/releases). The supported prebuilt package is the Linux x86_64 ZIP (Qt 6.8.3 or compatible for the 3D editor). The Windows x86_64 preview is a [GitHub Actions artifact](https://github.com/Nyan33/ayaori-blanc-forge/actions), not a public release or first-run installer download. The package does not require samples, an internet connection to play, or a separate host for its 3D panel.

**First public version: 1.0.0.** It contains the same instrument and interface as the private 1.4 candidate. The new public version number does not make it an automatic upgrade from that private build.

## Play

Extract the ZIP for your operating system into a plug-in folder, leaving `BlancForge.ayplug` intact. In Studio, select **Options → Plug-in folders**, add its *parent* folder and choose **Apply and rescan**. Choose **Add → Blanc Forge**. Approve only builds you trust. The DSP and optional editor have separate checksums; without approval for the latter, Studio presents its standard controls. No sample folder or external 3D viewer is required.

- **Left click** a drumhead or cymbal. Click different points on its surface to hear the geometry select a different articulation zone. **Shift-click** for a soft hit. **Right click** for the original articulations.
- **Middle drag** or drag empty space to orbit. Wheel to zoom. **Recenter** or **Home** to reset.
- **Mix** controls the five instrument groups, overheads, room and master. **Shape** sets tension, damping, beater, wire buzz, bronze brightness, wash, Weight and the close level. **Strike** has X/Y trim, Seed and Humanize. Drag vertically, or press **Esc** during a gesture to cancel. Shape changes affecting an excitation take effect on the next strike.
- Studio's generic editor offers **Factory…**. The nine standard AYP3 patches live in `BlancForge.ayplug/Presets`. If needed, use Load preset to select them there. **Cold Forge** is the starting sound; **Guillotine** tightens the double pedal, **Powder Snow** rounds the top, **Deep Freeze** lowers the heads, **Whiteout** brings up the wire, **Dead Room** removes the room return; **Iron Pressure** is an optional heavier kit; **Foundry Live** turns on the Coupled model; **Impact Room** uses a less clicky kick setting and the geometric stage mics for a live rock backbeat.

### MIDI numbers

Use the numbers if your host names octaves differently. Existing notes 35–66 retain their articulations.
Regular MIDI notes pick an articulation-specific default position. **Strike X/Y** offset that position continuously, following two axes fixed to the instrument. Knobs show −100 to +100 with 0 meaning no offset. In automation the values are 0 to 1 with 0.5 neutral. Deliberate 3D zones bypass the trim, so a preview does not edit the project. Moderate humanization (31% by default) varies position, contact stiffness and energy, not the programmed time. The saved Seed and the per-piece strike order make full renders reproducible; preview, transport restart or seek may establish a different prior hit history. At 0% there is no player variation, but stick noise and the resonances already in motion still act on the drum. Any MIDI channel works. Note-off does not mute a ringing drumhead. Use a matching choke or a closed/pedal hat to damp the metal.

| Part | Notes |
| --- | --- |
| Double pedal | 35 left · 36 right |
| Snare | 37 cross stick · 38 head · 40 rimshot |
| Four toms | 41 and 43 floor · 45/47 lower rack · 48/50 upper rack |
| Hi-hat | 42 closed · 44 pedal · 46 open · 60 half-open |
| Cymbals | 49 crash L · 51 ride bow · 52 China · 53 ride bell · 55 splash · 57 crash R · 59 ride edge |
| Chokes | 61 crash L · 62 crash R · 63 China · 64 ride · 65 splash · 66 hi-hat |

**Position notes**, nine per head: center; right/far/left/near at mid radius; right/far/left/near at edge radius.

| Instrument | Position notes |
| --- | --- |
| Kick | 67–75 |
| Snare | 76–84 |
| Top rack, lower rack, high floor, low floor | 85–93 · 94–102 · 103–111 · 112–120 |
| Inner strike: hat, left crash, ride, China, right crash, splash | 121 · 122 · 123 · 124 · 125 · 126 |

Legacy 1.0 patches keep their parameters; the new X, Y and Seed start neutral. A project that pins the old binary must be explicitly relinked and trusted. An old 1.1 preset gets Weight at zero and retains its exact sound. 1.0 patches remain valid, but play using the new physical model introduced in 1.1.

## Iron Pressure

Pick **Iron Pressure** under **Factory…**, or raise **Shape → Weight** manually. This is opt-in. At 0%, the factory default and older 1.1 projects produce the same PCM. The sound is voiced at the source: the kick head's fundamental and short damping are tuned together; the finite contact emphasizes the beater mid band, not all treble. The snare and tom modes shift down and favor low body motion. Metal lifetimes and chokes remain the same; only high cymbal energy is damped in the mix. Changing Weight during a tail reshapes the cymbal mix immediately via smoothing, while the drumhead voicing updates at the next strike.

The private A/B uses one identical MIDI phrase including double bass at 224 BPM. A is Cold Forge; B is Iron Pressure. Both are −19 LUFS after a fixed gain trim, with no new limiter on the comparison audio. This is numerical QA, not a listening verdict. To reproduce it with FFmpeg + NumPy:

```sh
python3 tools/heavy_check.py /trusted/old/BlancForge.so build/BlancForge.ayplug/BlancForge.so     'presets/07 Iron Pressure.aypreset' comparison
```

## Foundry Live / Coupled

**Factory → Foundry Live**, or **Strike → Coupled model**. It uses the same controls as **Iron Pressure**, but enables the new coupled acoustic model. Do not expect a commercial recorded kit. Existing patches retain **Classic** by default and the same audio. They still require approval of the replacement module if the project pinned the old build.

- Two independent unilateral tips pass through the contact and release calculation. Position-dependent recoil and short flexural modes of the beater face feed the contact and air radiation; already-moving modes affect contact on the next hit.
- Upper and lower membranes, two lossy cavity resonances and rear/vent radiation exchange energy. The snare wires can damp rear membrane motion; the changing clearance between two hihat plates affects rebound and choke. It is a reduced modal model, not a 3D finite-difference solver.
- [Official Toontrack Death & Darkness SDX](https://www.toontrack.com/product/death-darkness-sdx/) articulation demos were used for read-only numerical contrasts. Those mixed previews are not dry measurements. None of their audio, MIDI, impulse responses, model coefficients or samples are shipped. Stefan Bilbao's [snare paper](https://pubmed.ncbi.nlm.nih.gov/22280714/) is conceptual background for the interaction, not the implementation.
[Model and mic controls in the Linux editor](docs/Blanc-Forge-Stage.png).

## Impact Room / Live Mics

Pick **Factory → Impact Room**. It is an opt-in kit for an accented backbeat rather than a click-driven double-kick preset. **Strike → Live Mics** blends the new field independently; **Mix → Overheads** and **Room** set the relative microphone group gains. When Live Mics is at zero, playback remains identical to the older kits.

This field places two directional overheads and two room pickups around separate sound sources. Distance sets propagation delay; six virtual reflection surfaces generate early room taps per voice. A small delayed close-mic bleed and separate diffusion tail fill out the stereo recording without samples, recorded impulse responses or a new compressor. With these settings the kick is less pointed, the mid-body follows through the groove, and the hat/cymbal image leaves more space for the backbeat. Intent and measured effects are not an auditory comparison to a commercial mix.

- [Updated controls](docs/Blanc-Forge-Stage.png).

## How it works

The DSP uses a reduced physical model, not a finite-element solver or a recording of an existing kit. A finite contact excites split modes of a loaded membrane and shared cavity. The struck point projects onto each circular mode using a signed Bessel radial shape and sine/cosine angular lobes. Each pair can be split by tension and losses. Separate fixed pickup and wire paths preserve physical differences between mirrored strikes instead of faking the effect with pan or EQ. Closest-zone selection from perspective-correct surface coordinates is a UI discretization; the underlying X/Y response is continuous. Shell and head motion drive a thresholded wire bundle, including sympathetic spill. Each bronze surface has a bank of inharmonic modes with inter-mode coupling; short stochastic modes stand in for the unresolved high-frequency wash. Overhead and room channels are stereo approximations, not measured microphones. Everything is generated at run time, including noise and reflections. No WAV, impulse response or soundbank is loaded. The instrument has one stereo output, not discrete multichannel stems.

The scene is a procedurally built triangle mesh. A shared CPU rasterizer performs depth testing, picking, material shading and contact shadows outside the audio callback. Linux uses a Qt Widgets window. Windows uses a native Win32/GDI+ window under the same ABI 1 editor contract; SDK 2.2 writes its fixed `qt6-widgets` Studio host marker for both. The Windows companion does not link or ship another Qt runtime. Both expose 12 hit meters. The picture above is the Linux editor, not a Windows capture. The rehearsal room is a 3D enclosure with an observation window, acoustic treatment, props, a rug and a cast-shadow atlas from the kit. During orbit the shared CPU rasterizer drops resolution and restores it on release. The MIDI behavior and default Cold Forge sound of 1.1.1 are unchanged. [Rotated view](docs/Blanc-Forge-Room.png).

## Build and test

Use CMake ≥ 3.20, a C++20 compiler and [Ayaori Plugin SDK 2.2.0](https://github.com/Nyan33/ayaori-plugin-sdk/tree/12a94ca7a45fdad83fcd5638ef783a53709d3899) installed into a private prefix. Linux also needs Qt 6.5+ Widgets and Test (tested with Qt 6.8.2); match the host's Qt. Windows uses the system GDI+ libraries. Configure from a fresh build directory. Use `-DBLANC_EDITOR=OFF` for DSP-only builds.

```sh
cmake -S /path/to/ayaori-plugin-sdk -B sdk-build -DAY_BUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF --install-prefix "$PWD/sdk-local"
cmake --build sdk-build --config Release --target install
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DAyaoriSDK_DIR="$PWD/sdk-local/lib/cmake/AyaoriSDK"
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
python3 tools/package.py build/BlancForge.ayplug Blanc-Forge-linux.zip
```

With a multi-config generator, e.g. Visual Studio 2022 x64, the finished package path is `build/Release/BlancForge.ayplug`. The workflow tests every package. A new version on main creates a Git tag and a GitHub Release automatically; an existing tag is never overwritten. The release includes the Linux runtime ZIP and its checksum, not a nested source archive.

## License

Original code: [AGPL-3.0-only](LICENSE). Original screenshots and project artwork: [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt). See [Credits](CREDITS.md) for SDK and dependency licenses.
