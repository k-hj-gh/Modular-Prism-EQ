# Modular Prism EQ V5 — User Manual

**Celestial Laboratory | Windows x64 | VST3 and Standalone**

![Modular Prism EQ Precision workspace](media/precision.png)

PRISM brings three complementary kinds of equalization into one instrument. Precision handles conventional and dynamic filtering, Color provides independent tone shaping and saturation, and Spectral modifies frequency content through adaptive spectral processing. Arrange the engines in the order that suits your material, then use Solo and Delta monitoring to examine what each stage is doing.

This manual describes the V5 development preview and its current controls.

## Contents

- [Installation and system requirements](#1-installation-and-system-requirements)
- [First session](#2-first-session)
- [Interface and navigation](#3-interface-and-navigation)
- [Modular engine chain](#4-modular-engine-chain)
- [Precision EQ](#5-precision-eq)
- [Color EQ](#6-color-eq)
- [Spectral EQ](#7-spectral-eq)
- [Solo and Delta monitoring](#8-solo-and-delta-monitoring)
- [Example workflows](#9-example-workflows)
- [Presets, automation and session recall](#10-presets-automation-and-session-recall)
- [Latency and performance](#11-latency-and-performance)
- [Troubleshooting](#12-troubleshooting)
- [Interaction reference](#13-interaction-reference)

## 1. Installation and system requirements

PRISM is currently developed for 64-bit Windows. The VST3 edition requires a compatible 64-bit DAW. The Standalone edition runs as a separate Windows audio application. Distribution availability depends on the current release.

### Standalone

1. Extract the complete Windows x64 Standalone ZIP to a folder of your choice.
2. Open `Modular Prism EQ.exe`.
3. Select your audio device, input and output channels, sample rate and buffer size using the Standalone audio-device settings.
4. Route a signal into the application to begin processing.

Keep `PrismSkia.dll` beside the executable, together with the supplied resources. If Windows reports a missing Visual C++ runtime, install the Microsoft Visual C++ x64 Redistributable appropriate for your Windows installation.

### VST3

1. Extract the VST3 ZIP.
2. Copy the complete `Modular Prism EQ.vst3` directory into your DAW's scanned VST3 directory. The standard Windows location is:

   ```text
   C:\Program Files\Common Files\VST3\Modular Prism EQ.vst3
   ```

3. Restart the host or rescan its VST3 plugins.
4. Locate **Modular Prism EQ** in the audio effects list and insert it on a track, bus or master channel.

The VST3 bundle contains the plugin binary, graphics bridge and resources. Preserve its directory structure when installing or moving it.

See also the [installation guide](INSTALL.md).

## 2. First session

1. Start playback of a familiar audio passage.
2. Select **Precision** from the top engine rack. Enable the engine with its own power switch if necessary.
3. Double-click an empty area of the frequency graph. This activates an available band at that frequency and gain.
4. Drag the band horizontally to adjust frequency and vertically to change the gain of a compatible filter. Scroll over the node to adjust Q.
5. Open **Advanced** to see the complete set of available parameters.
6. Click **Solo** to isolate the band's frequency region, or **Delta** to listen to the band's actual contribution. Click again or press Escape to return to normal listening.
7. Add a Color or Spectral engine, or use the existing engine's power switch to bring it into the chain.
8. Adjust the global Output gain to compare processing at a similar perceived level. Save a preset or DAW session to recall your settings.

Begin with moderate adjustments. A small amount of processing is often enough to hear the characteristic effect of each engine.

## 3. Interface and navigation

![Precision contextual parameter drawer](media/precision-dynamics.png)

### Top engine rack

The horizontal rack shows the loaded engine instances and their processing order from left to right. Each engine has its own identifier, independent power switch, Delta button, duplication button, removal button and drag handle.

Click the engine name to open its workspace. Power controls determine whether the instance processes audio. The highlighted module is the currently focused instance.

Use **+ ENGINE** to add an engine and the left/right arrow buttons to access modules that extend beyond the visible rack. **Bypass** crossfades to the delayed dry input. **All Delta** activates the entire-chain audition. **?** enables contextual help.

### Main display

The graph combines configured filter responses and live spectral analysis. Read the two types of information using their respective scales.

- **Frequency (Hz)** uses a logarithmic horizontal axis.
- **Response (dB)** describes configured EQ gain or attenuation.
- **Spectrum (dBFS)** describes measured signal level at each frequency.
- Individual response curves show the contribution of each configured linear filter. The combined curve shows their resulting linear response.
- Color's nonlinear saturation is displayed through a separate transfer visualization because its effect depends on the input signal.
- Selecting a node emphasizes its response and fades the other individual curves.

On Precision and Color, the display uses a separate 8192-point analysis FFT with 256 logarithmic display points. Spectral uses its internal 2048-point STFT for its processing display. The traces reflect measured frequency content and will vary with playback and sample rate.

### Band strip, quick editor and drawer

The band strip below the graph provides direct access to all eight Precision bands or all four Color bands. Each strip includes its own Delta control.

Click a graph node or band strip to inspect its parameters. The node-attached quick editor provides common controls, while the drawer beneath the graph offers three workspace states:

- **Hidden:** maximum graph area. Click empty graph space or Close to dismiss the drawer.
- **Compact:** frequency, gain or amount, Q, shape, enable and audition controls.
- **Advanced:** dynamics or full Color Band controls and auxiliary information.

When the drawer is hidden, the graph expands to occupy the released space. Closing a drawer retains the current audio settings.

### Bottom status strip

The bottom strip contains input and output level meters, stereo/mono and sample-rate information, reported latency in samples and milliseconds, and the effective phase state.

Global input and output trims both cover **−24 to +24 dB**. Input trim changes the level entering all processing stages, including level-dependent effects. Output trim changes the final processed signal level.

The audition status text identifies the active Solo or Delta target.

## 4. Modular engine chain

![Six-instance processing rack](media/modular-rack.png)

PRISM supports six loaded engine instances, with two independent slots for each engine type.

- Precision 01 and 02
- Color 01 and 02
- Spectral 01 and 02

### Add, duplicate and remove

- **+ ENGINE:** choose the desired type from the menu. A free slot of that type receives default parameters and is appended to the chain.
- **+ on an engine:** create another instance of the same type using copied parameter values, provided a slot is available. Its DSP history and learned profile are independently maintained.
- **X:** remove an instance from the chain and free its slot.
- **ON:** toggle processing while retaining the loaded instance and its current settings.

An instance restored into a previously freed slot receives the initialization appropriate to the new addition. Duplicate is a convenient way to reuse settings, and spectral learning can be captured independently in the new instance.

### Reorder

Drag an engine by its handle and drop it at the desired position. The DSP follows the displayed order. For example:

`Input → Precision 01 → Color 01 → Spectral 01 → Precision 02 → Output`

The position can affect the result, especially with nonlinear saturation, dynamic filters and spectral processing. A Color stage placed before Spectral may generate harmonics that the later Spectral stage processes. Placing Spectral first can give the nonlinear stage a different input spectrum.

Each loaded instance owns its own parameter identity, filter history, analysis and processing state. Reordering preserves that identity.

## 5. Precision EQ

![Precision's full dynamics controls](media/precision-dynamics.png)

Precision provides eight bands per engine instance. Use it for detailed tonal correction, filtering, dynamic resonance control and stereo placement.

### Creating and editing bands

- Double-click empty graph space to activate the first available band.
- Drag a node to reposition it. For Bell and Shelf, vertical movement changes gain.
- Select a band in the strip to inspect its existing configuration. Use **ON** to control its enabled state.
- Scroll over a selected node to adjust Q where applicable.
- Use **Remove band** or Delete while the drawer is open to disable the selected band.

When **Smart Shape** is enabled, the initial frequency, gain and Q influence the suggested filter shape. Deep attenuation near the frequency extremes can suggest a cut, while other positions can suggest shelves or Bell. You can select a different shape at any time.

### Filter shapes

| Shape | What it does |
| --- | --- |
| Bell | Boosts or attenuates a region around the selected frequency. |
| Low Shelf | Changes the level below the corner frequency. |
| High Shelf | Changes the level above the corner frequency. |
| Low Cut | Attenuates the frequencies below the cutoff; also called high-pass. |
| High Cut | Attenuates the frequencies above the cutoff; also called low-pass. |
| Notch | Removes a narrow frequency region around its center. |
| Band Pass | Passes a frequency region around its center while attenuating the surrounding frequencies. |

The shape button cycles through these filters. Right-clicking a discrete cycling control moves in the opposite direction.

### Static parameters

- **Frequency (20 Hz–22 kHz):** center or cutoff frequency. Filter coefficients are constrained near the Nyquist limit of the active sample rate.
- **Gain (−24 to +24 dB):** boost or attenuation for Bell and Shelf. Cut, Notch and Band Pass ignore this parameter.
- **Q (0.15–18):** changes bandwidth or resonance. Higher Q produces narrower Bell, Notch and Band Pass responses. Multi-section cuts use calculated section Q values.
- **Slope:** 12, 24, 36 or 48 dB/octave for Low Cut and High Cut.
- **Placement:** Stereo, Left, Right, Mid or Side. Mid addresses the sum component of a stereo signal, while Side addresses the difference component. Side processing requires stereo material.

### Dynamics

Dynamic gain is available for Bell, Low Shelf and High Shelf. The band uses its own frequency-sensitive detector to vary its configured gain as the audio level changes.

#### Signed

Use **Range** to define the amount and direction of dynamic gain.

- Range **−18 to +18 dB**. Negative values attenuate as detected level rises, while positive values increase gain.
- Threshold **−72 to 0 dB**. It marks where the signed adjustment begins.
- The gain adjustment rises from zero toward the configured Range over an 18 dB interval above Threshold.
- A Range of 0 dB leaves the static filter response active with zero dynamic gain.

#### Above

Applies gain changes when the detected level exceeds Threshold. For ratios greater than 1:1 the dynamic contribution attenuates peaks. Ratios below 1:1 produce the opposite gain direction.

#### Below

Applies gain changes when the detected level falls below Threshold. With a ratio greater than 1:1, quiet signal regions are attenuated further. With a ratio below 1:1, quiet regions receive positive dynamic gain.

Above and Below both expose:

- **Threshold** (−72 to 0 dB) — detector level for the transition.
- **Ratio** (0.5:1–32:1) — strength and direction of the level-dependent response. A ratio of 1:1 gives zero dynamic contribution.
- **Knee** (0–18 dB) — width of the soft transition around Threshold.
- **Limit** (0–24 dB) — maximum absolute dynamic gain. Zero sets the dynamic contribution to zero.
- **Attack** (0.1–250 ms) — response time to increasing detector level.
- **Release** (5–2000 ms) — response time to decreasing detector level.

Attack and Release also apply in Signed mode. The displayed dynamic transfer graph illustrates the configured detector-to-gain behavior, and the band activity readout reports the actual applied dynamic adjustment.

### Topology and phase

**Serial** cascades the enabled filters, so each receives the result of the preceding filter.

**Parallel** evaluates the bands against a common input and adds their individual signal differences. Overlapping regions can behave differently from Serial.

**Minimum** uses the IIR processing path. **Linear** requests a prepared FIR response for compatible static stereo serial filtering. Dynamic filtering, parallel topology or split-channel placement can result in a minimum-phase fallback. The status strip reports the effective phase mode. Allow time for a new FIR kernel to be calculated when changing compatible linear-phase settings.

Linear-phase filtering can introduce pre-ringing, particularly around steep transitions. Compare both phase modes on transient material.

### Practical starting point

For an intermittent harsh resonance, start with a Bell at the offending frequency. Select Above mode, try a ratio around 2:1, a moderate Q and a low Limit such as 2–4 dB. Move Threshold until the dynamic activity follows the harsh passages. Use Delta to check the removed content, then return to normal listening and compare at matched level.

## 6. Color EQ

![Color EQ full band editor with boost, cut, saturation and Air controls](media/color.png)

Color provides four bands per engine instance. Each band combines independently tunable positive and negative tone-shaping filters with a separate frequency-selected nonlinear stage.

### Boost and Cut

Each band shares its enabled state and filter shape (Bell, Low Shelf or High Shelf) between the Boost and Cut nodes. The frequency, Q and amount of the two branches are independent.

| Control | Range | Function |
| --- | --- | --- |
| Boost Frequency | 20 Hz–22 kHz | Frequency of the positive EQ filter. |
| Boost | 0–18 dB | Amount of positive gain. |
| Boost Q | 0.2–6 | Bandwidth or shelf resonance. |
| Cut Frequency | 20 Hz–22 kHz | Frequency of the negative EQ filter. |
| Cut | 0–18 dB | Amount of attenuation. |
| Cut Q | 0.2–6 | Bandwidth or shelf resonance. |

The orange Boost node and cool-blue Cut node can be selected separately. Dragging adjusts the corresponding Frequency and Amount, and scrolling changes its Q. Double-clicking empty graph space above or below the zero line activates a free band using the matching Boost or Cut branch.

### Saturation

Select **Advanced** to access the nonlinear stage.

- **Soft / Round:** two original smooth transfer models. Soft uses a hyperbolic tangent shape, while Round uses an arctangent shape.
- **Drive (0–24 dB):** changes the level driving the nonlinear transfer and, consequently, its harmonic contribution.
- **Mix (0–100%):** blends the nonlinear residual into the output. Zero leaves the linear Boost/Cut processing active.
- **Color Frequency (20 Hz–22 kHz):** center of the signal isolation region feeding the nonlinear stage.
- **Color Q (0.2–8):** bandwidth of that isolation region.

The Color Frequency and Color Q allow saturation to be aimed at one region while the main Boost and Cut filters shape other regions. Low Mix values can introduce subtle character. Higher Drive and Mix produce more obvious saturation and harmonic changes.

The saturation graph illustrates the configured transfer curve. The real resulting spectrum depends on the incoming audio.

### Air Shelf

The Air Shelf is a separate high-frequency stage available in the expanded Color drawer.

- **ON:** enable the Air filter.
- **Frequency:** 2.5, 5, 10, 15, 20 or 40 kHz.
- **Air (0–12 dB):** amount of additional high-frequency gain.

The 40 kHz setting represents an ultrasonic filter corner whose effect extends into the audible range. At lower sample rates its audible contribution is reduced by the digital frequency limits.

### Practical starting point

For gentle tonal enhancement, set a broad Boost around the desired region and a smaller Cut nearby to balance it. Start with the saturation Mix at zero, then increase Drive and Mix gradually. Use the band Delta to listen to its complete linear and nonlinear contribution, and use engine Delta to include Air and all other Color bands.

## 7. Spectral EQ

![Spectral processing chamber and learned profile](media/spectral.png)

Spectral provides up to four processor modules per engine instance. Its algorithms use a 2048-point short-time Fourier transform (STFT) to analyze and modify successive frames of frequency content.

### Operating the rack

1. Open a Spectral instance in the engine rack.
2. Click **+ ADD MODULE** and choose an algorithm.
3. Select the module to display its algorithm-specific inspection area.
4. Use the module's frequency-window handles, Amount and Limit to set its operating range and intensity.
5. Collapse or expand the module using its detail button. Use the Up/Down buttons or mouse wheel over the rack to reach other modules.
6. Drag its handle to change evaluation order. Use **ON** to switch its contribution and **X** to remove it.

### Routing

**Parallel** lets the processors evaluate a common input spectrum and combine their contributions. **Serial** passes each processed complex spectrum to the next module in rack order. Serial routing is useful when the output of one algorithm should influence the behavior of the next.

### Common controls

- **Low/High Edge (20 Hz–22 kHz):** boundaries of the tapered frequency mask. Drag either handle to define the range. The extreme endpoints leave their respective edges open.
- **Amount (0–100%):** scales the mask and the amount of processing applied inside it.
- **Limit (0–12 dB):** bounds the gain modification for gain-based algorithms. For harmonic algorithms, the setting scales the predicted added magnitude relative to 12 dB.
- **Delta:** audition the actual contribution of this processor.

An Amount or Limit of zero suppresses the corresponding processing contribution.

### Resonance Suppression

Identifies local spectral peaks relative to their surrounding baseline, then applies bounded attenuation to qualifying peaks.

- **Floor Offset (−12 to +12 dB):** adjusts the level threshold below which bins are left alone.
- **Four threshold anchors (−12 to +12 dB):** define frequency-dependent floor adjustments at 80 Hz, 453 Hz, 2.56 kHz and 14.48 kHz.

Use a narrower frequency range when you want to focus on one problematic region. Adjust Amount and Limit gradually, and examine the applied-gain display and Node Delta for the actual energy affected.

### Spectral Compensation

Applies bounded positive or negative spectral correction toward a locally smoothed frequency reference and your selected target contour.

- **Target (−12 to +12 dB):** global offset for the desired correction.
- **Four compensation anchors (−12 to +12 dB):** configure the target contour at 80 Hz, 453 Hz, 2.56 kHz and 14.48 kHz.
- **Spectral learning:** optionally contributes the captured profile according to the selected Depth and the confidence of the learned bins.

A flat set of anchors represents a neutral configured contour. Use Amount, Limit and Delta to judge the resulting correction on real material.

### Harmonic Generation (experimental)

Detects spectral peaks and produces bounded second- and third-harmonic contributions. The generated frequency content is shaped by the selected range and Amount, and its predicted magnitude is limited by the Limit setting.

The analysis panel displays measured added partials. This processor is useful for creative harmonic enrichment and is best evaluated by ear, with a moderate operating range.

### Perceptual EQ (experimental)

Estimates masking using asymmetric Bark-scale frequency neighborhoods. It can tame dominant spectral components and recover quieter components according to its estimated masking reference.

- **Mask Offset (−12 to +12 dB):** offsets the reference used for the estimate.
- **Recover (0–100%):** scales the positive-gain portion of the response. At zero, the algorithm can still perform its attenuation component.
- **Amount and Limit:** control the overall scope and bound the applied gain.

Results are material-dependent. Start conservatively on full mixes and assess the effect at matched levels.

### Harmonic Gap Recovery (experimental)

Looks for a supported harmonic series and estimates missing or attenuated partials. It can also extend a supported harmonic sequence under its internal detection rules.

The result depends on harmonic structure and signal level. A signal without suitable harmonic evidence can produce little or no recovered content. This is best suited to harmonic material with a clear partial structure.

### Spectral learning

The learning controls appear below the module rack and belong to the current Spectral engine instance.

- **OFF:** turn off the learned-profile contribution.
- **LEARN:** observe the relative spectral deviations of the incoming material over time.
- **FREEZE:** retain the observed profile and stop updating it.
- **CLEAR:** clear the learned profile. Select Off, Learn or Freeze afterwards to leave the Clear mode.
- **DEPTH (−1 to +1):** scale the learned correction used by Spectral Compensation. Positive values reinforce the relative learned contour, negative values invert it, and zero removes this contribution.

The learned-profile graph shows the relative spectral contour and the confidence of the observation. Bins with insufficient excitation or confidence receive limited or no learned correction.

To explore adaptive correction, play a representative passage in Learn, select Freeze once the profile stabilizes, then adjust the Compensation processor and signed Depth.

## 8. Solo and Delta monitoring

![Actual Spectral Node Delta spectrum](media/spectral-delta.png)

### Band Solo

Solo isolates the approximate frequency region targeted by a Precision or Color filter for focused listening.

- Bell, Notch and Band Pass use a frequency- and Q-dependent listening band.
- Low Shelf and Low Cut use a low-frequency listening region, while High Shelf and High Cut use a high-frequency region.
- Precision Solo respects the selected stereo, left, right, mid or side placement.
- Color Solo follows the selected Boost or Cut branch.

### Band and Node Delta

Delta auditions the actual signal difference introduced by a processing section.

In Precision, use a band's Delta button to listen to its filter contribution. With compatible linear-phase processing the monitored signal comes from the prepared FIR contribution.

In Color, the band strip and expanded band drawer provide the full band contribution, including its nonlinear residual. The selected Boost or Cut node's quick editor provides that branch's linear contribution.

In Spectral, the Delta button on a processor module monitors the actual complex spectral change created by that processor, reconstructed into audio through inverse FFT and overlap-add.

### Engine and All Delta

![Global Delta monitoring of the entire chain](media/global-delta.png)

- **Engine Delta:** click Delta below an engine's name in the top rack. It auditions the changes introduced by that whole instance, aligned to the complete chain's latency.
- **All Delta:** click the global Delta button to hear the whole processed chain output minus the latency-aligned original input. This also includes changes introduced by global input and output trims.

The sign convention throughout PRISM is:

```text
Delta = processed output − latency-aligned input
```

During local audition, the selected contribution is monitored directly while the normal chain continues maintaining its processing state. Later EQ or saturation stages do not ordinarily alter that local audition signal.

An active Delta display shows measured audition audio. It can be very quiet when the processing contributes little signal energy. Band Solo and Delta are distinct listening modes with a shared single-target audition bus.

### Entering and leaving audition

- Click an audition button to toggle it.
- Shift-click and hold for momentary audition. Release the mouse to restore normal listening.
- Selecting another audition target replaces the previous selection.
- Press **Escape** to exit audition and dismiss the parameter drawer.
- Global Bypass takes priority over the audition output.

Listen to the full processed signal after inspecting a Delta contribution. Judge tonal balance and overall sound in context.

## 9. Example workflows

These sequences are starting points for experimentation. Adjust the values to suit the source and monitor the result at similar perceived loudness.

### Correct an occasional resonance

1. Add Precision, create a Bell and locate the offending frequency.
2. Use Solo to confirm the target region and exit Solo.
3. Open Advanced, select Above and configure a ratio greater than 1:1.
4. Set Threshold and Limit so the band responds mainly to the problematic passages.
5. Monitor Band Delta briefly, then compare the full output with Bypass.

### Add warmth with controlled high-frequency character

1. Add Color and choose a broad shelf or Bell.
2. Tune Boost and Cut independently.
3. Open Advanced, set Color Frequency and Color Q to the region you want to saturate.
4. Try Soft and Round at a low Mix value, then adjust Drive.
5. Enable Air if the source needs additional high-frequency lift.
6. Compare Band Delta and Engine Delta, and match the overall output level if needed.

### Process an uneven spectrum

1. Add Spectral and select Resonance Suppression.
2. Restrict its frequency range to the region of concern.
3. Start with a moderate Amount and a low Limit.
4. Add a Compensation module if broader balance correction is desired.
5. Experiment with Serial and Parallel routing and observe how the selected module's Delta changes.

### Create a mastering-oriented chain

A possible starting chain is:

```text
Input → Precision (correction) → Color (tone) → Spectral (adaptive processing) → Output
```

Make small moves on each stage. Match the output level and use the global Delta and Bypass controls to inspect the cumulative effect.

## 10. Presets, automation and session recall

In a DAW, use the host's preset system or save the project to retain the plugin's parameter state. PRISM stores the loaded engine instances, their order and settings, spectral rack state and learned profiles as part of its processor state.

Host automation operates on stable parameter identities. Reordering an instance preserves its parameter identity and its automation association. Removing and subsequently adding an engine initializes the free slot for the new configuration, so review existing automation when reusing that slot.

Temporary Solo and Delta monitoring is reset when restoring a saved state. Editor focus can change independently of the active audio path.

The V5 development build includes migration support for earlier state layouts. Keep a backup of important production sessions during development-preview testing.

## 11. Latency and performance

PRISM reports its processing latency to the host. In the current V5 build the reserved stage delays are:

| Loaded engine type | Reserved delay per instance |
| --- | ---: |
| Precision (Minimum or Linear) | 2048 samples |
| Color | 0 samples |
| Spectral | 2048 samples |

Loaded stages retain their reserved delay when disabled. The host's plugin delay compensation and internal dry-path alignment account for these delays. Removing a stage can change the total reported latency; reordering the same stages retains their combined delay.

The maximum configuration of two Precision and two Spectral instances reserves 8192 samples; two additional Color instances add no stage delay.

At 48 kHz, 2048 samples correspond to approximately 42.67 ms, 4096 samples to 85.33 ms and 8192 samples to 170.67 ms.

For real-time tracking or live monitoring, choose an appropriate configuration and consider a Color-only chain if you need zero stage latency in the current implementation. For mixing and mastering, larger audio buffers are useful when running multiple spectral processors, especially at high sample rates.

The development tests cover sample rates from 44.1 to 192 kHz, but the six-engine configuration with very small audio buffers at 192 kHz can exceed its processing budget. Increase the host audio buffer or reduce the number of demanding processors if you encounter interruptions.

## 12. Troubleshooting

**The Standalone window opens but the graphics are unavailable.** Keep the matching `PrismSkia.dll` next to the EXE. In a VST3 bundle, it must be in the corresponding binary directory. Re-extract the complete package if files are missing.

**My DAW cannot find PRISM.** Confirm that the compatible Windows x64 VST3 build is installed in a scanned directory. Rescan after extracting the entire bundle.

**The display says it is waiting for an active spectral frame.** Start audio playback or check your input routing. Disabled or silent stages may provide no active spectral analysis.

**Adding another engine is unavailable.** Check the two-per-type slot limit and the six-instance total capacity. Remove an existing instance to free its slot.

**Some controls are grayed out.** Check the currently selected filter or algorithm. Gain and dynamics apply to Precision Bell and Shelf, selectable slope applies to cuts, and linear phase requires compatible static Stereo Serial processing.

**Linear phase falls back to minimum.** Review Dynamics, Channel Placement and Serial/Parallel Topology. Allow time for the requested FIR kernel to become ready.

**Delta sounds quiet or silent.** Verify that the monitoring target is enabled, has an audio input and is producing an actual change. Neutral settings, unexcited harmonic processors or zero Amount can produce little or no difference.

**Audio sounds isolated when I expect normal playback.** Inspect the bottom audition status and press Escape or toggle the active Solo/Delta button.

**Audio glitches at high sample rates.** Increase the host audio buffer, check the number of active Spectral processors and review the latency shown in the status strip.

**A preset or automation behaves unexpectedly after removing a stage.** Check whether an occupied instance slot was removed and reused. Save a separate copy of the session when experimenting with graph topology.

For a reproducible issue, include the PRISM version, Windows and host versions, sample rate, buffer size, loaded engine types and order, relevant parameter settings and short steps to reproduce. A screenshot or recording can help explain the issue.

## 13. Interaction reference

| Gesture or control | Action |
| --- | --- |
| Click an engine name | Focus its workspace. |
| Click engine ON | Enable or disable its processing. |
| Drag an engine handle | Reorder the engine chain. |
| Click + ENGINE | Select a new engine type. |
| Click + on an engine | Duplicate its parameter settings into a free same-type slot. |
| Click X on an engine | Remove the engine instance. |
| Double-click empty EQ graph | Create a Precision or Color band in a free slot. |
| Click a node | Select and enable the corresponding band. |
| Drag an EQ node | Edit frequency and compatible gain or amount. |
| Scroll over a node | Adjust its Q when applicable. |
| Drag a continuous control | Adjust its value. |
| Shift while dragging or scrolling | Fine adjustment. |
| Right-click an individual continuous control | Open numeric entry. |
| Enter in numeric entry | Commit the typed value. |
| Escape in numeric entry | Cancel numeric editing. |
| Double-click an existing continuous control | Restore its default value. |
| Click a cycling choice | Advance to the next choice. |
| Right-click a cycling choice | Move to the previous choice. |
| Click Advanced / Compact | Change the selected band's drawer state. |
| Click Close or empty graph space | Dismiss the parameter drawer. |
| Delete with an EQ drawer open | Disable the selected Precision or Color band. |
| Click Solo or Delta | Toggle that monitoring target. |
| Shift-click and hold Solo or Delta | Momentary audition. |
| Escape outside numeric entry | Exit audition and dismiss the drawer. |
| Click ? | Enable contextual parameter help. |

---

**Modular Prism EQ · Celestial Laboratory**

[Project overview](README.md) · [Installation guide](INSTALL.md) · [Precision demo](media/precision-demo.mp4) · [Color & Spectral demo](media/color-spectral-demo.mp4)
