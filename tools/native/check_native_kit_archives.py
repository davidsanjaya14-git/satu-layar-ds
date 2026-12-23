"""Reject non-standalone static archives in a packaged Native Builder kit."""

import argparse
from contextlib import contextmanager
from pathlib import Path
import tarfile
import zipfile


@contextmanager
def archive_members(path):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            yield (
                (entry.filename, archive.open(entry))
                for entry in archive.infolist()
                if not entry.is_dir() and entry.filename.endswith(".a")
            )
    else:
        with tarfile.open(path) as archive:
            yield (
                (entry.name, archive.extractfile(entry))
                for entry in archive
                if entry.isfile() and entry.name.endswith(".a")
            )


def check(path):
    count = 0
    errors = []
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            names = set(archive.namelist())
        if "windows-kit/plat/lib/libsim.a" in names:
            required = {
                "plat/plat_build_win.py",
                "hgss/hgss_build_win.py",
                "windows-kit/eidos/fulldex/native_build.py",
                "windows-kit/llvm-mingw/bin/x86_64-w64-mingw32-clang.exe",
            }
            errors.extend(f"{path}: missing {name}" for name in sorted(required - names))
    with archive_members(path) as members:
        for name, stream in members:
            count += 1
            with stream:
                if stream.read(8) != b"!<arch>\n":
                    errors.append(f"{path}: {name} is not a standalone archive")
    if not count:
        errors.append(f"{path}: no static archives found")
    if not errors:
        print(f"{path}: checked {count} standalone static archives")
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("packages", nargs="+", type=Path)
    args = parser.parse_args()
    errors = [error for path in args.packages for error in check(path)]
    if errors:
        parser.exit(1, "\n".join(errors) + "\n")


if __name__ == "__main__":
    main()
