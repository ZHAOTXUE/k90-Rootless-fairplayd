#!/usr/bin/env python3
"""Build the KernelSU module zip for K90 one-click slot switch."""
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
NAME = "k90-switch-ios-1.0.0.zip"
FILES = {
    "module.prop": 0o644,
    "action.sh": 0o755,
    "post-fs-data.sh": 0o755,
    "README.md": 0o644,
}


def main() -> int:
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / NAME
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for name, mode in FILES.items():
            src = HERE / name
            if not src.is_file():
                print(f"missing: {src}", file=sys.stderr)
                return 1
            info = zipfile.ZipInfo(name)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (0o100000 | mode) << 16
            z.writestr(info, src.read_bytes())
    print(f"built: {out} ({out.stat().st_size} bytes)")
    with zipfile.ZipFile(out) as z:
        for info in z.infolist():
            print(f"{info.filename} mode={oct((info.external_attr >> 16) & 0o777)} bytes={info.file_size}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
