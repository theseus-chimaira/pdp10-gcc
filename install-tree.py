#!/usr/bin/env python3
"""Check or publish a completed GCC installation tree."""
from itertools import chain
import os
from pathlib import Path
import shutil
import shlex
import subprocess
import stat
import sys
import tempfile


def writable(path):
    while not path.exists():
        if path.is_symlink() or path == path.parent:
            return False
        path = path.parent
    return path.is_dir() and os.access(path, os.W_OK | os.X_OK)


def entries(root):
    for directory, dirs, files in os.walk(root, followlinks=False):
        for name in sorted(dirs + files):
            path = Path(directory) / name
            yield path
        dirs[:] = [name for name in sorted(dirs)
                   if not (Path(directory) / name).is_symlink()]


def blocked_directory(src, dst):
    for path in chain((src,), entries(src)):
        out = dst / path.relative_to(src)
        parent = out if path.is_dir() and not path.is_symlink() else out.parent
        if not writable(parent):
            return parent
    return None


def publish(src, dst):
    """Select privilege for publication only, never for a build."""
    mode = os.environ.get("PDP10_INSTALL_PRIV", "auto")
    if mode not in ("auto", "always", "never"):
        raise SystemExit("PDP10_INSTALL_PRIV must be auto, always or never")
    blocked = blocked_directory(src, dst)
    if mode == "never" and blocked is not None:
        raise SystemExit("installation destination is not writable: " + str(blocked))
    cmd = [sys.executable, str(Path(__file__).resolve()), "install",
           str(src), str(dst)]
    if os.geteuid() == 0 or mode == "never" or (mode == "auto" and blocked is None):
        subprocess.run(cmd, check=True)
        return
    providers = [shlex.split(os.environ.get(key, key.lower()))
                 for key in ("DOAS", "SUDO")]
    providers = [p for p in providers if p and shutil.which(p[0])]
    for options in (["-n"], []):
        for provider in providers:
            privilege = provider + options
            kw = {"stderr": subprocess.DEVNULL} if options else {}
            if subprocess.run(privilege + ["true"], **kw).returncode == 0:
                subprocess.run(privilege + cmd, check=True)
                return
    raise SystemExit("installation requires authorized doas or sudo")


def main():
    mode, src, dst = sys.argv[1:]
    src, dst = Path(src), Path(dst)
    if mode == "check":
        blocked = blocked_directory(src, dst)
        if blocked is not None:
            print(blocked)
        return
    if mode == "publish":
        publish(src, dst)
        return
    if mode != "install":
        raise SystemExit("invalid mode")
    dst.mkdir(parents=True, exist_ok=True)
    for path in entries(src):
        out = dst / path.relative_to(src)
        if path.is_dir() and not path.is_symlink():
            out.mkdir(exist_ok=True)
            continue
        if out.is_dir() and not out.is_symlink():
            raise SystemExit("refusing to replace directory " + str(out))
        with tempfile.TemporaryDirectory(prefix=".gcc-install.",
                                         dir=out.parent) as tmp:
            new = Path(tmp) / "file"
            if path.is_symlink():
                new.symlink_to(os.readlink(path))
            elif path.is_file():
                shutil.copyfile(path, new)
                new.chmod(stat.S_IMODE(path.stat().st_mode))
            else:
                raise SystemExit("unsupported staged file: " + str(path))
            os.replace(new, out)


if __name__ == "__main__":
    main()
