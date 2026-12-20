# Installation and first session

Modular Prism EQ is being developed for Windows x64. The VST3 build is intended for a compatible 64-bit DAW, with a separate Standalone build for local exploration. This showcase documents the installation workflow for holders of an authorized preview package.

## VST3 installation

1. Extract the ZIP package.
2. Locate the complete `Modular Prism EQ.vst3` directory.
3. Copy that entire directory into the standard VST3 location:

   ```text
   C:\Program Files\Common Files\VST3\Modular Prism EQ.vst3
   ```

4. Confirm that the bundle contains the Windows plugin binary, `PrismSkia.dll` and its resources. Keep these files together.
5. Open or restart your DAW and perform a VST3 plugin scan.
6. Find Modular Prism EQ in the effects list.

The Windows Standalone preview can be opened from its extracted folder using `Modular Prism EQ.exe`. Keep its companion renderer DLL and supplied resources in that folder.

## First session

- Start with a single Precision instance and double-click the response graph to create a band. Select a filter and inspect its compact or advanced parameters.
- Add Color for independently tuned boost, cut and saturation, or add Spectral for frequency-dependent processing. The top rack reflects the actual signal order.
- Use the individual power switches to compare different processing configurations. Use Solo to focus on a filter's frequency range and Delta to listen to its contribution.
- Watch the global status display for the active audition target and reported latency. Press Esc to exit audition, or toggle the selected Delta button again.
- Use the host's preset and project-saving facilities to retain the processing chain.

## Latency and performance

The current implementation allocates 2048 samples of stage latency for each loaded Precision or Spectral instance and zero for Color. With the available six slots, chain latency can range from zero to 8192 samples. The host's plugin delay compensation should align normal playback.

For demanding Spectral chains, particularly at elevated sample rates, use a larger audio buffer. Extreme 192 kHz configurations with 32–64 sample buffers remain a development performance limit.

## Troubleshooting

- **The plugin is not in the effects list:** confirm that the DAW is a 64-bit VST3 host, that the whole bundle is in a scanned VST3 folder, then rescan.
- **The editor does not render:** confirm that the matching PrismSkia.dll is present inside the bundle alongside the plugin binary. For Standalone, keep the DLL beside the executable.
- **Audio sounds unexpectedly isolated or quiet:** check the status bar for an active Solo or Delta target and exit audition.
- **The host reports excessive latency:** review the number of loaded Precision and Spectral instances and use an appropriate audio buffer for your workflow.

For a useful issue report on the project page, include the host version, Windows version, sample rate, host buffer size, loaded engine types and a concise description of the behavior. An image or short recording is especially helpful for editor issues.
