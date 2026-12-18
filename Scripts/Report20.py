"""Build the offline release review from original captures and live UE logs."""

from html import escape
import hashlib
import json
import math
import re
import statistics

from MobaGate import ROOT
from ReleaseGate20 import verify

TITLES = {
    "Weak": "固定弱网",
    "Delayed": "延迟与恢复",
    "Saturation": "移动缓存触顶",
    "Stress": "连续连招",
    "Guide": "锚点回收",
    "Lane": "仆从与兵线",
    "Metrics": "性能与可见性",
    "Visual": "三英雄视效",
    "Lifetime": "武器及集火",
    "Contact": "首击贴花",
    "Craft": "合成、恢复与机器人",
    "Layout": "界面布局",
    "AI": "行为树与碰撞",
    "Action": "六耳动作",
    "Audio": "战斗音效与布料",
    "Combat": "连招与防御",
    "Feel": "打击反馈",
    "Polish": "对局细节",
    "Overhaul": "界面与镜头",
    "Core": "核心战斗",
    "Keyboard": "实按映射",
}
HEROES = [
    "远程握杖",
    "御风悬停",
    "星盘发射",
    "Q 光矛穿透",
    "W 折跃",
    "近战命刃",
    "反扫",
    "Q 旋击",
    "E 时空穹顶",
    "普攻 A",
    "普攻 B",
    "普攻 C",
    "强化跃击",
    "Q 棍气",
    "W 立棍",
    "W 交叉落击",
    "E 巨棒",
    "权杖",
    "普攻脉冲",
    "Q 飞行器",
    "W 空投",
    "仆从狂暴",
    "E 磁场",
    "E 内爆",
]
WEAK_CAPTIONS = [
    "六耳连招",
    "预瞄后穿兵跃砸",
    "D 恢复 · 主控",
    "D 恢复 · 对手",
    "受击后预览清空",
    "海诺回溯",
    "米莱狄仆从狂暴",
    "六格背包查看差价",
    "扣除材料，三双鞋各占一格",
]
CRAFT_CAPTIONS = [
    "七件装备与战神之靴",
    "虚血预览",
    "受击清空",
    "机器人选择恢复",
    "外塔血条避让",
    "两件材料抵扣后差价 150 金",
    "满格合成影忍之足",
    "对方视角的虚血条",
    "空投与分裂",
    "水晶后折返",
    "机器人蓄力",
    "机器人低血回溯",
    "小地图查看水晶后方",
]


def nav(items):
    return (
        "<nav>" + "".join(f'<a href="{escape(url)}">{escape(label)}</a>' for label, url in items) + "</nav>"
    )


def panel(label, body):
    return f"<details><summary>{escape(label)}</summary>{body}</details>"


def table(headers, rows):
    def cells(tag, row):
        return "<tr>" + "".join(f"<{tag}>{escape(str(v))}</{tag}>" for v in row) + "</tr>"

    return (
        '<div class="hscroll" tabindex="0"><table><thead>'
        + cells("th", headers)
        + "</thead><tbody>"
        + "".join(cells("td", row) for row in rows)
        + "</tbody></table></div>"
    )


def band(label, title, anchor):
    return f'<h2 id="{anchor}"><em>{label}</em>{title}</h2>'


def opening(r, d):
    checks = sum(r.counts.values())
    shots = sum(len(v) for v in r.frames.values())
    runs = sum(d["runs"].values())
    stats = [
        (f"{checks:,}", f"{runs} 个 PIE 场景的通过项"),
        (d["package"]["processes"], "独立进程正常退出"),
        (shots, "1920 × 1080 游戏原图"),
        (d["architecture"]["files"], "源码与构建文件"),
    ]
    numbers = "".join(f"<div><strong>{value}</strong><span>{name}</span></div>" for value, name in stats)
    sections = [
        ("联机", "#network"),
        ("打包", "#build"),
        ("性能", "#timing"),
        ("视觉", "#visual"),
        ("架构", "#code"),
        ("总表", "#gates"),
        ("日志", "#archive"),
    ]
    return f"""
    <style>{(ROOT / "Scripts/Release20.css").read_text(encoding="utf8")}</style>
    <header><div class="mast"><small>MOBADEMO　 /　UE 5.9</small><span>WIN64　 DEVELOPMENT</span></div>
    <h1>墨家机关道 <span>1.0</span></h1>
    <p>单路 1v1 · 本机封版验证　{d["metrics"]["environment"]["engine"]}</p>
    {nav(sections)}</header>
    <div class="figures">{numbers}</div>
    <div class="featured">{r.gallery("Visual", [("海诺" if i < 9 else "心魔六耳" if i < 17 else "米莱狄") + "　/　" + v for i, v in enumerate(HEROES)], order=[11, 7, 17])}</div>
    <p class="fine">点击图片看原图，左右键切换。封版数字仅统计各组最终通过的检查，原始失败与修复过程见各专题记录。</p>"""


