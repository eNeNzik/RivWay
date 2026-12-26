"""Copy the game's own Windows version details to its UE bootstrap launcher."""
from ctypes import WinDLL, c_void_p, c_wchar_p, c_uint32, c_ushort, string_at, WinError, get_last_error
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

base=Path(__file__).resolve().parents[2]/'RivWay-Win64/Windows'
launcher=base/'RivWay.exe'
game=base/'RivWay/Binaries/Win64/RivWay.exe'
kernel=WinDLL('kernel32',use_last_error=True)
def api(name,ret,*args):
    call=getattr(kernel,name)
    call.argtypes=args
    call.restype=ret
    return call
P=c_void_p
U=c_uint32
W=c_wchar_p
load=api('LoadLibraryExW',P,W,P,U)
find=api('FindResourceExW',P,P,P,P,c_ushort)
size=api('SizeofResource',U,P,P)
get=api('LoadResource',P,P,P)
lock=api('LockResource',P,P)
free=api('FreeLibrary',U,P)
begin=api('BeginUpdateResourceW',P,W,U)
write=api('UpdateResourceW',U,P,P,P,c_ushort,P,U)
end=api('EndUpdateResourceW',U,P,U)
def required(value):
    if not value: raise WinError(get_last_error())
    return value
def version(path):
    module=required(load(str(path),None,2))
    try:
        resource=required(find(module,16,1,1033))
        return string_at(required(lock(required(get(module,resource)))),required(size(module,resource)))
    finally:free(module)
def main():
    data=version(game)
    if 'RivWay.exe'.encode('utf-16le') not in data:raise ValueError('Unexpected game version resource')
    old=version(launcher)
    if data==old:return
    if 'BootstrapPackagedGame'.encode('utf-16le') not in old:raise ValueError('Expected UE packaged launcher')
    with TemporaryDirectory(dir=base) as tmp:
        target=Path(tmp)/launcher.name
        copyfile(launcher,target)
        update=required(begin(str(target),0))
        try:
            required(write(update,16,1,1033,data,len(data)))
        except Exception:
            end(update,1)
            raise
        required(end(update,0))
        if version(target)!=data: raise ValueError('Launcher metadata did not match')
        target.replace(launcher)
    print('Launcher and game version details match.')
if __name__=='__main__':main()
