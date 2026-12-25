"""Keep Daymark release metadata and GitHub assets in sync (Python 3.11+)."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

VERSION = r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}"
CHANGELOG = Path("packaging/ifw/CHANGELOG")
README = Path("README.md")


def command(*args):
    return subprocess.check_output(args, encoding="utf-8").strip()


def project_version(source):
    match = re.search(r"(?m)^project\s*\(\s*Daymark\s+VERSION\s+(" + VERSION + r")\s", source)
    if not match:
        raise ValueError("Expected project(Daymark VERSION X.Y.Z LANGUAGES CXX)")
    return match[1]


def number(version):
    return tuple(map(int, version.split(".")))


def notes(version, changelog):
    header, _, entries = changelog.partition("\n")
    body = entries.split("\n日序 Daymark ", 1)[0].strip()
    if header != f"日序 Daymark {version}" or not body.startswith("- "):
        raise ValueError(f"Add release notes for Daymark {version} at the top of {CHANGELOG}")
    return body


def badges(version):
    major, minor, patch = number(version)
    dev = f"{major}.{minor}.{patch + 1}"
    return f"""<!-- daymark:readme-versions:start -->
<p align="center">
  <a href="{CHANGELOG.as_posix()}"><img src="https://img.shields.io/badge/version-{version}-7954C9?style=flat-square" alt="当前版本 {version}"></a>
  <a href="docs/RELEASE.md"><img src="https://img.shields.io/badge/development-{dev}-687386?style=flat-square" alt="开发中 {dev}"></a>
</p>
<!-- daymark:readme-versions:end -->"""


def check_readme(version, sync):
    original = README.read_text(encoding="utf-8")
    updated, count = re.subn(r"<!-- daymark:readme-versions:start -->.*?<!-- daymark:readme-versions:end -->",
                             badges(version), original, flags=re.S)
    if count != 1:
        raise ValueError("Expected exactly one README version block")
    if updated != original:
        if not sync:
            raise ValueError("Run python scripts/release.py sync to refresh README badges")
        README.write_text(updated, encoding="utf-8", newline="\n")


def should_release(version, before, tags):
    if not before:
        return False
    # Git uses full SHA-1 or SHA-256 IDs, with an all-zero ID for a new branch.
    if len(before) not in (40, 64) or not re.fullmatch("[0-9a-f]+", before):
        raise ValueError("Invalid push base: expected a 40- or 64-digit hexadecimal Git object ID")
    if before == "0" * len(before):
        return False
    # GitHub can initialize a repository with only a README before the first import.
    if not command("git", "ls-tree", "--name-only", before, "--", "CMakeLists.txt"):
        return False
    previous = project_version(command("git", "show", f"{before}:CMakeLists.txt"))
    published = [number(tag[1:]) for tag in tags if re.fullmatch("v" + VERSION, tag)]
    return number(version) > max([number(previous), *published])


def checksums(folder, version):
    expected = {f"Daymark-{version}-{system}-{arch}.{ext}"
                for system, ext in (("Windows", "zip"), ("macOS", "dmg"), ("Linux", "AppImage"))
                for arch in ("x64", "arm64")}
    expected.update(f"Daymark-{version}-Windows-{arch}-Setup.exe" for arch in ("x64", "arm64"))
    found = {p.name for p in folder.iterdir()}
    if found != expected:
        raise ValueError(f"Unexpected or missing artifacts: {sorted(found ^ expected)}")
    lines = []
    for name in sorted(expected):
        path = folder / name
        if path.is_symlink() or not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Invalid package: {name}")
        with path.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        lines.append(f"{digest}  {name}\n")
    (folder / "SHA256SUMS").write_text("".join(lines), encoding="ascii", newline="\n")


def publish(version, body):
    folder = Path("release-assets")
    checksums(folder, version)
    tag = f"v{version}"
    sha = os.environ["GITHUB_SHA"]
    marker = f"<!-- daymark-release:{sha} -->"
    releases = json.loads(command("gh", "api", "--paginate", "--slurp",
                                  "repos/{owner}/{repo}/releases?per_page=100"))
    drafts = [r for page in releases for r in page if r["tag_name"] == tag]
    if drafts:
        if len(drafts) != 1 or not drafts[0]["draft"] or marker not in (drafts[0]["body"] or ""):
            raise ValueError(f"Refusing to change an existing release for {tag}")
    else:
        Path("release-notes.md").write_text(
            f"{body}\n\nWindows 可选择 IFW 离线安装包（-Setup.exe）或免安装 ZIP。"
            "macOS 请打开 DMG，将 Daymark.app 拖入应用程序文件夹。Linux 提供 AppImage。"
            "请按系统与架构下载，运行前核对 SHA256SUMS。"
            "Linux 用户请先用 `chmod +x 文件名.AppImage` 添加执行权限。"
            f"本次构建未经发行商签名或 Apple 公证。\n\n{marker}\n", encoding="utf-8")
        command("gh", "release", "create", tag, "--draft", "--target", sha,
                "--title", f"日序 Daymark {version}", "--notes-file", "release-notes.md")
    command("gh", "release", "upload", tag, "--clobber", *sorted(folder.iterdir()))
    assets = json.loads(command("gh", "release", "view", tag, "--json", "assets"))["assets"]
    if {a["name"]: a["size"] for a in assets} != {p.name: p.stat().st_size for p in folder.iterdir()}:
        raise ValueError("Remote release assets differ from the local packages")
    print(command("gh", "release", "edit", tag, "--draft=false", "--target", sha))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["check", "sync", "publish"])
    args = parser.parse_args()
    version = project_version(Path("CMakeLists.txt").read_text(encoding="utf-8"))
    body = notes(version, CHANGELOG.read_text(encoding="utf-8"))
    check_readme(version, args.action == "sync")
    print(f"Daymark {version}")
    if args.action == "sync":
        return
    before = os.environ.get("PUSH_BEFORE")
    eligible = should_release(version, before, command("git", "tag", "--list", "v*").splitlines()) if before else False
    if args.action == "publish":
        if eligible:
            publish(version, body)
        else:
            print("Skipped: no new version or tag already exists.")
    elif "GITHUB_OUTPUT" in os.environ:
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            print(f"version={version}\npublish={str(eligible).lower()}", file=output)


if __name__ == "__main__":
    main()
