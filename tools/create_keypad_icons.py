"""Create scalable keypad icons and matching transparent raster exports."""

from pathlib import Path
from xml.sax.saxutils import escape
import math
import zipfile

from PIL import Image, ImageDraw, ImageFont


OUTPUT_DIRECTORY = Path(__file__).resolve().parents[1] / "graphics"
CANVAS_SIZE = 128
EXPORT_SIZE = 1024
SUPERSAMPLING = 3


def rectangle(left, top, right, bottom):
    return [(left, top), (right, top), (right, bottom), (left, bottom)]


def rounded_rectangle(left, top, right, bottom, upper_radius, lower_radius):
    points = []
    corners = [
        (right - upper_radius, top + upper_radius, upper_radius, -90),
        (right - lower_radius, bottom - lower_radius, lower_radius, 0),
        (left + lower_radius, bottom - lower_radius, lower_radius, 90),
        (left + upper_radius, top + upper_radius, upper_radius, 180),
    ]
    for center_horizontal, center_vertical, radius, start_angle in corners:
        for segment_index in range(25):
            angle = math.radians(start_angle + segment_index * 90 / 24)
            points.append((round(center_horizontal + radius * math.cos(angle), 4),
                           round(center_vertical + radius * math.sin(angle), 4)))
    return points


def direction_arrow(icon_name):
    if icon_name.endswith("-up"):
        return [(112, 41), (99, 61), (109, 61), (109, 103),
                (115, 103), (115, 61), (125, 61)]
    return [(112, 103), (99, 83), (109, 83), (109, 41),
            (115, 41), (115, 83), (125, 83)]


def icon_shapes(icon_name):
    # Each shape is an outer polygon followed by optional transparent holes.
    if icon_name.startswith("bunk-"):
        seat_shapes = []
        for seat_left in [6, 60]:
            seat_right = seat_left + 34
            seat_contour = [(seat_left + 7, 66), (seat_right - 7, 66)]
            for segment_index in range(25):
                angle = math.radians(-90 + segment_index * 90 / 24)
                seat_contour.append((round(seat_right - 7 + 7 * math.cos(angle), 4),
                                     round(73 + 7 * math.sin(angle), 4)))
            seat_contour.extend([(seat_right - 6, 108), (seat_left + 6, 108),
                                 (seat_left, 73)])
            for segment_index in range(25):
                angle = math.radians(180 + segment_index * 90 / 24)
                seat_contour.append((round(seat_left + 7 + 7 * math.cos(angle), 4),
                                     round(73 + 7 * math.sin(angle), 4)))
            seat_shapes.append([seat_contour])
            seat_shapes.append([rounded_rectangle(seat_left + 1.7, 108, seat_right - 1.7, 117, 2, 2)])
        if icon_name == "bunk-up":
            return [
                [rectangle(2, 29, 96, 35)],
                [rectangle(2, 25, 8, 35)],
                [rounded_rectangle(12, 25, 33, 29, 2, 1)],
            ] + seat_shapes + [[direction_arrow(icon_name)]]
        return [
            [rectangle(2, 42, 96, 58), rectangle(8, 48, 90, 52)],
            [rectangle(2, 30, 8, 58)],
            [rounded_rectangle(12, 35, 33, 42, 2, 1)],
        ] + seat_shapes + [[direction_arrow(icon_name)]]
    if icon_name == "upper-accent":
        return [
            [rectangle(15, 83, 113, 105), rectangle(21, 89, 107, 99)],
            [rectangle(61, 29, 67, 70)],
            [[(20, 42), (25, 38), (48, 68), (43, 72)]],
            [[(103, 38), (108, 42), (85, 72), (80, 68)]],
        ]
    shade_shapes = [
        [rectangle(12, 32, 94, 46), rectangle(18, 37, 88, 41)],
        [rectangle(21, 46, 85, 103), rectangle(27, 46, 79, 97)],
        [rectangle(8, 35, 12, 43)],
        [rectangle(94, 35, 98, 43)],
    ]
    if icon_name.startswith("windshield-"):
        shade_bottom = 46 if icon_name.endswith("-up") else 72
        shade_shapes = [
            # Class A panoramic glass: upright sides, broad top, minimal roof edge.
            [rounded_rectangle(2, 28, 96, 103, 14, 6),
             rounded_rectangle(8, 34, 90, 97, 8, 2)],
            [rounded_rectangle(8, 34, 90, shade_bottom, 8, 0)],
            [[(16, 84), (19, 79), (39, 90), (36, 95)]],
            [[(57, 84), (60, 79), (80, 90), (77, 95)]],
        ]
    return shade_shapes + [[direction_arrow(icon_name)]]


