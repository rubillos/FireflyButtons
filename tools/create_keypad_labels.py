"""Render five white-on-black button labels using outlined Nunito SemiBold."""

from pathlib import Path
from xml.etree import ElementTree
import zipfile

from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools.pens.svgPathPen import SVGPathPen
from PIL import Image, ImageDraw, ImageFont

from create_keypad_icons import OUTPUT_DIRECTORY, raster_icon, svg_document


def main():
    font_directory = OUTPUT_DIRECTORY / "fonts"
    static_font_path = font_directory / "Nunito-SemiBold.ttf"
    font = instantiateVariableFont(TTFont(font_directory / "Nunito-variable.ttf"),
                                   {"wght": 600}, inplace=False)
    font.save(static_font_path)
    glyph_set = font.getGlyphSet()
    character_map = font.getBestCmap()
    raster_scale = 5
    labels = [
        ("shade-up", "windshield-shade-up", ("SHADE", "UP")),
        ("shade-down", "windshield-shade-down", ("SHADE", "DOWN")),
        ("bunk-up", "bunk-up", ("BUNK", "UP")),
        ("bunk-down", "bunk-down", ("BUNK", "DOWN")),
        ("upper-accent", "upper-accent", ("UPPER", "ACCENT")),
    ]
    preview_tiles = []
    export_paths = []
    for label_index, (label_name, icon_name, lines) in enumerate(labels):
        # Give the shorter BUNK word a similar visual width to SHADE.
        font_size = 35 if label_name.startswith("bunk-") else 29
        font_scale = font_size / font["head"].unitsPerEm
        raster_font = ImageFont.truetype(str(static_font_path), font_size * raster_scale)
        # Grow upward to preserve the compact gap above the icon.
        text_baselines = [81 - round(34 * font_size / 29), 81]
        artwork = Image.new("RGB", (1000, 1200), "black")
        painter = ImageDraw.Draw(artwork)
        text_paths = []
        for line_text, baseline in zip(lines, text_baselines):
            glyph_names = [character_map[ord(character)] for character in line_text]
            text_width = sum(font["hmtx"][glyph_name][0] for glyph_name in glyph_names) * font_scale
            cursor = (200 - text_width) / 2
            for character, glyph_name in zip(line_text, glyph_names):
                pen = SVGPathPen(glyph_set)
                glyph_set[glyph_name].draw(pen)
                text_paths.append(f'<path fill="#fff" transform="translate({cursor} {baseline}) '
                                  f'scale({font_scale} {-font_scale})" d="{pen.getCommands()}"/>')
                painter.text((cursor * raster_scale, baseline * raster_scale), character,
                             font=raster_font, fill="white", anchor="ls")
                cursor += font["hmtx"][glyph_name][0] * font_scale
        icon_root = ElementTree.fromstring(svg_document(icon_name, "#ffffff"))
        icon_paths = "\n".join(ElementTree.tostring(element, encoding="unicode").strip()
                               for element in icon_root if element.tag.endswith("path"))
        document = ('<svg xmlns="http://www.w3.org/2000/svg" width="200" height="240" '
                    'viewBox="0 0 200 240">\n'
                    f'<title>{" ".join(lines)}</title>\n'
                    '<rect width="200" height="240" fill="#000"/>\n'
                    + "\n".join(text_paths)
                    + f'\n<g transform="translate(36 72)">{icon_paths}</g>\n</svg>\n')
        icon_image = raster_icon(icon_name, "white").resize((640, 640), Image.Resampling.LANCZOS)
        artwork.paste(icon_image, (180, 360), icon_image)
        content_left, content_top, content_right, content_bottom = artwork.getbbox()
        padding = 10 * raster_scale
        crop_bounds = (content_left - padding, content_top - padding,
                       content_right + padding, content_bottom + padding)
        artwork = artwork.crop(crop_bounds)
        view_left, view_top, view_right, view_bottom = [value / raster_scale for value in crop_bounds]
        view_width = view_right - view_left
        view_height = view_bottom - view_top
        document = document.replace(
            'width="200" height="240" viewBox="0 0 200 240"',
            f'width="{view_width}" height="{view_height}" '
            f'viewBox="{view_left} {view_top} {view_width} {view_height}"',
            1,
        )
        stem = OUTPUT_DIRECTORY / f"label-{label_name}-white-on-black"
        vector_path = stem.with_suffix(".svg")
        raster_path = stem.with_suffix(".png")
        vector_path.write_text(document)
        ElementTree.parse(vector_path)
        artwork.save(raster_path)
        preview_tiles.append(artwork.resize((round(view_width), round(view_height)),
                                            Image.Resampling.LANCZOS))
        export_paths.extend([vector_path, raster_path])
    preview = Image.new("RGB", (sum(tile.width for tile in preview_tiles) + 12 * 4,
                                max(tile.height for tile in preview_tiles)), "black")
    preview_left = 0
    for tile in preview_tiles:
        preview.paste(tile, (preview_left, 0))
        preview_left += tile.width + 12
    preview_path = OUTPUT_DIRECTORY / "labels-preview.png"
    preview.save(preview_path)
    with zipfile.ZipFile(OUTPUT_DIRECTORY / "keypad-labels.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for asset_path in export_paths + [preview_path, OUTPUT_DIRECTORY / "README.md"]:
            archive.write(asset_path, asset_path.name)


if __name__ == "__main__":
    main()
