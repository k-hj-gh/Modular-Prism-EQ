<div align="center">
  <img src="media/prism-mark.png" alt="PRISM mark" width="82">
  <h1>Modular Prism EQ</h1>
  <p><strong>See the spectrum. Hear the difference.</strong></p>
  <p>Precision equalization, musical color and adaptive spectral processing — in one modular audio instrument.</p>
  <p><code>VST3</code> · <code>Windows x64</code> · <code>V5 · Celestial Laboratory</code> · <code>Development preview</code></p>
  <p><a href="#watch-prism-in-action">Watch the demos</a> · <a href="#three-engines-one-instrument">Explore the engines</a> · <a href="#installation">Installation</a> · <a href="#under-the-hood">Engineering</a></p>
</div>

![PRISM Precision workspace with real-time input and output spectrum and individual filter responses](media/precision.png)

## Why PRISM?

Some EQ decisions are surgical. Others are about character, and sometimes the sound itself tells you where to intervene. PRISM brings these three ways of working into a single, reorderable processing chain.

Its three engine types are designed to complement one another: use **Precision** to shape the response exactly where you want it, **Color** to explore independent tone shaping and nonlinear character, and **Spectral** to work with evolving frequency content. The interface keeps the spectrum in view, opens detailed controls when you need them and lets you audition what each processing stage actually changes.

## Watch PRISM in action

Both recordings show the plugin running in a real DAW session. Turn on audio to explore how the controls and Delta monitoring behave in context.

<a href="media/precision-demo.mp4?raw=true"><img src="media/precision-demo-preview.png" alt="Precision EQ demonstration in a DAW" width="100%"></a>

**[Watch Precision · 0:56](media/precision-demo.mp4?raw=true)** — Live node editing, frequency, gain and Q, filter shapes and the contextual parameter drawer.

<a href="media/color-spectral-demo.mp4?raw=true"><img src="media/color-spectral-demo-preview.png" alt="Spectral EQ Delta monitoring in a DAW" width="100%"></a>

**[Watch Color & Spectral · 1:05](media/color-spectral-demo.mp4?raw=true)** — Color and Spectral workspaces, module-level audition and the actual monitored spectrum. Around **0:25**, Color engine Delta is active; around **0:42**, Spectral engine Delta is active.

## Three engines, one instrument

### Precision — sculpt with intent

![Precision EQ advanced dynamics drawer](media/precision-dynamics.png)

Eight independent parametric bands per instance, with bell, low/high shelf, low/high cut, notch and band-pass filters. Dynamic bell and shelf processing lets you work with level-dependent tonal changes, including above/below-threshold operation, signed range, ratio, knee, attack and release.

- Direct frequency, gain and Q editing on the graph, with a contextual quick editor and expanded parameter drawer.
- Adjustable cut slopes, stereo, left, right, mid and side placement.
- Minimum-phase processing and a linear-phase FIR mode for compatible static filter configurations.
- Serial or parallel band routing, with individual and combined response curves.
- Smart Shape suggestions when creating bands, alongside manual shape selection.
- Frequency-targeted Band Solo and per-band Delta.

### Color — shape the tone, then shape the character

![Color EQ independent boost and cut, saturation controls and Air shelf](media/color.png)

Each of the four bands per instance has independent boost and cut controls. A separate frequency-selective nonlinear path adds adjustable saturation, so tonal shaping and harmonic character can be explored together.

- Independent boost and cut frequency, amount and Q.
- Soft and Round saturation models, drive, mix, color frequency and color Q.
- Air shelf with selectable frequency and gain.
- Original first-order antiderivative antialiasing for the nonlinear stage.
- Separate boost and cut node editing, Solo, branch Delta and full band Delta.

### Spectral — work with the evolving spectrum

![Spectral processing rack with live spectrum, compensation controls and learning profile](media/spectral.png)

Up to four configurable processors per instance operate on a short-time Fourier transform (STFT). Each processor has its own frequency range, amount and limit, and the rack can run in serial or parallel.

| Processor | Purpose |
| --- | --- |
| Resonance Suppression | Reduce local spectral peaks relative to their surrounding baseline. |
| Spectral Compensation | Apply a bounded correction toward a configurable spectral target. |
| Harmonic Generation | Generate selected harmonic content from detected spectral peaks. |
| Perceptual EQ | Shape spectrum using a Bark-scale masking model. |
| Harmonic Gap Recovery | Experimental reconstruction of missing or attenuated harmonic partials. |

