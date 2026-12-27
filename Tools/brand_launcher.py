"""Validate the Win64 game resources and brand Unreal's bootstrap launcher."""

from argparse import ArgumentParser
import ctypes as ct
from pathlib import Path
from shutil import copyfile
from struct import unpack_from
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
base = root.parent / "RivWay-Win64/Windows"
launcher = base / "RivWay.exe"
game = base / "RivWay/Binaries/Win64/RivWay.exe"
icon = root / "Build/Windows/Application.ico"

kernel = ct.WinDLL("kernel32", use_last_error=True)
P, U, W = ct.c_void_p, ct.c_uint32, ct.c_wchar_p
LANG = 1033
RT_ICON, RT_GROUP_ICON, RT_VERSION = 3, 14, 16
LAUNCH_ICON, GAME_ICON = 101, 123


def api(name, ret, *args):
    call = getattr(kernel, name)
    call.argtypes, call.restype = args, ret
    return call


load = api("LoadLibraryExW", P, W, P, U)
find = api("FindResourceExW", P, P, P, P, ct.c_ushort)
size = api("SizeofResource", U, P, P)
get = api("LoadResource", P, P, P)
lock = api("LockResource", P, P)
free = api("FreeLibrary", U, P)
begin = api("BeginUpdateResourceW", P, W, U)
write = api("UpdateResourceW", U, P, P, P, ct.c_ushort, P, U)
end = api("EndUpdateResourceW", U, P, U)
query = ct.WinDLL("version", use_last_error=True).VerQueryValueW
query.argtypes = P, W, ct.POINTER(P), ct.POINTER(U)
query.restype = U


def required(value):
    if not value:
        raise ct.WinError(ct.get_last_error())
    return value


def resource(module, kind, name):
    item = required(find(module, kind, name, LANG))
    address = required(lock(required(get(module, item))))
    return ct.string_at(address, required(size(module, item)))


def branding(path, group):
    module = required(load(str(path), None, 2))  # LOAD_LIBRARY_AS_DATAFILE
    try:
        return resource(module, RT_VERSION, 1), resource(module, RT_GROUP_ICON, group)
    finally:
        free(module)


def check_name(path, data):
    names = {"ProductName": "RivWay", "FileDescription": "RivWay",
             "InternalName": "RivWay", "OriginalFilename": "RivWay.exe"}
    for field, expected in names.items():
        value, length = P(), U()
        key = fr"\StringFileInfo\040904b0\{field}"
        if not query(data, key, ct.byref(value), ct.byref(length)) or ct.wstring_at(value) != expected:
            raise ValueError(f"{path} has an unexpected {field}")


def verify(path, groups):
    source = icon.read_bytes()
    reserved, kind, count = unpack_from("<HHH", source)
    if reserved or kind != 1 or count < 1:
        raise ValueError("Invalid Application.ico")
    module = required(load(str(path), None, 2))
    try:
        check_name(path, resource(module, RT_VERSION, 1))
        for group in groups:
            data = resource(module, RT_GROUP_ICON, group)
            if unpack_from("<HHH", data) != (0, 1, count):
                raise ValueError(f"Invalid group {group} in {path}")
            for n in range(count):
                entry = unpack_from("<BBBBHHII", source, 6 + n * 16)
                header = unpack_from("<BBBBHHIH", data, 6 + n * 14)
                length, offset = entry[-2:]
                if (entry[:-1] != header[:-1] or not length or offset + length > len(source) or
                        resource(module, RT_ICON, header[-1]) != source[offset:offset+length]):
                    raise ValueError(f"{path} group {group}, frame {n} does not match Application.ico")
    finally:
        free(module)
    print(f"RivWay Win64 PASS | {path} | name and {count} icon sizes | groups {groups}")


def brand():
    version, _ = branding(game, GAME_ICON)
    old, primary = branding(launcher, LAUNCH_ICON)
    _, secondary = branding(launcher, GAME_ICON)
    if old == version and primary == secondary:
        return
    if old != version and "BootstrapPackagedGame".encode("utf-16le") not in old:
        raise ValueError("Expected UE packaged launcher")
    # UAT replaces RT_ICON resources and adds group 101. The stub's group 123
    # can still refer to obsolete offsets and frame sizes. Reuse the new
    # directory in both groups so extracting the second icon is safe too.
    with TemporaryDirectory(dir=base) as tmp:
        target = Path(tmp) / launcher.name
        copyfile(launcher, target)
        update = required(begin(str(target), 0))
        try:
            required(write(update, RT_VERSION, 1, LANG, version, len(version)))
            required(write(update, RT_GROUP_ICON, GAME_ICON, LANG, primary, len(primary)))
        except Exception:
            end(update, 1)
            raise
        required(end(update, 0))
        verify(target, (LAUNCH_ICON, GAME_ICON))
        target.replace(launcher)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", help="read both executables without editing")
    args = parser.parse_args()
    verify(game, (GAME_ICON,))
    if not args.verify:
        brand()
    verify(launcher, (LAUNCH_ICON, GAME_ICON))
    if branding(launcher, LAUNCH_ICON)[0] != branding(game, GAME_ICON)[0]:
        raise ValueError("Version details differ between the launcher and the game")


if __name__ == "__main__":
    main()
