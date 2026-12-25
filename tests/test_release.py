from contextlib import chdir
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from scripts import release


class ReleaseTest(unittest.TestCase):
    def test_metadata(self):
        self.assertEqual(release.project_version("project(Daymark VERSION 1.10.0 LANGUAGES CXX)"), "1.10.0")
        for value in ("1.2", "01.2.3", "1.2.3.4", "1.2.3-beta"):
            with self.assertRaises(ValueError):
                release.project_version(f"project(Daymark VERSION {value} LANGUAGES CXX)")
        self.assertIn("development-1.10.10-", release.badges("1.10.9"))
        changelog = "日序 Daymark 1.10.0\n\n- 新版\n\n日序 Daymark 1.9.0\n\n- 旧版"
        self.assertEqual(release.notes("1.10.0", changelog), "- 新版")
        with self.assertRaises(ValueError):
            release.notes("1.10.1", changelog)

    @patch.object(release, "command")
    def test_new_branch_and_invalid_push_bases(self, git):
        for base in (None, "", "0" * 40, "0" * 64):
            self.assertFalse(release.should_release("1.10.0", base, []))
        for base in ("HEAD", "a" * 39, "0" * 41, "a" * 63, "a" * 65, "g" * 64):
            with self.subTest(base=base), self.assertRaisesRegex(ValueError, "Invalid push base"):
                release.should_release("1.10.0", base, [])
        git.assert_not_called()

    @patch.object(release, "command", return_value="project(Daymark VERSION 1.9.9 LANGUAGES CXX)")
    def test_only_forward_push(self, git):
        for base in ("a" * 40, "b" * 64):
            with self.subTest(length=len(base)):
                self.assertTrue(release.should_release("1.10.0", base, ["v1.9.9", "vendor"]))
                git.assert_called_with("git", "show", base + ":CMakeLists.txt")
                self.assertFalse(release.should_release("1.9.9", base, []))
                self.assertFalse(release.should_release("1.9.8", base, []))
                self.assertFalse(release.should_release("1.10.0", base, ["v1.10.0"]))
                self.assertFalse(release.should_release("1.10.0", base, ["v2.0.0"]))
        git.return_value = ""
        self.assertFalse(release.should_release("1.10.0", "a" * 40, []))

    def packages(self, folder):
        for arch in ("x64", "arm64"):
            (folder / f"Daymark-1.2.3-Windows-{arch}-Setup.exe").write_bytes(b"installer")
            (folder / f"Daymark-1.2.3-Linux-{arch}.AppImage").write_bytes(b"appimage")
            (folder / f"Daymark-1.2.3-Windows-{arch}.zip").write_bytes(b"archive")
            (folder / f"Daymark-1.2.3-macOS-{arch}.dmg").write_bytes(b"disk image")

    def test_exact_inventory(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.packages(folder)
            extra = folder / "http-access.json"
            extra.touch()
            with self.assertRaises(ValueError):
                release.checksums(folder, "1.2.3")
            extra.unlink()
            package = folder / "Daymark-1.2.3-Windows-arm64-Setup.exe"
            package.write_bytes(b"")
            with self.assertRaises(ValueError):
                release.checksums(folder, "1.2.3")
            package.unlink()
            with self.assertRaises(ValueError):
                release.checksums(folder, "1.2.3")
            self.packages(folder)
            release.checksums(folder, "1.2.3")
            lines = (folder / "SHA256SUMS").read_text().splitlines()
            self.assertEqual(len(lines), 8)
            for line in lines:
                digest, name = line.split("  ")
                self.assertEqual(digest, hashlib.sha256((folder / name).read_bytes()).hexdigest())

    def test_missing_unix_package_blocks_release(self):
        for system, ext in (("macOS", "dmg"), ("Linux", "AppImage")):
            for arch in ("x64", "arm64"):
                with self.subTest(system=system, arch=arch), tempfile.TemporaryDirectory() as tmp, chdir(tmp):
                    folder = Path("release-assets")
                    folder.mkdir()
                    self.packages(folder)
                    (folder / f"Daymark-1.2.3-{system}-{arch}.{ext}").unlink()
                    with self.assertRaisesRegex(ValueError, f"{system}-{arch}[.]{ext}"):
                        release.publish("1.2.3", "- Change")
                    self.assertFalse((folder / "SHA256SUMS").exists())

    def test_obsolete_archives_are_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.packages(folder)
            for filename in ("macOS-x64.zip", "Linux-arm64.tar.gz"):
                old = folder / f"Daymark-1.2.3-{filename}"
                old.write_bytes(b"obsolete")
                with self.assertRaisesRegex(ValueError, "Unexpected or missing artifacts"):
                    release.checksums(folder, "1.2.3")
                old.unlink()

    @patch.dict("os.environ", GITHUB_SHA="abc")
    @patch.object(release, "command")
    def test_publish_after_all_uploads(self, gh):
        with tempfile.TemporaryDirectory() as tmp, chdir(tmp):
            folder = Path("release-assets")
            folder.mkdir()
            self.packages(folder)

            def respond(*args):
                if args[1] == "api":
                    return "[[]]"
                if args[2] == "view":
                    return json.dumps({"assets": [{"name": p.name, "size": p.stat().st_size}
                                                   for p in folder.iterdir()]})
                return ""

            gh.side_effect = respond
            release.publish("1.2.3", "- New feature")
            calls = [call.args for call in gh.call_args_list[1:]]
            self.assertEqual([cmd[2] for cmd in calls], ["create", "upload", "view", "edit"])
            self.assertIn("--draft", calls[0])
            for arch in ("x64", "arm64"):
                self.assertIn(folder / f"Daymark-1.2.3-Windows-{arch}-Setup.exe", calls[1])
                self.assertIn(folder / f"Daymark-1.2.3-Windows-{arch}.zip", calls[1])
                self.assertIn(folder / f"Daymark-1.2.3-macOS-{arch}.dmg", calls[1])
                self.assertIn(folder / f"Daymark-1.2.3-Linux-{arch}.AppImage", calls[1])
            self.assertIn(folder / "SHA256SUMS", calls[1])
            self.assertIn("--draft=false", calls[-1])
            self.assertIn("abc", calls[-1])
            self.assertIn("- New feature", Path("release-notes.md").read_text(encoding="utf-8"))

    @patch.dict("os.environ", GITHUB_SHA="abc")
    @patch.object(release, "command")
    def test_draft_retry_and_incomplete_upload(self, gh):
        with tempfile.TemporaryDirectory() as tmp, chdir(tmp):
            folder = Path("release-assets")
            folder.mkdir()
            self.packages(folder)
            draft = {"tag_name": "v1.2.3", "draft": True, "body": "<!-- daymark-release:abc -->"}
            gh.side_effect = [json.dumps([[draft]]), "", '{"assets": []}']
            with self.assertRaisesRegex(ValueError, "Remote release assets"):
                release.publish("1.2.3", "- Change")
            self.assertEqual([call.args[2] for call in gh.call_args_list[1:]], ["upload", "view"])
            (folder / "SHA256SUMS").unlink()
            draft["body"] = "User draft"
            gh.side_effect = [json.dumps([[draft]])]
            with self.assertRaisesRegex(ValueError, "Refusing"):
                release.publish("1.2.3", "- Change")
