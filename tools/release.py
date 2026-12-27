"""Package data and build inputs separately. Run from the repository root."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
roles = ["idle", "walk1", "walk2", "walk3", "walk4", "tap", "grab", "call", "sit", "sleep", "dizzy", "jump"]
files = [dist/"使用说明.txt",dist/"chirp.wav"]
roles+=["crouch","launch","slide","land","right"]
for stem in ("push","look","laugh","sit","lie","hear","comic","cheer","hold"):
    roles += [stem+str(i) for i in range(1,9 if stem in ("laugh","comic") else 5)]
assert len(set(roles))==61
files += [dist/"Characters"/"Nailoong"/(pose+".png") for pose in roles]
exe = dist / "TailCursor.exe"

def make(name, inputs, base):
    target = root / (name + ".zip")
    with ZipFile(target,"w",compression=ZIP_DEFLATED,compresslevel=9) as z:
        for p in inputs:
            assert p.is_file() and p.stat().st_size, p
            z.write(p, "TailCursor/"+p.relative_to(base).as_posix())
    with ZipFile(target,"r") as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(inputs)
        for p in inputs:
            assert z.read("TailCursor/"+p.relative_to(base).as_posix()) == p.read_bytes()
    print(target.name, target.stat().st_size, len(inputs), "files, byte check OK")

make("TailCursor-Windows-x64",[exe]+files,dist)
src = [root/"build.cmd",root/"README.md",root/"art"/"prompts.md"]
src += [root/p for p in ("Preview.gif","Idle.gif","Glance.gif")]
src += [root/"art"/p for p in ("Nailoong.png","Idle.png","Moves.png","Rest.png","Acting.png","Arms.png")]
src += sorted(p for p in (root/"src").iterdir() if p.suffix in (".cpp",".h",".rc",".ico",".manifest"))
src += sorted(p for p in (root/"tools").iterdir() if p.suffix in (".cpp",".cjs",".py"))
make("TailCursor-Source",src+files,root)