def gap_stats(chains):
    intervals = []
    for index, run in enumerate(chains, 1):
        for step, command in enumerate(run["inputs"]):
            previous, impact = run["contactSeconds"][step : step + 2]
            exit_time = command["dispatchOrExpiry"]
            assert previous <= exit_time <= impact
            intervals.append((run["gaps"][step], index, step, previous, exit_time, impact))
    intervals.sort()
    gap, index, step, start, stop, end = intervals[-1]
    return dict(
        count=len(intervals),
        p50=round(statistics.median(row[0] for row in intervals), 4),
        p95=intervals[math.ceil(0.95 * len(intervals)) - 1][0],
        longest=gap,
        chain=index,
        keys="WFQFEF"[step : step + 2],
        previousToExit=round(stop - start, 4),
        exitToImpact=round(end - stop, 4),
        maxFrameMs=max(row["peakFrameMs"] for row in chains),
        maxTimeToSlotMs=round(
            1000 * max(key["bufferSeen"] - key["press"] for row in chains for key in row["inputs"]), 1
        ),
    )


def gap_table(weak, stress):
    lines = []
    for label, stats in [("标准弱网", weak), ("连续压力", stress)]:
        lines.append(
            (
                label,
                stats["count"],
                f"{stats['p50']:.3f}",
                f"{stats['p95']:.3f}",
                f"{stats['longest']:.3f}",
                f"第 {stats['chain']} 套 · {' → '.join(stats['keys'])}",
                f"{stats['previousToExit']:.3f} + {stats['exitToImpact']:.3f}",
                f"{stats['maxFrameMs']:.1f}",
            )
        )
    return table(
        ["分组", "间隔数", "中位 s", "P95 s", "最长 s", "最长的一段", "出队前 + 出队后 s", "最大采样间隔 ms"],
        lines,
    )


