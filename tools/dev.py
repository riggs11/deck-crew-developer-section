"""dev.py: send commands to the Developer Section mod's command channel (0.2.61) and print its answers.

    python dev.py "pad wartable" ["slot 0 117" ...] [--wait 3]

Each command gets an id; the mod (game thread, every 0.05 s) runs it and logs "CMD <id> ...". This waits until each id
has an answer line (plus a "check" line for tp / pad) or --wait seconds pass, and prints those lines with the time taken.
"""
import glob
import os
import sys
import tempfile
import time

LOGS = os.path.join(os.environ.get("HELLFORGE_DIR", "HellForge"), "logs", "sessions")
CMD = os.path.join(tempfile.gettempdir(), "dev-section-cmd.txt")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    wait = 3.0
    if "--wait" in sys.argv:
        wait = float(sys.argv[sys.argv.index("--wait") + 1])
        args = [a for a in args if a != sys.argv[sys.argv.index("--wait") + 1]]
    log = os.path.join(max(glob.glob(os.path.join(LOGS, "*")), key=os.path.getmtime), "mod-riggs.dev-section.log")
    start = os.path.getsize(log)
    global CMD
    with open(log, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            if "CMD channel: reading " in line:
                CMD = line.split("CMD channel: reading ", 1)[1].split(" every ")[0].strip()
    base = int(time.time() * 1000) % 1000000
    ids = [f"c{base + i}" for i in range(len(args))]
    tmp = CMD + ".tmp"
    with open(tmp, "w") as f:
        f.write("\n".join(f"{i} {a}" for i, a in zip(ids, args)) + "\n")
    os.replace(tmp, CMD)
    t0 = time.time()
    # 0.2.137 floor-probe: uspawn answers 4 times (the call, the pose, the check, the matrix), grid 3 (start, spawned,
    # check), ufree / fps 2 (the call, then its read-back or result), as tp / pad 2. A one-line answer (a FAIL, busy,
    # "nothing held") ends that command's wait. Without --wait: 8 s with an fps (its window is 5 s), 6 s with a grid.
    many = {"tp": 2, "pad": 2, "uspawn": 4, "grid": 3, "ufree": 2, "fps": 2}
    need = {i: many.get(a.split()[0], 1) for i, a in zip(ids, args)}
    if "--wait" not in sys.argv:
        firsts = {a.split()[0] for a in args}
        wait = max([wait] + [8.0 for w in firsts if w == "fps"] + [6.0 for w in firsts if w == "grid"])
    seen = {i: 0 for i in ids}
    while time.time() - t0 < wait and any(seen[i] < need[i] for i in ids):
        time.sleep(0.05)
        with open(log, "r", encoding="utf-8", errors="replace") as f:
            f.seek(start)
            new = f.read()
        if "\n" not in new:
            continue
        start += len(new[: new.rfind("\n") + 1].encode("utf-8"))
        for line in new[: new.rfind("\n") + 1].splitlines():
            for i in ids:
                if f"CMD {i} " in line:
                    seen[i] += 1
                    if seen[i] == 1 and ("-> FAIL" in line or "-> nothing held" in line):  # a one-line answer
                        seen[i] = need[i]
                    print(f"+{time.time() - t0:.2f}s {line[:500]}")  # 0.2.137: the uspawn check line runs past 300
    for i, a in zip(ids, args):
        if seen[i] < need[i]:
            print(f"NO ANSWER for {i} {a} after {wait:g} s" + (" (file still there: the mod did not read it)" if os.path.exists(CMD) else ""))


if __name__ == "__main__":
    main()
