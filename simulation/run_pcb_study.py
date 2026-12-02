"""Run the retained shielding grids with the common PCB geometry."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import contextmanager
import csv
from dataclasses import dataclass
from decimal import Decimal
import hashlib
from itertools import zip_longest
import json
import math
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
STUDIES = ("electronics", "reference", "additives", "stopping", "sweep")
MATERIALS = ("HDPE", "Silicone", "Polyimide", "TPU")
DEVICES = {"board", "mcu", "memory"}
TRANSPORT_COUNTS = (
    "primary_exit_count", "primary_stopped_count", "primary_other_exit_count",
    "primary_missed_shield_count",
)


@dataclass(frozen=True)
class Job:
    study: str
    label: str
    arguments: tuple[str, ...]
    # Each case is a configuration ID, proton energy in MeV, and areal density in g/cm^2.
    expected_cases: set[tuple[str, int, Decimal]]

    def directory(self, parts: Path) -> Path:
        return parts / self.study / self.label


def reference_densities():
    densities = {}
    with (ROOT / "Analysis/tables/compare_thickness.csv").open(newline="") as file:
        for row in csv.DictReader(file):
            if row["Material"] != "HDPE":
                continue
            energy = float(row["Energy (MeV)"])
            if 20 <= energy <= 75:
                densities[int(energy)] = Decimal(row["Plateau Start Areal Density (g/cm^2)"])
    return densities


def additive_jobs(reference):
    # Keep each formulation together so one Geant4 process can reuse its materials.
    formulations = {"reference_hdpe", "reference_pdms"}
    for prefix in ("composite_wHDPE", "layers_pdms_hdpe_wHDPE", "layers_hdpe_pdms_wHDPE"):
        for percent in range(5, 41, 5):
            formulations.add(f"{prefix}_{percent / 100:.6f}")
    for percent in range(5, 96, 5):
        formulations.add(f"hydrated_wWater_{percent / 100:.6f}")

    for formulation in sorted(formulations):
        arguments = ("--configuration-id", formulation)
        expected = {(formulation, energy, density) for energy, density in reference.items()}
        yield Job("additives", formulation, arguments, expected)


def stopping_jobs(energy):
    formulations = (
        ("pdms_hdpe_composite", "0.40", "composite_wHDPE_0.400000"),
        ("hydrated_pdms", "0.95", "hydrated_wWater_0.950000"),
    )
    # The retained high-energy scans continue to 5 g/cm^2. Each tenth is one scan point.
    last_tenth = 50 if energy >= 65 else 35
    for configuration, fraction, formulation in formulations:
        for first in range(1, last_tenth + 1, 10):
            last = min(last_tenth, first + 9)
            arguments = (
                "--energy", str(energy),
                "--configuration", configuration,
                "--fraction", fraction,
                "--min-areal-density", str(Decimal(first) / 10),
                "--max-areal-density", str(Decimal(last) / 10),
            )
            expected = {(formulation, energy, Decimal(tenth) / 10) for tenth in range(first, last + 1)}
            yield Job("stopping", f"{energy}-{configuration}-{first:02d}", arguments, expected)


def make_jobs():
    yield Job("electronics", "aluminum", ("--energy", "40"), {
        ("none", 40, Decimal(0)),
        ("G4_Al", 40, Decimal("0.8097")),
    })

    reference = reference_densities()
    yield from additive_jobs(reference)
    for energy, density in reference.items():
        expected = {(material, energy, density) for material in ("HDPE", "Silicone")}
        yield Job("reference", str(energy), ("--energy", str(energy)), expected)
        yield from stopping_jobs(energy)

    for tenth in range(1, 36):
        density = Decimal(tenth) / 10
        for material in MATERIALS:
            arguments = ("--material", material, "--areal-density", str(density))
            expected = {(material, energy, density) for energy in range(5, 101, 5)}
            yield Job("sweep", f"{tenth:02d}-{material}", arguments, expected)


def validate_job(path: Path, job: Job, events: int) -> int:
    cases = defaultdict(dict)
    with path.open(newline="") as file:
        for row in csv.DictReader(file):
            case_id, device = row["case_id"], row["device"]
            if row["study"] != job.study or device in cases[case_id]:
                raise ValueError(f"Unexpected row in {path}: {case_id}, {device}")
            if int(row["primaries"]) != events:
                raise ValueError(f"Wrong primary count in {path}: {case_id}")
            primary_outcomes = sum(int(row[key]) for key in TRANSPORT_COUNTS)
            if primary_outcomes != events:
                raise ValueError(f"Primary outcomes do not sum to {events} in {path}: {case_id}")
            candidates = int(row["events_with_seu_candidate"])
            deposits = int(row["events_with_cell_deposit"])
            if not 0 <= candidates <= deposits <= events:
                raise ValueError(f"Inconsistent PCB event counts in {path}: {case_id}")
            if not math.isclose(float(row["candidate_probability_per_primary"]), candidates / events):
                raise ValueError(f"Inconsistent SEU candidate probability in {path}: {case_id}")
            cases[case_id][device] = row
    observed_cases = set()
    candidate_events = 0
    for case_id, device_rows in cases.items():
        if set(device_rows) != DEVICES:
            raise ValueError(f"Missing or unexpected device in {path}: {case_id}")
        board = device_rows["board"]
        observed_cases.add((
            board["configuration_id"],
            int(board["proton_energy_MeV"]),
            Decimal(board["shield_areal_density_g_cm2"]),
        ))
        candidate_events += int(board["events_with_seu_candidate"])
    if observed_cases != job.expected_cases or len(cases) != len(job.expected_cases):
        raise ValueError(f"Unexpected energy, density or configuration grid in {path}")
    return candidate_events


def csv_suffixes(study):
    if study == "reference":
        return ("", "_candidates", "_particle_types", "_tracks")
    return ("", "_candidates")


def run_job(executable, parts, job, events, seed):
    directory = job.directory(parts)
    directory.mkdir(parents=True, exist_ok=True)
    output = directory / "result.csv"
    marker = directory / "complete"
    expected_files = [directory / f"result{suffix}.csv" for suffix in csv_suffixes(job.study)]
    if marker.is_file() and all(path.is_file() for path in expected_files):
        return validate_job(output, job, events)

    # A retry invalidates any completion marker from an earlier attempt.
    marker.unlink(missing_ok=True)
    command = [
        str(executable),
        "--study", job.study,
        "--events", str(events),
        "--seed", str(seed),
        "--output", str(output),
        *job.arguments,
    ]
    log_path = directory / "geant4.log"
    with log_path.open("wb") as log:
        log.write((subprocess.list2cmdline(command) + "\n").encode())
        log.flush()
        result = subprocess.run(command, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(f"{job.study}/{job.label} exited with {result.returncode}. See {log_path}")

    # A batch is resumable only after its output passes the case and event-count checks.
    candidate_events = validate_job(output, job, events)
    marker.touch()
    return candidate_events


def merge_jobs(output, parts, study, jobs):
    for suffix in csv_suffixes(study):
        destination = output / f"{study}{suffix}.csv"
        temporary = destination.with_suffix(".tmp")
        header = None
        with temporary.open("wb") as merged:
            for job in jobs:
                part_csv = job.directory(parts) / f"result{suffix}.csv"
                with part_csv.open("rb") as source:
                    current_header = source.readline()
                    if header is None:
                        header = current_header
                        merged.write(header)
                    elif header != current_header:
                        raise ValueError(f"CSV headers differ for {study}{suffix}")
                    shutil.copyfileobj(source, merged)
        temporary.replace(destination)


def write_json(path, data):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    temporary.replace(path)


@contextmanager
def lock_output(output):
    parts = output / "_parts"
    parts.mkdir(parents=True, exist_ok=True)
    with (parts / "active.lock").open("ab") as lock:
        try:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise RuntimeError(f"Another batch is using {output}") from error
        yield parts


def record_run_settings(parts, executable, events, seed):
    metadata_path = parts / "run.json"
    with executable.open("rb") as binary:
        metadata = {
            "events_per_case": events,
            "random_seed": seed,
            "executable_sha256": hashlib.file_digest(binary, "sha256").hexdigest(),
        }
    if metadata_path.is_file() and json.loads(metadata_path.read_text()) != metadata:
        raise ValueError("The existing parts use different settings or a different executable. Choose a new output directory.")
    write_json(metadata_path, metadata)


def run(args, executable, output, parts):
    record_run_settings(parts, executable, args.events, args.seed)
    selected = tuple(dict.fromkeys(args.study)) if args.study else STUDIES
    jobs_by_study = {study: [] for study in selected}
    for job in make_jobs():
        if job.study in jobs_by_study:
            jobs_by_study[job.study].append(job)

    progress = {}
    batches_left = {}
    for study, jobs in jobs_by_study.items():
        progress[study] = {
            "cases": sum(len(job.expected_cases) for job in jobs),
            "cases_completed": 0,
            "failed_batches": 0,
            "board_seu_candidate_events": 0,
        }
        batches_left[study] = len(jobs)

    progress_path = output / "progress.json"
    write_json(progress_path, progress)
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        # Submit jobs round-robin across studies so each study can start early.
        futures = {}
        for group in zip_longest(*jobs_by_study.values()):
            for job in group:
                if job is not None:
                    future = executor.submit(run_job, executable, parts, job, args.events, args.seed)
                    futures[future] = job

        for future in as_completed(futures):
            job = futures[future]
            study = job.study
            state = progress[study]
            try:
                candidate_events = future.result()
            except Exception as error:
                state["failed_batches"] += 1
                message = f"{study}/{job.label}: {error}"
            else:
                state["cases_completed"] += len(job.expected_cases)
                state["board_seu_candidate_events"] += candidate_events
                batches_left[study] -= 1
                if batches_left[study] == 0:
                    merge_jobs(output, parts, study, jobs_by_study[study])
                message = f"{study}: {state['cases_completed']}/{state['cases']} cases"
            write_json(progress_path, progress)
            print(message, flush=True)

    if any(state["failed_batches"] for state in progress.values()):
        raise RuntimeError(f"Some PCB batches failed. See {progress_path} and the Geant4 batch logs.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, default=ROOT / "outputs/pcb_study_10000")
    parser.add_argument("--events", type=int, default=10_000)
    parser.add_argument("--seed", type=int, default=12345)
    parser.add_argument("--workers", type=int, default=min(os.cpu_count() or 1, 8))
    parser.add_argument("--study", action="append", choices=STUDIES)
    args = parser.parse_args()
    if min(args.events, args.seed, args.workers) < 1:
        parser.error("--events, --seed and --workers must be positive")
    executable = args.executable.resolve(strict=True)
    output = args.output_dir.resolve()
    with lock_output(output) as parts:
        run(args, executable, output, parts)


if __name__ == "__main__":
    main()
