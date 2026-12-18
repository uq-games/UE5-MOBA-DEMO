"""Build a local, standalone trace viewer from the live log cross-check, without a web server."""
from html import escape
import statistics


def chain_plot(item):
    stamps=item['contactSeconds']
    stop=stamps[-1]+.24
    scale=786/stop
    def x(t):return 78+t*scale
    svg=['<svg role="img" aria-label="按键、等待确认及服务端命中时序" viewBox="0 0 1010 287">']
    for i in range(int(stop*2)+1):
        mark=x(i*.5)
        svg.append(f'<path d="M{mark:.1f} 26V269" stroke="#2c4352" stroke-dasharray="3 4"/>'
                   f'<text x="{mark:.1f}" y="18" text-anchor="middle">{i*.5:g}s</text>')
    compact=[]
    for i,(key,hit,value) in enumerate(zip('WFQFEF',stamps,item['hits'])):
        y=51+39*i
        entry=item['inputs'][i-1] if i else {}
        a=x(entry.get('press',0))
        b=x(entry.get('dispatchOrExpiry',0))
        c=x(hit)
        title=f'{key} · 输入 {entry.get("press",0):.3f} s · 服务端命中 {hit:.3f} s'
        seen=mobile_seen=''
        if entry:
            title+=f' · 入队 {entry["bufferSeen"]:.3f} s · 出队 {entry["dispatchOrExpiry"]:.3f} s'
            marker=x(entry["bufferSeen"])
            seen=f'<path d="M{marker:.2f} {y-8}v16" stroke="#ffeaca" stroke-width="2"/>'
            mobile_seen=f'<em style="left:{(marker-78)/7.86:.2f}%"></em>'
        compact.append(f'<div class="mini"><b>{key}</b><div class="track">'
                       f'<i style="left:{(a-78)/7.86:.2f}%;width:{(b-a)/7.86:.2f}%"></i>'
                       f'{mobile_seen}'
                       f'<i style="left:{(b-78)/7.86:.2f}%;width:{(c-b)/7.86:.2f}%"></i></div>'
                       f'<span>{hit:.3f}s</span><b>−{value:g}</b></div>')
        svg.append(f'<g><title>{title}</title><text class="k" x="16" y="{y+6}">{key}</text>'
                   f'<path d="M42 {y}H870" stroke="#223745"/>'
                   f'<path d="M{a:.2f} {y} H{b:.2f}" stroke="#e4b266" stroke-width="8"/>'
                   f'{seen}'
                   f'<path d="M{b:.2f} {y} H{c:.2f}" stroke="#5bcab5" stroke-width="8"/>'
                   f'<circle cx="{a:.2f}" cy="{y}" r="5" fill="#f1f5f8"/>'
                   f'<path d="M{c:.2f} {y-8}l8 8 -8 8 -8 -8z" fill="#5ad6c1"/>'
                   f'<text x="874" y="{y+5}">{hit:.3f}s</text>'
                   f'<text class="k" x="985" text-anchor="end" y="{y+5}">−{value:g}</text></g>')
    svg.append('</svg>')
    rows=[]
    for i,(event,impact) in enumerate(zip(item['inputs'],stamps[1:])):
        rows.append(f'<tr><td>{event["key"]}</td><td>{event["press"]:.3f}</td>'
                    f'<td>{event["bufferSeen"]:.3f}</td><td>{event["dispatchOrExpiry"]:.3f}</td>'
                    f'<td>{impact:.3f}</td><td>{item["gaps"][i]*1000:.0f}</td></tr>')
    links=item['ownerLink']
    up,down=[links[-1][i]-links[0][i] for i in (3,4)]
    wait=max(event['bufferSeen']-event['press'] for event in item['inputs'])
    return f"""<div class="scroll wide">{''.join(svg)}</div>
    <div class="scroll compact">{''.join(compact)}</div>
    <div class="scroll"><table><thead><tr><th>衔接键</th><th>按下 s</th><th>入队 s</th>
    <th>出队 s</th><th>命中 s</th><th>间隔 ms</th></tr></thead><tbody>{''.join(rows)}</tbody></table></div>
    <p>本套最长相邻采样间隔 {item["peakFrameMs"]:.1f} ms，按下到观测入队最长 {wait*1000:.1f} ms。
    松开 W 至最后一击，主控上行与专服回程的丢包计数分别增加 {up}、{down}。这些计数覆盖整条连接，无法确定丢失的是哪次按键。</p>"""


