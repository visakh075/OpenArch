#!/usr/bin/env python3
"""Minimal Windows PE DLL dependency walker using objdump."""

import argparse
import os
import re
import shutil
import subprocess
from pathlib import Path

SYSTEM_DLLS = {
    "advapi32.dll", "bcrypt.dll", "comctl32.dll", "comdlg32.dll",
    "crypt32.dll", "d3d11.dll", "d3d9.dll", "dbghelp.dll",
    "dnsapi.dll", "dwmapi.dll", "dxgi.dll", "gdi32.dll",
    "imm32.dll", "iphlpapi.dll", "kernel32.dll", "mpr.dll",
    "msvcrt.dll", "netapi32.dll", "ntdll.dll", "ole32.dll",
    "oleaut32.dll", "opengl32.dll", "psapi.dll", "rpcrt4.dll",
    "secur32.dll", "setupapi.dll", "shell32.dll", "shlwapi.dll",
    "ucrtbase.dll", "user32.dll", "userenv.dll", "uxtheme.dll",
    "version.dll", "winhttp.dll", "winmm.dll", "winspool.drv",
    "ws2_32.dll", "wsock32.dll", "wtsapi32.dll",
}

DLL_NAME_RE = re.compile(r"^\s*DLL Name:\s*(\S+)\s*$", re.IGNORECASE | re.MULTILINE)


def list_pe_imports(pe_path: Path, objdump: str) -> list[str]:
    res = subprocess.run(
        [objdump, "-p", str(pe_path)],
        capture_output=True,
        text=True,
        check=False,
    )
    if res.returncode != 0:
        return []
    return DLL_NAME_RE.findall(res.stdout)


def build_bin_index(mingw_bin: Path) -> dict[str, Path]:
    index: dict[str, Path] = {}
    if not mingw_bin.is_dir():
        return index
    for entry in mingw_bin.iterdir():
        if entry.is_file() and entry.suffix.lower() == ".dll":
            index[entry.name.lower()] = entry
    return index


def resolve_deps(
    stage_dir: Path,
    mingw_bin: Path,
    objdump: str = "x86_64-w64-mingw32-objdump",
    extra_dll_patterns: list[str] | None = None,
) -> list[str]:
    bin_index = build_bin_index(mingw_bin)
    copied: list[str] = []
    scanned: set[Path] = set()

    # Copy any explicitly requested extra_dlls matching regexes
    if extra_dll_patterns:
        compiled = [re.compile(pat, re.IGNORECASE) for pat in extra_dll_patterns]
        for lower_name, src_path in bin_index.items():
            if any(rx.match(src_path.name) for rx in compiled):
                dst = stage_dir / src_path.name
                if not dst.exists():
                    shutil.copy2(src_path, dst)
                    copied.append(src_path.name)

    changed = True
    while changed:
        changed = False
        pe_files = [
            p for p in stage_dir.rglob("*")
            if p.is_file() and p.suffix.lower() in {".exe", ".dll"} and p not in scanned
        ]
        for pe in pe_files:
            scanned.add(pe)
            for dll_name in list_pe_imports(pe, objdump):
                lower_dll = dll_name.lower()
                if lower_dll in SYSTEM_DLLS or lower_dll.startswith("api-ms-win-"):
                    continue
                if (stage_dir / dll_name).exists():
                    continue
                src = bin_index.get(lower_dll)
                if src and src.exists():
                    shutil.copy2(src, stage_dir / src.name)
                    copied.append(src.name)
                    changed = True

    return sorted(set(copied))


def main() -> int:
    parser = argparse.ArgumentParser(description="Resolve MinGW/Qt Windows DLL dependencies.")
    parser.add_argument("--stage-dir", required=True, type=Path)
    parser.add_argument(
        "--mingw-bin",
        type=Path,
        default=Path(os.environ.get("MINGW_PREFIX", "/usr/x86_64-w64-mingw32/sys-root/mingw")) / "bin",
    )
    parser.add_argument("--objdump", default="x86_64-w64-mingw32-objdump")
    parser.add_argument("--extra-dll", action="append", default=[])
    args = parser.parse_args()

    copied = resolve_deps(args.stage_dir, args.mingw_bin, args.objdump, args.extra_dll)
    print(f"[pe_deps] Copied {len(copied)} DLL(s) into {args.stage_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
