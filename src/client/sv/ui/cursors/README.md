# Selected SV cursors

The client embeds these approved vector assets as PNG32/40/48/64. Runtime
does not read `.scratch/`, require an SVG renderer, or depend on cursor files
in the user's profile. `images.h` is generated and included by `ui/cursor.c`.

| Shape | Approved artwork | Hotspot on canvas40 |
| --- | --- | --- |
| default | Head-only forged steel arrow | 4,3 |
| interactive | W2 amber bronze arrow | 4,3 |
| text | T1 smooth I-beam | 20,20 |
| target | Refined G3-B | 20,20 |
| grab / grabbing | Simplified P1 A with dark edge | 20,21 |
| resize-ew/ns/nwse/nesw | Refined R1, four rotations | 20,20 |
| unavailable | Crimson N1 without the extra pale arc | 4,3 |
| busy/00.svg … busy/47.svg | B3 B+S0, dark V3 track and metallic amber sector | 4,3 |

Artwork choices are recorded in `.scratch/sv-ui-c015-c016/issues/02-custom-cursor.md`.
Busy contains 48 frames of 40 ms, a 1.92 s revolution. Frame selection uses a monotonic
clock; painting faster does not speed it up. The OS/display scale determines
the native pointer size, independently of the user's UI/map zoom.

After editing SVG sources regenerate from the repository root:

```bash
python3 src/client/sv/ui/cursors/build.py
make -C src -f makefile.sv -j4 tomenet-sv
```

Generation requires `rsvg-convert`. The native client needs no generation tool.
Keep style order/hotspots in `build.py` aligned with `SvCursorKind`.

Use `sv_cursor_begin`/`end` once per full scene, register output-pixel regions
with `sv_cursor_region` (or the interactive/text/unavailable helpers). Later
regions win. A modal input owner must exclude controls beneath it. Register
`sv_cursor_wait` only for actual blocking work, not a prompt awaiting user input.
It appears after 200 ms; controls that genuinely remain enabled keep their own
pointer. `sv_cursor_select` can explicitly select a shape, including immediate
busy in the gallery. Renderer-owned native resources are created lazily and
reused; failed optional resources fall back to normal/default and never block
the client. Renderer cleanup restores the system pointer before destruction.

Current automatic consumers: endpoint forms/buttons/disabled actions, name
acceptance and connection/play/startup waits, Character controls and unavailable
DUMP, overview navigation buttons, editable server-request fields and blocking
map/quantity transitions. Input prompts and PAUSE do not trigger busy.

Target, grab/grabbing and resize are included and selectable by the cursor API,
but their gameplay consumers are not implemented yet. They are exposed in the
gallery; no target/drag/resize actions were added merely to use their artwork.
The outer OS window border remains owned by the window manager.

Preview all 12 native shapes without connecting to a server or opening a profile:

```bash
./src/tomenet-sv --cursor-preview --library "$PWD/lib"
```

Hover cards to try the native pointer, click to pin, use Left/Right to cycle,
Space/right-click to release and Esc to close. Images on the cards use the same
embedded resources. `--frames N --capture FILE.bmp` allows a bounded invisible
review through `tests/sv_test_display.py`; see `tests/README.sv.md`.
