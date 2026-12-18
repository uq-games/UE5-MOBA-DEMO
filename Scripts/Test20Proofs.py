"""Reject corrupt or incomplete release evidence without editing the actual logs, reports or assets."""

from pathlib import Path
import json
import copy
import re
import ast
from unittest.mock import patch
from MobaGate import ROOT, read_log
import MetricGate20
import LaneGate20, WeakGate20, StressGate20, Audit20Architecture

out = ROOT / "Saved/Phase20_Verification"


def reject(name, call):
    try:
        call()
    except (AssertionError, KeyError, ValueError):
        print("rejected", name)
        return 1
    raise RuntimeError(name + " not rejected")


def bindings():
    Audit20Architecture.binding_proofs(out)
    count = 0
    for source, old, new in [
        ("ActionLocks", "State.Dead", "State.NotDead"),
        ("ArchitectureBindings", "IA_BasicAttack", "IA_Invalid"),
        ("ReadbackHeroUI", "LiuEr", "Hero"),
    ]:
        path = out / (source + ".json")
        loader = Path.read_text

        def mutated(p, *args, **kw):
            s = loader(p, *args, **kw)
            if p == path:
                if old not in s:
                    raise RuntimeError("fixture " + source)
                return s.replace(old, new, 1)
            return s

        with patch.object(Path, "read_text", mutated):
            count += reject(source, lambda: Audit20Architecture.binding_proofs(out))
    return count


def lane(file="Lane"):
    count = 0
    path = out / (file + ".log")
    original = read_log(path)
    LaneGate20.verify(path)
    line = re.search(r"P17 HANDOFF (\S+) [^ ]+ (.*)", original)
    h = ast.literal_eval(line[2])
    moving = next(i for i, r in enumerate(h) if not r[4])
    for name, index, field, change in [
        ("stale block", moving, 5, 1),
        ("out of sync", 1, 1, h[1][1] + 1),
        ("incorrect seed", 0, 0, 0.1),
    ]:
        bad = h[:]
        fields = list(bad[index])
        fields[field] = change
        bad[index] = tuple(fields)
        with patch.object(LaneGate20, "read_log", return_value=original.replace(line[2], str(bad), 1)):
            count += reject(name, lambda: LaneGate20.verify(path))
    for old, new in [
        ("P17 LIVING STRIKE BP_Nexus_Red", "expired"),
        ("BP_Turret_Red", "BP_Neutral"),
        ("P20_Lane1_Tower", "P20_Other"),
    ]:
        data = (
            re.sub("FRAME " + old, "FRAME " + new, original)
            if old.startswith("P20_")
            else original.replace(old, new)
        )
        with patch.object(LaneGate20, "read_log", return_value=data):
            count += reject(old, lambda: LaneGate20.verify(path))
    return count


def delay(file="Delayed"):
    s = read_log(out / (file + ".log"))
    WeakGate20.verify_delay(out, s)
    total = 0
    for name, replace, new in [
        ("ignored timeout", "Buffered timeout", "skipped timeout"),
        ("no ready", "Buffered ready", "no"),
        ("no confirmation", "Buffered admit", "no"),
        ("false lag", "(485,", "(45,"),
        ("no restoration", "P20 DELAY LINK (90,", "P20 WRONG LINK (90,"),
        ("lost correction", "goalErrorCm", "noGoal"),
        ("duplicate hit", "'hits': [161.0, 135.0]", "'hits': [161.0, 135.0, 135.0]"),
    ]:
        if replace not in s:
            raise RuntimeError("bad fixture: " + name)
        start = s.index(" ack {") if name == "no restoration" else 0
        changed = s[:start] + s[start:].replace(replace, new, 1)
        total += reject(name, lambda: WeakGate20.verify_delay(out, changed))
    return total


def saturation(file="Saturation"):
    source = read_log(out / (file + ".log"))
    WeakGate20.verify_delay(out, source, True)
    count = 0
    for label, old, new in [
        ("no saturation", "CreateSavedMove: Hit limit of 96", "unobserved"),
        ("old packet queue", "'oldRaw': ", "'oldRaw': 0, 'unread': "),
        ("prediction flooded after drain", " restored {", " CreateSavedMove: Hit limit restored {"),
        ("no rest window", "'holdErrorsCm': [", "'holdErrorsCm': [[0.0, 37.0], "),
        ("invalid uplink", "P20 DELAY LINK (2400,", "P20 DELAY LINK (240,"),
    ]:
        if old not in source:
            raise RuntimeError("missing fixture " + label)
        changed = source.replace(old, new)
        count += reject(label, lambda: WeakGate20.verify_delay(out, changed, True))
    return count