def build_trace(out,data,logname='Weak.log'):
    cases=data['cases']
    s=data['summary']
    trials=[cases['combo20']['combo']]+[cases['repeat20']['combo'+str(i)] for i in range(1,6)]
    labels=['首局']+[f'连测 {i}' for i in range(1,6)]
    tabs=''.join(f'<button aria-pressed="{str(i==0).lower()}" aria-controls="run{i}">{k}</button>'
                 for i,k in enumerate(labels))
    plots=''.join(f'<section id="run{i}" {"" if i==0 else "hidden"}>{chain_plot(t)}</section>' for i,t in enumerate(trials))
    directions=dict(BlueToServer='蓝方 → 专服',RedToServer='红方 → 专服',ServerToBlue='专服 → 蓝方',ServerToRed='专服 → 红方')
    rows=[]
    for k,label in directions.items():
        q=[v['links'][k] for v in cases.values()]
        packets=sum(t['outPackets'] for t in q)
        lost=sum(t['outLost'] for t in q)
        rtt=statistics.median(n for t in q for n in t['rttSamplesMs'])
        rows.append(f'<tr><td>{label}</td><td>{packets:,}</td><td>{lost}</td><td>{lost/packets:.2%}</td>'
                    f'<td>{rtt:.1f}</td><td>{sum(t["outBytes"] for t in q)/1024:.1f}</td></tr>')
    critical=cases['expire20']['expiry']['visibleSeconds']*1000
    page="""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1"><title>六耳输入时序 · MobaDemo 1.0</title>
    <style>
    *{box-sizing:border-box}body{margin:0;color:#d4e2e9;background:#0a151e;font:15px/1.7 system-ui,"Microsoft YaHei",sans-serif}
    main{max-width:1110px;margin:auto;padding:40px 24px 68px}h1{font-size:clamp(29px,4.8vw,46px);line-height:1.25;margin:.4em 0;color:white}
    h2{color:white;margin:36px 0 12px}a{color:#72dcca;text-underline-offset:5px;margin-right:24px}p{color:#a8c1cf;margin:10px 0 18px}
    small{color:#6dd8c1;letter-spacing:2px;font-weight:650}strong,.k{color:white;fill:white;font-weight:650}
    .scroll{overflow-x:auto;border-radius:10px;background:#10222e;margin-top:12px}svg,table{width:100%;min-width:670px}
    svg{display:block;padding:12px 8px;fill:#a9c1cb;font:15px Consolas,monospace}table{border-collapse:collapse;font-variant-numeric:tabular-nums}
    td,th{padding:8px 14px;text-align:right;border-bottom:1px solid #203848}td:first-child,th:first-child{text-align:left}
    th{font-weight:500;color:#9fb9c7}button{background:#142a36;border:1px solid #33505f;color:#ccdae2;border-radius:7px;margin:3px 7px 3px 0;padding:8px 17px;cursor:pointer;font:inherit}
    button[aria-pressed=true]{background:#72dcca;color:#092732;border-color:#72dcca;font-weight:650}button:focus-visible{outline:2px solid #e4b266}
    .legend{display:flex;gap:6px 24px;flex-wrap:wrap;color:#b6c9d3;font-size:14px;margin:13px 0 0}
    .compact{display:none}.mini{display:grid;grid-template-columns:18px 1fr 52px 40px;gap:6px;align-items:center;padding:9px 10px;
    font:14px/1.5 Consolas,monospace;border-bottom:1px solid #273c49}.mini b:last-child{text-align:right;color:#fff}
    .track{height:7px;background:#263e4a;position:relative}.track i{position:absolute;top:0;height:100%;background:#e4b266}
    .track em{position:absolute;top:-3px;height:13px;width:2px;background:#ffeaca;z-index:1}
    .track i:last-child{background:#5bcab5}.track i:before{content:"";background:white;position:absolute;left:-2px;top:0;
    width:4px;height:7px;border-radius:2px}.track i:last-child:before{left:auto;right:-3px;width:7px;transform:rotate(45deg);background:#5ad6c1}
    @media(max-width:750px){.compact{display:block}.wide{display:none}nav{display:grid;grid-template-columns:repeat(3,1fr)}.legend{font-size:13px}}
    @media(max-width:620px){main{padding:24px 14px}button{padding:6px 9px}
    table{min-width:0;font-size:clamp(10px,3.15vw,13px);table-layout:fixed;line-height:1.4}
    td,th{padding:10px 3px;text-align:center;overflow-wrap:anywhere}td:first-child,th:first-child{text-align:center}h2{font-size:20px}}
    </style><main>"""
    page+=f"""<small>MOBADEMO 1.0 · 20A / PIE</small><h1>从按键到专服命中</h1>
    <p>一局独立测试，另一局连续五套。主控关闭自动普攻，W 蓄力后松开，随后 F、Q、F、E、F 各输入一次。
    六套共 <strong>36 次命中</strong>，相邻命中最长间隔 <strong>{max(max(t['gaps']) for t in trials)*1000:.0f} ms</strong>。</p>
    <nav aria-label="选择连招轮次">{tabs}</nav>
    <div class="legend"><span>● 输入</span><span style="color:#e4b266">━ 按下至出队</span>
    <span style="color:#5bcab5">━ 出队至专服命中</span><span>◆ 首次观测到扣血</span><span>最右列为单次伤害</span></div>
    {plots}<p>各行使用同一局的服务端世界时钟，以 W 松开采样帧为零点。浅色竖线表示首次观察到输入槽被占用。随后首次观察到清空记为出队。
    间隔为相邻两次权威命中的时间差。只有预测接触点落在 220 ms 窗口内才可申请等待确认，服务端仍独立判定。
    过早输入的对照组中，F 在 {critical:.0f} ms 后消失，只造成 W 的 260 点伤害。逐帧采样存在一帧左右的观测误差。</p>
    <h2>四个发包方向</h2><p>单进程 PIE，专服与两个客户端分别设置单向 90 ± 15 ms、随机丢包 2%，游戏速度 1 倍。
    {len(cases)} 局合计 {s['outPackets']:,} 个出站包，UE 报告丢失 {s['outLost']} 个。连接 AvgLag 中位数 {s['medianRttMs']:.1f} ms，
    P95 为 {s['p95RttMs']:.1f} ms。按各连接定时观察统计，含帧调度和确认时间。未等待断线时仍在途的包。</p>
    <div class="scroll"><table><thead><tr><th>方向</th><th>已发包</th><th>报告丢失</th><th>占比</th>
    <th>往返中位 ms</th><th>出站 KiB</th></tr></thead><tbody>{''.join(rows)}</tbody></table></div>
    <p><a href="WeakNetReport.json">逐局 JSON</a><a href="{escape(logname)}">原始日志</a></p></main>"""
    page+="""<script>
    const b=Array.from(document.querySelectorAll('button'));
    b.forEach((el,i)=>el.addEventListener('click',()=>b.forEach((it,k)=>{
      it.setAttribute('aria-pressed',String(i===k))
      document.getElementById('run'+k).hidden=i!==k
    })))
    </script></html>"""
    (out/'WeakNet.html').write_text(page,encoding='utf8')
