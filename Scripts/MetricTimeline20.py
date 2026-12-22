"""Offline performance explorer. All displayed statistics come from the reconciled capture."""
import csv
import json
import statistics
from html import escape

def build_timeline(out,data):
    raw=json.loads((out/'MetricsInputs.json').read_text(encoding='utf8'))
    groups=data['fog']['groups']
    bar=[]
    colors=['#f3c27e','#68d6bf','#92bff5']
    for i,(key,label) in enumerate([('lit','视野内'),('brush','草丛'),('far','远端')]):
        g=groups[key]
        bar.append(f'''<div class="network"><b>{label}</b>
            <div class="bar"><i style="background:{colors[i]};width:{100*g['bytesPerSecond']/groups['lit']['bytesPerSecond']:.2f}%"></i></div>
            <span>{g['bytesPerSecond']/1000:.2f} kB/s</span><small>{g['bytesPerPacket']:.1f} B/包 · {g["frames"]} 帧 · {sum(g['relevant'])} 个相关目标</small></div>''')
    tabs,panels=[],[]
    for i,(key,opponent) in enumerate([('staff20','猴子'),('fate20','法师')]):
        g=data['combat'][key]
        with (out/g['raw']['server']).open(encoding='utf8',newline='') as f:sv=list(csv.DictReader(f))
        with (out/g['raw']['client']).open(encoding='utf8',newline='') as f:cl=list(csv.DictReader(f))
        # Fixed one-second windows by world clock; include unusually long frames and GC spikes.
        total=int(float(sv[-1]['time'])-float(sv[0]['time']))+1
        buckets=[[] for _ in range(total)]
        for r,s in zip(sv,cl):
            buckets[int(float(r['time'])-float(sv[0]['time']))].append((r,s))
        series=[]
        for bin in buckets:
            if not bin:continue
            values=[[float(r['tickMs']) for r,s in bin],[float(s['tickMs']) for r,s in bin],
                    [float(r['intervalMs']) for r,s in bin if float(r['intervalMs'])>0]]
            point=[bin[0][0]['frame'],bin[-1][0]['frame'],max(int(r['mechs']) for r,s in bin),
                   max(int(s['onScreen']) for r,s in bin)]
            point.extend([[round(statistics.mean(v),3),round(max(v),3)] for v in values])
            series.append(point)
        tabs.append(f'<button aria-pressed="{str(i==0).lower()}" aria-controls="{key}">机械师 × {opponent}</button>')
        rows=[]
        for section,label in [('full','全员同屏'),('sustained','持续交战')]:
            d=g[section]
            for stat,title in [('serverTickMs','专服'),('clientTickMs','客户端'),('pieIntervalMs','进程帧间隔')]:
                row=d[stat]
                rows.append(f'<tr><td>{label}</td><td>{title}</td><td>{row["n"]}</td>'+
                            ''.join(f'<td>{row[k]:.2f}</td>' for k in ['mean','p95','p99','max'])+'</tr>')
        pop=g['population']['counts']
        gc=[]
        for scope,col,label in [('server','processObjects','进程 UObject'),('server','processMiB','进程驻留 MiB'),
                ('server','actors','专服 Actor'),('client','actors','客户端 Actor'),
                ('server','components','专服组件'),('client','components','客户端组件'),
                ('server','audio','专服音频'),('client','audio','客户端音频')]:
            stat=pop[scope][col]
            trend=stat['postGC']
            n=max(1,max(trend)-min(trend))
            points=' '.join(f'{5+i*10},{23-(v-min(trend))/n*19:.2f}' for i,v in enumerate(trend))
            desc=' / '.join(str(round(v,1)) for v in trend)
            gc.append(f'<tr><td>{label}</td><td><svg viewBox="0 0 120 28" aria-label="{desc}" role="img"><title>{desc}</title>'
                      f'<polyline stroke="#69dac0" fill="none" stroke-width="1.7" points="{points}"/></svg></td>'
                      f'<td>{stat["fight"]["min"]:g} – {stat["fight"]["max"]:g}</td><td>{stat["postGcChange"]:+g}</td>'
                      f'<td>{stat["drained"]:g}</td></tr>')
        shots=''.join(f'<a href="{stem}.png"><img loading="lazy" src="{stem}.png" alt="{opponent}交战截图"></a>'
                      for stem in data['frames'] if key in stem)
        panels.append(f'''<section id="{key}" {"" if i==0 else "hidden"}>
          <div class="shots">{shots}</div>
          <h2>三套行为树同时运行</h2><p>共 {g["totalFrames"]:,} 帧 · {g["seconds"]:.1f} 秒 ·
          满编同屏 {g["full"]["frames"]:,} 帧 · 受到伤害的次数为机械师 {g["heroHits"][0]}、{opponent} {g["heroHits"][1]}。</p>
          <div class="scroll"><table><thead><tr><th>窗口</th><th>测量项</th><th>帧数</th>
          <th>平均 ms</th><th>P95</th><th>P99</th><th>最大值</th></tr></thead><tbody>{''.join(rows)}</tbody></table></div>
          <h2>逐秒均值</h2><p>包含开场和最后停止补充仆从的区间。拖动下方滑块或点击曲线可查看每一秒的峰值。</p>
          <div class="plot" data-values='{json.dumps(series,separators=(",",":"))}'>
          <canvas aria-label="逐秒帧时曲线"></canvas>
          <input type="range" min="0" max="{len(series)-1}" value="{len(series)//2}" aria-label="选择采样秒数">
          <div class="read" aria-live="polite"></div></div>
          <h2>每轮垃圾回收后</h2><p>折线各用自己的纵轴，共 12 个点。变化量取第 9–12 轮中位数减第 2–5 轮中位数。末列在停止召唤 9 秒后采集，兵线和英雄仍在交战。</p>
          <div class="scroll"><table><thead><tr><th>指标</th><th>趋势</th><th>战斗范围</th><th>变化量</th><th>仆从退场后</th></tr></thead>
          <tbody>{''.join(gc)}</tbody></table></div>
          <p>服务器的音频、UI、贴花、粒子、表现网格和表现灯光均为 0。储存状态的角色主骨架用于动作通知。进程数值包含编辑器与两个世界。</p>
          <nav><a href="{g['raw']['server']}">专服逐帧 CSV</a><a href="{g['raw']['client']}">客户端逐帧 CSV</a></nav></section>''')
    content=f'''<header>MOBADEMO　/　20C</header>
    <h1>迷雾与战斗性能</h1>
    <p>{escape(data["environment"]["system"])}<br>UE 5.9 Development Editor · 1920 × 1080 · AudioMixer · 1 倍速 · 单进程 PIE</p>
    <nav><a href="MetricsReport.json">指标总表</a><a href="MetricsInputs.json">原始记录</a><a href="Metrics.log">运行日志</a></nav>
    <h2>六个移动目标的复制开销</h2>
    <p>蓝方观察一名敌方英雄、三名敌方小兵、两只野怪。重复八次 3 秒采样，每次让六个目标移动 30 步。服务端相关性、实际通道、客户端 NetGUID 副本逐帧一致。</p>
    <div class="shots two"><a href="P20_Fog_lit.png"><img src="P20_Fog_lit.png" alt="目标可见"></a>
    <a href="P20_Fog_brush.png"><img src="P20_Fog_brush.png" alt="草丛中目标隐藏"></a></div>
    {''.join(bar)}
    <p>合并草丛和远端窗口，蓝方连接的下行字节率降低 <b>{data['fog']['lessBytesPercent']:.2f}%</b>，每包减少
    {data['fog']['lessBytesPerPacketPercent']:.2f}%。采样窗口从通道收敛后开始，仍包括协议、计分和公开状态等流量。<a href="fog20_Channels.csv">逐帧通道掩码</a></p>
    <h2>选择对局</h2>
    <p>保留首波双方共六名兵、两个野怪和真实英雄 AI。提高生命值、补充法力并缩短测试用技能等待，连续施法 12 轮。
    满编同屏另要求五只仆从、三类行为树都在运行，双方世界帧号相同，全部 15 个骨架最近 200 ms 内上屏。</p>
    <p>世界耗时由引擎游戏线程的 Tick 起止事件测得。进程帧间隔还包括渲染等待、编辑器、测试脚本和 GC。
    持续交战统计排除最初 9 秒及停止召唤后的尾段。百分位采用最近秩法。</p>
    <div class="toggles">{''.join(tabs)}</div>{''.join(panels)}'''
    (out/'Metrics.html').write_text(STYLE+content+JS,encoding='utf8')

