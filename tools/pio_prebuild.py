"""PlatformIO pre-build step: embed the current web UI in the firmware."""
import os
import sys

Import("env")  # noqa: F821  (provided by PlatformIO)

sys.path.insert(0, os.path.join(env["PROJECT_DIR"], "tools"))  # noqa: F821
import build_web  # noqa: E402

build_web.build_header()
