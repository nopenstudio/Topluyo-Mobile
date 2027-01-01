"""Apply the Android reference image layer to offscreen Vulkan captures."""
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


def place_image(frame, source, circle, geometry):
    x, y, width, height, clip_x, clip_y, clip_w, clip_h = geometry
    left, top, right, bottom = map(round, (x, y, x + width, y + height))
    width, height = right - left, bottom - top
    if width <= 0 or height <= 0:
        return
    clip = (
        max(left, round(clip_x), 0),
        max(top, round(clip_y), 0),
        min(right, round(clip_x + clip_w), frame.width),
        min(bottom, round(clip_y + clip_h), frame.height),
    )
    if clip[2] <= clip[0] or clip[3] <= clip[1]:
        return
    cover = source.stem.endswith("-cover")
    with Image.open(source) as original:
        photo = original.convert("RGBA")
        if not cover:
            side = min(photo.size)
            dx, dy = (photo.width - side) // 2, (photo.height - side) // 2
            photo = photo.crop((dx, dy, dx + side, dy + side))
    photo = photo.resize((width, height), Image.Resampling.LANCZOS)
    if not cover and source.stem != "logo":
        scale = 3
        mask = Image.new("L", (width * scale, height * scale))
        radius = width * (0.5 if circle else 0.21) * scale
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, mask.width - 1, mask.height - 1), radius, fill=255)
        alpha = ImageChops.multiply(photo.getchannel("A"), mask.resize(photo.size, Image.Resampling.LANCZOS))
        photo.putalpha(alpha)
    crop = (clip[0] - left, clip[1] - top, clip[2] - left, clip[3] - top)
    frame.alpha_composite(photo.crop(crop), dest=clip[:2])


def main():
    out, assets = map(Path, sys.argv[1:])
    sources = {f"ref:{path.stem}": path for path in assets.glob("*.png")}
    for geometry in sorted(out.glob("topluyo-*.images.tsv")):
        ppm = geometry.with_name(geometry.name.removesuffix(".images.tsv") + ".ppm")
        png = ppm.with_suffix(".png")
        with Image.open(ppm) as original:
            frame = original.convert("RGBA")
        count = 0
        for row in geometry.read_text().splitlines()[:40]:
            circle, *bounds, key = row.split("\t")
            if key in sources:
                place_image(frame, sources[key], circle == "1", tuple(map(float, bounds)))
                count += 1
        frame.convert("RGB").save(png)
        ppm.unlink()
        geometry.unlink()
        print(f"PNG_READY {png.name} bytes={png.stat().st_size} reference_images={count}")


if __name__ == "__main__":
    main()
