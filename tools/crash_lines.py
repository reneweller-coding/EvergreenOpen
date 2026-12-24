"""
Turns the calls in a crash.log ("Evergreen.exe+0x1234") into functions and source lines.

  python tools/crash_lines.py crash.log [--symbols DIR]

DIR holds what the packages' build kept: Evergreen.exe with Evergreen.pdb (Windows), Evergreen.debug (Linux), libmain.debug
(Android). Default: dist/symbols/<the version in the log>, else this copy's own build. The symbols must be of the very build that
crashed. Windows' own debugging library reads the PDB; for the others addr2line in WSL.
"""
import argparse, ctypes, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def windows(folder, offsets):
    """offset -> text, with dbghelp.dll."""
    from ctypes import wintypes as w
    dbg = ctypes.WinDLL("dbghelp", use_last_error=True)

    class Symbol(ctypes.Structure):
        _fields_ = [("SizeOfStruct", w.ULONG), ("TypeIndex", w.ULONG), ("Reserved", ctypes.c_uint64 * 2), ("Index", w.ULONG), ("Size", w.ULONG),
                    ("ModBase", ctypes.c_uint64), ("Flags", w.ULONG), ("Value", ctypes.c_uint64), ("Address", ctypes.c_uint64), ("Register", w.ULONG),
                    ("Scope", w.ULONG), ("Tag", w.ULONG), ("NameLen", w.ULONG), ("MaxNameLen", w.ULONG), ("Name", ctypes.c_char * 512)]

    class Line(ctypes.Structure):
        _fields_ = [("SizeOfStruct", w.DWORD), ("Key", ctypes.c_void_p), ("LineNumber", w.DWORD), ("FileName", ctypes.c_char_p), ("Address", ctypes.c_uint64)]

    me, base, out = ctypes.c_void_p(0x1234), 0x10000000, {}
    dbg.SymSetOptions(0x00000010 | 0x00000002)   # lines, undecorated names
    dbg.SymInitialize(me, folder.encode(), False)
    dbg.SymLoadModuleEx.restype = ctypes.c_uint64
    dbg.SymLoadModuleEx.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint64, w.DWORD, ctypes.c_void_p, w.DWORD]
    if not dbg.SymLoadModuleEx(me, None, f"{folder}/Evergreen.exe".encode(), None, base, 0, None, 0):
        sys.exit(f"no Evergreen.exe with its PDB in {folder}")
    dbg.SymFromAddr.argtypes = [ctypes.c_void_p, ctypes.c_uint64, ctypes.POINTER(ctypes.c_uint64), ctypes.POINTER(Symbol)]
    dbg.SymGetLineFromAddr64.argtypes = [ctypes.c_void_p, ctypes.c_uint64, ctypes.POINTER(w.DWORD), ctypes.POINTER(Line)]
    for o in offsets:
        s, l, d, d64 = Symbol(), Line(), w.DWORD(), ctypes.c_uint64()
        s.SizeOfStruct, s.MaxNameLen, l.SizeOfStruct = 88, 511, ctypes.sizeof(Line)
        name = s.Name.decode(errors="replace") if dbg.SymFromAddr(me, base + o, ctypes.byref(d64), ctypes.byref(s)) else "?"
        where = f"{os.path.basename(l.FileName.decode(errors='replace'))}:{l.LineNumber}" if dbg.SymGetLineFromAddr64(me, base + o, ctypes.byref(d), ctypes.byref(l)) else ""
        out[o] = f"{name}  {where}"
    dbg.SymCleanup(me)
    return out


def elf(path, offsets):
    """offset -> text, with addr2line."""
    path = os.path.abspath(path)
    p = "/mnt/" + path[0].lower() + path[2:].replace("\\", "/")
    r = subprocess.run(["wsl", "-d", "Ubuntu-22.04", "--", "addr2line", "-f", "-C", "-s", "-e", p] + [hex(o) for o in offsets], capture_output=True, text=True)
    lines = r.stdout.splitlines()
    if len(lines) < 2 * len(offsets):
        sys.exit(r.stderr or "addr2line said nothing")
    return {o: f"{lines[2 * k]}  {lines[2 * k + 1]}" for k, o in enumerate(offsets)}


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("log")
    a.add_argument("--symbols", default="")
    o = a.parse_args()
    text = open(o.log, encoding="utf-8", errors="replace").read().splitlines()
    version = next((m.group(1) for l in text if (m := re.search(r"Evergreen Open ([\d.]+)", l))), "")
    folder = o.symbols or f"{ROOT}/dist/symbols/{version}"
    if not os.path.isdir(folder):
        folder = f"{ROOT}/build/msvc/Release"
    print(f"symbols: {folder}")
    call = re.compile(r"^  (\S+)\+0x([0-9a-f]+)$")
    calls = [(m.group(1), int(m.group(2), 16)) for l in text if (m := call.match(l))]
    names = {}
    for module, reader in (("Evergreen.exe", lambda x: windows(folder, x)), ("Evergreen", lambda x: elf(f"{folder}/Evergreen.debug", x)), ("libmain.so", lambda x: elf(f"{folder}/libmain.debug", x))):
        # A return address points behind its call: one byte back is the call's own line (not for the first, where it crashed).
        first = next((c for c in calls), None)
        mine = [off if (mod, off) == first else off - 1 for mod, off in calls if mod == module]
        if mine:
            for k, v in reader(mine).items():
                names[(module, k)] = v
    first = True
    for l in text:
        m = call.match(l)
        if m:
            off = int(m.group(2), 16)
            l += "   " + names.get((m.group(1), off if first else off - 1), "")
            first = False
        print(l.rstrip())
