"""
All checks of one working copy: the suites (ctest) and the shaders for ES and desktop, side by side.

  python tools/check_all.py [-j N] [--only REGEX]

Only one working copy at a time runs its suites: the others wait at a lock in the main folder's work/, so that several
branches together do not overload the computer. Ends with 0 when everything holds; failed suites are printed in full.
"""
import argparse, os, subprocess, sys, tempfile, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOCK = "G:/Tools/Games/Golf/work/checks.lock"


def alive(pid):
    out = subprocess.run(["tasklist", "/FI", f"PID eq {pid}", "/NH"], capture_output=True, text=True).stdout
    return str(pid) in out


def lock():
    os.makedirs(os.path.dirname(LOCK), exist_ok=True)
    told = False
    while True:
        try:
            fd = os.open(LOCK, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
            os.write(fd, str(os.getpid()).encode())
            os.close(fd)
            return
        except (FileExistsError, PermissionError):
            try:
                pid = open(LOCK).read().strip()
                if pid and not alive(pid):
                    os.remove(LOCK)   # its owner is gone
                    continue
            except OSError:
                pass
            if not told:
                print("waiting: another working copy runs its checks", flush=True)
                told = True
            time.sleep(2)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("-j", type=int, default=14)
    a.add_argument("--only", default="")
    o = a.parse_args()
    exe = f"{ROOT}/bin/msvc/Evergreen.exe"
    lock()
    try:
        t0 = time.time()
        with tempfile.TemporaryDirectory() as tmp:
            shaders = {g: subprocess.Popen([exe, "--shader-check", "--glsl", g, "--mute", "--settings-dir", f"{tmp}/{g}"],
                                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace") for g in ("es", "desktop")}
            cmd = ["ctest", "--test-dir", f"{ROOT}/build/msvc", "-C", "Release", "-j", str(o.j), "--output-on-failure"]
            if o.only:
                cmd += ["-R", o.only]
            r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
            lines = r.stdout.splitlines()
            print("\n".join(lines if r.returncode else lines[-4:]))
            bad = r.returncode != 0
            for g, p in shaders.items():
                out, _ = p.communicate()
                last = [l for l in out.splitlines() if "shader check:" in l]
                print(g, last[-1] if last else out[-400:])
                bad = bad or p.returncode != 0
        print(f"{'FAILED' if bad else 'all good'} in {time.time() - t0:.0f} s")
        return 1 if bad else 0
    finally:
        os.remove(LOCK)


sys.exit(main())
