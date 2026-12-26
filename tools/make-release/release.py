#!/usr/bin/env python3
"""Files of a release (used by .github/workflows/release.yml).

  release.py version                       print the version number (UI/UI.csproj)
  release.py notes                         print the text of the release (RELEASE_NOTES.md, without its title)
  release.py pack MESEN_EXE OWNER/REPO OUT  make the zip and latestversion.json
  release.py test                          check what "pack" makes, with a file in the place of Mesen.exe

- Mesen_<version>_Windows.zip: Mesen.exe and the licenses. The application's update function takes the first file of the zip.
- latestversion.json: read by "Check for updates" (UpdatePromptViewModel), from the latest release. It contains the address of
  the zip, its SHA-256 and the text of RELEASE_NOTES.md.
"""
import hashlib
import json
import pathlib
import re
import sys
import tempfile
import zipfile

root = pathlib.Path(__file__).resolve().parents[2]


def get_version():
    project = (root / "UI/UI.csproj").read_text(encoding="utf-8-sig")
    version = re.search(r"<Version>(\d+\.\d+\.\d+\.\d+)</Version>", project).group(1)
    if f"<FileVersion>{version}</FileVersion>" not in project:
        sys.exit("UI.csproj: Version and FileVersion are different")
    return version


def get_notes(version):
    notes = (root / "RELEASE_NOTES.md").read_text(encoding="utf-8")
    if version not in notes.split("\n")[0]:
        sys.exit(f"RELEASE_NOTES.md isn't about version {version}")
    return notes


def to_plain_text(markdown):
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", markdown)
    return re.sub(r"^#+ ", "", text, flags=re.M).replace("**", "").replace("`", "").strip() + "\n"


def pack(exe, repo, out):
    version = get_version()
    notes = get_notes(version)
    data = pathlib.Path(exe).read_bytes()
    if data[:2] != b"MZ" or version.encode("utf-16-le") not in data:
        sys.exit(f"{exe} isn't Mesen.exe {version}")

    out = pathlib.Path(out)
    out.mkdir(parents=True, exist_ok=True)
    name = f"Mesen_{version}_Windows.zip"
    with zipfile.ZipFile(out / name, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        archive.write(exe, "Mesen.exe")
        archive.write(root / "LICENSE", "LICENSE.txt")
        archive.write(root / "THIRD-PARTY-LICENSES.txt", "THIRD-PARTY-LICENSES.txt")

    info = {
        "LatestVersion": version,
        "ReleaseNotes": to_plain_text(notes),
        "Files": [{
            "Platform": ["win-x64-aot", "win-x64-jit"],
            "DownloadUrl": f"https://github.com/{repo}/releases/download/{version}/{name}",
            "Hash": hashlib.sha256((out / name).read_bytes()).hexdigest().upper(),
        }],
    }
    (out / "latestversion.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
    print(f"{name}: {(out / name).stat().st_size} bytes, SHA-256 {info['Files'][0]['Hash']}")


def test():
    version = get_version()
    source = (root / "UI/ViewModels/UpdatePromptViewModel.cs").read_text(encoding="utf-8-sig")
    releases_url = re.search(r'ReleasesUrl = "(https://github.com/([^/]+/[^/]+)/releases/)"', source)
    with tempfile.TemporaryDirectory() as folder:
        folder = pathlib.Path(folder)
        exe = folder / "Mesen.exe"
        exe.write_bytes(b"MZ" + bytes(1000) + version.encode("utf-16-le") + bytes(1000))
        pack(exe, releases_url.group(2), folder / "out")

        info = json.loads((folder / "out/latestversion.json").read_text(encoding="utf-8"))
        file = info["Files"][0]
        archive_path = folder / "out" / file["DownloadUrl"].split("/")[-1]
        # The same steps as the application's
        assert info["LatestVersion"] == version
        assert file["DownloadUrl"].startswith(releases_url.group(1)), "the application refuses this address"
        assert file["Hash"] == hashlib.sha256(archive_path.read_bytes()).hexdigest().upper()
        with zipfile.ZipFile(archive_path) as archive:
            assert archive.namelist()[0] == "Mesen.exe" and archive.read("Mesen.exe") == exe.read_bytes()
            assert archive.testzip() is None
        assert "**" not in info["ReleaseNotes"] and "](" not in info["ReleaseNotes"]
    print(f"Files of the release {version}: ok")


match sys.argv[1:]:
    case ["version"]:
        print(get_version())
    case ["notes"]:
        print(get_notes(get_version()).split("\n", 1)[1].strip())
    case ["pack", exe, repo, out]:
        pack(exe, repo, out)
    case ["test"]:
        test()
    case _:
        sys.exit(__doc__)
