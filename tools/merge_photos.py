#!/usr/bin/env python3
"""
Photo Merger for MangaViewer
----------------------------
Merges two photos side-by-side (or stacked) with a user-controlled gap/space
between them, and saves the result as a new image.

Usage:
    python3 tools/merge_photos.py <image1> <image2> [--output merged.png] [--mode side-by-side|stacked] [--gap 20] [--bg white]

Examples:
    python3 tools/merge_photos.py photo1.jpg photo2.jpg --output merged.jpg --gap 30
    python3 tools/merge_photos.py a.png b.png --mode stacked --gap 10 --bg black
"""

import argparse
import os
import sys
from PIL import Image, ImageOps, ImageColor


def load_image(path):
    """Load an image, converting to RGB for consistent merging."""
    if not os.path.isfile(path):
        print(f"[!] File not found: {path}")
        sys.exit(1)
    try:
        img = Image.open(path)
        img = ImageOps.exif_transpose(img)  # honor EXIF orientation
        return img.convert("RGB")
    except Exception as exc:
        print(f"[!] Failed to load {path}: {exc}")
        sys.exit(1)


def parse_color(name):
    """Parse a color name or hex string into an RGB tuple."""
    try:
        return ImageColor.getrgb(name)
    except Exception:
        print(f"[!] Invalid color: {name}")
        sys.exit(1)


def merge_side_by_side(img1, img2, gap, bg_color):
    """Place two images side-by-side with `gap` pixels between them."""
    # Scale both to the same height (the taller one's height)
    target_height = max(img1.height, img2.height)
    w1 = int(img1.width * target_height / img1.height)
    w2 = int(img2.width * target_height / img2.height)
    i1 = img1.resize((w1, target_height), Image.LANCZOS)
    i2 = img2.resize((w2, target_height), Image.LANCZOS)

    total_width = w1 + gap + w2
    canvas = Image.new("RGB", (total_width, target_height), bg_color)
    canvas.paste(i1, (0, 0))
    canvas.paste(i2, (w1 + gap, 0))
    return canvas


def merge_stacked(img1, img2, gap, bg_color):
    """Stack two images vertically with `gap` pixels between them."""
    # Scale both to the same width (the wider one's width)
    target_width = max(img1.width, img2.width)
    h1 = int(img1.height * target_width / img1.width)
    h2 = int(img2.height * target_width / img2.width)
    i1 = img1.resize((target_width, h1), Image.LANCZOS)
    i2 = img2.resize((target_width, h2), Image.LANCZOS)

    total_height = h1 + gap + h2
    canvas = Image.new("RGB", (target_width, total_height), bg_color)
    canvas.paste(i1, (0, 0))
    canvas.paste(i2, (0, h1 + gap))
    return canvas


def merge_images(path1, path2, output, mode, gap, bg):
    img1 = load_image(path1)
    img2 = load_image(path2)

    bg_color = parse_color(bg)

    if mode == "side-by-side":
        result = merge_side_by_side(img1, img2, gap, bg_color)
    elif mode == "stacked":
        result = merge_stacked(img1, img2, gap, bg_color)
    else:
        print(f"[!] Unknown mode: {mode}")
        sys.exit(1)

    # Determine output format from extension
    ext = os.path.splitext(output)[1].lower()
    save_kwargs = {}
    if ext in (".jpg", ".jpeg"):
        save_kwargs["quality"] = 95
        save_kwargs["optimize"] = True

    os.makedirs(os.path.dirname(os.path.abspath(output)) or ".", exist_ok=True)
    result.save(output, **save_kwargs)
    print(f"[+] Merged image saved to: {output}  ({result.width}x{result.height})")


def main():
    parser = argparse.ArgumentParser(
        description="Merge two photos with a controllable gap between them."
    )
    parser.add_argument("image1", help="Path to the first image")
    parser.add_argument("image2", help="Path to the second image")
    parser.add_argument(
        "--output",
        default="merged.png",
        help="Output path for the merged image (default: merged.png)",
    )
    parser.add_argument(
        "--mode",
        choices=["side-by-side", "stacked"],
        default="side-by-side",
        help="Merge layout (default: side-by-side)",
    )
    parser.add_argument(
        "--gap",
        type=int,
        default=20,
        help="Space in pixels between the two images (default: 20)",
    )
    parser.add_argument(
        "--bg",
        default="white",
        help="Background color name or hex (default: white)",
    )
    args = parser.parse_args()

    if args.gap < 0:
        print("[!] Gap must be >= 0")
        sys.exit(1)

    merge_images(args.image1, args.image2, args.output, args.mode, args.gap, args.bg)


if __name__ == "__main__":
    main()
