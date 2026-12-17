#!/usr/bin/env python3
"""Turn preview.exe output (raw RGB565 frames) into README images.

  python frames.py <work_dir> <out_dir>

Reads frames-<lang>.raw / stills-<lang>.txt for en and zh, writes <still>.png,
demo.gif, demo-zh.gif and hero.png.  Needs: pip install pillow numpy
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H = 480, 854
STEP_MS = 50
FRAME_BYTES = W * H * 2


def load(raw: Path, index: int) -> Image.Image:
    with raw.open("rb") as f:
        f.seek(index * FRAME_BYTES)
        buf = f.read(FRAME_BYTES)
    px = np.frombuffer(buf, dtype="<u2").reshape(H, W)
    r = ((px >> 11) & 0x1F).astype(np.uint16) * 255 // 31
    g = ((px >> 5) & 0x3F).astype(np.uint16) * 255 // 63
    b = (px & 0x1F).astype(np.uint16) * 255 // 31
    return Image.fromarray(np.dstack([r, g, b]).astype(np.uint8), "RGB")


def device(img: Image.Image, scale: float) -> Image.Image:
    """Put a screen inside a slim dark bezel with a soft shadow."""
    sw, sh = int(W * scale), int(H * scale)
    screen = img.resize((sw, sh), Image.LANCZOS)
    pad = int(16 * scale)
    bw, bh = sw + 2 * pad, sh + 2 * pad
    margin = int(40 * scale)
    out = Image.new("RGBA", (bw + 2 * margin, bh + 2 * margin), (0, 0, 0, 0))
    shadow = Image.new("RGBA", out.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        [margin, margin + int(14 * scale), margin + bw, margin + bh + int(14 * scale)],
        radius=int(40 * scale), fill=(0, 0, 0, 190))
    out = Image.alpha_composite(out, shadow.filter(ImageFilter.GaussianBlur(int(24 * scale))))
    d = ImageDraw.Draw(out)
    d.rounded_rectangle([margin, margin, margin + bw, margin + bh], radius=int(40 * scale),
                        fill=(24, 26, 31, 255), outline=(62, 66, 76, 255), width=max(2, int(3 * scale)))
    mask = Image.new("L", (sw, sh), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, sw - 1, sh - 1], radius=int(24 * scale), fill=255)
    out.paste(screen, (margin + pad, margin + pad), mask)
    return out


def hero(frames: list, out: Path):
    scale = 0.62
    devs = [device(f, scale) for f in frames]
    dw, dh = devs[0].size
    gap = -30
    width = len(devs) * dw + (len(devs) - 1) * gap + 80
    height = dh + 60
    top, bottom = np.array([18, 22, 32]), np.array([10, 12, 17])
    grad = np.linspace(0, 1, height)[:, None] * (bottom - top) + top
    bg = Image.fromarray(np.repeat(grad[:, None, :], width, axis=1).astype(np.uint8), "RGB").convert("RGBA")
    glow = Image.new("RGBA", bg.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([width // 2 - 460, height // 2 - 280, width // 2 + 460, height // 2 + 280], fill=(79, 140, 255, 70))
    gd.ellipse([width // 2 - 200, height // 2 - 120, width // 2 + 380, height // 2 + 260], fill=(255, 193, 69, 30))
    bg = Image.alpha_composite(bg, glow.filter(ImageFilter.GaussianBlur(120)))
    x = 40
    for i, dev in enumerate(devs):
        y = 30 if i == len(devs) // 2 else 50
        bg.alpha_composite(dev, (x, y))
        x += dw + gap
    bg.convert("RGB").save(out, optimize=True)


def gif(raw: Path, out: Path, start=0, scale=0.6, every=2):
    count = raw.stat().st_size // FRAME_BYTES
    size = (int(W * scale), int(H * scale))
    frames = [load(raw, i).resize(size, Image.LANCZOS) for i in range(start, count, every)]
    # One shared palette (from a busy dashboard frame) keeps colours stable and the file small.
    pal = frames[int(len(frames) * 0.45)].quantize(colors=160, method=Image.MEDIANCUT)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    durations = [STEP_MS * every] * len(q)
    durations[-1] = 1800  # linger on the last frame before looping
    q[0].save(out, save_all=True, append_images=q[1:], duration=durations, loop=0, optimize=True, disposal=1)


def main():
    work, out_dir = Path(sys.argv[1]), Path(sys.argv[2])
    out_dir.mkdir(parents=True, exist_ok=True)
    stills = {}
    for lang in ("en", "zh"):
        raw = work / f"frames-{lang}.raw"
        for line in (work / f"stills-{lang}.txt").read_text().split("\n"):
            if line.strip():
                idx, name = line.split()
                stills[name] = load(raw, int(idx))
                stills[name].save(out_dir / f"{name}.png", optimize=True)
    hero([stills["climate"], stills["dashboard"], stills["dashboard-zh"]], out_dir / "hero.png")
    gif(work / "frames-en.raw", out_dir / "demo.gif")
    gif(work / "frames-zh.raw", out_dir / "demo-zh.gif", start=90)  # skip the setup part
    for p in sorted(out_dir.iterdir()):
        print(f"{p.name:22s} {p.stat().st_size // 1024:6d} KB")


if __name__ == "__main__":
    main()
