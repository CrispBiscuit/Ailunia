"""Relink an existing Meson/Ninja Ailunia build with a diagnostic Cairo renderer."""
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import shutil
import subprocess

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path, help="existing noctalia build directory with zui enabled")
parser.add_argument("output", type=Path, help="new, separate directory (must not exist)")
parser.add_argument("--variant", choices=("soft5", "soft6"), default="soft5")
args = parser.parse_args()
build = args.build.resolve(strict=True)
out = args.output.resolve()
source = here / (args.variant + ".cpp")
header = here.parents[2] / "zui-shim" / "include"
standard = build / "ailunia"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def output(*cmd):
    return subprocess.check_output(cmd, cwd=build, text=True)


if not (header / "ailunia_zui.h").is_file() or not standard.is_file():
    parser.error("expected the checkout headers and a completed Ailunia build")
if out.exists():
    parser.error("select a fresh output directory")
before = digest(standard)
commands = json.loads(output("ninja", "-t", "compdb", "-x"))
links = [row["command"] for row in commands if row["output"] == "ailunia"]
if len(links) != 1:
    parser.error("expected exactly one ailunia link command")
link = shlex.split(links[0])
archives = [i for i, word in enumerate(link) if Path(word).name == "libailunia_zui.a"]
if len(archives) != 1 or link.count("-o") != 1 or link[link.index("-o") + 1] != "ailunia":
    parser.error("expected the zui static library and a single -o ailunia")
cflags = shlex.split(output("pkg-config", "--cflags", "cairo", "wayland-client"))
obj = out / (args.variant + ".o")
probe = out / "ailunia"
out.mkdir()
subprocess.run(["c++", "-std=c++23", "-O3", "-DNDEBUG", "-fdata-sections",
                "-ffunction-sections", "-Wall", "-Wextra", "-Werror", "-I" + str(header),
                *cflags, "-c", str(source), "-o", str(obj)], cwd=build, check=True)
link[archives[0]] = str(obj)
link[link.index("-o") + 1] = str(probe)
subprocess.run([*link, "-lwayland-client", "-lcairo"], cwd=build, check=True)
if digest(standard) != before or b"QA_SOFT created" not in probe.read_bytes():
    raise RuntimeError("unexpected change to baseline or missing probe marker")
if (build / "ailuniactl").is_file():
    shutil.copy2(build / "ailuniactl", out / "ailuniactl")
for file in (standard, probe, source, here / "soft5-shapes.h", here / "soft5-images.h"):
    print(digest(file), file)