def network(r, d):
    a = d["weak"]["summary"]
    b = d["stress"]["summary"]
    cases = d["weak"]["cases"]
    heal = cases["heal20"]["recovery"]
    starts = cases["tide20"]["actionStarts"]
    standard = [cases["combo20"]["combo"]] + [cases["repeat20"][f"combo{i}"] for i in range(1, 6)]
    repeated = [chain for world in d["stress"]["cases"] for chain in world["combos"]]
    assert len(standard) == 6 and len(repeated) == 30
    d["gaps"] = dict(weak=gap_stats(standard), stress=gap_stats(repeated))
    assert d["gaps"]["weak"]["p95"] == a["p95GapSeconds"]
    assert d["gaps"]["stress"]["longest"] == b["maxGapSeconds"]
    movement = []
    labels = ["等待一次确认", "等待中按停止", "超过硬截止", "耗尽移动历史"]
    for label, case in zip(labels, [*d["delay"].values(), d["saturation"]]):
        row = case["restored"]
        movement.append(
            (
                label,
                case["ack"]["uplink"],
                " + ".join(f"{n:g}" for n in row["strikes"]),
                f"{case['fresh']['samples'][-1][0]:.3f}",
                f"{row['peakMoves']} → {row['savedMoves']}",
                f"{max(max(frame) for frame in row['holdErrorsCm']):.3f}",
            )
        )
    stats = table(
        ["故障注入", "上行 ms", "实收伤害", "恢复用时 s", "峰值 → 停稳记录数", "停稳最大误差 cm"], movement
    )
    return (
        band("01", "弱网下的六次输入", "network")
        + f"""
    <div class="pair"><div>
    <h3>专服与双端 · 单向 90 ± 15 ms，丢包 2%</h3>
    <p>九局四条连接累计发送 {a["outPackets"]:,} 包，连接报告丢失 {a["outLost"]:,} 包，实测 {a["reportedLossPct"]:.2f}%。
    RTT 中位数 {a["medianRttMs"]:.1f} ms，P95 为 {a["p95RttMs"]:.1f} ms。选人前启用模拟，初始握手未包含在内。</p>
    <p>每套 W → F → Q → F → E → F 产生 260、135、161、135、420、135，合计 1,246 点。六套 {a["impacts"]} 次命中，最长间隔 {a["maxGapSeconds"]:.3f} 秒。
    另开六局连续施放 {b["combos"]} 套，{b["hits"]} 次命中，最长间隔 {b["maxGapSeconds"]:.3f} 秒，实测丢包 {b["lossPct"]:.2f}%。</p>
    </div><div><h3>按键、治疗和交易走各自的权威路径</h3>
    <p>提前输入窗口保持 220 ms。只对已入队且能关联上次预测动作的输入等待服务器确认。压力样本中有 {b["waitsOver550ms"]} 次等待超过旧上限 550 ms。主控动作开始次数、逐帧队列和双方生命一起核对。</p>
    <p>海诺两次 W 和两次 E，主控 / 专服分别记录到 {starts["owner"]["Traverse"]} / {starts["authority"]["Traverse"]} 次穿行和 {starts["owner"]["Domain"]} / {starts["authority"]["Domain"]} 次领域。两次回溯各播一次，按激活预测键核对起手。</p>
    <p>敌方攻击打断 D，{heal["bothClearedMs"]:.1f} ms 后观测到两端虚血预览均已消失。米莱狄满级 W 的充能周期只同步给拥有者。
    满包分别合成三双鞋，每次扣 150 金。非法购买和第七件均被拒绝。</p></div></div>
    {gap_table(**d["gaps"])}
    <p class="fine">每套只统计五个相邻命中间隔。最长的一段以上次权威命中为起点，按本地缓冲槽清空的观测帧分段。
    后半段含上行、服务器施法和采样，无法直接当作单向网络时延。首次压力运行有两套输入调度错误、另两套超过 0.95 秒，单独保留在弱网记录中。</p>
    {nav([("六套按键时序 ↗", "WeakNet.html"), ("弱网数据", "WeakNetReport.json"), ("压力记录", "ChainStress.json"), ("实现与复现", "../../Docs/Phase20/Weak_Network.md")])}
    {panel("弱网实拍 · 9 张", r.gallery("Weak", WEAK_CAPTIONS))}
    <h3>额外对照 · 下行 90 ms，临时增加上行，关闭随机丢包</h3>
    {stats}
    <p>恢复用时从上行设回 90 ms 起算，到连续收到正常应答时结束。延迟组中触及引擎移动历史上限的警告出现 {d["saturationWarnings"]["Delayed"]} 次，另设的 2,400 ms 组触及 {d["saturationWarnings"]["Saturation"]} 次。极端延迟可引起位置校正，恢复后再测一次地面移动。三方停稳 120 ms 后另观察 540 ms。
    标准弱网与压力组均未触顶。</p>
    {nav([("应答阶跃", "DelayedAck.json"), ("触顶恢复", "MoveRecovery.json")])}"""
    )


