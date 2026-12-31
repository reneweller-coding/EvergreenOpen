"""
Packs what was built into dist/ and checks every package against assets/.

  python tools/pack.py [windows] [linux] [android] [--check] [--replace]

  windows   build/msvc/Release/Evergreen.exe                          -> EvergreenOpen-<version>-windows-x64.zip
  linux     bin/linux/Evergreen (tools/build_linux.sh)                -> EvergreenOpen-<version>-linux-x86_64.tar.gz
  android   bin/android/EvergreenOpen-release.apk (tools/sign_android.ps1), else the test one, which then says so in its name
                                                                      -> EvergreenOpen-<version>-android.apk / -android-test.apk
  --check     look at the packages of this version only, make none
  --replace   overwrite a package that is there already (otherwise it stays and the run fails)

Nothing named: windows and linux and android. The symbols (tools/crash_lines.py) go to dist/symbols/<version>/. The programs
must be of this very version; the players' readme comes from package/.
"""
import argparse, io, os, re, shutil, subprocess, sys, tarfile, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
DIST = f"{ROOT}/dist"
VERSION = re.search(r"project\( Evergreen VERSION ([\d.]+)", open(f"{ROOT}/CMakeLists.txt", encoding="utf-8").read()).group(1)
bad = []


def assets():
    out = {}
    for folder, _, files in os.walk(f"{ROOT}/assets"):
        for f in files:
            p = os.path.join(folder, f)
            out[os.path.relpath(p, ROOT).replace("\\", "/")] = os.path.getsize(p)
    return out


TEXTS = {"LIESMICH.txt": "package/LIESMICH.txt", "README.txt": "package/README.txt", "LICENSE.txt": "LICENSE", "CREDITS.txt": "docs/CREDITS.txt"}


def readme(name, newline):
    t = open(f"{ROOT}/{TEXTS[name]}", encoding="utf-8").read().replace("@VERSION@", VERSION)
    return ("\ufeff" if newline == "\r\n" else "").encode("utf-8") + t.replace("\n", newline).encode("utf-8")   # the BOM is for Windows' editor


def fresh(path):
    if os.path.exists(path) and not o.replace:
        sys.exit(f"{path} is there already (--replace)")
    os.makedirs(DIST, exist_ok=True)
    return path


def holds(path):
    """The program carries this version (its own text), so nothing old is packed by mistake."""
    if f"Evergreen Open {VERSION}".encode() not in open(path, "rb").read():
        sys.exit(f"{path} is not version {VERSION}: build it first")


def keep(files):
    os.makedirs(f"{DIST}/symbols/{VERSION}", exist_ok=True)
    for f in files:
        shutil.copy2(f, f"{DIST}/symbols/{VERSION}/")


def check(path, have, rest):
    miss = [a for a in ASSETS if have.get(a) != ASSETS[a]]
    extra = [h for h in have if h not in ASSETS]
    print(f"{os.path.basename(path)}: {os.path.getsize(path) / 1e6:.1f} MB, {len(have)} asset files, missing or different {len(miss)} {miss[:4]}, extra {len(extra)} {extra[:4]}")
    print("   besides:", rest)
    if miss or extra:
        bad.append(path)


def windows():
    top, path, exe = f"EvergreenOpen-{VERSION}-windows-x64", f"{DIST}/EvergreenOpen-{VERSION}-windows-x64.zip", f"{ROOT}/build/msvc/Release/Evergreen.exe"
    if not o.check:
        holds(exe)
        with zipfile.ZipFile(fresh(path), "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            z.write(exe, f"{top}/Evergreen.exe")
            for r in TEXTS:
                z.writestr(f"{top}/{r}", readme(r, "\r\n"))
            for a in sorted(ASSETS):
                z.write(f"{ROOT}/{a}", f"{top}/{a}")
        keep([exe, exe[:-3] + "pdb"])
    z = zipfile.ZipFile(path)
    if z.testzip():
        bad.append(path)
    items = [i for i in z.infolist() if not i.is_dir()]
    check(path, {i.filename.split("/", 1)[1]: i.file_size for i in items if "/assets/" in i.filename}, [i.filename for i in items if "/assets/" not in i.filename])


def linux():
    top, path, exe = f"EvergreenOpen-{VERSION}-linux-x86_64", f"{DIST}/EvergreenOpen-{VERSION}-linux-x86_64.tar.gz", f"{ROOT}/bin/linux/Evergreen"
    if not o.check:
        holds(exe)

        def plain(t, mode=0o644):
            t.uid = t.gid = 0
            t.uname = t.gname = ""
            t.mode = mode
            return t

        with tarfile.open(fresh(path), "w:gz") as t:
            t.add(exe, f"{top}/Evergreen", filter=lambda i: plain(i, 0o755))
            for r in TEXTS:
                text = readme(r, "\n")
                info = tarfile.TarInfo(f"{top}/{r}")
                info.size, info.mtime = len(text), int(os.path.getmtime(f"{ROOT}/{TEXTS[r]}"))
                t.addfile(plain(info), io.BytesIO(text))
            for a in sorted(ASSETS):
                t.add(f"{ROOT}/{a}", f"{top}/{a}", filter=plain)
        keep([f"{ROOT}/bin/linux/symbols/Evergreen.debug"])
    items = [i for i in tarfile.open(path).getmembers() if i.isfile()]
    check(path, {i.name.split("/", 1)[1]: i.size for i in items if "/assets/" in i.name}, [(i.name, oct(i.mode)) for i in items if "/assets/" not in i.name])


def android():
    signed, test = f"{ROOT}/bin/android/EvergreenOpen-release.apk", f"{ROOT}/bin/android/EvergreenOpen.apk"
    real = os.path.exists(signed)
    path = f"{DIST}/EvergreenOpen-{VERSION}-android{'' if real else '-test'}.apk"
    if not o.check:
        apk = signed if real else test
        for lib in (n for n in zipfile.ZipFile(apk).namelist() if n.endswith("libmain.so")):
            if f"Evergreen Open {VERSION}".encode() not in zipfile.ZipFile(apk).read(lib):
                sys.exit(f"{apk} is not version {VERSION}: build it first")
        shutil.copyfile(apk, fresh(path))
        for abi in os.listdir(f"{ROOT}/bin/android/symbols"):
            os.makedirs(f"{DIST}/symbols/{VERSION}/{abi}", exist_ok=True)
            shutil.copy2(f"{ROOT}/bin/android/symbols/{abi}/libmain.debug", f"{DIST}/symbols/{VERSION}/{abi}/")
    z = zipfile.ZipFile(path)
    if z.testzip():
        bad.append(path)
    items = [i for i in z.infolist() if not i.is_dir()]
    check(path, {i.filename[7:]: i.file_size for i in items if i.filename.startswith("assets/")}, [i.filename for i in items if not i.filename.startswith(("assets/", "res/"))])


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("what", nargs="*")
    a.add_argument("--check", action="store_true")
    a.add_argument("--replace", action="store_true")
    o = a.parse_args()
    makers = {"windows": windows, "linux": linux, "android": android}
    if any(w not in makers for w in o.what):
        sys.exit(__doc__)
    ASSETS = assets()
    print(f"version {VERSION}, {len(ASSETS)} asset files, {sum(ASSETS.values()) / 1e6:.1f} MB")
    for w in o.what or makers:
        makers[w]()
    sys.exit(f"NOT RIGHT: {bad}" if bad else 0)
