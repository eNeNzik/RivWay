"""Regression check for the Win64 archive allowlist. No UE or Steam needed."""

from pathlib import Path
from runpy import run_path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

tools = run_path(str(Path(__file__).resolve().parents[1] / "Tools" / "archive_windows.py"))
payload, verify = tools["payload"], tools["verify"]
steam = "Engine/Binaries/ThirdParty/Steamworks/Steamv164/Win64/steam_api64.dll"
names = sorted(tools["runtime"] | {steam})
private = ("RivWay/Saved/SaveGames/Offline/Career.rws", "RivWay/Saved/Config/User.ini",
           "RivWay/Saved/Logs/RivWay.log", "RivWay/Saved/Screenshots/sample.png",
           "RivWay/Binaries/Win64/steam_appid.txt", "unused.dll")


def rejected(test, *args):
    try:
        test(*args)
    except RuntimeError:
        return
    raise AssertionError("Unexpectedly accepted an invalid build")


with TemporaryDirectory() as folder:
    root = Path(folder) / "Windows"
    manifest = root / "Manifest_NonUFSFiles_Win64.txt"
    for item in names + list(tools["containers"]) + list(private):
        path = root / item
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(item.encode("utf-8"))

    def stage(files):
        manifest.write_text("\n".join(f"{name}\t2026-12-27" for name in files), encoding="utf-8-sig")
        return dict(payload(root))

    valid = stage(names)
    assert len(valid) == len(names) + len(tools["containers"])
    assert not any(tools["prefix"] + item in valid for item in private)
    rejected(stage, names + ["RivWay.exe"])
    for required in (steam, "RivWay/Binaries/Win64/AudioCredits.txt", "RivWay/Binaries/Win64/VehicleCredits.txt"):
        assert tools["prefix"] + required in valid
        rejected(stage, [s for s in names if s != required])
    for bad in (*private, "RivWay/Binaries/Win64/../private.dll", "RivWay/Binaries/Win64/Saved/test.json"):
        rejected(stage, names + [bad])
    out = Path(folder) / "RivWay.zip"
    with ZipFile(out, "w") as archive:
        for name, source in valid.items():
            archive.write(source, name)
    verify(out, valid)
    (root / "RivWay.exe").write_bytes(b"changed")
    rejected(verify, out, valid)
    with ZipFile(out, "a") as archive:
        archive.writestr("unrelated.log", b"")
    rejected(verify, out, valid)

print("Portable PASS: both executables, Steam API, asset credits, containers, no user data, archive matches build")
