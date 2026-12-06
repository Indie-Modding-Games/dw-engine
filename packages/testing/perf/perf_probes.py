"""The three measurements of the performance budget (apps/docs/guides/perf-budget.md), one sample each.

Times are CPU or wall seconds on this machine; perf_budget.py divides them by calibrate()'s seconds, so a faster or
slower runner moves both alike. Memory is the peak resident size in MiB, which does not depend on the CPU.
"""

from __future__ import annotations

import csv
import os
import resource
import shutil
import subprocess
import tempfile
import time
import zlib
from dataclasses import dataclass
from pathlib import Path

HERE = Path(__file__).resolve().parent
STARTUP_ROUTE = HERE / "startup.yaml"
# The line the route logs one frame after the main menu shows (its screenshot step, without a --shots folder).
MENU_MARK = "autotest: screenshot main-menu"
STARTUP_TIMEOUT = 180
SIM_TIMEOUT = 600
BATTLE_FRAMES_PER_SECOND = 20
BATTLE = ("--scenario", "battle", "--param", "partner=tsfa", "--param", "enemies=tsfb", "--threads", "1")
BATTLE_RUNS = "48"
MEMORY = ("--scenario", "clock", "--runs", "1", "--threads", "1")
LAVAPIPE_ICDS = ("/usr/share/vulkan/icd.d/lvp_icd.x86_64.json", "/usr/share/vulkan/icd.d/lvp_icd.json")
CALIBRATION_ROUNDS = 4


class ProbeSkipped(Exception):
    """The machine cannot take the measurement (no Xvfb, no lavapipe): the test is skipped, not failed."""


@dataclass(frozen=True)
class Programs:
    game: Path | None
    sim: Path | None
    stand_in: Path | None
    content: Path | None


def calibrate() -> float:
    """CPU seconds of a fixed zlib workload: the unit the times are given in."""
    data = b"".join(str(number * number).encode() for number in range(150_000))
    start = time.process_time()
    for level in range(CALIBRATION_ROUNDS):
        zlib.compress(data, 6 + level % 3)
    return time.process_time() - start


def _wait_measured(process: subprocess.Popen[bytes], timeout: int) -> tuple[int, resource.struct_rusage]:
    deadline = time.monotonic() + timeout
    while True:
        pid, status, usage = os.wait4(process.pid, os.WNOHANG)
        if pid != 0:
            process.returncode = os.waitstatus_to_exitcode(status)
            return process.returncode, usage
        if time.monotonic() > deadline:
            process.kill()
            process.wait()
            raise RuntimeError(f"{process.args[0]} took more than {timeout} s")
        time.sleep(0.02)


def _run_measured(command: list[str], timeout: int) -> tuple[float, int]:
    """Runs a program to its end: its CPU seconds and its own peak resident size in KiB."""
    with tempfile.TemporaryFile() as log:
        process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=log)
        code, usage = _wait_measured(process, timeout)
        if code != 0:
            log.seek(0)
            tail = log.read()[-3000:].decode(errors="replace")
            raise RuntimeError(f"{' '.join(command)} failed ({code}):\n{tail}")
    return usage.ru_utime + usage.ru_stime, usage.ru_maxrss


def _sim(programs: Programs, arguments: tuple[str, ...], out: Path | None = None) -> tuple[float, int]:
    if programs.sim is None or programs.stand_in is None:
        raise ProbeSkipped("no dwe-sim or stand-in content given")
    command = [str(programs.sim), "--content", str(programs.stand_in), *arguments]
    if out is not None:
        command += ["--out", str(out)]
    return _run_measured(command, SIM_TIMEOUT)


