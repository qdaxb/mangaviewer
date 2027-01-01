#!/usr/bin/env python3
"""
Image Scraper for MangaViewer
-----------------------------
Scrapes all images from a given website URL and downloads them into a local
folder that can be opened directly in the MangaViewer desktop app.

Usage:
    python3 tools/scraper.py <URL> [--output ./scraped_images] [--delay 0.5] [--limit 0]

Examples:
    python3 tools/scraper.py https://example.com/chapter-1
    python3 tools/scraper.py https://example.com/manga --output ./my_manga --limit 50
"""

import os
import sys
import argparse
import time
import re
from urllib.parse import urljoin, urlparse, unquote
from concurrent.futures import ThreadPoolExecutor, as_completed

import requests
from bs4 import BeautifulSoup

# Common image extensions
IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".gif", ".webp", ".bmp", ".avif"}

# Default user agent so sites don't block a bare python-requests request
HEADERS = {
    "User-Agent": (
        "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
        "(KHTML, like Gecko) Chrome/120.0 Safari/537.36"
    ),
    "Accept": "image/avif,image/webp,image/*,*/*;q=0.8",
    "Accept-Language": "en-US,en;q=0.9",
}


def is_image_url(url):
    """Return True if the URL points to an image file by extension."""
    path = urlparse(url).path
    ext = os.path.splitext(path)[1].lower()
    return ext in IMAGE_EXTENSIONS


def sanitize_filename(url, index):
    """Create a safe, sortable filename from an image URL."""
    path = urlparse(url).path
    base = os.path.basename(unquote(path))
    if not base or not is_image_url(base):
        base = f"image_{index:04d}.jpg"
    # Strip query strings / fragments
    base = base.split("?")[0].split("#")[0]
    # Remove unsafe characters
    base = re.sub(r"[^A-Za-z0-9._-]", "_", base)
    # Prefix with zero-padded index so files stay in scrape order
    name, ext = os.path.splitext(base)
    return f"{index:04d}_{name}{ext}"


def discover_images(session, url):
    """Fetch a page and return a list of absolute image URLs found on it."""
    print(f"[*] Fetching {url}")
    try:
        resp = session.get(url, headers=HEADERS, timeout=30)
        resp.raise_for_status()
    except Exception as exc:
        print(f"[!] Failed to fetch {url}: {exc}")
        return []

    html = resp.text
    soup = BeautifulSoup(html, "html.parser")

    found = []

    # 1) Standard <img src> and <img data-src> (lazy loading)
    for img in soup.find_all("img"):
        for attr in ("src", "data-src", "data-lazy-src", "data-original", "srcset"):
            val = img.get(attr)
            if not val:
                continue
            # srcset can contain multiple URLs with descriptors
            if attr == "srcset":
                for part in val.split(","):
                    part = part.strip()
                    if not part:
                        continue
                    candidate = part.split()[0]
                    abs_url = urljoin(url, candidate)
                    if is_image_url(abs_url):
                        found.append(abs_url)
            else:
                abs_url = urljoin(url, val)
                if is_image_url(abs_url):
                    found.append(abs_url)

    # 2) <link rel="preload" as="image"> and <source srcset>
    for tag in soup.find_all(["link", "source"]):
        val = tag.get("srcset") or tag.get("href")
        if not val:
            continue
        abs_url = urljoin(url, val)
        if is_image_url(abs_url):
            found.append(abs_url)

    # Deduplicate while preserving order
    seen = set()
    unique = []
    for u in found:
        if u not in seen:
            seen.add(u)
            unique.append(u)

    print(f"[*] Discovered {len(unique)} image(s) on {url}")
    return unique


def download_image(session, url, output_dir, index):
    """Download a single image to output_dir. Returns (index, success, path_or_error)."""
    try:
        resp = session.get(url, headers=HEADERS, timeout=60)
        resp.raise_for_status()
        content_type = resp.headers.get("Content-Type", "")
        if "image" not in content_type and not is_image_url(url):
            # Skip non-image responses even if URL looks like an image
            return (index, False, f"not an image ({content_type})")
        filename = sanitize_filename(url, index)
        out_path = os.path.join(output_dir, filename)
        with open(out_path, "wb") as f:
            f.write(resp.content)
        return (index, True, out_path)
    except Exception as exc:
        return (index, False, str(exc))


def scrape(url, output_dir, delay=0.5, limit=0, workers=4):
    """Scrape images from `url` and save them into `output_dir`."""
    os.makedirs(output_dir, exist_ok=True)

    session = requests.Session()
    session.headers.update(HEADERS)

    image_urls = discover_images(session, url)

    if limit and limit > 0:
        image_urls = image_urls[:limit]
        print(f"[*] Limited to first {limit} image(s)")

    if not image_urls:
        print("[!] No images found. Nothing to download.")
        return 0

    downloaded = 0
    failed = 0

    with ThreadPoolExecutor(max_workers=workers) as executor:
        futures = {
            executor.submit(download_image, session, u, output_dir, i): i
            for i, u in enumerate(image_urls, start=1)
        }
        for future in as_completed(futures):
            index, ok, info = future.result()
            if ok:
                downloaded += 1
                print(f"  [OK] {index}/{len(image_urls)} {os.path.basename(info)}")
            else:
                failed += 1
                print(f"  [FAIL] {index}/{len(image_urls)} {info}")
            if delay > 0:
                time.sleep(delay)

    print(f"\n[+] Done. Downloaded {downloaded}, failed {failed}. Saved to: {output_dir}")
    return downloaded


def main():
    parser = argparse.ArgumentParser(
        description="Scrape images from a website for MangaViewer."
    )
    parser.add_argument("url", help="Website URL to scrape images from")
    parser.add_argument(
        "--output",
        default="./scraped_images",
        help="Output folder for downloaded images (default: ./scraped_images)",
    )
    parser.add_argument(
        "--delay",
        type=float,
        default=0.5,
        help="Delay in seconds between downloads (default: 0.5)",
    )
    parser.add_argument(
        "--limit",
        type=int,
        default=0,
        help="Maximum number of images to download (0 = unlimited, default: 0)",
    )
    parser.add_argument(
        "--workers",
        type=int,
        default=4,
        help="Number of parallel download threads (default: 4)",
    )
    args = parser.parse_args()

    scrape(args.url, args.output, delay=args.delay, limit=args.limit, workers=args.workers)


if __name__ == "__main__":
    main()
