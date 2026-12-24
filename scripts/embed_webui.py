#!/usr/bin/env python3
"""Packs WebUI/dist into EmbeddedUiResources.gen.cpp for ABDPluginManager."""
import mimetypes
import os
import sys

MIME_MAP = {
    ".html": "text/html; charset=utf-8",
    ".js": "application/javascript; charset=utf-8",
    ".mjs": "application/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".svg": "image/svg+xml",
    ".png": "image/png",
    ".webp": "image/webp",
}


def mime_for(path: str) -> str:
    ext = os.path.splitext(path)[1].lower()
    if ext in MIME_MAP:
        return MIME_MAP[ext]
    guessed, _ = mimetypes.guess_type(path)
    return guessed or "application/octet-stream"


def main() -> int:
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <dist_dir> <out_cpp>", file=sys.stderr)
        return 1
    dist_dir = os.path.abspath(sys.argv[1])
    out_cpp = os.path.abspath(sys.argv[2])
    entries = []
    if os.path.isdir(dist_dir):
        for root, _, names in os.walk(dist_dir):
            for name in sorted(names):
                full = os.path.join(root, name)
                rel = os.path.relpath(full, dist_dir).replace("\\", "/")
                entries.append((f"/{rel}", full, mime_for(full)))
    entries.sort(key=lambda x: x[0])

    os.makedirs(os.path.dirname(out_cpp), exist_ok=True)
    with open(out_cpp, "w", encoding="utf-8") as out:
        out.write('#include "EmbeddedResources.h"\n\nnamespace abd::pm {\nnamespace {\n')
        for idx, (url_path, full, _) in enumerate(entries):
            with open(full, "rb") as rf:
                data = rf.read()
            out.write(f"// {url_path} ({len(data)} bytes)\n")
            if not data:
                out.write(f"const std::uint8_t kData_{idx}[] = {{ 0 }};\n")
            else:
                out.write(f"const std::uint8_t kData_{idx}[] = {{\n")
                for off in range(0, len(data), 24):
                    out.write("  " + ",".join(f"0x{b:02x}" for b in data[off : off + 24]) + ",\n")
                out.write("};\n")
        out.write("const EmbeddedResource kResources[] = {\n")
        for idx, (url_path, full, mime) in enumerate(entries):
            sz = os.path.getsize(full)
            ptr = f"kData_{idx}" if sz > 0 else "nullptr"
            out.write(f'  {{ "{url_path}", {ptr}, {sz}u, "{mime}" }},\n')
        out.write("};\n} // namespace\n\n")
        out.write("std::span<const EmbeddedResource> getEmbeddedUiResources() {\n")
        out.write("  return kResources;\n" if entries else "  return {};\n")
        out.write("}\n} // namespace abd::pm\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
