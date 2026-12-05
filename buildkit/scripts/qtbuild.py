#!/usr/bin/env python3
"""Unified build, test, stage, package, and release CLI for qt-buildkit."""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import tarfile
import zipfile
from pathlib import Path

from pe_deps import resolve_deps


def run(cmd: list[str], cwd: Path | None = None, env: dict[str, str] | None = None) -> None:
    print(f"+ {' '.join(cmd)}", flush=True)
    subprocess.run(cmd, cwd=str(cwd) if cwd else None, env=env, check=True)


def load_manifest(root: Path) -> dict:
    manifest_path = root / "qtapp.json"
    with manifest_path.open("r", encoding="utf-8") as f:
        meta = json.load(f)

    tag = os.environ.get("DRONE_TAG", "").strip()
    if not tag:
        res = subprocess.run(
            ["git", "describe", "--tags", "--exact-match", "HEAD"],
            cwd=str(root),
            capture_output=True,
            text=True,
            check=False,
        )
        if res.returncode == 0:
            tag = res.stdout.strip()

    m = re.match(r"^v?(\d+\.\d+\.\d+.*)$", tag)
    if m:
        meta["version"] = m.group(1)

    return meta


def preset_build_dir(root: Path, preset: str) -> Path:
    return root / "build" / preset


def is_windows_preset(preset: str) -> bool:
    return preset.startswith("win-")


def cmd_build(root: Path, preset: str, jobs: int) -> None:
    run(["cmake", "--preset", preset], cwd=root)
    run(["cmake", "--build", "--preset", preset, "-j", str(jobs)], cwd=root)


def cmd_test(root: Path, preset: str) -> None:
    build_dir = preset_build_dir(root, preset)
    env = os.environ.copy()
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    run(["ctest", "--test-dir", str(build_dir), "--output-on-failure"], cwd=root, env=env)


def find_mingw_qt_plugins_dir() -> Path | None:
    mingw_prefix = Path(os.environ.get("MINGW_PREFIX", "/usr/x86_64-w64-mingw32/sys-root/mingw"))
    candidates = [
        mingw_prefix / "lib" / "qt6" / "plugins",
        mingw_prefix / "lib64" / "qt6" / "plugins",
        mingw_prefix / "lib" / "qt5" / "plugins",
        mingw_prefix / "plugins",
    ]
    for c in candidates:
        if c.is_dir():
            return c
    return None


def cmd_stage(root: Path, preset: str, meta: dict) -> Path:
    build_dir = preset_build_dir(root, preset)
    stage_dir = build_dir / "stage"
    if stage_dir.exists():
        shutil.rmtree(stage_dir)

    run(["cmake", "--install", str(build_dir), "--prefix", str(stage_dir)], cwd=root)

    app_id = meta["id"]
    app_name = meta["name"]
    main_exe = meta.get("main_executable", app_id)

    if is_windows_preset(preset):
        plugins_dir = find_mingw_qt_plugins_dir()
        if plugins_dir:
            for rel_plugin in meta.get("qt_plugins", []):
                src = plugins_dir / rel_plugin
                if src.is_file():
                    dst = stage_dir / rel_plugin
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(src, dst)
                else:
                    print(f"[qtbuild] Warning: Qt plugin not found: {src}")
        else:
            print("[qtbuild] Warning: MinGW Qt plugins directory not found")

        (stage_dir / "qt.conf").write_text(
            "[Paths]\nPrefix = .\nPlugins = .\nLibraries = .\n",
            encoding="utf-8",
        )

        mingw_bin = Path(os.environ.get("MINGW_PREFIX", "/usr/x86_64-w64-mingw32/sys-root/mingw")) / "bin"
        if mingw_bin.is_dir():
            copied = resolve_deps(
                stage_dir=stage_dir,
                mingw_bin=mingw_bin,
                extra_dll_patterns=meta.get("extra_dlls", []),
            )
            print(f"[qtbuild] Staged {len(copied)} Windows runtime DLL(s)")
    else:
        install_sh = stage_dir / "install.sh"
        install_sh.write_text(
            f"""#!/usr/bin/env bash
set -euo pipefail
PREFIX="${{1:-/usr/local}}"
SCRIPT_DIR="$(cd "$(dirname "${{BASH_SOURCE[0]}}")" && pwd)"
echo "Installing {app_name} to ${{PREFIX}}..."
install -d "${{PREFIX}}/bin" "${{PREFIX}}/share"
cp -a "${{SCRIPT_DIR}}/bin/." "${{PREFIX}}/bin/"
if [ -d "${{SCRIPT_DIR}}/share" ]; then
    cp -a "${{SCRIPT_DIR}}/share/." "${{PREFIX}}/share/"
fi
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "${{PREFIX}}/share/applications" || true
command -v gtk-update-icon-cache >/dev/null 2>&1 && gtk-update-icon-cache -f -t "${{PREFIX}}/share/icons/hicolor" || true
echo "Done. Run '{main_exe}' to launch {app_name}."
""",
            encoding="utf-8",
        )
        install_sh.chmod(0o755)

    return stage_dir