def svg_document(icon_name, color):
    paths = []
    for shape in icon_shapes(icon_name):
        contours = []
        for polygon in shape:
            contours.append("M " + " L ".join(
                f"{horizontal},{vertical}" for horizontal, vertical in polygon
            ) + " Z")
        paths.append(f'  <path fill="{color}" fill-rule="evenodd" d="{" ".join(contours)}"/>')
    title = escape(icon_name.replace("-", " ").title())
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" '
            'viewBox="0 0 128 128" role="img">\n'
            f'  <title>{title}</title>\n' + "\n".join(paths) + "\n</svg>\n")


def raster_icon(icon_name, color):
    pixel_size = EXPORT_SIZE * SUPERSAMPLING
    scale_factor = pixel_size / CANVAS_SIZE
    mask = Image.new("L", (pixel_size, pixel_size), 0)
    painter = ImageDraw.Draw(mask)
    for shape in icon_shapes(icon_name):
        for contour_index, polygon in enumerate(shape):
            scaled_points = [(horizontal * scale_factor, vertical * scale_factor)
                             for horizontal, vertical in polygon]
            painter.polygon(scaled_points, fill=255 if contour_index == 0 else 0)
    mask = mask.resize((EXPORT_SIZE, EXPORT_SIZE), Image.Resampling.LANCZOS)
    result = Image.new("RGBA", mask.size, color)
    result.putalpha(mask)
    return result


def main():
    OUTPUT_DIRECTORY.mkdir(parents=True, exist_ok=True)
    original_icons = ["upper-accent", "shade-up", "shade-down"]
    windshield_icons = ["windshield-shade-up", "windshield-shade-down"]
    bunk_icons = ["bunk-up", "bunk-down"]
    icon_names = original_icons + windshield_icons + bunk_icons
    for icon_name in icon_names:
        for variant, color in [("white", "#ffffff"), ("black", "#000000")]:
            stem = OUTPUT_DIRECTORY / f"{icon_name}-{variant}"
            stem.with_suffix(".svg").write_text(svg_document(icon_name, color))
            raster_icon(icon_name, color).save(stem.with_suffix(".png"))

    caption_font = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial.ttf", 24)
    for preview_name, preview_icons in [("preview", original_icons),
                                        ("windshield-preview", windshield_icons),
                                        ("bunk-preview", bunk_icons)]:
        preview = Image.new("RGB", (360 * len(preview_icons), 360), "#252525")
        painter = ImageDraw.Draw(preview)
        for icon_index, icon_name in enumerate(preview_icons):
            thumbnail = raster_icon(icon_name, "white").resize((240, 240), Image.Resampling.LANCZOS)
            preview.paste(thumbnail, (icon_index * 360 + 60, 30), thumbnail)
            caption = icon_name.removeprefix("windshield-").replace("-", " ").upper()
            painter.text((icon_index * 360 + 180, 295), caption,
                         font=caption_font, fill="white", anchor="mt")
        preview.save(OUTPUT_DIRECTORY / f"{preview_name}.png")

    with zipfile.ZipFile(OUTPUT_DIRECTORY / "keypad-icons.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for asset_path in sorted(OUTPUT_DIRECTORY.iterdir()):
            if asset_path.suffix in {".svg", ".png", ".md"}:
                archive.write(asset_path, asset_path.name)


if __name__ == "__main__":
    main()
