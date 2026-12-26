"""Build one reviewed native target. CoreKit resolves the Cargo closure."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import platform
import re
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
TARGETS = [row["target"] for row in json.loads((ROOT / ".shinki/targets.json").read_bytes())]


def inspect_android(library, target):
    ndk = Path(os.environ["ANDROID_NDK_HOME"])
    host = {"win32": "windows", "darwin": "darwin", "linux": "linux"}[sys.platform]
    tools = ndk / f"toolchains/llvm/prebuilt/{host}-x86_64/bin"
    readelf = tools / ("llvm-readelf.exe" if host == "windows" else "llvm-readelf")
    info = subprocess.check_output([readelf, "-h", "-d", "--dyn-syms", "--wide", library],
                                   text=True)
    machine = "AArch64" if target.startswith("aarch64") else "Advanced Micro Devices X86-64"
    if not re.search(r"Machine:\s+" + re.escape(machine), info):
        raise RuntimeError("unexpected ELF machine")
    if not re.search(r"FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+shinki_emu_query$", info, re.M):
        raise RuntimeError("missing Android ABI export")
    deps = set(re.findall(r"Shared library: \[(.*?)\]", info))
    private = deps - {"libc.so", "libm.so", "libdl.so", "liblog.so", "libz.so", "libandroid.so"}
    if private:
        raise RuntimeError(f"unexpected private Android imports: {private}")


def inspect_mac(image, target, core):
    arch = "arm64" if target.startswith("aarch64") else "x86_64"
    if subprocess.check_output(["lipo", "-archs", image], text=True).strip() != arch:
        raise RuntimeError(f"wrong macOS architecture for {image}")
    if core:
        exports = subprocess.check_output(["nm", "-gU", image], text=True)
        if not re.search(r"\b_shinki_emu_query$", exports, re.M):
            raise RuntimeError("missing macOS ABI export")
    else:
        imports = subprocess.check_output(["otool", "-L", image], text=True).splitlines()[1:]
        for entry in imports:
            if not entry.strip().startswith(("/usr/lib/", "/System/Library/")):
                raise RuntimeError(f"non-system worker dependency: {entry}")


def inspect_windows(image, core):
    header = subprocess.check_output(["objdump", "-f", image], text=True)
    if "file format pei-x86-64" not in header:
        raise RuntimeError(f"expected PE x64 image: {image}")
    imports = subprocess.check_output(["objdump", "-p", image], text=True)
    if core and not re.search(r"\bshinki_emu_query\s*$", imports, re.M):
        raise RuntimeError("missing Windows ABI export")
    # The executable is a resource, so inspect its import table independently.
    for name in re.findall(r"DLL Name:\s+(\S+)", imports):
        if not name.lower().startswith(("api-ms-win-", "ext-ms-win-")) and not (
                Path(os.environ["SystemRoot"]) / "System32" / name).is_file():
            raise RuntimeError(f"non-system Windows dependency: {name}")


def build_web(out):
    kit = Path(os.environ["SHINKI_COREKIT_ROOT"]).resolve()
    manager = Path(os.environ["SHINKI_WEB_MANAGER"]).resolve()
    work = ROOT / ".local/corekit-web"
    env = dict(os.environ, EM_CACHE=str(ROOT / ".local/system35-emcache"))
    subprocess.run([sys.executable, "-B", ROOT / "shinki/worker.py", kit, work,
                    "--manager", manager], cwd=ROOT, env=env, check=True)
    out.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(work / "dist/v2/shinki-emu-xsystem35-web.zip", out / "core.zip")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True, choices=TARGETS)
    parser.add_argument("--mode", required=True, choices=["standalone"])
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    if args.target == "wasm32-unknown-emscripten":
        build_web(args.out.resolve())
        return
    windows = args.target.endswith("-windows-msvc")
    if windows and (sys.platform != "win32" or
                    subprocess.check_output(["gcc", "-dumpmachine"], text=True).strip()
                    != "x86_64-w64-mingw32"):
        raise RuntimeError("Windows requires native x64 MinGW-w64 in PATH")
    linux = args.target.endswith("-linux-gnu")
    mac = args.target.endswith("-apple-darwin")
    if linux and os.environ.get("GITHUB_ACTIONS") == "true" and Path("/etc/debian_version").exists():
        subprocess.run(["sudo", "apt-get", "install", "-y", "--no-install-recommends",
                        "pax-utils", "python3-pyelftools", "libsdl2-dev",
                        "libsdl2-mixer-dev", "libportmidi-dev", "libwebp-dev",
                        "libfreetype-dev", "zlib1g-dev", "gettext"], check=True)
    kit = Path(os.environ.get("SHINKI_COREKIT", ROOT.parent / "corekit")).resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    log = args.out / "cargo.jsonl"
    with log.open("wb") as stream:
        subprocess.run(["cargo", "build", "--locked", "--release", "--lib",
                        "--manifest-path", ".shinki/producer/Cargo.toml",
                        "--target", args.target, "--message-format=json"],
                       cwd=ROOT, env=dict(os.environ, SHINKI_COREKIT=str(kit)),
                       stdout=stream, check=True)
    reports = [Path(msg["out_dir"]) / "core-build.json" for msg in
               map(json.loads, log.read_bytes().splitlines())
               if msg.get("reason") == "build-script-executed"
               and (Path(msg["out_dir"]) / "core-build.json").is_file()]
    report, = reports
    manifest = json.loads(report.read_bytes())
    if manifest["target"] != args.target or manifest["plugin_id"] != "shinki-emu-xsystem35":
        raise RuntimeError("unexpected producer identity")
    library = Path(manifest["native_library"])
    if not linux:
        if windows:
            worker, = (Path(row["source"]) for row in manifest["resources"]
                       if row["dest"] == "Resources/xsystem35.exe")
            inspect_windows(library, True)
            inspect_windows(worker, False)
        elif mac:
            inspect_mac(library, args.target, True)
            worker, = (Path(row["source"]) for row in manifest["resources"]
                       if row["dest"] == "Resources/xsystem35")
            if not os.access(worker, os.X_OK):
                raise RuntimeError("xsystem35 worker lost its executable bit")
            inspect_mac(worker, args.target, False)
        else:
            inspect_android(library, args.target)
        # Only platform imports remain. Static library notices are in core-build.json.
        inputs = dict(runtime=[], licenses=[], package_files=[], ndk_openmp=False)
        report.with_name("native-inputs.json").write_text(json.dumps(inputs), encoding="utf-8")
        if not windows and (not mac or platform.machine() != (
                "arm64" if args.target.startswith("aarch64") else "x86_64")):
            print(f"Static checks passed. Cross-target load skipped for {args.target}.")
            return
    if os.environ.get("SHINKI_VERIFY_DYNAMIC_LOAD") != "false":
        describe_native(kit, args.out, library)
    if linux:
        linux_inputs(report, manifest, library)


def describe_native(kit, out, library):
    # Match the complete native descriptor against the reviewed candidate.
    runtime = json.loads((ROOT / ".shinki/runtime.json").read_bytes())
    implementation, = runtime["implementations"]
    windows = sys.platform == "win32"
    describe = out.resolve() / ("describe-core.exe" if windows else "describe-core")
    flags = ["-municode", "-static"] if windows else ["-ldl"]
    subprocess.run(["gcc" if windows else "cc", "-std=c11", "-I",
                    kit / "Source/FamilyApi/shinki-emu-abi/include",
                    kit / "tools/core-ci/describe_core.c", *flags, "-o", describe], check=True)
    subprocess.run([describe, library, implementation["plugin_id"], implementation["family_id"],
                    runtime["display_name"], "2.20.0-shinki-1"], check=True)


def linux_inputs(report, manifest, library):
    # Only offer ELF dependencies to CoreKit. Its resolver decides the final closure.
    deps = set()
    worker, = [Path(row["source"]) for row in manifest["resources"]
               if row["dest"] == "Resources/xsystem35"]
    if not os.access(worker, os.X_OK):
        raise RuntimeError("xsystem35 worker lost its executable bit")
    for image in [library, worker]:
        paths = subprocess.check_output(["/usr/bin/python3", "/usr/bin/lddtree", "-l", image],
                                        text=True).splitlines()
        for entry in paths[1:]:
            path = Path(entry)
            if not path.is_absolute() or not path.is_file():
                raise RuntimeError(f"unresolved import {entry} in {image}")
            deps.add(path.resolve())
    notices = {}
    if Path("/etc/debian_version").is_file():
        for path in sorted(deps):
            # A merged /usr may retain older /lib paths in the package database.
            names = [str(path)]
            if str(path).startswith("/usr/lib"):
                names.append(str(path)[4:])
            for name in names:
                owner = subprocess.run(["dpkg-query", "-S", name], capture_output=True, text=True)
                if owner.returncode == 0:
                    package = owner.stdout.split(":", 1)[0]
                    break
            else:
                raise RuntimeError(f"no package owner for {path}")
            notice = Path("/usr/share/doc") / package / "copyright"
            notices[package] = dict(source=str(notice.resolve(strict=True)),
                                    dest=f"licenses/debian/{package}/copyright")
    inputs = dict(runtime=sorted(map(str, deps)), licenses=list(notices.values()),
                  package_files=[], ndk_openmp=False)
    report.with_name("native-inputs.json").write_text(json.dumps(inputs), encoding="utf-8")


if __name__ == "__main__":
    main()
