#!/usr/bin/env python3
"""Builds the WebAssembly game core and docs/simulator.html.

The simulator runs the same C++ as the firmware, so rebuild it after changing
anything under src/. Only a clang with the wasm32 target is needed (any LLVM,
emsdk or Android NDK install); set CY_CLANG to choose one.

    python tools/build_sim.py            # wasm + simulator
    python tools/build_sim.py --wasm     # wasm only (for the tests)
"""
import base64
import glob
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
OUT = os.path.join(ROOT, "build")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import build_web  # noqa: E402


def find_clang():
    """Returns a clang++ that can link wasm32."""
    candidates = []
    if os.environ.get("CY_CLANG"):
        candidates.append(os.environ["CY_CLANG"])
    exe = ".exe" if os.name == "nt" else ""
    sdk_roots = [
        os.environ.get("ANDROID_NDK_HOME"),
        os.path.join(os.environ.get("LOCALAPPDATA", ""), "Android", "Sdk", "ndk", "*"),
        os.path.expanduser("~/Android/Sdk/ndk/*"),
        os.path.expanduser("~/Library/Android/sdk/ndk/*"),
    ]
    for pattern in filter(None, sdk_roots):
        candidates += sorted(
            glob.glob(os.path.join(pattern, "toolchains", "llvm", "prebuilt", "*", "bin",
                                   "clang++" + exe)),
            reverse=True)
    if os.environ.get("EMSDK"):
        candidates.append(os.path.join(os.environ["EMSDK"], "upstream", "bin", "clang++" + exe))
    for name in ("clang++", "clang++-19", "clang++-18", "clang++-17"):
        found = shutil.which(name)
        if found:
            candidates.append(found)

    for clang in candidates:
        if not os.path.exists(clang):
            continue
        probe = subprocess.run([clang, "--print-targets"], capture_output=True, text=True)
        if "wasm32" in probe.stdout:
            return clang
    sys.exit("No clang with the wasm32 target found. Install LLVM (with lld) or the "
             "Android NDK, or set CY_CLANG to a suitable clang++.")


def core_sources():
    """Every portable source file: everything except the ESP8266-only layer."""
    files = []
    for path in glob.glob(os.path.join(SRC, "**", "*.cpp"), recursive=True):
        rel = os.path.relpath(path, SRC).replace(os.sep, "/")
        if rel == "main.cpp" or rel.startswith("hw/") or rel == "web/web_server.cpp":
            continue
        files.append(path)
    return sorted(files)


def build_wasm():
    os.makedirs(OUT, exist_ok=True)
    target = os.path.join(OUT, "cyclone.wasm")
    cmd = [
        find_clang(), "--target=wasm32", "-nostdlib", "-ffreestanding", "-std=gnu++17",
        "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics", "-mbulk-memory",
        "-Os", "-Wall", "-Wextra", "-Wno-unused-parameter", "-I", SRC,
        "-Wl,--no-entry", "-Wl,--strip-all", "-Wl,-z,stack-size=65536",
        "-o", target,
    ] + core_sources() + [os.path.join(ROOT, "tools", "wasm", "wasm_api.cpp")]
    result = subprocess.run(cmd)
    if result.returncode:
        sys.exit(result.returncode)
    print("built %s (%d bytes)" % (os.path.relpath(target, ROOT), os.path.getsize(target)))
    return target


def build_simulator(wasm_path):
    with open(wasm_path, "rb") as f:
        wasm = base64.b64encode(f.read()).decode("ascii")
    html = build_web.assemble("sim.html", {"WASM_BASE64": wasm})
    target = os.path.join(ROOT, "docs", "simulator.html")
    with open(target, "w", encoding="utf-8", newline="\n") as f:
        f.write(html)
    print("built %s (%d bytes)" % (os.path.relpath(target, ROOT), os.path.getsize(target)))


if __name__ == "__main__":
    path = build_wasm()
    if "--wasm" not in sys.argv:
        build_simulator(path)