def shipping(r, d):
    p = d["package"]
    unsupported = p["server"]["status"] == "unsupported"
    if unsupported:
        limit = "当前安装版引擎拒绝 TargetType.Server，未生成 MobaDemoServer.exe。游戏包直接加 -server 时实际仍为单机，无网络驱动。专服验证使用独立的 UnrealEditor -server 无头进程和两个已打包客户端。"
    else:
        limit = "运行独立打包的 MobaDemoServer.exe 和两个已打包客户端。"
    runs = p["runs"]
    solo = runs["Solo"]["SoloBot"]
    inventory = p["inventory"]
    info = []
    shots = []
    roles = {
        "Host": "监听主机",
        "Client1": "客户端 1",
        "Client2": "客户端 2",
        "EditorServer": "编辑器专服",
        "Server": "打包专服",
        "GameFlag": "参数对照",
        "SoloBot": "单人对战",
    }
    for case, records in runs.items():
        for key, row in records.items():
            uptime = (
                f"{row['stableSeconds']:.1f} s"
                if "stableSeconds" in row
                else "35 s"
                if key == "SoloBot"
                else "只测模式"
            )
            info.append((case, roles[key], row["mode"], row["binary"], uptime, row["warnings"], row["code"]))
            if "frame" in row:
                shots.append(
                    ("监听局" if case == "Listen" else "专服局") + " · " + roles[key] + "　" + row["mesh"]
                )
    stage = p["client"]
    return (
        band("02", "实际运行的 Win64 游戏包", "build")
        + f"""
    <p>{stage["bytes"] / (1024**3):.3f} GiB · Win64 Development · Cook 0 错误，{stage["warnings"]} 条警告。
    IoStore 中有 {inventory["gamePackages"]:,} 个 /Game 资源包，{inventory["required"]} 项检查通过。所有渲染端均加载 70 个音效组合与 177 个波形。
    SoloBot 的 35 秒内观测到 {solo["contacts"]} 次权威动画命中通知。</p>
    <p class="note">{limit}</p>
    {table(["场景", "角色", "运行模式", "程序", "观测", "日志警告", "退出码"], info)}
    <p>联机端核对 GameState、开战时间、双方 Pawn 与 PlayerState 上的 ASC。三人英雄目录来自类默认值。截图前确认渲染代理和实际绘制时间。警告包含旧资产的碰撞重算、Rig 类型及无头编辑器载入材质的提示，详见打包记录。</p>
    {nav([("打包与限制", "../../Docs/Phase20/Packaging.md"), ("独立进程", "PackagedSmoke.json"), ("打包日志", "PackageClient.log"), ("Server 目标", "PackageServer.log"), ("容器索引", "IoStore.csv"), ("链接记录", "ReceiptClient.json")])}
    {r.gallery("Package", shots)}
    """
    )


