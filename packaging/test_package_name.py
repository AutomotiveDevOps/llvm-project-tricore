"""Tests for package-name, as .claude/rules/packaging.md asks for.

Run with: make package-test
"""

import os
import subprocess
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().with_name("package-name")
# 23:30 on the 7th at UTC-5 is the 8th in UTC. The author date is different.
COMMITTER_DATE = "2026-12-07T23:30:00-05:00"
AUTHOR_DATE = "2020-01-02T12:00:00+00:00"


class PackageName(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.repo = self.tmp / "repo"
        self.repo.mkdir()
        # Keep the user's own Git settings and any outer repository out.
        self.env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        self.env.pop("PKG_TAG", None)
        self.env.update(
            GIT_CONFIG_GLOBAL=os.devnull,
            GIT_CONFIG_NOSYSTEM="1",
            GIT_CEILING_DIRECTORIES=str(self.tmp),
            GIT_AUTHOR_NAME="t",
            GIT_AUTHOR_EMAIL="t@example.com",
            GIT_COMMITTER_NAME="t",
            GIT_COMMITTER_EMAIL="t@example.com",
            GIT_AUTHOR_DATE=AUTHOR_DATE,
            GIT_COMMITTER_DATE=COMMITTER_DATE,
        )

    def git(self, *args, cwd=None):
        return subprocess.run(
            ["git", "-c", "protocol.file.allow=always", *args],
            cwd=cwd or self.repo,
            env=self.env,
            check=True,
            capture_output=True,
            text=True,
        ).stdout.strip()

    def commit(self, text="one", init_args=()):
        if not (self.repo / ".git").exists():
            self.git("init", "-q", *init_args)
        (self.repo / "file").write_text(text)
        self.git("add", "file")
        self.git("commit", "-q", "-m", text)
        return self.git("rev-parse", "HEAD")[:12]

    def run_script(self, *args, root=None, **env):
        return subprocess.run(
            ["sh", str(SCRIPT), str(root or self.repo), *args],
            env={**self.env, **env},
            capture_output=True,
            text=True,
        )

    def name(self, **env):
        result = self.run_script("powerpc-vle-llvm", "deb", **env)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout.strip()

    def assert_fails(self, message, **kwargs):
        result = self.run_script("x", "deb", **kwargs)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn(message, result.stderr)

    def test_untagged_clean(self):
        commit = self.commit()
        self.assertEqual(self.name(), f"powerpc-vle-llvm~git20261208.{commit}.deb")

    def test_untagged_dirty(self):
        commit = self.commit()
        (self.repo / "file").write_text("changed")
        self.assertEqual(
            self.name(), f"powerpc-vle-llvm~git20261208.{commit}.dirty.deb"
        )

    def test_tagged_clean(self):
        commit = self.commit()
        self.git("tag", "-a", "v1.0.0", "-m", "release")
        self.assertEqual(
            self.name(), f"powerpc-vle-llvm-v1.0.0~git20261208.{commit}.deb"
        )

    def test_tagged_dirty(self):
        commit = self.commit()
        self.git("tag", "v1.0.0")
        (self.repo / "file").write_text("changed")
        self.assertEqual(
            self.name(), f"powerpc-vle-llvm-v1.0.0~git20261208.{commit}.dirty.deb"
        )

    def test_ancestor_tag_is_not_used(self):
        self.commit()
        self.git("tag", "v1.0.0")
        commit = self.commit("two")
        self.assertEqual(self.name(), f"powerpc-vle-llvm~git20261208.{commit}.deb")

    def test_several_tags_need_a_selection(self):
        commit = self.commit()
        self.git("tag", "v1.0.0")
        self.git("tag", "v1.0.1")
        self.assert_fails("several tags")
        self.assertEqual(
            self.name(PKG_TAG="v1.0.1"),
            f"powerpc-vle-llvm-v1.0.1~git20261208.{commit}.deb",
        )

    def test_selected_tag_must_be_on_the_commit(self):
        self.commit()
        self.git("tag", "v1.0.0")
        self.commit("two")
        self.assert_fails("is not a tag on", PKG_TAG="v1.0.0")

    def test_tag_with_slash_is_rejected(self):
        self.commit()
        self.git("tag", "release/1")
        self.assert_fails("slash")

    def test_missing_git_metadata(self):
        self.assert_fails("no Git metadata")

    def test_no_commit(self):
        self.git("init", "-q")
        self.assert_fails("has no commit")

    def test_other_repository_around_the_sources(self):
        self.commit()
        inner = self.repo / "unpacked"
        inner.mkdir()
        self.assert_fails("not the top", root=inner)

    def test_staged_and_untracked_files_are_dirty(self):
        self.commit()
        (self.repo / "new").write_text("")
        self.assertIn(".dirty.", self.name())
        self.git("add", "new")
        self.assertIn(".dirty.", self.name())

    def test_changed_submodule_is_dirty(self):
        self.commit()
        sub = self.tmp / "sub"
        self.git("clone", "-q", str(self.repo), str(sub))
        self.git("submodule", "add", "-q", str(sub), "sub")
        self.git("commit", "-q", "-m", "submodule")
        self.assertNotIn(".dirty", self.name())
        (self.repo / "sub" / "file").write_text("changed")
        self.assertIn(".dirty.", self.name())

    def test_sha256_repository(self):
        commit = self.commit(init_args=("--object-format=sha256",))
        self.assertEqual(self.name(), f"powerpc-vle-llvm~git20261208.{commit}.deb")

    def test_stamp_only(self):
        commit = self.commit()
        self.assertEqual(
            self.run_script().stdout.strip(), f"git20261208.{commit}"
        )


if __name__ == "__main__":
    unittest.main()
