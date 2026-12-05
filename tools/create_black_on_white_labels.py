"""Export the existing label artwork with black foreground and white background."""

from pathlib import Path
import zipfile

from PIL import Image, ImageOps


def main():
    graphics_directory = Path(__file__).resolve().parents[1] / "graphics"
    export_paths = []
    for source_path in sorted(graphics_directory.glob("label-*-white-on-black.png")):
        output_path = source_path.with_name(
            source_path.name.replace("white-on-black", "black-on-white")
        )
        with Image.open(source_path) as source_image:
            ImageOps.invert(source_image.convert("RGB")).save(output_path)
        export_paths.append(output_path)

    preview_path = graphics_directory / "labels-black-on-white-preview.png"
    with Image.open(graphics_directory / "labels-preview.png") as preview_image:
        ImageOps.invert(preview_image.convert("RGB")).save(preview_path)

    with zipfile.ZipFile(graphics_directory / "keypad-labels-black-on-white.zip",
                         "w", zipfile.ZIP_DEFLATED) as archive:
        for export_path in export_paths:
            archive.write(export_path, export_path.name)


if __name__ == "__main__":
    main()