def timing(r, d):
    m = d["metrics"]
    fog = m["fog"]
    full = m["fullFrames"]
    groups = fog["groups"]
    byview = []
    for key, label in [("lit", "可见"), ("brush", "草丛"), ("far", "远端"), ("hidden", "隐藏合计")]:
        row = groups[key]
        byview.append(
            (
                label,
                row["frames"],
                " / ".join(map(str, row["relevant"])),
                f"{row['bytesPerSecond']:,.1f}",
                f"{row['bytesPerPacket']:.1f}",
            )
        )
    table_time = []
    memory = []
    samples = 0

    def pair(frame, key):
        return f"{frame[key]['mean']:.2f} / {frame[key]['p95']:.2f}"

    for label, key in [("米莱狄 × 六耳", "staff20"), ("米莱狄 × 海诺", "fate20"), ("合并样本", None)]:
        data = m["combat"].get(key)
        sample = data["full"] if key else full
        table_time.append(
            (
                label,
                f"{sample['frames']:,}",
                *[pair(sample, k) for k in ("serverTickMs", "clientTickMs", "pieIntervalMs")],
            )
        )
        if not data:
            continue
        samples += data["population"]["samples"]
        counts = data["population"]["counts"]
        for side, side_label in [("server", "服务端"), ("client", "客户端")]:
            fields = counts[side]

            def span(field):
                values = fields[field]["fight"]
                return f"{values['min']:g}–{values['max']:g}"

            memory.append(
                (
                    label,
                    side_label,
                    span("actors"),
                    span("components"),
                    span("audio"),
                    f"{fields['processObjects']['postGcChange']:+g}" if side == "server" else "同进程",
                )
            )
    captions = {
        "P20_Fog_brush": "草丛视野关闭",
        "P20_Fog_lit": "同一组目标可见",
        **{
            f"P20_{case}_{i}": label + " · 样本 " + str(i + 1)
            for case, label in [("staff20", "米莱狄对六耳"), ("fate20", "米莱狄对海诺")]
            for i in range(3)
        },
    }
    return (
        band("03", "视野裁剪与同屏帧时", "timing")
        + f"""
    <div class="pair"><div>
    <h3>一个连接，六个移动目标</h3>
    <p>专服到被测客户端的下行从 {groups["lit"]["bytesPerSecond"]:,.1f} 降至 {groups["hidden"]["bytesPerSecond"]:,.1f} B/s，下降 {fog["lessBytesPercent"]:.2f}%。
    每个稳定窗口同时检查相关性、Actor 通道和客户端实际副本。隐藏样本中六个动态目标均不可见，协议、公开属性与建筑等其他流量仍在。</p>
    {table(["范围", "帧", "英雄 / 兵 / 野怪", "B/s", "B/包"], byview)}</div>
    <div><h3>两名英雄、六名小兵、五台仆从、两只野怪</h3>
    <p>两局分别运行 12 轮 9 秒交战。样本要求三类行为树执行、两端同一引擎帧、15 个单位全部在场且客户端最近 200 ms 内绘制了它们的网格。夹具增加生命并补足资源、冷却和充能。</p>
    {table(["对局", "满编帧", "专服", "客户端", "PIE 间隔"], table_time)}
    <p class="fine">平均 / P95，单位为毫秒。单进程 PIE 世界的游戏线程耗时。帧间隔还包含渲染等待、采集、GC 等开销。</p></div></div>
    {nav([("交互式时间线 ↗", "Metrics.html"), ("完整测量", "MetricsReport.json"), ("视野原始帧", "fog20_Channels.csv"), ("方法与边界", "../../Docs/Phase20/Measurement.md")])}
    <h3>战斗期间的组件与回收</h3>
    {table(["对局", "世界", "Actor", "组件", "音频", "进程对象变化"], memory)}
    <p>{samples} 次普查中，专服游戏侧的外观附属网格、灯光、贴花、粒子、音频与 UI 均为零。权威蒙太奇使用的主骨骼保留。
    进程对象变化取第 9–12 轮和第 2–5 轮回收后中位数之差。测量覆盖这段战斗时长，未覆盖长时间在线运行。</p>
    {panel("视野对照和两局交战 · 8 张", r.gallery("Metrics", [captions[f.stem] for f in r.frames["Metrics"]]))}"""
    )


