#!/usr/bin/env python3
"""Packages the Linux build in build/NeuralNote_artefacts/Release.

Fails unless every binary runs on glibc 2.35, carries its own C++ runtime, does
not link the Vulkan loader, and the VST3 exports only its entry points. Then
moves the debug info into separate files, linked back with .gnu_debuglink, and
writes NeuralNote_Linux_x64.tar.gz and NeuralNote_Symbols_ForDebugging_Linux_x64.tar.gz
to Installers/Linux/Output. LLVM_BIN in the environment names the LLVM tools.
"""

import os
import re
import shutil
import subprocess
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RELEASE_DIR = ROOT / "build" / "NeuralNote_artefacts" / "Release"
OUTPUT_DIR = ROOT / "Installers" / "Linux" / "Output"
LLVM_BIN = Path(os.environ["LLVM_BIN"])

PACKAGE_NAME = "NeuralNote_Linux_x64"
SYMBOLS_NAME = "NeuralNote_Symbols_ForDebugging_Linux_x64"

STANDALONE = Path("NeuralNote")
VST3 = Path("NeuralNote.vst3")
VST3_LIBRARY = VST3 / "Contents" / "x86_64-linux" / "NeuralNote.so"

MAX_GLIBC = (2, 35)
FORBIDDEN_LIBRARIES = ("libvulkan", "libstdc++", "libgcc_s")
VST3_EXPORTS = {"GetPluginFactory", "ModuleEntry", "ModuleExit"}


def tool(name: str, *arguments: str | Path) -> str:
    return subprocess.run(
        [str(LLVM_BIN / name), *map(str, arguments)], capture_output=True, text=True, check=True
    ).stdout


def check(binary: Path) -> None:
    dynamic = tool("llvm-readelf", "--dynamic", binary)
    needed = re.findall(r"\(NEEDED\)\s+Shared library: \[([^]]+)\]", dynamic)

    if forbidden := [library for library in needed if library.startswith(FORBIDDEN_LIBRARIES)]:
        raise SystemExit(f"{binary.name} links {', '.join(forbidden)}")

    versions = tool("llvm-readelf", "--version-info", binary)
    glibc = {tuple(map(int, match)) for match in re.findall(r"GLIBC_(\d+)\.(\d+)", versions)}

    if (newest := max(glibc)) > MAX_GLIBC:
        raise SystemExit(f"{binary.name} needs GLIBC_{newest[0]}.{newest[1]}, newer than {MAX_GLIBC}")

    if cxx := sorted(set(re.findall(r"(GLIBCXX_[\d.]+|CXXABI_[\d.]+)", versions))):
        raise SystemExit(f"{binary.name} needs the system C++ runtime: {', '.join(cxx)}")

    print(f"{binary.name}: needs {', '.join(needed)}; glibc {newest[0]}.{newest[1]}")


def check_vst3_exports(library: Path) -> None:
    exports = set(tool("llvm-nm", "--dynamic", "--defined-only", "--format=just-symbols", library).split())

    if exports != VST3_EXPORTS:
        raise SystemExit(f"{library.name} exports {sorted(exports)}, expected {sorted(VST3_EXPORTS)}")


def split_debug_info(binary: Path, symbols_dir: Path) -> None:
    debug_file = symbols_dir / f"{binary.name}.debug"
    tool("llvm-objcopy", "--only-keep-debug", binary, debug_file)
    tool("llvm-objcopy", "--strip-debug", f"--add-gnu-debuglink={debug_file}", binary)
    print(f"Moved the debug info of {binary.name} to {debug_file.name}")


def write_archive(source: Path, archive: Path) -> None:
    def normalise(info: tarfile.TarInfo) -> tarfile.TarInfo:
        info.uid = info.gid = 0
        info.uname = info.gname = ""
        return info

    with tarfile.open(archive, "w:gz") as tar:
        tar.add(source, arcname=source.name, filter=normalise)

    print(f"Wrote {archive.relative_to(ROOT)}")


def main() -> None:
    staging = Path(os.environ.get("RUNNER_TEMP", "/tmp")) / "linux-package"
    shutil.rmtree(staging, ignore_errors=True)
    package_dir = staging / PACKAGE_NAME
    symbols_dir = staging / SYMBOLS_NAME
    package_dir.mkdir(parents=True)
    symbols_dir.mkdir()

    shutil.copy2(RELEASE_DIR / "Standalone" / STANDALONE, package_dir / STANDALONE)
    shutil.copytree(RELEASE_DIR / "VST3" / VST3, package_dir / VST3, symlinks=True)

    for binary in (package_dir / STANDALONE, package_dir / VST3_LIBRARY):
        check(binary)
        split_debug_info(binary, symbols_dir)

    check_vst3_exports(package_dir / VST3_LIBRARY)

    shutil.copy2(ROOT / "Installers" / "Linux" / "install.sh", package_dir / "install.sh")
    shutil.copy2(ROOT / "NeuralNote" / "Assets" / "Logo" / "neuralnote.svg", package_dir / "neuralnote.svg")
    shutil.copy2(ROOT / "Installers" / "Linux" / "README.txt", package_dir / "README.txt")
    shutil.copy2(ROOT / "Installers" / "license.txt", package_dir / "LICENSE.txt")

    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    write_archive(package_dir, OUTPUT_DIR / f"{PACKAGE_NAME}.tar.gz")
    write_archive(symbols_dir, OUTPUT_DIR / f"{SYMBOLS_NAME}.tar.gz")


if __name__ == "__main__":
    main()
