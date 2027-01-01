"""Package only runtime files from a successful Build-RivWay.cmd run."""

from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path, PurePosixPath
from subprocess import run
from sys import executable
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile

project = Path(__file__).resolve().parents[1]
output = project.parent / "RivWay-Win64"
windows = output / "Windows"
target = output / "RivWay-Win64.zip"
prefix = "RivWay-Win64/"
containers = {
    "RivWay/Content/Paks/RivWay-Windows." + suffix
    for suffix in ("pak", "utoc", "ucas")
} | {"RivWay/Content/Paks/global.utoc", "RivWay/Content/Paks/global.ucas"}
runtime = {
    "RivWay.exe",
    "RivWay/Binaries/Win64/RivWay.exe",
    "RivWay/Binaries/Win64/AudioCredits.txt",
    "RivWay/Binaries/Win64/VehicleCredits.txt",
    "Engine/Config/StagedBuild_RivWay.ini",
    "Engine/Content/Renderer/TessellationTable.bin",
    "Engine/Content/Slate/Cursor/invisible.cur",
    "Engine/Plugins/NNE/NNERuntimeORT/Binaries/ThirdParty/Onnxruntime/Win64/onnxruntime.dll",
    "NOTICES.txt",
}


def payload(root):
    # Do not glob the user's install. Launches add logs, screenshots,
    # local config, Steam test files and crash reports beside the build.
    lines = (root / "Manifest_NonUFSFiles_Win64.txt").read_text(encoding="utf-8-sig").splitlines()
    names = {line.split("\t")[0].replace("\\", "/") for line in lines}
    if len(names) != len(lines) or len({s.casefold() for s in names}) != len(names):
        raise RuntimeError("Duplicate paths in the staging manifest")
    missing = runtime - names
    if missing:
        raise RuntimeError(f"Missing runtime files in the staging manifest: {sorted(missing)}")
    if not any(name.endswith("/steam_api64.dll") for name in names):
        raise RuntimeError("Steam runtime missing from staging manifest")
    for name in sorted(names | containers):
        rel = PurePosixPath(name)
        library = (name.startswith(("Engine/Binaries/ThirdParty/", "RivWay/Binaries/Win64/"))
                   and rel.suffix.lower() in (".dll", ".json"))
        if (name not in (runtime | containers) and not library) or (
                ".." in rel.parts or ":" in name or "saved" in name.lower().split("/")):
            raise RuntimeError(f"Unexpected runtime entry {name!r}")
        source = (root / name).resolve(strict=True)
        if not source.is_file() or not source.is_relative_to(root.resolve()):
            raise RuntimeError(f"Staged file outside the runtime directory: {name}")
        yield prefix + name, source


def digest(file):
    value = sha256()
    for block in iter(lambda: file.read(1024 * 1024), b""):
        value.update(block)
    return value.digest()


def verify(path, files):
    with ZipFile(path) as archive:
        if archive.namelist() != list(files):
            raise RuntimeError("Unexpected or missing files in archive")
        for name, source in files.items():
            with archive.open(name) as a, source.open("rb") as b:
                if digest(a) != digest(b):
                    raise RuntimeError(f"Archive differs from the current build: {name}")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="read and verify the existing archive")
    args = parser.parse_args()
    run([executable, "-I", str(project / "Tools" / "brand_launcher.py"), "--verify"], check=True)
    files = dict(payload(windows))
    if args.verify:
        verify(target, files)
    else:
        with TemporaryDirectory(dir=output) as tmp:
            archive_path = Path(tmp) / target.name
            with ZipFile(archive_path, "w", ZIP_DEFLATED, compresslevel=6) as archive:
                for name, source in files.items():
                    archive.write(source, name)
            verify(archive_path, files)
            archive_path.replace(target)
    with target.open("rb") as file:
        print(f"RivWay portable PASS | {len(files)} files | {target.stat().st_size} bytes | {target}")
        print(f"SHA256 {digest(file).hex()}")


if __name__ == "__main__":
    main()