def visuals(r, d):
    measurements = d["visual"]["measures"]
    rows = []
    for key, label in [("ocean19", "海诺"), ("queen19", "米莱狄")]:
        group = measurements[key]
        a, b = (group["grip"][side] for side in ("owner", "observer"))
        rows.append(
            (
                label,
                a["frames"],
                b["frames"],
                f"{max(a['max_grip'], b['max_grip']):.2f}",
                f"{max(p['ms'] for p in group['peaks']):.3f}",
            )
        )
    source = ROOT / "Docs/Phase19/Visual_Reference_And_Scorecard.md"
    scores = []
    for line in source.read_text(encoding="utf8").split("## 六维复评结果")[-1].splitlines():
        if re.match(r"^\| D[1-6] ", line):
            scores.append([v.strip() for v in line.split("|")[1:6]])
    assert len(scores) == 6 and all(float(y[-1]) >= 0.85 * float(y[1]) for y in scores)
    totals = [sum(float(row[i]) for row in scores) for i in range(1, 5)]
    assert totals == [100, 37, 79.5, 89.5]
    scores.append(["合计", *[f"{total:g}" for total in totals]])
    compare = [
        ("评分与返工", "../../Docs/Phase19/Visual_Reference_And_Scorecard.md"),
        ("本轮动作测量", "../Phase20_Regression19/Visual19.json"),
        ("声音事件", "VoiceReport.json"),
        ("波形测量", "AudioReport.json"),
    ]
    if (r.out.parent / "Phase19_Verification/index.html").exists():
        compare.insert(0, ("24 组改造前后对照 ↗", "../Phase19_Verification/index.html"))
    if (r.out.parent / "Phase18_Verification/index.html").exists():
        compare.append(("合成与恢复初验", "../Phase18_Verification/index.html"))
    captions = [
        ("海诺" if i < 9 else "心魔六耳" if i < 17 else "米莱狄") + " · " + v for i, v in enumerate(HEROES)
    ]
    active = [n for n in range(24) if n not in (11, 7, 17)]
    details = panel("三英雄核心动作 · 页首三张以外的 21 张", r.gallery("Visual", captions, active))
    details += panel("挥击、位移、子机与爆点 · 14 张", r.gallery("VisualExtra"))
    details += panel(
        "专服同帧施加 12 个伤害效果与比分栏避让",
        r.gallery("Lifetime", ["两个客户端各自收到 12 个爆点与 12 个独立数字", "头顶名字避开顶部比分栏"]),
    )
    details += panel(
        "第一次受击、第二次受击、Q 命中 · 各 8 帧",
        r.gallery(
            "Contact",
            order=sorted(
                range(24),
                key=lambda i: ["Strike", "Repeat", "Sunk"].index(r.frames["Contact"][i].stem.split("_")[1]),
            ),
        ),
    )
    details += panel("装备、恢复、英雄行为树与建筑寻路 · 13 张", r.gallery("Craft", CRAFT_CAPTIONS))
    details += panel("界面布局 · 10 张", r.gallery("Layout"))
    return (
        band("04", "武器、动作与反馈", "visual")
        + f"""
    <div class="pair"><div><h3>封版构建 · 双端实测</h3>
    {table(["英雄", "主控帧", "观察帧", "最大握点距离 cm", "峰值偏差 ms"], rows)}
    <p>握点距离按腕骨到武器握点测量。观察端仅统计目标可见时段。动作使用 0.32 倍游戏时钟，
    16 段动作中有 14 段按实战通知、两段按手势节点计时。未注入延迟的六耳连招共六次命中，相邻最大间隔为 {max(r.gaps):.3f} 秒。</p>
    <p>复核 177 个原始波形，最大峰值 {d["waves"]["peak"]:.2f} dBFS。音频专项客户端实际请求 {len(r.voices["counts"])} 种声音，共 {len(r.voices["events"])} 次。</p>
    </div><div><h3>Phase 19 · 同机位视觉自评</h3>{table(["维度", "满分", "基线", "首轮", "终评"], scores)}
    <p class="fine">自评分沿用 Phase 19 逐图检查记录。此页展示重新编译后的实拍，未把回归测试折算为新评分。</p></div></div>
    {nav(compare)}{details}"""
    )


def design(r, d):
    audit = d["architecture"]
    numbers = audit["totals"]
    reg = audit["registry"]
    source = d["metrics"]["source"]
    inventory = d["metrics"]["assets"]
    handoff = d["lane"]["summary"]
    guide_samples = sum(row["samples"] for row in d["guide"])
    return (
        band("05", "依赖、生命周期与复制", "code")
        + f"""
    <div class="pair">
    <div><h3>运行模块与编辑器工具</h3>
    <p>{source["total"]["files"]} 个 C++ 文件共 {source["total"]["lines"]:,} 行，另有 {numbers["buildRules"]} 个构建文件。
    控制器按输入标签工作。英雄实现自己的机器人技能排序，通用控制器重验视野与攻击条件。
    技能槽状态、血条避让、锚点指引与体积特效批次分别独立。</p>
    <p>核对 {numbers["delegateSites"]} 个订阅点、{numbers["networkFields"]} 个网络字段、{numbers["rpcs"]} 个项目 RPC。
    {numbers["ownerOnly"]} 个属性仅同步给拥有者。运行模块没有反向包含工具模块。{d["architecture"]["controls"]} 个源码反例与 {d["evidenceControls"]} 个证据反例均被拒绝。</p>
    </div><div><h3>从类默认值到游戏实例</h3>
    <p>{reg["types"]} 种原生父类对应 {reg["projectChildren"]} 份蓝图，{reg["locks"]} 组限制标签与基线一致。
    资产清单覆盖 {inventory["GABlueprints"]} 个技能蓝图、{inventory["behaviorTrees"]} 棵行为树、
    {inventory["blackboards"]} 份黑板、{inventory["soundCues"]} 个声音组合、
    {inventory["cueNotifies"]} 个 Cue 通知和 {inventory["vfxPackages"]} 份战斗特效资源包。</p>
    <p>{handoff["mechs"]} 台仆从在首次解除激活的样本中均已解除黑板阻塞，最短推进 {handoff["minProgressCm"]} cm。
    连续三次锚点测试采样 {guide_samples} 帧，两次回溯和一次死亡都清空指引。对手仅能看见视野里的场景标记。</p>
    </div></div>
    {nav([("架构审查", "../../Docs/Phase20/Architecture_Audit_Report.md"), ("逐文件索引", "../../Docs/Phase20/Architecture_Sources.md"), ("字段与句柄", "Architecture.json"), ("蓝图回读", "ArchitectureBindings.json"), ("兵线记录", "LaneReport.json")])}
    {panel("海诺锚点 · 接近、远离与回溯", r.gallery("Guide", ["回溯后清除", "220 cm 内隐藏", "拥有者视角", "移出半径后重新指向锚点", "对手视角"], [2, 4, 1, 3, 0]))}
    {panel("仆从与兵线 · 六局分别见证塔和水晶扣血", r.gallery("Lane", order=[i for j in range(6) for i in (2 * j + 1, 2 * j)]))}"""
    )


