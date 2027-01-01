"""Offline AppImage tool and dependency checks. No game or network required."""
import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import build_appimage as recipe


class PackagingToolsTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.dest = root / "stage" / "runtime-x86_64"
        self.cache = root / "cache"
        self.cache.mkdir()
        self.source = self.cache / self.dest.name
        self.tool = b"verified fixture"
        self.url = recipe.RUNTIME_URL
        patches = [
            patch.object(recipe, "TOOL_CACHE", self.cache),
            patch.dict(recipe.TOOL_HASHES, {self.url: hashlib.sha256(self.tool).hexdigest()}),
            patch.object(subprocess, "run"),
        ]
        for item in patches:
            self.run_tool = item.start()
            self.addCleanup(item.stop)

    def test_offline_seed_and_recheck(self):
        self.source.write_bytes(self.tool)
        recipe.download(self.url, self.dest)
        self.assertEqual(self.dest.read_bytes(), self.tool)
        self.dest.write_bytes(b"changed")
        with self.assertRaisesRegex(RuntimeError, "checksum mismatch"):
            recipe.download(self.url, self.dest)
        self.assertEqual(self.source.read_bytes(), self.tool)
        self.run_tool.assert_not_called()

    def test_bad_seed_fails_before_use(self):
        self.source.write_bytes(b"bad")
        with self.assertRaisesRegex(RuntimeError, "checksum mismatch"):
            recipe.download(self.url, self.dest)
        self.assertFalse(self.dest.exists())
        self.run_tool.assert_not_called()

    def test_changed_download_leaves_no_partial_tool_and_can_retry(self):
        def fetch(args, check):
            Path(args[args.index("-o") + 1]).write_bytes(payload)

        self.run_tool.side_effect = fetch
        payload = b"new upstream runtime"
        with self.assertRaisesRegex(RuntimeError, "checksum mismatch"):
            recipe.download(self.url, self.dest)
        self.assertFalse(self.dest.exists())
        payload = self.tool
        recipe.download(self.url, self.dest)
        self.assertEqual(self.dest.read_bytes(), payload)

    def test_ldd_handles_spaces(self):
        path = Path("/build tree/ffmpeg/libavutil.so.60")
        listing = f"  libavutil.so.60 => {path.as_posix()} (0x1234)\n"
        with patch.object(subprocess, "check_output", return_value=listing):
            self.assertEqual(recipe.original_libraries(), {"libavutil.so.60": path.resolve()})


if __name__ == "__main__":
    unittest.main()

