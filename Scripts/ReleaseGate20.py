"""Read-only cross-checks for the 1.0 release. Reports are derived from the last complete build."""

import ast
import hashlib
import json
import re

import Audit20Architecture
import PackagedGate20
from MobaGate import ROOT, Evidence, read_log
from WeakGate20 import weak, delayed, move_recovery
from StressGate20 import stress
from LaneGate20 import lane
from MetricGate20 import metrics
from VisualGate19 import visual, visual_lifecycle


def fresh(report, *files):
    for item in files:
        path = report.out / item
        assert path.is_file() and path.stat().st_mtime >= report.build_time, (
            "missing or older than build",
            item,
        )


def readbacks(report):
    for key, marker in {
        "Readback18": "PHASE18 READBACK PASS",
        "ReadbackWeapons": "PHASE19 ARMS PASS 3/3",
        "ReadbackSlash": "PHASE19 SLASH PASS 12/12",
        "ReadbackImpact": "PHASE19 IMPACT PASS 3/3",
    }.items():
        fresh(report, key + ".log")
        report.inspect(key, marker)
    for token in [
        "ITEMS PASS 7/7",
        "RECOVERY PASS",
        "IMC_MobaDefault",
        "BB_MobaHeroBot BT_MobaHeroBot",
        "WBP_OverheadHealthBar PendingHealBar",
        "WBP_BattleHUD PendingHealBar",
        "3x6",
        "Blue core mesh cosmetic",
        "Red core mesh cosmetic",
    ]:
        assert token in report.logs["Readback18"], token
    return architecture(report)


def architecture(report):
    for key, marker in {
        "Bindings": "PHASE20 ARCHITECTURE BINDINGS PASS",
        "ReadbackHeroUI": "PHASE20 HERO UI READBACK PASS 3",
        "ArchitectureAudit": "PHASE20 ARCHITECTURE PASS",
    }.items():
        fresh(report, key + ".log")
        report.inspect(key, marker)
    fresh(
        report,
        "Architecture.json",
        "ArchitectureBindings.json",
        "ReadbackHeroUI.json",
        "ActionLocks.json",
        "Audit.log",
    )
    log = report.logs["ArchitectureAudit"]
    source_controls = log.count("Rejected ")
    assert source_controls >= 32 and f"{source_controls} negative controls rejected" in log
    bindings = Audit20Architecture.binding_proofs()
    assert ast.literal_eval(re.search(r"PHASE20 NATIVE DEFAULTS (\{.+\})", log)[1]) == bindings
    recorded = json.loads(read_log(report.out / "Architecture.json"))
    current = Audit20Architecture.run()
    assert recorded == json.loads(json.dumps(current)), "Architecture inventory changed after audit"
    index = (ROOT / "Docs/Phase20/Architecture_Sources.md").read_text(encoding="utf8")
    files = re.findall(r"\]\(\.\./\.\./(Source/[^)]+)\)", index)
    assert len(set(files)) == len(files) and set(files) == set(current["files"])
    # Verify the source inventory independently of the delivery ledger.
    for path, meta in current["files"].items():
        text = (ROOT / path).read_text(encoding="utf-8-sig")
        assert hashlib.sha256(text.encode()).hexdigest() == meta["sha256"], path
    return dict(registry=bindings, totals=current["totals"], files=len(files), controls=source_controls)


def packaged(report):
    fresh(
        report,
        "PackageClient.log",
        "PackageServer.log",
        "CookClient.log",
        "ReceiptClient.json",
        "CookRoots.json",
        "IoStore.csv",
        "PackagedSmoke.log",
        "PackagedSmoke.json",
    )
    package = PackagedGate20.verify(save=False)
    for key, marker in [
        ("CookRoots", "PHASE20 COOK ROOTS PASS"),
        ("IoStore", "UnrealPak executed in"),
        ("PackageClient", "BUILD SUCCESSFUL"),
        ("CookClient", "Success - 0 error(s)"),
        ("PackagedSmoke", "PHASE20 PACKAGED PASS"),
    ]:
        report.inspect(key, marker)
    unsupported = package["server"]["status"] == "unsupported"
    report.inspect("PackageServer", "UNSUPPORTED_SERVER_TARGET UBT=" if unsupported else "BUILD SUCCESSFUL")
    shots = []
    for case, roles in package["runs"].items():
        for role, d in roles.items():
            fresh(report, d["log"])
            assert d["code"] == 0
            if "frame" in d:
                fresh(report, d["frame"])
                shots.append(report.out / d["frame"])
    assert len(shots) == len(set(shots)) == 4
    report.frames["Package"] = shots
    return package


