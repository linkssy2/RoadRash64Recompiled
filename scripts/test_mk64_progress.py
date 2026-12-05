"""Progress contention must not abort conversion; final reports remain mandatory."""
import errno
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from mk64_importer import common


class ProgressTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.path = Path(self.temporary.name) / "progress.json"
        self.cancel = self.path.parent / "cancel"
        self.progress = common.Progress(self.path, self.cancel)
        common.atomic_json(self.path, {"stage": "sound", "percent": 77})

    def percent(self):
        return json.loads(self.path.read_text())["percent"]

    def sharing_error(self, code):
        error = PermissionError(errno.EACCES, "File in use", str(self.path) + ".tmp")
        error.winerror = code
        error.filename2 = str(self.path)
        return error

    def test_transient_windows_sharing_errors_recover(self):
        replace = os.replace
        for code in (5, 32):
            with self.subTest(winerror=code):
                common.atomic_json(self.path, {"percent": 77})
                with patch.object(common.os, "replace") as mocked:
                    def attempt(source, destination):
                        if mocked.call_count == 1:
                            raise self.sharing_error(code)
                        return replace(source, destination)
                    mocked.side_effect = attempt
                    self.progress.update("sound", "Next effect", 78)
                self.assertEqual(self.percent(), 78)

    def test_persistent_progress_lock_is_bounded_and_keeps_old_record(self):
        with patch.object(common.os, "replace", side_effect=self.sharing_error(5)) as mocked:
            self.progress.update("sound", "Next effect", 78)
        self.assertLessEqual(mocked.call_count, 5)
        self.assertEqual(self.percent(), 77)
        self.progress.update("sound", "Following effect", 79)
        self.assertEqual(self.percent(), 79)
        self.assertFalse(self.path.with_name(self.path.name + ".tmp").exists())

    def test_cancellation_during_contention(self):
        def locked(*args):
            self.cancel.touch()
            raise self.sharing_error(5)
        with patch.object(common.os, "replace", side_effect=locked):
            with self.assertRaises(common.Cancelled):
                self.progress.update("sound", "Next effect", 78)
        self.assertEqual(self.percent(), 77)

    def test_cancellation_without_progress_file(self):
        self.cancel.touch()
        with self.assertRaises(common.Cancelled):
            common.Progress(cancel_file=self.cancel).update("sound", "Next effect", 78)

    def test_other_io_and_serialization_errors_stay_fatal(self):
        failures = [PermissionError(errno.EACCES, "Permission denied"),
                    OSError(errno.ENOSPC, "Disk full"), self.sharing_error(19)]
        temporary_denied = self.sharing_error(5)
        temporary_denied.filename2 = None
        failures.append(temporary_denied)
        for error in failures:
            with self.subTest(error=repr(error)), patch.object(common, "atomic_json", side_effect=error):
                with self.assertRaises(type(error)):
                    self.progress.update("sound", "Next effect", 78)
        with self.assertRaises(TypeError):
            self.progress.update("sound", object(), 78)

    def test_final_result_write_errors_stay_fatal(self):
        with patch.object(common.os, "replace", side_effect=self.sharing_error(5)):
            with self.assertRaises(PermissionError):
                common.atomic_json(self.path.parent / "result.json", {"success": True})
        self.assertFalse((self.path.parent / "result.json").exists())

    @unittest.skipUnless(os.name == "nt", "Windows sharing semantics")
    def test_real_open_reader_preserves_progress_then_recovers(self):
        with self.path.open("rb"):
            self.progress.update("sound", "Next effect", 78)
            self.assertEqual(self.percent(), 77)
        self.progress.update("sound", "Following effect", 79)
        self.assertEqual(self.percent(), 79)

    @unittest.skipUnless(os.name == "nt", "Windows sharing semantics")
    def test_real_reader_closing_during_retry_allows_update(self):
        reader = self.path.open("rb")
        self.addCleanup(reader.close)
        with patch("time.sleep", side_effect=lambda _: reader.close()):
            self.progress.update("sound", "Next effect", 78)
        self.assertEqual(self.percent(), 78)

    @unittest.skipUnless(os.name == "nt", "Windows sharing semantics")
    def test_real_final_result_lock_stays_fatal(self):
        result = self.path.parent / "result.json"
        common.atomic_json(result, {"success": False})
        with result.open("rb"):
            with self.assertRaises(PermissionError):
                common.atomic_json(result, {"success": True})
        self.assertEqual(json.loads(result.read_text()), {"success": False})


if __name__ == "__main__":
    unittest.main()