Spectral learning captures a reference profile that can be frozen, adjusted or cleared. The selected processor's applied gain or generated content is visible alongside the live spectrum.

## Make your own processing chain

![Six-slot modular engine rack](media/modular-rack.png)

Build a chain from up to six independently parameterized engine instances, with two slots per engine type. Add, duplicate, disable, remove and reorder stages while keeping each instance's identity and state.

`Input → Precision 01 → Color 01 → Precision 02 → Spectral 01 → Output`

Every engine has its own processing history and controls. Clicking a module opens its workspace, while the independent power switch controls its contribution to the audio path.

## Hear exactly what changed

![Spectral processor Delta view with actual monitored audio spectrum](media/spectral-delta.png)

Delta monitoring is central to PRISM's workflow. It lets you listen to the difference between processed audio and its latency-aligned input, so you can evaluate the effect of a small correction, a nonlinear stage or a spectral transformation.

- **Node / band Delta:** isolate the contribution of a Precision or Color band, an individual Color boost/cut branch or a Spectral processor.
- **Engine Delta:** listen to the complete contribution of any one engine instance.
- **All Delta:** audition the difference introduced by the complete processing chain.
- **Band Solo:** isolate the frequency region targeted by a Precision or Color filter for more focused listening.

The monitor has its own spectrum display and a single active target. Spectral Delta is reconstructed from complex frequency-domain differences using inverse FFT and overlap-add.

![Entire-chain Delta monitoring](media/global-delta.png)

## Installation

PRISM is currently a **Windows x64 development preview**. This public project page contains demonstrations and documentation; source code and installable builds are currently private.

For an authorized preview build:

1. Extract the Windows VST3 package.
2. Copy the entire `Modular Prism EQ.vst3` bundle to `C:\Program Files\Common Files\VST3\`.
3. Restart the DAW or rescan its VST3 plugins.
4. Insert **Modular Prism EQ** on an audio track, bus or master channel.

Keep the bundle's internal structure intact, including the companion `PrismSkia.dll` renderer. See the [installation and first-session guide](INSTALL.md) for Standalone setup, latency and troubleshooting.

## Under the hood

PRISM is built in modern C++ with a modular, bounded DSP graph, instance-specific processing state, a dedicated audition bus and an original instrument-style interface.

- **Audio and host integration:** [JUCE](https://github.com/juce-framework/JUCE).
- **UI hosting and rendering integration:** [Visage](https://github.com/VitalAudio/visage).
- **Custom two-dimensional graphics and materials:** [Skia](https://skia.org/).
- **Geometry:** [GLM](https://github.com/g-truc/glm).
- **Build and testing:** [CMake](https://cmake.org/), MSVC, CTest and [pluginval](https://github.com/Tracktion/pluginval).
- **Typography:** [Inter](https://rsms.me/inter/).

The spectrum and audition displays use real measured signals. Precision and Color use an independent 8192-point display analyzer. Spectral processing uses a 2048-point STFT and 256 logarithmic display points. The UI shares layout and interaction geometry across graph editing, controls and module racks.

The project reserves processing resources ahead of time, maintains stable parameter identities across engine reordering and preserves legacy preset compatibility. Local delay alignment supports both engine and whole-chain Delta audition.

## Development status

The Windows Release and Debug builds have been produced locally. The independent EQ regression suite has passed all eight tests, including DSP, latency, audition, GUI capture and geometry. A previous Release also passed pluginval strictness level 5. The videos above show actual DAW operation.

Further host-specific compatibility testing, listening evaluation and performance refinement are ongoing. The most demanding configuration at 192 kHz with very small host buffers can exceed its real-time processing budget. Larger buffers are appropriate for heavy Spectral configurations, especially in mastering workflows.

## Acknowledgements

PRISM is an independent audio software project. Thanks to the maintainers of JUCE, Visage, Skia, GLM and the wider audio developer community whose tools make projects like this possible.

<div align="center">
  <img src="media/prism-mark.png" alt="" width="30">
  <p><strong>Modular Prism EQ · Celestial Laboratory</strong></p>
</div>
