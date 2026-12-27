"""Show or change the Steam development App ID used by UE and Win64 builds."""
from pathlib import Path
import argparse
import configparser
import re

ENGINE = Path(__file__).resolve().parents[1] / "Config" / "DefaultEngine.ini"


def configured(data: bytes, target: int | None) -> tuple[int, bytes]:
    # Preserve the original engine INI, including repeated array keys, BOM
    # and CRLF. Only the existing SteamDevAppId number can change.
    parser = configparser.ConfigParser(interpolation=None, strict=False, allow_no_value=True)
    parser.read_string(data.decode("utf-8-sig"))
    current = parser.getint("OnlineSubsystemSteam", "SteamDevAppId")
    if not 0 < current < 2**31:
        raise ValueError("Invalid SteamDevAppId in Config/DefaultEngine.ini")
    if target is None:
        return current, data
    if not 0 < target < 2**31:
        raise ValueError("Use a positive Steam App ID that fits UE's signed integer field")
    pattern = rb"(?im)^([ \t]*SteamDevAppId[ \t]*=[ \t]*)[0-9]+(?=[ \t]*\r?$)"
    changed, count = re.subn(pattern, lambda m: m[1]+str(target).encode("ascii"), data)
    if count != 1 or configured(changed, None)[0] != target:
        raise ValueError("Expected one SteamDevAppId in the Steam section")
    return target, changed


def main() -> None:
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("appid", type=int, nargs="?", help="new App ID, or omit to check the current one")
    args.add_argument("--dry-run", action="store_true")
    values = args.parse_args()
    old = ENGINE.read_bytes()
    try:
        appid, new = configured(old, values.appid)
    except (ValueError, configparser.Error) as error:
        args.error(str(error))
    if new != old and not values.dry_run:
        ENGINE.write_bytes(new)
        print("Restart the editor and run Build-RivWay.cmd for the packaged game.")
    print(f"SteamDevAppId={appid}  (Config/DefaultEngine.ini)")


if __name__ == "__main__":
    main()