STYLE="""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>MobaDemo · 20C 战斗性能</title>
<style>
*{box-sizing:border-box}body{margin:auto;padding:clamp(17px,4vw,55px);max-width:1100px;background:#0b151e;color:#f0f6fb;
font:16px/1.75 system-ui,"Microsoft YaHei",sans-serif;font-variant-numeric:tabular-nums}
header{font:700 14px monospace;color:#73d6c2;letter-spacing:.14em}h1{font-size:clamp(29px,5vw,49px);margin:7px 0}
h2{margin:2em 0 8px;font-size:clamp(21px,3.6vw,29px);letter-spacing:.02em}p{color:#bed0e1;margin:.7em 0 1.3em}a,b{color:#82dfcb}
nav,.toggles{display:flex;flex-wrap:wrap;gap:10px}button,nav a{font:inherit;text-decoration:none;border:1px solid #335363;
padding:7px 15px;border-radius:6px;background:#142936;color:#e1ecfa;cursor:pointer}button[aria-pressed=true]{color:#071e23;background:#82dfcb;font-weight:700}
a:hover,button:hover{outline:1px solid #86dacc}.shots{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin:20px 0 27px}
.two{grid-template-columns:1fr 1fr}img{width:100%;display:block;border-radius:6px}
.network{display:grid;gap:15px;align-items:center;grid-template-columns:53px auto 95px 244px;margin:12px 0;font-weight:500}
.network small{color:#c7d5e8}.bar{background:#203545;border-radius:3px}.bar i{display:block;height:16px;border-radius:3px}
.scroll{overflow:auto}table{border-collapse:collapse;width:100%;white-space:nowrap;font-size:15px}
td,th{padding:9px 14px 9px 0;text-align:right;border-bottom:1px solid #233848}td:first-child,th:first-child{text-align:left}
th{color:#92bff5}td svg{width:110px;display:block;margin-left:auto}canvas{display:block;width:100%;height:245px;cursor:crosshair}
.plot{background:#10232f;padding:15px;border-radius:8px}input{width:100%;accent-color:#70d9c2}
.read{display:flex;flex-wrap:wrap;gap:0 15px;font-size:14px}.read strong{width:100%;font-weight:500;color:#cedeef}
@media(max-width:680px){.network{grid-template-columns:52px auto 87px;gap:4px 8px}.network small{grid-column:2/4}
.shots{grid-template-columns:1fr}body{font-size:15px}button,nav a{padding:6px 10px}.plot{padding:8px}td,th{font-size:14px}}
</style><body>"""