def ledger(r, d):
    assert set(TITLES) == set(r.counts)
    rows = []
    for key, label in TITLES.items():
        n = len(r.frames.get(key, [])) + (len(r.frames["VisualExtra"]) if key == "Visual" else 0)
        rows.append((label, key + ".log", d["runs"][key], r.counts[key], n))
    title = band("06", "逐组通过数", "gates")
    rows.append(
        ("PIE 合计", "", sum(d["runs"].values()), sum(r.counts.values()), sum(row[-1] for row in rows))
    )
    return (
        title
        + f"""
    <p>按各组正常关闭的日志逐一匹配 PIE 结束行与实际通过行。压力组重复相同场景，计数包含重复验证的断言。构建、审计、资源读回、反例、独立包运行及四张独立包实拍单独统计。</p>
    {table(["场景", "原始日志", "PIE 次数", "通过项", "实拍"], rows)}
    {nav([("验收清单", "Checks.json"), ("性能与汇总", "MetricsReport.json"), ("反例运行", "NegativeControls.log"), ("源码与资源摘要", "Release20.json"), ("报告校验", "Evidence20.sha256")])}
    <p class="fine">本次覆盖 Windows 开发构建、本机回环和编辑器专服。未测公网、跨设备、Shipping 与长时部署。保留全部场景的原始图像和日志。</p>
    <div id="archive">{r.archive()}</div>"""
    )


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def movement_summary(record):
    state = record["restored"]
    return dict(
        uplinkMs=record["ack"]["uplink"],
        damage=state["strikes"],
        freshSeconds=record["fresh"]["samples"][-1][0],
        peakSavedMoves=state["peakMoves"],
        finalSavedMoves=state["savedMoves"],
        travelCm=state["travelCm"],
        maxHoldErrorCm=max(max(frame) for frame in state["holdErrorsCm"]),
    )


