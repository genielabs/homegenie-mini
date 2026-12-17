"""Run with python test/scheduler/run.py (C and C++17 compilers required).

Set CC and CXX to override cc and c++. Only the Arduino interfaces, schedule
registry and solar inputs are simulated. No network or hardware is needed.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
repo = here.parents[1]
flags = ["-DCRON_USE_LOCAL_TIME", "-DCRON_DISABLE_YEARS"]
with tempfile.TemporaryDirectory() as work:
    tmp = Path(work)
    for filename in ("ExtendedCron.cpp", "ExtendedCron.h", "SolarTime.h"):
        shutil.copy(repo / "src/automation" / filename, tmp)
    for header in ("Config.h", "Utility.h", "SolarCalculator.h", "Scheduler.h"):
        (tmp / header).write_text('#include "host.h"\n')
    subprocess.run([os.environ.get("CC", "cc"), *flags, "-c",
                    repo / "lib/supertinycron/ccronexpr.c", "-o", "cron.o"],
                   cwd=tmp, check=True)
    exe = tmp / ("scheduler.exe" if os.name == "nt" else "scheduler")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", *flags,
                    "-I", tmp, "-I", here, "-I", repo / "src", "-I", repo, "-I", repo / "lib/LinkedList",
                    "ExtendedCron.cpp", here / "test.cpp", "cron.o", "-o", exe],
                   cwd=tmp, check=True)
    subprocess.run([exe], cwd=tmp, check=True)

