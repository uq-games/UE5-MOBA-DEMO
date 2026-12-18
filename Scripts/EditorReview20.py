"""UE editor review. These checks deliberately have a different scope from the full release report."""

import json
from MobaGate import ROOT, Evidence
from ReleaseGate20 import architecture, fresh, metrics, visual, weak
from Report20 import HEROES, TITLES, CRAFT_CAPTIONS, band, digest, gap_stats, nav, panel, table, timing


def collect():
    r = Evidence(20)
    arch = architecture(r)
    r.inspect("CookRoots", "PHASE20 COOK ROOTS PASS")
    fresh(
        r,
        "CookRoots.json",
        "WeakNetReport.json",
        "MetricsInputs.json",
        "../Phase20_Regression19/Visual19.json",
    )
    v = visual(r)
    w = weak(r)
    r.craft("Craft")
    r.inspect("Keyboard", "KEYBOARD PASS", 1, 60)
    m = metrics(r, scope="editor")
    assert set(r.counts) == {"Visual", "Weak", "Craft", "Keyboard", "Metrics"}
    assert m["gates"]["pieChecks"] == sum(r.counts.values())
    assert m["gates"]["scope"] == "editor"
    assert m["source"]["total"]["files"] + arch["totals"]["buildRules"] == arch["files"]
    for key in r.counts:
        log = r.logs[key]
        assert "Log file closed" in log
        for marker in (
            "Reliable buffer overflow",
            "Network Failure:",
            "Connection TIMED OUT",
            "CreateSavedMove: Hit limit",
        ):
            assert marker not in log, (key, marker)
    photos = [p for group in r.frames.values() for p in group]
    assert len(photos) == len(set(photos))
    assert all(p.stat().st_mtime >= r.build_time for p in photos)
    cases = w["cases"]
    gaps = gap_stats([cases["combo20"]["combo"]] + [cases["repeat20"]["combo" + str(i)] for i in range(1, 6)])
    assert gaps["p95"] == w["summary"]["p95GapSeconds"]
    assert gaps["longest"] == w["summary"]["maxGapSeconds"]
    actions = {}
    for k in ("ocean19", "queen19"):
        group = v["measures"][k]
        actions[k] = dict(
            maxGripCm=max(item["max_grip"] for item in group["grip"].values()),
            maxPeakErrorMs=max(item["ms"] for item in group["peaks"]),
            sampleFrames={side: item["frames"] for side, item in group["grip"].items()},
        )
    handoff = [p for p in v["measures"]["ocean19"]["peaks"] if p["key"].endswith(("_Domain", "_Rewind"))]
    assert len(handoff) == 2 and all(p["start"] < p["goal"] < p["last"] and p["ms"] < 15 for p in handoff)
    assert (
        v["compressed"]["AM12_Hainuo_Rewind"]["peak_reach"]
        > v["compressed"]["AM12_Hainuo_Domain"]["peak_reach"] + 4
    )
    d = dict(
        schema=1,
        scope="UE 5.9 Development Editor / selected PIE suites, not the full release gate",
        counts=r.counts,
        pieChecks=sum(r.counts.values()),
        captures=len(photos),
        worlds={k: r.logs[k].count("MOBA3 PIE FINISHED") for k in r.counts},
        environment=m["environment"],
        architecture=arch,
        sizes=m["source"],
        assets=m["assets"],
        audit=m["gates"]["audit9"],
        buildErrors=m["gates"]["buildErrors"],
        deprecated=m["gates"]["deprecated"],
        sourceControls=arch["controls"],
        profile=w["profile"],
        weak=w["summary"],
        intervals={"weak": gaps},
        recovery=cases["heal20"]["recovery"],
        hainuoStarts=cases["tide20"]["actionStarts"],
        visual=actions,
        domainToRewind=handoff,
        timings=m["fullFrames"],
        fog={k: m["fog"][k] for k in ("groups", "lessBytesPercent", "lessBytesPerPacketPercent", "method")},
        combat={},
        countsMethod="Fight min, max, delta of post-GC medians. Process object counts include both worlds.",
    )
    for key, sample in m["combat"].items():
        pop = sample["population"]
        d["combat"][key] = dict(
            pair=sample["pair"],
            seconds=sample["seconds"],
            frames=sample["full"]["frames"],
            heroHits=sample["heroHits"],
            samples=pop["samples"],
            counts={
                side: {
                    name: [t["fight"]["min"], t["fight"]["max"], t["postGcChange"]]
                    for name, t in data.items()
                }
                for side, data in pop["counts"].items()
            },
        )
    return r, d, m


