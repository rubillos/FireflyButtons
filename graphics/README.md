# Keypad icons

## Panel photographs and mockups

`kitchen-keypad-original.png` and `sofa-keypad-original.png` are PNG exports of the
user's original IMG_1145.HEIC and IMG_1144.HEIC photographs, respectively, scaled
to a 1450-pixel longest edge. The corresponding `*-keypad-latest-mockup.png`
files show proposed label updates, not installed replacement labels. The root
[README](../README.md) presents the original photos beside these mockups and
explains how to customize the project for another RV.

## Text and icon labels

Black-on-white PNG counterparts are `label-*-black-on-white.png`. They preserve
the original dimensions and spacing with a white border. Download the five PNGs
together in `keypad-labels-black-on-white.zip`; see `labels-black-on-white-preview.png`.
Regenerate after the originals with `tools/create_black_on_white_labels.py`.

`label-*-white-on-black.svg` and matching PNGs combine two-line Nunito SemiBold
labels with the current windshield shade, cab bunk, and upper accent icons.
Each has an opaque black background and white artwork. SVG lettering is outlined
so no installed font is required. SVG and PNG canvases are cropped individually
to the artwork with a small 10-unit black border; PNGs use 5 pixels per unit.
Dimensions are not measured physical button dimensions. `labels-preview.png`
shows all five; `keypad-labels.zip` bundles them.
The icons sit close beneath the text, with a 19–20 unit visible gap to match
the compact spacing of the existing keypad graphics.
Regenerate using `tools/create_keypad_labels.py` with the same Python interpreter as the icons.
Font source files and SIL Open Font License are in `fonts`.
Bunk labels use 35-unit lettering versus 29 units for the other labels so the
shorter BUNK word better matches SHADE visually; both lines are enlarged.

`bunk-up` and `bunk-down` depict the drop-down cab bunk above the driver and
passenger seats. UP shows the two seatbacks beneath a raised horizontal line
with a small flattened pillow and short headboard at its left end, both reaching
the same height above the bunk;
DOWN shows a single bed with pillow above the same seatbacks. Seats are solid
silhouettes with full-width rounded tops, no protruding headrests, and sides
tapering inward toward narrower bottoms (6 units per side). A solid lower cushion
at each seat bottom is 30.6 units wide (90% of the 34-unit seatback top width),
centered beneath the backrest. Direction arrows beside the seats match the
shade labels. See `bunk-preview.png`.

Three icons redrawn as vector geometry from the approved sofa keypad mockup:
upper accent (light strip and three upward rays), shade up, and shade down.
The two shade icons share the same roller-shade drawing and differ only in arrow direction.

Alternative `windshield-shade-up` and `windshield-shade-down` icons depict a broad
Class A front windshield with upright sides and a narrow roof edge, a partially lowered shade, two small wipers, and a direction
arrow. See `windshield-preview.png`. Original roller-shade icons remain available.
The windshield has rounded upper corners. Its shade bottom edge is higher in
the UP icon and lower in the DOWN icon, reinforcing the direction arrows.

- SVG: editable, filled vector paths; no fonts, linked images, or background.
- PNG: 1024 × 1024 pixels, antialiased, transparent background.
- White versions suit the dark keypad. Black versions suit editing and cutting workflows.
- All files share a 128 × 128 coordinate system and a nominal 6-unit line thickness.
- Dimensions are a design canvas, not measured physical dimensions. Scale uniformly and
  compare a paper proof with the actual keypad before printing or cutting.
- Preview captions are explanatory and are not a specimen of the recommended font.

Recommended label font: Nunito SemiBold (weight 600), uppercase, centered on two lines:
UPPER / ACCENT, SHADE / UP, SHADE / DOWN. Use normal tracking initially and match the
actual printed letter height of nearby labels. Nunito is a visual approximation;
the manufacturer font has not been identified. Font source:
https://fonts.google.com/specimen/Nunito

Convert final label text to outlines when sending artwork to a print/cutting service.
For a quick Mac alternative, try Arial Rounded MT Bold, which is heavier.

Regenerate with:
`/Library/Frameworks/Python.framework/Versions/3.11/bin/python3 tools/create_keypad_icons.py`
