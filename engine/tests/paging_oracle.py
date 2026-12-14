"""Check the paging CLI against a small list-based model. Python standard library only."""
import random
import subprocess
import sys
import tempfile
from pathlib import Path


def label(page):
    return f"P{page[0]}/{page[1]}"


def frame_list(frames):
    return "[" + ",".join(map(label, frames)) + "]"


def check(report, requests, policy, count, capacity):
    header, cache_header, columns, *rows = report.splitlines()
    assert len(rows) == len(requests) and header.startswith(policy + " ")
    assert columns.startswith("tick | PID/VPN")
    frames, fifo, lru, cache, dirty = [], [], [], [], set()
    faults = evictions = writes = hits = invalidations = displaced = 0
    pages = [(pid, va // 256) for pid, va, _ in requests]
    for i, (page, row) in enumerate(zip(pages, rows)):
        _, address, mode = requests[i]
        before = frame_list(frames)
        resident = page in frames
        cached = page in cache
        victim = "-"
        if not resident:
            faults += 1
            assert not cached
            if len(frames) == count:
                evictions += 1
                if policy == "Optimal":
                    # Scan the suffix directly, using frame order for equal distances.
                    rest = pages[i + 1:]
                    old = max(frames, key=lambda p: rest.index(p) if p in rest else len(rest))
                else:
                    old = (fifo if policy == "FIFO" else lru)[0]
                victim = label(old)
                if old in dirty:
                    writes += 1
                    dirty.remove(old)
                    victim += "*"
                if old in cache:
                    invalidations += 1
                    cache.remove(old)
                fifo.remove(old)
                lru.remove(old)
                frames[frames.index(old)] = page
            else:
                frames.append(page)
            fifo.append(page)
        else:
            lru.remove(page)
        lru.append(page)
        if mode == "W":
            dirty.add(page)
        if capacity:
            if cached:
                hits += 1
                cache.remove(page)
            elif len(cache) == capacity:
                displaced += 1
                cache.pop(0)
            cache.append(page)
        expected = [str(i + 1), label(page), mode, before, "hit" if resident else "fault",
                    victim, frame_list(frames), ("hit" if cached else "miss") if capacity else "off",
                    str(frames.index(page) * 256 + address % 256)]
        assert row.split(" | ") == expected, (policy, i, row, expected)

    total = len(requests)
    lookups = total if capacity else 0
    for line, expected_counts in (
        (header, {"frames": count, "references": total, "faults": faults, "hits": total - faults,
                  "rate": faults / total, "loads": faults, "evictions": evictions, "write-backs": writes,
                  "free": count - len(frames), "occupied": len(frames)}),
        (cache_header, {"capacity": capacity, "lookups": lookups, "hits": hits, "misses": lookups - hits,
                        "hit-ratio": hits / lookups if lookups else 0,
                        "miss-ratio": (lookups - hits) / lookups if lookups else 0,
                        "evictions": displaced, "invalidations": invalidations}),
    ):
        counters = dict(field.split("=") for field in line.split()[1:])
        for key, value in expected_counts.items():
            # Ratios are printed to four decimal places.
            assert abs(float(counters[key]) - value) <= 0.00005001, (policy, key, value, counters[key])


def main(binary):
    rng = random.Random(6091)
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "workload.trace"
        for _ in range(100):
            count = rng.randint(1, 8)
            capacity = rng.choice([0, 1, 2, 4, 8, 16, 32])
            pids = rng.randint(1, 4)
            requests = [(i + 1 if i < pids else rng.randint(1, pids),
                         rng.randrange(8 * 256), rng.choice("RWX")) for i in range(64)]
            path.write_text("".join(f"{i} {p} {a} {op}\n" for i, (p, a, op) in enumerate(requests, 1)))
            output = subprocess.check_output([binary, "--file", str(path), "--frames", str(count),
                                              "--tlb", str(capacity)], text=True)
            reports = output.strip().split("\n\n")
            assert len(reports) == 3
            for policy, report in zip(("FIFO", "LRU", "Optimal"), reports):
                check(report, requests, policy, count, capacity)
    print("Matched all 300 paging runs and 19,200 reference rows.")


if __name__ == "__main__":
    main(sys.argv[1])