def save_index(r, d):
    root = r.out
    stats = d["metrics"]
    # Keep reviewable data in a portable summary, separate from large local traces and captures.
    movement = {**d["delay"], "saturation20": d["saturation"]}
    processes = {}
    for case, roles in d["package"]["runs"].items():
        processes[case] = {
            name: {
                key: row[key]
                for key in (
                    "mode",
                    "binary",
                    "code",
                    "cooked",
                    "warnings",
                    "stableSeconds",
                    "battleStart",
                    "contacts",
                    "meleeParticleDraws",
                    "verifiedASC",
                    "picks",
                )
                if key in row
            }
            for name, row in roles.items()
        }
    combat = {}
    for name, match in stats["combat"].items():
        population = match["population"]
        combat[name] = dict(
            pair=match["pair"],
            seconds=match["seconds"],
            frames=match["full"]["frames"],
            heroHits=match["heroHits"],
            samples=population["samples"],
            counts={
                key: {
                    field: [row["fight"]["min"], row["fight"]["max"], row["postGcChange"]]
                    for field, row in world.items()
                    if not (key == "client" and field.startswith("process"))
                }
                for key, world in population["counts"].items()
            },
        )
    summary = dict(
        schema=1,
        environment=stats["environment"],
        architecture=d["architecture"],
        timings=stats["fullFrames"],
        combat=combat,
        countsMethod="Min and max during combat, then difference of medians after GC (cycles 9-12 vs 2-5). Process totals cover both PIE worlds.",
        fog={
            key: stats["fog"][key]
            for key in ("groups", "lessBytesPercent", "lessBytesPerPacketPercent", "method")
        },
        sizes=stats["source"],
        assets=stats["assets"],
        audit=stats["gates"]["audit9"],
        buildErrors=stats["gates"]["buildErrors"],
        deprecated=stats["gates"]["deprecated"],
        sourceControls=d["architecture"]["controls"],
        evidenceControls=d["evidenceControls"],
        worlds=d["runs"],
        counts=r.counts,
        pieChecks=sum(r.counts.values()),
        captures=sum(len(group) for group in r.frames.values()),
        visual={
            key: {
                "maxGripCm": max(row["max_grip"] for row in value["grip"].values()),
                "maxPeakErrorMs": max(row["ms"] for row in value["peaks"]),
                "sampleFrames": {side: row["frames"] for side, row in value["grip"].items()},
            }
            for key, value in d["visual"]["measures"].items()
            if key in ("ocean19", "queen19")
        },
        audio=dict(**d["waves"], types=len(r.voices["counts"]), events=len(r.voices["events"])),
        comboGapsSeconds=r.gaps,
        profile=d["weak"]["profile"],
        weak=d["weak"]["summary"],
        hainuoStarts=d["weak"]["cases"]["tide20"]["actionStarts"],
        stress=d["stress"]["summary"],
        recovery=d["weak"]["cases"]["heal20"]["recovery"],
        movement={key: movement_summary(v) for key, v in movement.items()},
        intervals=d["gaps"],
        historyWarnings=d["saturationWarnings"],
        handoff=d["lane"]["summary"],
        guide=d["guide"],
        package={k: d["package"][k] for k in ("client", "server", "inventory", "processes")},
        processes=processes,
        sha256={
            name: digest(root / name)
            for name in (
                "Checks.json",
                "Frames.sha256",
                "MetricsReport.json",
                "WeakNetReport.json",
                "ChainStress.json",
                "Architecture.json",
                "PackagedSmoke.json",
                "../Phase20_Regression19/Visual19.json",
            )
        },
    )
    (root / "Release20.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf8", newline="\n"
    )
    evidence = [
        "index.html",
        "Checks.json",
        "Frames.sha256",
        "Release20.json",
        "Metrics.html",
        "WeakNet.html",
        "AudioReport.json",
        "VoiceReport.json",
        "MetricsReport.json",
        "WeakNetReport.json",
        "ChainStress.json",
        "DelayedAck.json",
        "MoveRecovery.json",
        "Architecture.json",
        "ArchitectureBindings.json",
        "ActionLocks.json",
        "ReadbackHeroUI.json",
        "LaneReport.json",
        "ReceiptClient.json",
        "PackagedSmoke.json",
        "CookRoots.json",
        "IoStore.csv",
        "../Phase20_Regression19/Visual19.json",
        "../Phase20_Regression16/Live16.json",
    ]
    evidence += list(d["metrics"]["rawSha256"])
    evidence += [key + ".log" for key in r.logs]
    evidence += [p.relative_to(root).as_posix() for p in (root / "Packaged").rglob("processes.json")]
    hashes = []
    for name in sorted(set(evidence)):
        hashes.append(digest(root / name) + "  " + name)
    (root / "Evidence20.sha256").write_text("\n".join(hashes) + "\n", encoding="utf8", newline="\n")


def main():
    r, d = verify()
    body = "".join(section(r, d) for section in [opening, network, shipping, timing, visuals, design, ledger])
    assert body.count("<img ") == sum(len(files) for files in r.frames.values())
    r.save(body)
    save_index(r, d)
    print("PHASE20 RELEASE VERIFIED", sum(d["runs"].values()), "PIE runs,", sum(r.counts.values()), "checks")


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--editor", action="store_true", help="Read the five PIE suites only. No package required."
    )
    args = parser.parse_args()
    if args.editor:
        from EditorReview20 import editor_review

        editor_review()
    else:
        main()
