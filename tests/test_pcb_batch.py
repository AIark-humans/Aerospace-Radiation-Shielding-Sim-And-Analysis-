from decimal import Decimal
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from simulation import run_pcb_study


class PcbBatchTests(unittest.TestCase):
    def test_failed_retry_clears_the_old_completion_marker(self):
        job = run_pcb_study.Job("electronics", "bare", (), {("none", 40, Decimal(0))})
        with TemporaryDirectory() as temp:
            parts = Path(temp)
            directory = job.directory(parts)
            directory.mkdir(parents=True)
            summary = directory / "result.csv"
            candidates = directory / "result_candidates.csv"
            marker = directory / "complete"
            summary.write_text("case_id\nelectronics/none/40/0\n", encoding="utf-8")
            marker.touch()

            return_codes = iter((1, 0))

            def simulate(command, **kwargs):
                code = next(return_codes)
                rows = "case_id\n" if code else "case_id\nelectronics/none/40/0\n"
                candidates.write_text(rows, encoding="utf-8")
                return CompletedProcess(command, code)

            arguments = (Path("sim"), parts, job, 10_000, 12345)
            with (
                patch.object(run_pcb_study.subprocess, "run", side_effect=simulate) as launch,
                patch.object(run_pcb_study, "validate_job", return_value=1) as validate,
            ):
                with self.assertRaisesRegex(RuntimeError, "exited with 1"):
                    run_pcb_study.run_job(*arguments)
                self.assertTrue(candidates.is_file())
                self.assertFalse(marker.exists())
                validate.assert_not_called()

                self.assertEqual(run_pcb_study.run_job(*arguments), 1)
                self.assertEqual(launch.call_count, 2)
                validate.assert_called_once_with(summary, job, 10_000)
                self.assertTrue(marker.is_file())