def weak(file="Weak"):
    s = read_log(out / (file + ".log"))
    WeakGate20.verify_weak(out, s)
    count = 0
    for name, replace, new in [
        ("bad budget", "allowance=", "extra="),
        ("missing readback", "Buffered ready", "discarded"),
        ("old state", "Buffered admit", "Buffered timeout"),
        ("clipped", "Buffered ready", "when no more RPCs are allowed"),
        ("stage activation", "P16 confirmed stage AM12_Hainuo_Traverse", "unmatched ACK"),
        ("stage start count", "actionStarts {'owner': {", "actionStarts {'owner': {'replayed': 1, "),
        ("domain server notify", "Authoritative montage contact AM12_Hainuo_Domain", "missing notify"),
        ("bad latency", "'lag': 90.0", "'lag': 0.0"),
    ]:
        section = s.index("LogPython: CASE combo20")
        if replace not in s[section:]:
            raise RuntimeError("bad fixture " + name)
        count += reject(
            name, lambda: WeakGate20.verify_weak(out, s[:section] + s[section:].replace(replace, new, 1))
        )
    return count


def stress(file="Stress"):
    path = out / (file + ".log")
    s = read_log(path)
    StressGate20.verify(path)
    count = 0
    for old, new in [
        ("Buffered ready", "missed"),
        ("Buffered admit", "Buffered timeout"),
        ("51, 0", "50, 0"),
        ("'contactSeconds': [", "'contactSeconds': [0.0, "),
        ("'bufferSeen': ", "'bufferSeen': -"),
        ("'dispatchOrExpiry': ", "'dispatchOrExpiry': -"),
        ("'peakFrameMs': ", "'peakFrameMs': -"),
        ("'ownerLink': [", "'ownerLink': [[0,0,0,0,0], "),
        ("135.0, 161.0, 135.0, 420.0, 135.0]", "135.0]"),
    ]:
        if old not in s:
            raise RuntimeError("missing fixture " + old)
        with patch.object(StressGate20, "read_log", return_value=s.replace(old, new)):
            count += reject(old, lambda: StressGate20.verify(path))
    return count


def metrics():
    cases = json.loads((out / "MetricsInputs.json").read_text(encoding="utf8"))["cases"]
    fog = cases["fog20"]
    MetricGate20.traffic(out, fog)
    rows = MetricGate20.read_csv(out / fog["raw"])
    target = next(i for i, r in enumerate(rows) if r["mode"] == "brush") + 10
    count = 0
    for field in ("open", "replica", "relevant", "closing", "bytes", "frame", "known"):
        changed = copy.deepcopy(rows)
        if field == "bytes":
            changed[-1][field] = str(int(changed[-1][field]) + 1)
        else:
            changed[target][field] = "1"
        with patch.object(MetricGate20, "read_csv", return_value=changed):
            count += reject("fog " + field, lambda: MetricGate20.traffic(out, fog))
    duel = cases["staff20"]
    MetricGate20.match(out, "staff20", duel)
    snapshots = copy.deepcopy(duel["population"])
    snapshots[50]["server"]["audio"] = 1
    count += reject("1 DS voice", lambda: MetricGate20.steady(snapshots))
    snapshots = copy.deepcopy(duel["population"])
    for row in [s for s in snapshots if s["reason"] == "postGC"][-4:]:
        row["server"]["processObjects"] += 1500
    count += reject("1500+ post GC objects", lambda: MetricGate20.steady(snapshots))
    for field in ("frame", "campBT", "onScreen", "ownerCommit", "botCommit", "liuErLOD"):
        a, b = [MetricGate20.read_csv(out / duel["raw"][s]) for s in ("server", "client")]
        if field == "frame":
            b[len(b) // 2][field] = "0"
        else:
            for row in a + b:
                row[field] = "None" if field.endswith("Commit") else "1"
        with patch.object(MetricGate20, "read_csv", side_effect=[a, b]):
            count += reject("bad " + field, lambda: MetricGate20.match(out, "staff20", duel))
    return count


def controls():
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    # Derived reports can be regenerated by positive gates. No file writes during controls.
    with patch.object(Path, "write_text"):
        count = bindings() + lane() + delay() + saturation() + weak() + stress() + metrics()
    assert count == 53
    print("PHASE20 EVIDENCE PASS", count, "controls rejected")
    return count


if __name__ == "__main__":
    controls()
