"""Read-only Linux build. CoreKit consumes the Cargo log and validates closure."""
import argparse
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TARGET = "x86_64-unknown-linux-gnu"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", required=True, choices=[TARGET])
    parser.add_argument("--mode", required=True, choices=["standalone"])
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    if os.environ.get("GITHUB_ACTIONS") == "true":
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
    library = Path(manifest["native_library"])
    # Match the complete native descriptor against the reviewed candidate.
    runtime = json.loads((ROOT / ".shinki/runtime.json").read_bytes())
    implementation, = runtime["implementations"]
    describe = args.out.resolve() / "describe-core"
    subprocess.run(["cc", "-std=c11", "-I", kit / "Source/FamilyApi/shinki-emu-abi/include",
                    kit / "tools/core-ci/describe_core.c", "-ldl", "-o", describe], check=True)
    subprocess.run([describe, library, implementation["plugin_id"], implementation["family_id"],
                    runtime["display_name"], "0.1.0"], check=True)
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
