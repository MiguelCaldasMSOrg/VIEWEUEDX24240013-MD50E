#!/usr/bin/env python3
"""Build and run the host tests. The demo test links the installed LVGL library, configured by BoardDemo/build_opt.h."""

import argparse
import concurrent.futures
import os
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
TESTS = ROOT / "tests"
OPTIONS = ROOT / "BoardDemo" / "build_opt.h"
WARNINGS = ["-std=c++17", "-Wall", "-Wextra", "-Werror"]


def default_lvgl():
    command = ["arduino-cli", "config", "get", "directories.user"]
    user = subprocess.run(command, capture_output=True, text=True, check=True).stdout.strip()
    return pathlib.Path(user) / "libraries" / "lvgl"


def compile_lvgl(lvgl, build):
    include = lvgl / "src"
    sources = sorted(path for path in include.rglob("*") if path.suffix in (".c", ".cpp"))
    if not sources:
        sys.exit(f"No LVGL sources under {lvgl}. Install LVGL 9 or pass --lvgl.")
    objects = build / "lvgl"
    objects.mkdir(parents=True, exist_ok=True)

    def compile_source(source):
        output = objects / ("_".join(source.relative_to(include).parts) + ".o")
        if not output.exists() or output.stat().st_mtime < max(source.stat().st_mtime, OPTIONS.stat().st_mtime):
            compiler = "gcc" if source.suffix == ".c" else "g++"
            subprocess.run([compiler, "-O1", "-w", f"@{OPTIONS}", "-I", str(include), "-c", str(source), "-o", str(output)], check=True)
        return output

    with concurrent.futures.ThreadPoolExecutor() as pool:
        outputs = list(pool.map(compile_source, sources))
    # Response files treat backslashes as escapes, so list the objects with forward slashes.
    listing = build / "lvgl_objects.txt"
    listing.write_text("\n".join(f'"{output.as_posix()}"' for output in outputs))
    library = build / "liblvgl.a"
    library.unlink(missing_ok=True)
    subprocess.run(["ar", "rcs", str(library), f"@{listing}"], check=True)
    return library


def run_test(build, name, arguments, scenarios=((),)):
    program = build / (name + ".exe")
    subprocess.run(["g++", *WARNINGS, str(TESTS / (name + ".cpp")), *arguments, "-o", str(program)], check=True)
    for scenario in scenarios:
        # A failed LVGL assertion loops forever, so limit the run time. A UTC zone gives a short, predictable zone name.
        subprocess.run([str(program), *scenario], check=True, timeout=60, env={**os.environ, "TZ": "UTC0"})
        print("PASS", name, *scenario, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lvgl", type=pathlib.Path, help="LVGL library folder (default: the Arduino sketchbook library)")
    parser.add_argument("--build-dir", type=pathlib.Path, default=pathlib.Path(tempfile.gettempdir()) / "viewe-demo-tests", help="folder for build outputs (default: %(default)s)")
    options = parser.parse_args()
    lvgl = options.lvgl or default_lvgl()
    build = options.build_dir
    build.mkdir(parents=True, exist_ok=True)
    run_test(build, "inputs_test", [])
    library = compile_lvgl(lvgl, build)
    arguments = [f"@{OPTIONS}", "-I", str(TESTS / "stubs"), "-isystem", str(lvgl / "src"), str(library)]
    # Once as a board without saved Wi-Fi credentials and once with them.
    run_test(build, "demo_test", arguments, scenarios=((), ("saved",)))


if __name__ == "__main__":
    main()