def guide(report):
    log = report.inspect("Guide", "PHASE20 GUIDE PASS 3/3", 1, 36)
    assert "P20 guide exit paths rewind=2 death=1" in log
    assert log.count("CHECK PASS dedicated zero FX audio UI anchor cycle") == 6
    rows = []
    for n in range(1, 4):
        prefix = "CHECK PASS anchor cycle " + str(n) + " "

        def matches(label):
            return re.findall(re.escape(prefix + label) + r" *([^\r\n]*)", log)

        points, error = ast.literal_eval(matches("one live guide fixed to local root")[0])
        assert points >= 3 and 0 <= error < 0.2
        assert len(matches("owner marker only, despite enemy line of sight")) == 1
        assert [ast.literal_eval(v)[-2:] for v in matches("inside radius")] == [(False, 0)] * 2
        assert [ast.literal_eval(v)[-2:] for v in matches("redirect on reentry")] == [(True, 1)] * 2
        assert len(matches("active during domain" if n < 3 else "owner killed")) == 1
        assert len(matches("guide core marker and map clear")) == 1
        rows.append(dict(samples=points, maxErrorCm=error))
    report.images("Guide", 20, 5, report.out / "Guide")
    return rows


def sound_sources(report):
    fresh(report, "AudioReport.json", "Waves.log")
    data = json.loads(read_log(report.out / "AudioReport.json"))
    report.inspect("Waves", "WAVE PASS 177")
    assert (data["rate"], data["bits"], data["cues"], data["waves"], data["errors"]) == (
        48000,
        16,
        70,
        177,
        [],
    )
    rows = data["measurements"]
    sources = {p.stem: p for p in (ROOT / "AudioSource15").glob("*.wav")}
    assert len(rows) == 177 and sources.keys() == rows.keys()
    for key, p in sources.items():
        assert hashlib.sha256(p.read_bytes()).hexdigest() == rows[key]["sha256"], key
    return dict(
        peak=max(m["peak"] for m in rows.values()),
        low=min(m["rms"] for m in rows.values()),
        high=max(m["rms"] for m in rows.values()),
    )


def verify():
    if not __debug__:
        raise RuntimeError("Run with Python assertions enabled")
    r = Evidence(20)
    data = dict(architecture=readbacks(r), package=packaged(r), waves=sound_sources(r))
    fresh(r, "NegativeControls.log")
    checks = r.inspect("NegativeControls", "PHASE20 EVIDENCE PASS 53 controls rejected")
    data["evidenceControls"] = len(re.findall(r"^rejected ", checks, re.M))
    assert data["evidenceControls"] == 53
    data.update(
        weak=weak(r),
        delay=delayed(r),
        saturation=move_recovery(r),
        stress=stress(r),
        guide=guide(r),
        lane=lane(r),
    )
    data["visual"] = visual(r)
    visual_lifecycle(r)
    r.craft("Craft")
    r.inspect("Layout", "MOBA UI LAYOUT PASS 10/10", 1, 64)
    r.images("Layout", "UI", 10)
    r.regressions()
    # Last suite: its JSON includes the number of checks independently parsed from every PIE log.
    measurements = data["metrics"] = metrics(r)
    assert (
        measurements["source"]["total"]["files"]
        == data["architecture"]["files"] - data["architecture"]["totals"]["buildRules"]
    )
    assert measurements["gates"]["pieChecks"] == sum(r.counts.values())
    assert measurements["gates"]["scope"] == "release"
    fresh(
        r,
        "WeakNetReport.json",
        "DelayedAck.json",
        "MoveRecovery.json",
        "ChainStress.json",
        "LaneReport.json",
        "MetricsInputs.json",
        "../Phase20_Regression19/Visual19.json",
        "../Phase20_Regression16/Live16.json",
    )
    for key in r.counts:
        log = r.logs[key]
        assert "Log file closed" in log, key
        for problem in ["Reliable buffer overflow", "Network Failure:", "Connection TIMED OUT"]:
            assert problem not in log, (key, problem)
        if key not in ("Delayed", "Saturation"):
            assert "CreateSavedMove: Hit limit" not in log, key
    data["runs"] = {k: r.logs[k].count("MOBA3 PIE FINISHED") for k in r.counts}
    data["saturationWarnings"] = {
        k: r.logs[k].count("CreateSavedMove: Hit limit") for k in ("Delayed", "Saturation")
    }
    photos = [photo for group in r.frames.values() for photo in group]
    assert len(photos) == len(set(photos))
    assert all(p.stat().st_mtime >= r.build_time for p in photos)
    return r, data
