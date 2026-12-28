"""Offline release checks. No real release, tag, or feed writes."""
from io import BytesIO
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
import release as r

TAG = "v1.7.6-qt.1"


class Releases(unittest.TestCase):
    def test_tags(self):
        self.assertEqual(r.build_number(TAG), 1070601)
        self.assertEqual(r.build_number("v1.7.7-qt.2"), 1070702)
        for value in ("v1.7.6", "v1.7.6-deck.1", "v1.7.6-qt.0", "v1.7.6-qt.01", "../v1.7.6-qt.1"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                r.build_number(value)

    def test_unmerged_tag(self):
        with patch.object(r, "git", side_effect=["release", "first-parent unrelated-parent"]):
            with self.assertRaisesRegex(ValueError, "Merge"):
                r.merged(TAG)

    def test_relabelled_tag(self):
        with patch.object(r, "git", return_value="local"), patch.object(r, "remote_ref", return_value="other"):
            with self.assertRaisesRegex(ValueError, "tag mismatch"):
                r.merged(TAG, online=True)

    def test_revision_preserves_base_installers(self):
        previous = r.read_feeds(r.FEEDS)
        with TemporaryDirectory() as tmp:
            paths = {ch: Path(tmp) / path.name for ch, path in r.INSTALLERS.items()}
            for ch, path in paths.items():
                shutil.copyfile(r.INSTALLERS[ch], path)
            header = Path(tmp) / r.HEADER.name
            shutil.copyfile(r.HEADER, header)
            with patch.object(r, "HEADER", header), patch.object(r, "INSTALLERS", paths), patch.object(r, "merged"):
                with self.assertRaisesRegex(ValueError, "newer"):
                    r.prepare(previous["windows"][0], previous)
                with patch("builtins.print"):
                    r.prepare("v99.99.99-qt.99", previous)
                self.assertEqual(r.source_tag(), "v99.99.99-qt.99")
                for ch, path in paths.items():
                    self.assertIn(previous[ch][1], path.read_text("utf8").lower())

    def test_failed_download_does_not_advance_either_feed(self):
        with (patch.object(r, "publication_guard"), patch.object(r, "remote_ref", return_value="head"),
              patch.object(r, "run"), patch.object(r, "git", return_value="") as git,
              patch.object(r, "urlopen", return_value=BytesIO(b"wrong bytes")),
              patch.object(r.shutil, "copyfile") as copy):
            with self.assertRaisesRegex(ValueError, "Feed unchanged"):
                r.publish(TAG, "head", [r.HEADER])
            copy.assert_not_called()
            self.assertEqual([call.args[0] for call in git.call_args_list], ["ls-remote"])


if __name__ == "__main__":
    unittest.main()
