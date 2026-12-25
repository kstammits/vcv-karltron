# Karltron for VCV Rack

Karltron Eurorack modules as a [VCV Rack 2](https://vcvrack.com/Rack) plugin —
18 modules ported from the hardware. The hardware originals, build guides and
BOMs live at [karltron.com](https://karltron.com).

## Install

1. Download the plugin package for your platform from
   [`dist/`](dist/) — the filename includes the version, e.g.
   `karltron-2.1.44-mac-arm64.vcvplugin`.
2. In VCV Rack, choose **Library → Install Plugin from File…** and pick the
   downloaded file.
3. Restart Rack when prompted. The karltron modules appear in the browser.

Alternatively, drop the `.vcvplugin` file into Rack's user plugins folder
(**Help → Open user folder**) and restart Rack — it unpacks the file on
launch. Leave the file intact; Rack extracts it itself.

The package is platform-specific. The only build today is macOS (Apple
Silicon); Windows and Linux packages are not published yet.

## Modules (18)

| Module | Type | | Module | Type |
|---|---|---|---|---|
| Mult | utility | | uVCO | VCO |
| AD/AR | envelope | | Mixer | utility |
| Dual Delay | effect | | TM2 | sequencer |
| Saws | VCO | | spVCF | filter |
| Perk | percussion | | XORBell | logic VCO |
| Shady | dual VCO | | Crimps | dual LFO |
| VCA | dual VCA | | CMP | comparator |
| Noise | noise | | Clock | clock |
| Tube | waveshaper | | DCCF | cv offset |

## Build from source

Requires the [VCV Rack plugin SDK](https://vcvrack.com/manual/PluginDevelopmentTutorial)
(2.6.6) and a C/C++ toolchain — Xcode command line tools on macOS. Point
`RACK_DIR` at the SDK (this workspace keeps it one level up at `../sdk`).

```sh
bash build.sh    # builds, packages dist/karltron-<version>-<platform>.vcvplugin,
                 # and copies it into your local Rack plugins folder
```

`make dist` builds the package only. Restart Rack after installing to load
the new build.

## License

GPL-3.0-or-later — see [LICENSE.txt](LICENSE.txt). Author: Karl Stamm.

The code and documentation were developed with LLM assistance (Qwen4);
copyright is held by Karl Stamm.
