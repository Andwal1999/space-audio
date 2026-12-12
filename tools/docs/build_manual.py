#!/usr/bin/env python3
"""Build the Polish user manual (docs/instrukcja/NN-*.md) into one self-contained HTML file.

Usage: python3 tools/docs/build_manual.py <output.html> [--version 0.2.0]
Needs: pip install markdown
Images referenced as img/<name> are embedded as data: URIs, so the file can be opened anywhere
(installer: Start menu -> "Instrukcja SPACE REVERB"). A missing image is an error.
"""
import argparse
import base64
import datetime
import html
import mimetypes
import pathlib
import re
import sys

import markdown
from markdown.extensions.toc import slugify_unicode

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "docs" / "instrukcja"

CSS = """
:root { --bg:#0f1218; --panel:#171c25; --text:#dfe5ee; --dim:#9aa6b6; --accent:#5cc8ff; --warn:#ffb454; --line:#2a3240; }
* { box-sizing: border-box; }
body { margin:0; background:var(--bg); color:var(--text); font:16px/1.6 "Segoe UI", system-ui, sans-serif; }
header { padding:32px 40px 24px; border-bottom:1px solid var(--line); background:var(--panel); }
header h1 { margin:0; font-size:28px; letter-spacing:.08em; }
header p { margin:4px 0 0; color:var(--dim); }
.wrap { display:flex; align-items:flex-start; }
nav { position:sticky; top:0; width:260px; flex:none; max-height:100vh; overflow:auto; padding:24px 20px; border-right:1px solid var(--line); font-size:14px; }
nav ul { list-style:none; margin:0; padding-left:0; } nav ul ul { padding-left:14px; }
nav a { color:var(--dim); text-decoration:none; display:block; padding:2px 0; } nav a:hover { color:var(--accent); }
main { flex:1; min-width:0; max-width:980px; padding:16px 48px 80px; }
main h1 { margin-top:56px; padding-top:16px; border-top:1px solid var(--line); font-size:26px; }
main h1:first-child { margin-top:16px; border-top:none; }
h2 { margin-top:36px; font-size:20px; color:var(--accent); }
a { color:var(--accent); }
code { background:#202734; padding:1px 5px; border-radius:4px; font-size:.92em; }
table { border-collapse:collapse; width:100%; margin:16px 0; font-size:14.5px; }
th, td { border:1px solid var(--line); padding:7px 10px; text-align:left; vertical-align:top; }
th { background:#1d2430; }
img { max-width:100%; border:1px solid var(--line); border-radius:6px; margin:12px 0; }
blockquote { margin:16px 0; padding:10px 16px; border-left:4px solid var(--warn); background:#231d12; color:#f1dcc0; }
@media print { @page { size:A4; margin:16mm 14mm; }
  nav { display:none; } body { background:#fff; color:#000; font-size:11pt; } main { max-width:none; padding:0; }
  header { background:#fff; border:none; padding:0 0 12px; } header p { color:#444; }
  main h1 { break-before:page; border-top:none; margin-top:0; } main h1:first-child { break-before:auto; }
  h1, h2 { break-after:avoid; } img, tr, blockquote { break-inside:avoid; }
  th { background:#eee; } th, td { border-color:#999; } code { background:#eee; } a { color:#000; }
  blockquote { background:#fff6e5; color:#000; } h2 { color:#000; } img { border-color:#999; } }
@media (max-width: 900px) { nav { display:none; } main { padding:16px; } }
"""


def embed_images(text: str, base: pathlib.Path) -> str:
    def repl(m: re.Match) -> str:
        src = m.group(2)
        if src.startswith(("data:", "http:", "https:")):
            return m.group(0)
        path = (base / src).resolve()
        if not path.is_file():
            sys.exit(f"build_manual: missing image {src} (looked for {path})")
        mime = mimetypes.guess_type(path.name)[0] or "application/octet-stream"
        data = base64.b64encode(path.read_bytes()).decode("ascii")
        return f'{m.group(1)}"data:{mime};base64,{data}"'
    return re.sub(r'(<img[^>]*?src=)"([^"]+)"', repl, text)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("output")
    ap.add_argument("--version", default="")
    args = ap.parse_args()

    chapters = sorted(p for p in SRC.glob("[0-9][0-9]-*.md"))
    if not chapters:
        sys.exit("build_manual: no chapters found")
    source = "\n\n".join(p.read_text(encoding="utf-8") for p in chapters)

    md = markdown.Markdown(extensions=["tables", "toc", "sane_lists"],
                           extension_configs={"toc": {"slugify": slugify_unicode, "toc_depth": "1-2"}})
    body = embed_images(md.convert(source), SRC)
    version = f"wersja {html.escape(args.version)} · " if args.version else ""
    today = datetime.date.today().isoformat()
    page = f"""<!DOCTYPE html>
<html lang="pl"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>SPACE REVERB – instrukcja użytkownika</title><style>{CSS}</style></head>
<body><header><h1>SPACE REVERB</h1><p>Instrukcja użytkownika · {version}{today}</p></header>
<div class="wrap"><nav><b>Spis treści</b>{md.toc}</nav><main>{body}</main></div></body></html>
"""
    out = pathlib.Path(args.output)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page, encoding="utf-8")
    print(f"build_manual: {len(chapters)} chapters -> {out} ({out.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