def sim_frame_seconds(programs: Programs) -> float:
    """CPU seconds per simulated battle frame: the battle scenario's duel, played BATTLE_RUNS times."""
    with tempfile.TemporaryDirectory(prefix="dwe-perf-sim-") as folder:
        cpu, _ = _sim(programs, (*BATTLE, "--runs", BATTLE_RUNS, "--seed", "11"), Path(folder))
        with (Path(folder) / "battle-runs.csv").open(encoding="utf-8") as runs:
            seconds = sum(float(row["seconds"]) for row in csv.DictReader(runs))
    frames = seconds * BATTLE_FRAMES_PER_SECOND
    if frames <= 0:
        raise RuntimeError("the battle scenario played no frames")
    return cpu / frames


def species_memory_mib(programs: Programs, species: Path, shape: str) -> float:
    """Peak resident MiB of dwe-sim with the synthetic species installed (folders) or mounted as a mod (pack)."""
    option = "--species" if shape == "folders" else "--mods"
    _, peak_kib = _sim(programs, (*MEMORY, option, str(species)))
    return peak_kib / 1024


def _lavapipe_icd() -> str:
    for icd in LAVAPIPE_ICDS:
        if Path(icd).is_file():
            return icd
    raise ProbeSkipped("no lavapipe Vulkan driver")


def _start_xvfb() -> tuple[subprocess.Popen[bytes], str]:
    if shutil.which("Xvfb") is None:
        raise ProbeSkipped("no Xvfb")
    read, write = os.pipe()
    server = subprocess.Popen(
        ["Xvfb", "-displayfd", str(write), "-screen", "0", "1280x720x24", "-nolisten", "tcp"],
        pass_fds=(write,),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    os.close(write)
    with os.fdopen(read) as display:
        number = display.readline().strip()
    if not number:
        server.kill()
        raise ProbeSkipped("Xvfb did not start")
    return server, f":{number}"


def _game_environment(home: Path, display: str) -> dict[str, str]:
    icd = _lavapipe_icd()
    environment = dict(os.environ)
    environment.update(
        HOME=str(home),
        XDG_DATA_HOME=str(home / "data"),
        XDG_CONFIG_HOME=str(home / "config"),
        DISPLAY=display,
        VK_DRIVER_FILES=icd,
        VK_ICD_FILENAMES=icd,
        LP_NUM_THREADS="2",
        SDL_AUDIO_DRIVER="dummy",
    )
    return environment


def _seconds_to_mark(lines, start: float) -> tuple[float | None, list[str]]:
    """Seconds from start to the first line with MENU_MARK, or None and the last lines when it never comes."""
    tail: list[str] = []
    for line in lines:
        if MENU_MARK in line:
            return time.monotonic() - start, tail
        tail = (tail + [line])[-40:]
        if time.monotonic() - start > STARTUP_TIMEOUT:
            break
    return None, tail


def _menu_seconds(command: list[str], environment: dict[str, str]) -> float:
    """Wall seconds from the start of the game to its MENU_MARK line; the game is stopped there."""
    start = time.monotonic()
    with subprocess.Popen(
        command, env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True
    ) as game:
        try:
            seconds, tail = _seconds_to_mark(game.stderr, start)
        finally:
            game.kill()
            game.wait()
    if seconds is None:
        raise RuntimeError("the game never showed the main menu:\n" + "".join(tail))
    return seconds


def startup_runner(programs: Programs):
    """A function that measures one start of the game to its main menu, with the Xvfb display it needs. The content is
    --content's, else the simulator's stand-in content (the CI has no extracted content)."""
    if programs.game is None:
        raise ProbeSkipped("no game given")
    server, display = _start_xvfb()
    home = Path(tempfile.mkdtemp(prefix="dwe-perf-home-"))
    environment = _game_environment(home, display)
    command = [str(programs.game), "--autotest", str(STARTUP_ROUTE), "--saves", str(home / "saves")]
    command += ["--reports", str(home / "reports"), "--no-vsync"]
    content = programs.content or programs.stand_in
    if content is not None:
        command += ["--content", str(content)]

    def measure() -> float:
        return _menu_seconds(command, environment)

    def close() -> None:
        server.kill()
        server.wait()
        shutil.rmtree(home, ignore_errors=True)

    return measure, close
