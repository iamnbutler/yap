import contextlib
import hashlib
import io
from pathlib import Path
import tempfile
import unittest

from parakeet import install, manifest


class Install(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dest = Path(tmp.name) / "private" / "model"
        self.shared = Path(tmp.name) / "other"
        self.meta = manifest()
        self.assertEqual(len(self.meta["files"]), 13)
        self.meta["files"] = [(n, len(n), hashlib.sha256(n.encode()).hexdigest()) for n in ("a", "b/c")]
        self.count = 0

    def fetch(self, url, path, size):
        self.count += 1
        self.assertIn(self.meta["revision"], url)
        path.write_bytes(url[-size:].encode())

    def attempt(self, fn=None, check=False):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return install(self.dest, self.shared, self.meta, check, fn or self.fetch)

    def test_verified_reuse(self):
        self.assertEqual(self.attempt(check=True), 1)
        self.assertFalse(self.dest.parent.exists())
        self.assertEqual(self.attempt(), 0)
        self.assertEqual(self.attempt(), 0)
        self.dest.rename(self.shared)
        self.assertEqual(self.attempt(), 0)
        self.assertEqual(self.count, 2)
        self.assertFalse(self.dest.exists())

    def test_incomplete_and_racing_files(self):
        def racing(url, path, size):
            self.fetch(url, path, size)
            if self.count == 1:
                self.dest.mkdir()
                (self.dest / "keep").write_bytes(b"x")
        with self.assertRaises(FileExistsError):
            self.attempt(racing)
        self.assertEqual(self.attempt(), 2)
        self.assertEqual([p.name for p in self.dest.iterdir()], ["keep"])
        self.assertEqual([self.dest], list(self.dest.parent.iterdir()))

    def test_interrupted_and_corrupt(self):
        def incomplete(url, path, size):
            self.fetch(url, path, size)
            if self.count == 2:
                raise OSError("cut")
        with self.assertRaises(OSError):
            self.attempt(incomplete)
        with self.assertRaises(ValueError):
            self.attempt(lambda url, path, size: path.write_bytes(bytes(size)))
        self.assertEqual(list(self.dest.parent.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
