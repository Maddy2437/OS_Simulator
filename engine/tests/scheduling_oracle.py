"""Optional differential test. Only this small input oracle steps one tick at a time."""

from collections import defaultdict
from pathlib import Path
import random
import re
import subprocess
import sys

POLICIES = ("fcfs", "sjf", "srtf", "rr", "priority", "priority-preemptive")


def reference(jobs, policy, quantum, overhead):
    incoming = defaultdict(list)
    for index, job in enumerate(jobs):
        incoming[job[0]].append(index)
    ready, trace = [], []
    pc = [0] * len(jobs)
    waits = [0] * len(jobs)
    response = [None] * len(jobs)
    finishes = [None] * len(jobs)
    active = reserved = rotate = previous = None
    slice_left = remaining_switch = switches = 0

    def key(i):
        job = jobs[i]
        if policy in ("sjf", "srtf"):
            until = job[3] if len(job) > 3 and pc[i] < job[3] else job[1]
            return until - pc[i]
        return job[2] if policy.startswith("priority") else 0

    preemptive = policy in ("priority-preemptive", "srtf")
    for t in range(2000):
        ready.extend(incoming[t])
        if rotate is not None:
            ready.append(rotate)
            rotate = None
        if active is not None and preemptive and ready and min(map(key, ready)) < key(active):
            previous = active
            ready.append(active)
            active = None
        if reserved is None and active is None and ready:
            reserved = min(ready, key=key)
            if previous is not None and previous != reserved:
                switches += 1
                remaining_switch = overhead
        previous = None

        if remaining_switch:
            trace.append(-1)
            remaining_switch -= 1
        elif reserved is None and active is None:
            trace.append(0)
        else:
            if reserved is not None:
                active = min(ready, key=key) if preemptive else reserved
                ready.remove(active)
                reserved = None
                slice_left = quantum
                if response[active] is None:
                    response[active] = t - jobs[active][0]
            trace.append(active + 1)
            pc[active] += 1
            slice_left -= 1
            job = jobs[active]
            if pc[active] == job[1]:
                finishes[active] = t + 1
                previous, active = active, None
            elif len(job) > 3 and pc[active] == job[3]:
                incoming[t + 1 + job[4]].append(active)
                previous, active = active, None
            elif policy == "rr" and slice_left == 0:
                previous = rotate = active
                active = None
        for i in ready:
            waits[i] += 1
        if None not in finishes:
            return trace, waits, response, finishes, switches
    raise AssertionError("reference did not finish within the small workload bound")


def parse_report(text, policy):
    trace = []
    for start, end, kind in re.findall(r"^\[(\d+),(\d+)\) (P\d+|Idle|Switch)", text, re.M):
        occupant = int(kind[1:]) if kind.startswith("P") else -int(kind == "Switch")
        trace.extend([occupant] * (int(end) - int(start)))
    rows = [list(map(int, row[1:].split())) for row in text.splitlines()
            if re.fullmatch(r"P\d+(?:\s+\d+){7}", row)]
    summary = next(line for line in text.splitlines() if line.startswith(policy + " "))
    return (trace, [r[-2] for r in rows], [r[-1] for r in rows],
            [r[-4] for r in rows], int(summary.split()[-2]))


def validate(binary):
    rng = random.Random(497413)
    for case in range(200):
        jobs = []
        for _ in range(rng.randrange(1, 9)):
            job = [rng.randrange(12), rng.randrange(1, 10), rng.randrange(-3, 4)]
            if job[1] > 1 and rng.random() < 0.55:
                job.extend([rng.randrange(1, job[1]), rng.randrange(1, 7)])
            jobs.append(job)
        quantum, cost = rng.randrange(1, 6), rng.randrange(5)
        for policy in POLICIES:
            cmd = [binary, "--algorithm", policy, "--quantum", str(quantum), "--switch", str(cost)]
            for job in jobs:
                cmd.extend(["--process", ",".join(map(str, job))])
            text = subprocess.check_output(cmd, text=True, timeout=5)
            actual = parse_report(text, policy)
            expected = reference(jobs, policy, quantum, cost)
            if actual != expected:
                raise AssertionError((case, cmd, actual, expected, text))
    print("Matched all 1,200 schedules, wait times, responses, completions and switch counts.")


if __name__ == "__main__":
    validate(Path(sys.argv[1]).resolve())