def render(r, d, m):
    total = sum(d["worlds"].values())
    w = d["weak"]
    gaps = d["intervals"]["weak"]
    n = d["architecture"]["totals"]
    captions = [
        ("海诺" if i < 9 else "心魔六耳" if i < 17 else "米莱狄") + " · " + v for i, v in enumerate(HEROES)
    ]
    featured = [11, 7, 17]
    figures = [
        (d["pieChecks"], "本轮 PIE 通过项"),
        (total, "PIE 场景"),
        (d["captures"], "1920 × 1080 实机图"),
        (d["architecture"]["files"], "源码与构建文件"),
    ]
    stats = "".join(f"<div><strong>{x}</strong><span>{y}</span></div>" for x, y in figures)
    pages = [
        (f"Phase {k} · 前次验收", f"../Phase{k}_Verification/index.html")
        for k in [18, 19]
        if (r.out.parent / f"Phase{k}_Verification/index.html").exists()
    ]
    pages.append(("视觉评分与来源", "../../Docs/Phase19/Visual_Reference_And_Scorecard.md"))
    rows = []
    for key in r.counts:
        count = len(r.frames.get(key, [])) + (len(r.frames["VisualExtra"]) if key == "Visual" else 0)
        rows.append((TITLES[key], key + ".log", d["worlds"][key], r.counts[key], count))
    rows.append(("本轮合计", "", total, d["pieChecks"], d["captures"]))
    measured = []
    for key, title in [("ocean19", "海诺"), ("queen19", "米莱狄")]:
        a = d["visual"][key]
        measured.append(
            (
                title,
                a["sampleFrames"]["owner"],
                a["sampleFrames"]["observer"],
                a["maxGripCm"],
                a["maxPeakErrorMs"],
            )
        )
    peaks = {p["key"].split("_")[-1]: p for p in d["domainToRewind"]}
    return f"""
    <style>{(ROOT / "Scripts/Release20.css").read_text(encoding="utf8")}</style>
    <header><div class="mast"><small>MOBADEMO　 /　UE 5.9</small><span>DEVELOPMENT EDITOR</span></div>
    <h1>墨家机关道 <span>1.0</span></h1>
    <p>编辑器试玩版 · 双端联机与单人人机 · {d["environment"]["engine"]}</p>
    {nav([("开局", "#play"), ("动作", "#visual"), ("弱网", "#network"), ("性能", "#timing"), ("代码", "#code"), ("记录", "#gates")])}
    </header>
    <div class="figures">{stats}</div>
    <div class="featured">{r.gallery("Visual", captions, featured)}</div>
    <p class="fine">点击原图可放大并用方向键切换。本页只统计当前构建的五组试玩检查。旧版本回归、额外压力样本和独立进程均未计入。</p>
    {band("01", "从编辑器开始", "play")}
    <div class="pair"><div><h3>单人对战</h3><p>在 UE 5.9 打开 MobaDemo.uproject，进入 L_Mojia1v1。PIE 设为一个玩家，选择英雄后点击「单人 1v1 人机对战」。右键移动，F 普攻，Q / W / E 预瞄后松手。D 恢复，B 买装备，G 快购。</p></div>
    <div><h3>双端专服</h3><p>将玩家数设为 2，网络模式选择 Play As Client。两端分别选人并锁定。复测覆盖专服与两个客户端的选人、移动、战斗，以及六格背包中用两件材料合鞋。</p></div></div>
    {panel("装备合成、恢复打断、英雄行为树 · 13 张", r.gallery("Craft", CRAFT_CAPTIONS))}
    {band("02", "握持和动作衔接", "visual")}
    <div class="pair"><div><h3>双端实拍</h3>
    {table(["英雄", "主控帧", "观察帧", "最大握距 cm", "峰值偏差 ms"], measured)}
    <p class="fine">0.32 倍游戏时钟，按 14 个实战通知和两个手势节点核对 16 段动作。观察端仅统计目标可见帧。</p></div>
    <div><h3>海诺 · 领域与回溯</h3>
    <p>先解决主控端重复播放，再修回溯的抬手轨迹。计入混合首帧，领域峰值落在 {peaks["Domain"]["at"]:.5f} 秒，目标 1.50 秒。回溯峰值落在 {peaks["Rewind"]["at"]:.5f} 秒，目标 0.18 秒。</p>
    <p>Phase 19 同机位自评为 37 → 79.5 → 89.5。本轮直接报告实机测量，不重复打分。</p></div></div>
    {nav(pages)}
    {panel("三英雄核心动作 · 除页首外 21 张", r.gallery("Visual", captions, [i for i in range(24) if i not in featured]))}
    {panel("位移、挥击与爆点 · 14 张", r.gallery("VisualExtra"))}
    {timing(r, dict(metrics=m))}
    {band("04", "弱网下的输入与命中", "network")}
    <div class="pair"><div><h3>四条实际出站连接</h3><p>选人前设置单向 90 ± 15 ms，随机丢包 2%。本机 PIE 共报丢失 {w["outLost"]:,} / {w["outPackets"]:,} 包。RTT 中位数 {w["medianRttMs"]:.2f} ms，P95 为 {w["p95RttMs"]:.2f} ms。</p>
    <p>六耳 W → F → Q → F → E → F 共六套，{w["impacts"]} 次命中，每套 1,246 点。相邻命中间隔中位数 {gaps["p50"]:.4f} 秒，最长 {gaps["longest"]:.4f} 秒。</p></div>
    <div><h3>主控预测与服务端结算</h3><p>两次 W 和两次 E，海诺的穿行、领域和回溯在主控和专服各播放两次。满级米莱狄 W 充能时间只同步给主控。验证六次磁场脉冲和最终引爆。</p>
    <p>敌方命中后 {d["recovery"]["bothClearedMs"]:.1f} ms 观测到双方的恢复预览均清空。满包合鞋三次，每次扣 150 金。</p></div></div>
    {nav([("按键时序 ↗", "WeakNet.html"), ("原始报告", "WeakNetReport.json"), ("复现与限制", "../../Docs/Phase20/Weak_Network.md")])}
    {panel("选人、技能和交易 · 9 张", r.gallery("Weak"))}
    {band("05", "运行代码和编辑器工具", "code")}
    <p>检查 {d["sizes"]["total"]["files"]} 个 C++ 文件，{d["sizes"]["total"]["lines"]:,} 行。核对 {n["delegateSites"]} 个委托订阅点，{n["networkFields"]} 个复制字段与 {n["rpcs"]} 个项目 RPC。控制器仅保留通用输入协调，英雄策略、目标筛选、界面快照及技能表现按职责拆分。</p>
    {nav([("技术说明", "../../README.md"), ("架构报告", "../../Docs/Phase20/Architecture_Audit_Report.md"), ("逐文件索引", "../../Docs/Phase20/Architecture_Sources.md"), ("审计结果", "Architecture.json")])}
    {band("06", "本轮通过数与日志", "gates")}
    {table(["场景", "原始日志", "PIE 次数", "通过项", "实拍"], rows)}
    <p>构建 0 错误、0 弃用，Audit 9 零违规。启动、资产绑定和 {d["sourceControls"]} 项源码反例不加入 PIE 计数。范围为本机编辑器试玩，未在此次修复后重跑全套历史、额外压力或跨设备测试。</p>
    {nav([("验收摘要", "Release20.json"), ("日志摘要", "Checks.json"), ("原图校验", "Frames.sha256"), ("结果校验", "Evidence20.sha256")])}
    <h3>本机原始记录</h3><nav>{"".join(r.links)}</nav>
    """


def editor_review():
    r, d, m = collect()
    html = render(r, d, m)
    assert html.count("<img ") == d["captures"]
    r.save(html, editor_only=True)
    base = [
        "Checks.json",
        "Frames.sha256",
        "MetricsReport.json",
        "WeakNetReport.json",
        "Architecture.json",
        "ArchitectureBindings.json",
        "ReadbackHeroUI.json",
        "ActionLocks.json",
        "CookRoots.json",
        "../Phase20_Regression19/Visual19.json",
    ]
    d["sha256"] = {key: digest(r.out / key) for key in base}
    (r.out / "Release20.json").write_text(
        json.dumps(d, ensure_ascii=False, indent=2) + "\n", encoding="utf8", newline="\n"
    )
    files = set(base + ["Release20.json", "index.html", "WeakNet.html", "Metrics.html"])
    files.update(m["rawSha256"])
    files.update(key + ".log" for key in r.logs)
    (r.out / "Evidence20.sha256").write_text(
        "".join(digest(r.out / key) + "  " + key + "\n" for key in sorted(files)),
        encoding="utf8",
        newline="\n",
    )
    print("PHASE20 EDITOR REVIEW", sum(d["worlds"].values()), "PIE sessions,", d["pieChecks"], "checks")
