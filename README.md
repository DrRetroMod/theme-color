# Theme Color

A RepriseOS extension that recolors the stock iPod interface in any color you choose.
It changes the blue selection bar, the Now Playing progress and volume bars, the
sliding On/Off switches (such as the alarm's), the
stock accent blues and the colors that extension screens use.

Open **Settings → Theme Color**:

- **Theme Color**: On or Off. Off puts back the stock look and stops everything
  Theme Color does in the background, but remembers your color, so turning it On
  brings that color straight back. Settings shows "Off" next to Theme Color while
  it is off. While it is off, choosing a color or mixing a Custom one changes what
  On will bring back, without showing it yet.
- **Color**: Classic Blue (stock), Red, Orange, Yellow, Green, Teal, Indigo,
  Purple, Pink, Graphite or Custom.
- **Custom Color**: mix any color. Turn the wheel to choose Hue, Saturation or
  Brightness and press Select to edit it. Turn the wheel to change the value,
  then press Select or Menu to go back. Hold Select to reset the highlighted value
  to the stock blue. The preview at the top shows the selection bar and the hex
  code. Your first change switches the theme to Custom.

Your choices, the On/Off switch included, survive restarts. RepriseOS writes extension settings to disk only when
the iPod sleeps, so Theme Color also keeps its own copy, `color.bin` in its data
folder, written two seconds after your last change and read back at boot. A restart
without a sleep first (Menu + Select, a crash, a flat battery) keeps your color too.
Reset All Settings removes the copy.

Changes apply at once. Classic Blue restores the stock look. The extension works with
Dark Mode. When the chosen color is very light, white text on the selection bar
turns dark so it stays readable.

## How it works

| What | How |
|---|---|
| Selection bar | The firmware's bar drawer has a second renderer that takes its colors from RAM (`SelectionBar_RamGradient`, `SelectionBar_RamHighlight`). The stock firmware never reaches it. The extension writes the colors there and binds a word hook on `RV_SITE_SelectionBar_StyleBranch_word` that turns the stock `beq` into `b`. It then clears the cached gradient bitmap's bounds so the bar is rebuilt. |
| Bars and switches | Apple's bitmaps live in RAM, and the views draw straight from them. The extension looks up the blue art by resource ID (`NowPlaying_ProgressBar_Active_Fill`, which the progress and volume bars share, the scrub knob, the Genius slider, and the blue thumb of the option bars, the sliding On/Off switches such as the alarm's, in their white and black styles) through `ResourceBank_GetResource`. It checks each layout against the reported length, saves the stock colors, and recolors the palette or pixels in place. Blue shades follow your color, lighter or darker, and greys stay. Classic Blue restores the saved bytes exactly. |
| Accent blues | Filters on `TextView_DrawColor`, `MarqueeTextView_DrawColor` and `GraphicsContext_FillRect` replace the stock accent fill (35, 108, 197) and accent text (49, 133, 208). These are the colors RepriseOS's Dark Mode remaps. The filters run before Dark Mode's mapping. |
| Extension canvases | `api->ui_set_colors` with RepriseOS's light or dark roles, plus the accent's highlight, accent-text and bar roles. Dark Mode is read from its store record every 10 seconds while a color is applied. |
| Sleep | Filters on `RV_SITE_Sleep_Idle_call` and `RV_SITE_Sleep_Request_call` stop the extension's timer before the iPod sleeps and start it again after. The sleep mode goes in and the wake flags come back untouched. |

### Sleep and power use

The iPod sleeps, dims and refreshes exactly as stock. Theme Color runs one one-shot
timer, and only while Theme Color is on, a color other than Classic Blue is applied
and the iPod is awake:

- **Just after boot or a color change**: once a second, for up to 10 seconds, while
  something the boot was too early for is still pending (the selection bar's branch,
  the bar artwork, the canvas roles).
- **Otherwise**: every 10 seconds, it reads Dark Mode's record and nothing else.
- **While the iPod sleeps**: nothing runs. The timer is stopped before the iPod's sleep
  call and restarted after it returns.

A tick redraws the screen only when it applied something new or Dark Mode changed.
So after you switch Dark Mode, extension screens and accent text can take up to 10
seconds to follow. With Theme Color off or Classic Blue chosen there is no timer at
all, nothing is recolored and nothing is redrawn. Its hooks stay in place, but they only
pass every call straight on to the iPod. To remove even those, turn the extension off
in **Settings → Extensions**.

Unloading the extension, turning Theme Color off, or choosing Classic Blue, puts back the stock RAM words,
the branch and the canvas roles.

### Limits

- The scroll bar on the right of long lists isn't recolored. Dark Mode swaps that
  bitmap itself and checks its bytes against the stock checksum before switching on,
  so recoloring it would stop Dark Mode turning on. It is grey in stock anyway.
- Other blue icons, like the play/pause status icons and the blue rating star, stay blue.
- `ui_set_colors` allows only one holder at a time. If a full theme extension already
  holds the canvas roles, Theme Color still recolors the stock screens but leaves
  canvases to that theme.

## Build

You need the [RepriseOS RVX SDK](https://github.com/RepriseOS/repriseos/tree/main/rvx-sdk),
Python 3.11+ and the Rockbox `arm-elf-eabi-` GCC 9.5.0 toolchain:

```sh
make SDK=/path/to/repriseos/rvx-sdk PYTHON=python3.11 CROSS_COMPILE=arm-elf-eabi-
```

On macOS, build the toolchain with Rockbox's `tools/rockboxdev.sh --target=a`. It needs
Homebrew `coreutils texinfo autoconf automake make`. Then use `gmake`:

```sh
gmake SDK=~/toolchains/rvx-sdk PYTHON=python3.13 \
  CROSS_COMPILE=~/toolchains/rockbox-arm/bin/arm-elf-eabi-
```

Copy `build/theme-color.rvx` to `/Reprise/Extensions/` on the iPod, eject, restart,
then turn it on in **Settings → Extensions**.

Host tests for the color math and for saving and restoring the color:

```sh
mkdir -p build && cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
  test.c color.c presets.c -o build/test-theme-color && build/test-theme-color
cc -std=c11 -Wall -Wextra -Werror -Wno-unknown-attributes -I/path/to/rvx-sdk \
  -fsanitize=address,undefined test_save.c save.c -o build/test-save && build/test-save
```

Re-render or check the Settings icon (needs ImageMagick):

```sh
python3 assets/render.py --check
```

## Files

| File | |
|---|---|
| `main.c` | settings, the Theme Color screen, the Settings entry and the draw hooks |
| `theme.c` | applies a color: selection bar, accent filters, canvas roles, Dark Mode |
| `art.c` | recolors the blue bar artwork in place and restores it |
| `save.c` | keeps `color.bin` so the color and the On/Off switch survive a restart without a sleep |
| `editor.c` | the Custom Color canvas (module `editor`, loaded when the screen opens) |
| `color.c`, `presets.c` | integer HSB/RGB math and the preset colors |
| `test.c`, `test_save.c` | host tests |
| `assets/` | the Settings pane icon and its render script |

## License

GPL-3.0-only, like RepriseOS and its extensions. `tools/settings_icon.py` comes from
[RepriseOS/extensions](https://github.com/RepriseOS/extensions). The selection-bar
technique follows the core's documentation of the `SelectionBar_StyleBranch_word` site.
