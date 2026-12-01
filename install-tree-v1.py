#!/usr/bin/env python3
"""Check or publish a completed GCC installation tree."""
import os
from pathlib import Path
import shutil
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


def main():
    mode, src, dst = sys.argv[1:]
    src, dst = Path(src), Path(dst)
    if mode == "check":
        # Output the first actual unwritable destination directory.
        for path in [src, *entries(src)]:
            out = dst / path.relative_to(src)
            parent = out if path.is_dir() and not path.is_symlink() else out.parent
            if not writable(parent):
                print(parent)
                return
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
        with tempfile.TemporaryDirectory(prefix=".gcc-install-v1.",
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