def render_nsis_script(root: Path, build_dir: Path, stage_dir: Path, meta: dict) -> Path:
    tmpl_path = root / "buildkit" / "templates" / "installer.nsi.in"
    content = tmpl_path.read_text(encoding="utf-8")

    app_id = meta["id"]
    app_name = meta["name"]
    ico_path = root / "resources" / f"{app_id}.ico"
    icon_define = f'!define MUI_ICON "{ico_path}"\n!define MUI_UNICON "{ico_path}"' if ico_path.exists() else ""

    extra_shortcuts = []
    extra_uninst = []
    for helper in meta.get("helper_executables", []):
        if helper.endswith("-editor") or "gui" in helper:
            label = f"{app_name} Theme Editor" if "theme-editor" in helper else helper
            extra_shortcuts.append(
                f'CreateShortcut "$SMPROGRAMS\\{app_name}\\{label}.lnk" "$INSTDIR\\{helper}.exe" "" "$INSTDIR\\{helper}.exe" 0'
            )
            extra_uninst.append(f'Delete "$SMPROGRAMS\\{app_name}\\{label}.lnk"')

    replacements = {
        "@QTAPP_NAME@": app_name,
        "@QTAPP_ID@": app_id,
        "@QTAPP_VERSION@": meta["version"],
        "@QTAPP_PUBLISHER@": meta.get("publisher", ""),
        "@QTAPP_DESCRIPTION@": meta.get("description", ""),
        "@QTAPP_MAIN_EXECUTABLE@": meta.get("main_executable", app_id),
        "@QTAPP_NSI_ICON_DEFINE@": icon_define,
        "@QTAPP_NSI_EXTRA_SHORTCUTS@": "\n    ".join(extra_shortcuts),
        "@QTAPP_NSI_EXTRA_UNINSTALL_SHORTCUTS@": "\n    ".join(extra_uninst),
    }
    for k, v in replacements.items():
        content = content.replace(k, v)

    nsi_out = build_dir / f"{app_id}.nsi"
    nsi_out.write_text(content, encoding="utf-8")
    return nsi_out


def cmd_package(root: Path, preset: str, jobs: int, skip_build: bool = False) -> list[Path]:
    meta = load_manifest(root)
    if not skip_build:
        cmd_build(root, preset, jobs)

    stage_dir = cmd_stage(root, preset, meta)
    releases_dir = root / "releases"
    releases_dir.mkdir(parents=True, exist_ok=True)

    app_name = meta["name"]
    version = meta["version"]
    artifacts: list[Path] = []

    if is_windows_preset(preset):
        zip_path = releases_dir / f"{app_name}-v{version}-windows-x64.zip"
        with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
            for p in sorted(stage_dir.rglob("*")):
                if p.is_file():
                    zf.write(p, p.relative_to(stage_dir))
        artifacts.append(zip_path)
        print(f"[qtbuild] Created {zip_path}")

        if shutil.which("makensis"):
            build_dir = preset_build_dir(root, preset)
            nsi_script = render_nsis_script(root, build_dir, stage_dir, meta)
            exe_path = releases_dir / f"{app_name}-Setup-{version}.exe"
            run(
                [
                    "makensis",
                    "-V3",
                    f"-DDIST_DIR={stage_dir}",
                    f"-DOUTPUT_INSTALLER={exe_path}",
                    str(nsi_script),
                ],
                cwd=root,
            )
            artifacts.append(exe_path)
            print(f"[qtbuild] Created {exe_path}")
        else:
            print("[qtbuild] makensis not found; skipping NSIS installer")
    else:
        tar_path = releases_dir / f"{app_name}-v{version}-linux-x86_64.tar.gz"
        root_folder = f"{app_name}-v{version}-linux-x86_64"
        with tarfile.open(tar_path, "w:gz") as tf:
            for p in sorted(stage_dir.rglob("*")):
                tf.add(p, arcname=str(Path(root_folder) / p.relative_to(stage_dir)), recursive=False)
        artifacts.append(tar_path)
        print(f"[qtbuild] Created {tar_path}")

    return artifacts


def write_checksums(releases_dir: Path, app_name: str) -> Path:
    sums_path = releases_dir / "SHA256SUMS.txt"
    lines: list[str] = []
    for p in sorted(releases_dir.iterdir()):
        if p.is_file() and p.name.startswith(f"{app_name}-"):
            digest = hashlib.sha256(p.read_bytes()).hexdigest()
            lines.append(f"{digest}  {p.name}")
    sums_path.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
    print(f"[qtbuild] Wrote {sums_path}")
    return sums_path


def main() -> int:
    parser = argparse.ArgumentParser(description="qt-buildkit CLI")
    sub = parser.add_subparsers(dest="command", required=True)

    for name in ("build", "test", "stage", "package", "release"):
        p = sub.add_parser(name)
        p.add_argument("--preset", required=True)
        p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 2)
        if name in ("package", "release"):
            p.add_argument("--skip-build", action="store_true")

    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    meta = load_manifest(root)

    if args.command == "build":
        cmd_build(root, args.preset, args.jobs)
    elif args.command == "test":
        cmd_test(root, args.preset)
    elif args.command == "stage":
        cmd_stage(root, args.preset, meta)
    elif args.command == "package":
        cmd_package(root, args.preset, args.jobs, skip_build=args.skip_build)
    elif args.command == "release":
        cmd_package(root, args.preset, args.jobs, skip_build=args.skip_build)
        write_checksums(root / "releases", meta["name"])

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
