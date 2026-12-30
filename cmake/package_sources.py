"""Build the companion source archive for a CPack release (Python 3.10+)."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
import zipfile


ROOT = Path(__file__).resolve().parents[1]
QT = "6.12.1"
QT_MODULES = {
    "qtbase": "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53",
    "qtimageformats": "20a40732228cf0734c5b2335d4a816c1cab97dcdcc6d13073c0b1065e1c6c608",
    "qtmultimedia": "5a125bc2bede8c6512296e0f3204a9922741fd144fcae7d4a66b3c007bb125e3",
    "qtsvg": "6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1",
    "qttranslations": "5d537a0b849df9a0586fb20435ce232bc3e21e95025134f6ea8f5cc19622158a",
}
MINGW_BUILDS = "0cb18c0ae12f2753de8dfaca26b526a613bb23d0"
TOOLKIT = {
    "ffmpeg": "ffmpeg-ffmpeg-n9.1.tar.gz",
    "mp3lame": "lame-3.100.tar.gz",
    "openh264": "cisco-openh264-v2.7.0.tar.gz",
    "opus": "xiph-opus-v1.6.1.tar.gz",
    "aom": "aom-b141d9c45db236335351c8a4b2a14b3ade27c937.tar.gz",
    "x264": "videolan-x264-b35605ace3ddf7c1a5d67a2eb553f034aef41d55.tar.gz",
    "x265": "Multicorewareinc-x265-4.3.tar.gz",
}


def stream_digest(stream, algorithm="sha256"):
    result = hashlib.new(algorithm)
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        result.update(block)
    return result.hexdigest()


def digest(path, algorithm="sha256"):
    with path.open("rb") as stream:
        return stream_digest(stream, algorithm)


def fetch(cache, name, url, expected):
    path = cache / name
    if not path.exists():
        print(f"Fetching {url}", flush=True)
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            download = Path(tmp) / name
            with urllib.request.urlopen(url, timeout=120) as response, download.open("wb") as out:
                shutil.copyfileobj(response, out)
            if digest(download) != expected:
                raise ValueError(f"SHA-256 mismatch for {url}")
            download.replace(path)
    elif digest(path) != expected:
        raise ValueError(f"SHA-256 mismatch in cache: {path}")
    return path


def runtime_sources(args, cache):
    modules = QT_MODULES.copy()
    if not args.platform.startswith("windows-"):
        # Qt's FFmpeg plugin can pull in Quick and QML even in a Widgets application.
        modules["qtdeclarative"] = "91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc"
    if args.platform.startswith("linux-"):
        modules["qtwayland"] = "226cafcfd3b8c009f178d157d0772f902f6ee693ee39d219aba50eef0473c143"
        yield "playback/nv-codec-headers-12.0.16.1.tar.gz", fetch(
            cache, "nv-codec-headers-12.0.16.1.tar.gz",
            "https://github.com/FFmpeg/nv-codec-headers/releases/download/n12.0.16.1/nv-codec-headers-12.0.16.1.tar.gz",
            "bfb3306f22c169fedcfc5489b344f414089eec796ffd528412677b0c872bc6e2")
    for module, checksum in modules.items():
        name = f"{module}-everywhere-src-{QT}.tar.xz"
        url = f"https://download.qt.io/official_releases/qt/6.12/{QT}/submodules/{name}"
        yield f"qt/{name}", fetch(cache, name, url, checksum)
        options = args.qt_prefix / f"config_{module}.opt"
        if options.is_file():
            yield f"qt/{options.name}", options
    # The Qt supermodule contains the platform-specific FFmpeg provisioning scripts.
    yield f"qt/qt5-{QT}.tar.gz", fetch(
        cache, f"qt5-{QT}.tar.gz", f"https://codeload.github.com/qt/qt5/tar.gz/refs/tags/v{QT}",
        "9e6189575c0763eba3b977bbc458fe04ba6ea7423def9e98194fef6a933c6909")
    yield "qt/public_suffix_list.dat", fetch(
        cache, "public_suffix_list.dat",
        "https://raw.githubusercontent.com/publicsuffix/list/e452c7058d6946bd76952b128c12f5ce87a5acb8/public_suffix_list.dat",
        "5c75b7ea88e26f7940a888a34872345cb85c9484a4d0056c4063525d8c8aa184")
    yield "playback/ffmpeg-9.0.2.tar.gz", fetch(
        cache, "ffmpeg-9.0.2.tar.gz", "https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.gz",
        "84960df915059e8754fef2cd7c9afeb614062b1b5458ec471eecee619ee04e98")
    if args.platform.startswith("windows-"):
        yield "windows/gcc-15.1.0.tar.xz", fetch(
            cache, "gcc-15.1.0.tar.xz", "https://mirrors.kernel.org/gnu/gcc/gcc-15.1.0/gcc-15.1.0.tar.xz",
            "e2b09ec21660f01fecffb715e0120265216943f038d0e48a9868713e54f06cea")
        name = f"mingw-builds-{MINGW_BUILDS}.tar.gz"
        yield f"windows/{name}", fetch(
            cache, name, f"https://codeload.github.com/niXman/mingw-builds/tar.gz/{MINGW_BUILDS}",
            "fc32908aaf47f5a09f9c9610b903abd04bd7f1fd87938b303c5a90ca5773d8b5")


def verify_aom(path, source):
    # vcpkg_from_git produces a local git archive without a fixed gzip checksum.
    contents = hashlib.sha256()
    with tarfile.open(path, "r|gz") as archive:
        if archive.pax_headers.get("comment") != source["downloadLocation"].split("@")[-1]:
            raise ValueError("Unexpected libaom commit")
        for entry in archive:
            if entry.isfile():
                data = archive.extractfile(entry).read()
                contents.update(entry.name.encode() + b"\0" + hashlib.sha256(data).digest())
            elif not entry.isdir():
                raise ValueError(f"Unexpected libaom archive member: {entry.name}")
    if contents.hexdigest() != "0b435f6006dacb2cf54eec8e1d5deab3673b3f83e1ab39466978fe8b4b8497b5":
        raise ValueError("Unexpected libaom source contents")


def toolkit_sources(args, tmp):
    manifest = ROOT / "extensions/ff_toolkit/vcpkg.json"
    baseline = json.loads(manifest.read_text("utf-8"))["builtin-baseline"]
    vcpkg = Path(os.environ["VCPKG_ROOT"])
    downloads = Path(os.environ.get("VCPKG_DOWNLOADS", vcpkg / "downloads"))
    prefix = args.build_dir / "extensions/ff_toolkit/vcpkg_installed" / args.triplet
    if any(not (downloads / name).is_file() for name in TOOLKIT.values()):
        # Binary cache hits can leave the source cache empty. Keep the install tree intact.
        subprocess.run([
            vcpkg / ("vcpkg.exe" if os.name == "nt" else "vcpkg"), "install",
            "--only-downloads", "--binarysource=clear", f"--triplet={args.triplet}",
            f"--host-triplet={args.triplet}", f"--x-manifest-root={manifest.parent}",
            f"--x-install-root={tmp / 'installed'}", f"--x-buildtrees-root={tmp / 'trees'}",
        ], check=True)
    git = ["git", "-C", vcpkg, "-c", "core.autocrlf=false"]
    yield "toolkit/vcpkg.json", manifest
    yield "toolkit/CMakeLists.txt", manifest.with_name("CMakeLists.txt")
    changes = [f"vcpkg baseline {baseline}",
               "Dates are the installed packages' SPDX creation times (UTC).",
               "The following patch files are in the corresponding vcpkg ports.",
               "See portfile.cmake for order, platform conditions and inline edits."]
    tool_hashes = {}
    for port, name in TOOLKIT.items():
        spdx = prefix / "share" / port / "vcpkg.spdx.json"
        record = json.loads(spdx.read_text("utf-8"))
        recipe, binary, source = record["packages"]
        tree = subprocess.check_output([*git, "rev-parse", f"{baseline}:ports/{port}"], text=True).strip()
        if not recipe["downloadLocation"].endswith("@" + tree) or binary["name"] != f"{port}:{args.triplet}":
            raise ValueError(f"Installed {port} does not match {baseline} and {args.triplet}")
        if port == "ffmpeg":
            tool_hashes = {entry["fileName"]: checksum["checksumValue"].lower()
                           for entry in record["files"] for checksum in entry["checksums"]
                           if checksum["algorithm"] == "SHA256"}
        changes.append(f"\n{port} {recipe['versionInfo']}  {record['creationInfo']['created']}")
        changes.extend(f"  ports/{port}/{entry['fileName'][2:]}" for entry in record["files"]
                       if entry["SPDXID"].startswith("SPDXRef-port-file-")
                       and entry["fileName"].endswith((".patch", ".diff", ".diff.in")))
        archive = downloads / name
        if port == "aom":
            verify_aom(archive, source)
        else:
            expected = next(c["checksumValue"] for c in source["checksums"] if c["algorithm"] == "SHA512")
            if digest(archive, "sha512") != expected.lower():
                raise ValueError(f"Source does not match installed {port}: {archive}")
        yield f"toolkit/downloads/{name}", archive
        yield f"toolkit/spdx/{port}.json", spdx
    patch_list = tmp / "patches.txt"
    patch_list.write_text("\n".join(changes) + "\n", encoding="utf-8")
    yield "toolkit/patches.txt", patch_list

    # Include the unmodified ports, patches, build helpers, triplets and licenses.
    recipes = tmp / f"vcpkg-{baseline}.tar.gz"
    subprocess.run([*git, "archive", "--prefix=vcpkg/", "-o", recipes, baseline], check=True)
    yield f"toolkit/{recipes.name}", recipes

    for program in ("ffmpeg", "ffprobe"):
        executable = prefix / "tools/ffmpeg" / (program + (".exe" if os.name == "nt" else ""))
        if digest(executable) != tool_hashes.get(f"./tools/ffmpeg/{executable.name}"):
            raise ValueError(f"Installed {program} does not match the vcpkg build record")
        config = subprocess.check_output([executable, "-hide_banner", "-buildconf"],
                                         stderr=subprocess.STDOUT, text=True, encoding="utf-8")
        # Keep feature selections without publishing local build and user paths.
        flags = [line.strip() for line in config.splitlines()
                 if line.strip().startswith(("--enable-", "--disable-", "--target-os=", "--arch="))]
        if "--enable-gpl" not in flags or "--enable-nonfree" in flags or "--enable-version3" in flags:
            raise ValueError(f"Review changed FFmpeg licensing options in {program}")
        options = tmp / f"{program}.txt"
        options.write_text("\n".join(flags) + "\n", encoding="utf-8")
        yield f"toolkit/{options.name}", options


def package_digest(package, parser):
    if not package.is_file():
        parser.error(f"Run CPack first. Missing {package}")
    checksum = digest(package)
    if checksum != Path(f"{package}.sha256").read_text("utf-8").split()[0]:
        parser.error(f"CPack checksum mismatch for {package}")
    return checksum


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("output", "qt-prefix", "build-dir"):
        parser.add_argument("--" + key, required=True, type=Path)
    for key in ("platform", "qt-version", "compiler", "triplet"):
        parser.add_argument("--" + key, required=True)
    parser.add_argument("--extensions", choices=("ON", "OFF"), required=True)
    parser.add_argument("--installer")
    args = parser.parse_args()
    system = args.platform.split("-")[0]
    if args.qt_version != QT or (system == "windows" and args.compiler != "GNU-15.1.0"):
        parser.error("Review the source versions and notices for this Qt kit and compiler first")
    extension = {"windows": ".zip", "linux": ".tar.gz", "macos": ".dmg"}[system]
    output = args.output
    package = output.parent.parent / (output.name.removesuffix("-sources.zip") + extension)
    info = {"package": package.name, "sha256": package_digest(package, parser), "compiler": args.compiler,
            "qt": args.qt_version, "triplet": args.triplet, "extensions": args.extensions}
    if args.installer:
        installer = package.parent / args.installer
        info["installer"] = {"package": installer.name, "sha256": package_digest(installer, parser)}
    cache = Path(os.environ.get("ALCOR_SOURCE_CACHE", args.build_dir / "source-cache"))
    cache.mkdir(parents=True, exist_ok=True)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as work:
        tmp = Path(work)
        files = dict(runtime_sources(args, cache))
        if args.extensions == "ON":
            files.update(toolkit_sources(args, tmp))
        files["README.md"] = ROOT / "docs/REBUILD.md"
        files["LICENSE"] = ROOT / "LICENSE"
        files["SOURCES.txt"] = args.build_dir / "SOURCES.txt"
        files["package_sources.py"] = Path(__file__)
        files["build.json"] = tmp / "build.json"
        files["build.json"].write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
        archive = tmp / output.name
        with zipfile.ZipFile(archive, "w") as out:
            checksums = []
            for name, path in sorted(files.items()):
                out.write(path, name)
                checksums.append(f"{digest(path)}  {name}\n")
            out.writestr("SHA256SUMS", "".join(checksums))
        with zipfile.ZipFile(archive) as source_zip:
            for line in source_zip.read("SHA256SUMS").decode("utf-8").splitlines():
                checksum, name = line.split("  ", 1)
                with source_zip.open(name) as member:
                    if stream_digest(member) != checksum:
                        raise ValueError(f"Archive checksum mismatch for {name}")
        archive.replace(output)
    print(f"{digest(output)}  {output.name}")


if __name__ == "__main__":
    main()
