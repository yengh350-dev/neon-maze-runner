import pathlib
import subprocess
import sys
import tempfile
import unittest

BIN = pathlib.Path(sys.argv.pop(1)).resolve()
ROOT = pathlib.Path(__file__).resolve().parents[1]


class MazeTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.cwd = pathlib.Path(folder.name)
        self.score = self.cwd / "scores"

    def run_cli(self, *args, keys="", code=0):
        result = subprocess.run([BIN, "--scores", self.score, *args], cwd=ROOT,
                                text=True, input=keys, capture_output=True)
        self.assertEqual(result.returncode, code, result.stderr)
        return result.stdout + result.stderr

    def test_campaign_carry_and_stable_leaderboard(self):
        for name in ("Aster Vale", "Jun"):
            result = self.run_cli("--player", name, "--level", "levels/practice.txt",
                                  "--level", "levels/practice.txt", "--quiet", keys="ddddd\nddddd\n")
            self.assertIn("CAMPAIGN COMPLETE | Score 300 | Sectors 2 | Turns 10", result)
            self.assertIn("XP 50", result)
        table = self.run_cli("--leaderboard")
        self.assertLess(table.index("Aster Vale"), table.index("Jun"))

    def test_original_campaign_and_skills(self):
        result = self.run_cli(keys="skills\ndds\nquit\n")
        self.assertIn("Nodes 5  Depth 3  Leaves 2", result)
        self.assertIn("Shards 87", result)
        self.assertIn("Run aborted.", result)
        self.assertFalse(self.score.exists())

    def test_loss_and_persisted_result(self):
        level = self.cwd / "lose.txt"
        level.write_text("#######\n#@..X.#\n#######\n")
        result = self.run_cli("--level", level, "--quiet", keys="." * 24 + "\n")
        self.assertIn("SIGNAL LOST", result)
        self.assertIn("Runner", self.run_cli("--leaderboard"))

    def test_invalid_map_and_score_file(self):
        level = self.cwd / "bad.txt"
        level.write_text("#######\n#@X#..#\n#######\n")
        self.assertIn("Unreachable shard", self.run_cli("--level", level, code=1))
        self.score.write_text("broken\n")
        self.assertIn("Invalid leaderboard row", self.run_cli("--leaderboard", code=1))


if __name__ == "__main__":
    unittest.main(verbosity=2)
