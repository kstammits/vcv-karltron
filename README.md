# Karltron VCV Rack Plugin

Karltron Eurorack modules ported to a [VCV Rack 2](https://vcvrack.com/Rack) plugin.
Hardware originals, build guides and BOMs live at [karltron.com](https://karltron.com)
(module pages, e.g. [karltron.com/spvcf/](https://karltron.com/spvcf/)); the plugin's
`pluginUrl` points there too so Rack's plugin browser shows the site.

Authored by Karl and Qwen4. Licensed GPL-3.0-or-later
(see [`LICENSE.txt`](LICENSE.txt)).

## Modules (17)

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

## Build and install

Building needs the VCV Rack plugin SDK at `RACK_DIR` (Makefile default
`../sdk`) plus clang and make (Xcode CLT on macOS). This workspace keeps
the SDK (2.6.6) one level up; a fresh clone must point `RACK_DIR` at its
own SDK.

```sh
make dist        # builds plugin.dylib + tarball in dist/
```

`make install` only copies the tarball; to actually install it:

```sh
rm -rf "$HOME/Library/Application Support/Rack2/plugins-mac-arm64/karltron"
make install
cd "$HOME/Library/Application Support/Rack2/plugins-mac-arm64"
tar --zstd -xf karltron-2.1.35-mac-arm64.vcvplugin
```

After editing any header: `touch src/*.cpp` before rebuilding.
Smoke test: `Rack -t 1` (append `END` to `~/Library/Application Support/Rack2/log.txt` first or it hangs; it only writes new PNGs, so `rm` the target screenshot to recapture).

## Panel conventions

- House print: `#111` title, `#333` labels on `#f2f0ea`; labels size 2.8, jack labels +6.8 below the jack.
- Mount holes: run `python3 panels/make-holes.py` (default col `[7.74]`), then `sh panels/make-res.sh` to bake `res/`.
- Knobs: 16 mm KarlKnobs (KCOL_BLUE), centralized in `src/knob.hpp`; on 6HP panels they stagger diagonally saws-style.
- Slide switches: up = first option (default), down = second.
- Panel truth: hardware photos / KiCad boards / karltron.com module pages win over renders when they disagree.

## Repo notes

- `plugin.json` needs a module entry or Rack refuses the whole plugin; the Makefile globs `src/*.cpp`.
- Plugin version is 2.1.35 (2.x tracks Rack 2, per Karl); bump the patch digit during development (2.1.36, ...).
- Build artifacts (`build/`, `dist/`, `plugin.dylib`) are gitignored.
