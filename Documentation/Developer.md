# Developer guide

## Layout
| Path | Contents |
|---|---|
| `Source/DSP` | Engine and processors. Plain C++20, **no JUCE** |
| `Source/Parameters` | The one parameter table (ID, range, default, engine field) |
| `Source/PluginProcessor` | Host integration, state, cabinet loading, A/B |
| `Source/PluginEditor`, `Source/UI` | Interface |
| `Source/Presets` | Factory presets and user preset files |
| `Tests` | DSP, plugin and installation tests |
| `Packaging`, `cmake`, `.github/workflows` | Installers, build and release |

## Real-time rules
- `Engine::process` allocates nothing, takes no locks and touches no files. `no_allocation_in_process` enforces
  the allocation part.
- The engine runs in chunks of at most 64 samples, so any host buffer size works.
- Parameters travel as atomics (JUCE) -> `EngineParams` snapshot per block -> smoothed in the engine.
- Cabinet kernels are built on the message thread and handed over with an atomic pointer; the audio thread
  never deletes them.

## Adding a parameter
1. Add a field to `EngineParams`.
2. Add one line to `ParameterSpec.h`.
3. Use it in the engine and add a control in `UI/Pages`.
Tests fail if it has no audible effect or no control. **Never rename or reuse an ID.**

## Tests
`sidb_dsp_tests [name-substring]` runs the engine tests and prints measurements.
`sidb_plugin_tests` covers layouts, latency, state, presets, IR loading, A/B and the editor, and writes
screenshots to `ui-screenshots/`. Test signals are synthetic (sines, noise, impulses, a Karplus-Strong
bass). There are **no real DI recordings** in the suite yet.