JS="""<script>
const all=s=>Array.from(document.querySelectorAll(s))
function render(el){
 const series=JSON.parse(el.dataset.values),canvas=el.querySelector('canvas'),range=el.querySelector('input'),read=el.querySelector('.read')
 const ctx=canvas.getContext('2d'),w=canvas.clientWidth,h=canvas.clientHeight,dpr=devicePixelRatio||1
 if(!w)return
 const palette=['#73dac2','#92bff5','#f3c27e'],names=['专服','客户端','帧间隔'],x=i=>39+i*(w-51)/(series.length-1)
 let max=10
 for(const r of series) for(let k=4;k<=6;k++)max=Math.max(max,Math.ceil(r[k][0]/10)*10)
 const y=v=>h-24-(h-43)*v/max
 canvas.width=w*dpr;canvas.height=h*dpr;ctx.scale(dpr,dpr)
 ctx.font="12px sans-serif";ctx.fillStyle='#bbd0e3';ctx.textAlign='right'
 for(let a=0;a<=4;a++){
   const v=a*max/4;ctx.fillText(v,30,y(v)+4);ctx.strokeStyle='#294150'
   ctx.beginPath();ctx.moveTo(38,y(v));ctx.lineTo(w-12,y(v));ctx.stroke()
 }
 ctx.textAlign='center'
 for(let i=0;i<series.length-4;i+=w<500?30:15)ctx.fillText(i+'s',x(i),h-3)
 const index=Number(range.value),r=series[index]
 ctx.beginPath();ctx.moveTo(x(index),10);ctx.lineTo(x(index),h-24);ctx.strokeStyle='#dce9f9';ctx.stroke()
 read.innerHTML='<strong>第 '+index+' 秒 · 帧 '+r[0]+' 至 '+r[1]+' · 最多 '+r[2]+' 只仆从、'+r[3]+' 个单位上屏</strong>'
 for(let k=0;k<3;k++){
   ctx.beginPath();ctx.strokeStyle=palette[k];ctx.lineWidth=1.65
   series.forEach((p,i)=>ctx.lineTo(x(i),y(p[4+k][0])));ctx.stroke()
   ctx.beginPath();ctx.arc(x(index),y(r[k+4][0]),4,0,2*Math.PI);ctx.fillStyle=palette[k];ctx.fill()
   read.innerHTML+='<span style="color:'+palette[k]+'">'+names[k]+' '+r[4+k][0].toFixed(2)+' ms · 峰值 '+r[4+k][1].toFixed(2)+'</span>'
 }
}
function draw(){render(document.querySelector('section:not([hidden]) .plot'))}
for(const el of all('.plot')){
 const slider=el.querySelector('input'),c=el.querySelector('canvas')
 slider.oninput=()=>render(el)
 c.onpointerdown=e=>{slider.value=Math.round((e.clientX-c.getBoundingClientRect().left-39)/(c.clientWidth-51)*slider.max);render(el)}
}
for(const b of all('button'))b.onclick=()=>{
 for(const tab of all('button')){
   tab.setAttribute('aria-pressed',String(tab===b));document.getElementById(tab.getAttribute('aria-controls')).hidden=tab!==b
 }
 draw()
}
window.addEventListener('resize',draw);draw()
</script></body></html>"""
