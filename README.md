<p align="center"><img src="store/banner_720x320.png" alt="Slashimi Rush on Pebble Time 2 and Pebble Round 2"></p>

<p align="center"><b>English</b> · <a href="README.it.md">Italiano</a></p>

# Slashimi Rush

A thirty-second sushi game for **Pebble Time 2** and **Pebble Round 2**, in the style of the [Slashimi](https://github.com/Syax89/slashimi) watchface. Follow the dashed line and slice whatever lands on the counter.

<p align="center"><img src="store/emery_2.png" alt="An onigiri to cut upwards" width="200"> <img src="store/emery_4.png" alt="The Total Slash" width="200"> <img src="store/gabbro_5.png" alt="The final count on Pebble Round 2" width="228"></p>

## Install

Download `slashimi-rush.pbw` from the [latest release](https://github.com/Syax89/slashimi-rush/releases/latest) and open it on your phone with the Pebble app.

## How to play

| Cut | Button | Swipe |
|---|---|---|
| Upwards | Up | ↗ |
| Across | Select | → |
| Downwards | Down | ↘ |

- **Be quick.** A fast cut is *clean*: double points, and it charges the blade.
- **Keep the combo going.** The multiplier climbs up to ×4.
- **Leave the wasabi alone.** It has no dashed line. Cutting it costs you the combo and three seconds.
- **Total Slash.** Eight clean cuts bring a giant tuna: strike as often as you can, with buttons, swipes or by shaking your wrist.

The game speaks Italian when the watch does, otherwise English. It needs no phone app or account and collects no data.

## Build

With the [Pebble SDK](https://developer.repebble.com/sdk/):

```sh
pebble build
pebble install --emulator emery    # or gabbro
```

| Path | What it is |
|---|---|
| `src/c/main.c` | the game: rules, screens, input |
| `src/c/draw.c` | an anti-aliased polygon painter |
| `src/c/shapes.h` | digits, sushi and lettering as polygons; generated |
| `tools/bake.py` | generates the shapes and the icons |
| `store/` | texts, screenshots, icons and banner for the appstore |

Everything on screen is a polygon, because Pebble cannot tilt text.

## Releasing

1. Raise `version` in `package.json` and add a section with the same number to [`CHANGELOG.md`](CHANGELOG.md).
2. Push to `main`.

[`publish.yml`](.github/workflows/publish.yml) then creates the GitHub release. If the repository variable `PEBBLE_APP_ID` is set, it also sends the update to the Pebble appstore, live at once. Pushes that keep the version are only built.

## Licence

[PolyForm Noncommercial 1.0.0](LICENSE): use it, study it, change it and share it for any noncommercial purpose. Third-party parts keep their own licences, see [THIRD_PARTY.txt](THIRD_PARTY.txt).
