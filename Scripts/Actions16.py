"""All source times are frame numbers at 30 Hz. Target anchors are seconds."""
import json
exec((scripts/'Motion16.py').read_text(encoding='utf8'))
actions16={}
def stroke16(key,source,event,hit,blend,limit,knots):
    assert hit in dict(knots)
    actions16[key]=dict(source=source,event='Event.Combat.'+event+'Hit',strike=hit,
                        duration=knots[-1][0],blend=blend,shaft=limit,knots=knots)

for letter,frame,end,duration in [('A',4.59,31,.70),('B',4.22,30,.72),('C',6.29,16,.76)]:
    stroke16('Attack'+letter,'Primary_Melee_'+letter+'_Slow','BasicAttack',.24,(.04,.15),0,
             [(0,.15),(.115,2.3 if letter!='C' else 3.1),(.24,frame),(.38,frame+2.2),
              (duration,end)])
stroke16('Leap','Q_Slam','BasicAttack',.32,(.04,.16),149,
         [(0,0),(.16,1.13),(.32,4),(.42,7),(.54,14),(.76,22)])
stroke16('Cleave','LevelStart','SkillQ',.24,(.036,.14),0,
         [(0,78),(.104,82.9),(.24,87),(.37,90.1),(.72,98)])
stroke16('Advance','Q_Slam','SkillW',.38,(.042,.16),154,
         [(0,0),(.145,.86),(.38,4),(.49,7.5),(.63,14),(.82,21)])
stroke16('Pillar','Q_Slam','SkillE',.34,(.044,.18),153,
         [(0,1.16),(.17,1.86),(.34,4),(.50,8),(.68,14),(.92,22)])

folder16='/Game/Blueprints/Character/LiuEr/'
path16=scripts.parent/'Saved/Phase16_Verification'
profile16_path=path16/'WukongAnimProfile.json'
if any(s in u.SystemLibrary.get_command_line() for s in ['Phase16Staff_Verification','PhaseHit_Verification']):
    path16=scripts.parent/'Saved'/('PhaseHit_Verification' if 'PhaseHit_Verification' in u.SystemLibrary.get_command_line() else 'Phase16Staff_Verification')
else:
    exec((scripts/'MobaEvidence.py').read_text(encoding='utf8'))
    path16=evidence_dir(scripts,16)
def timed16(key):
    cfg=actions16[key]
    # Rebuilding a sequence needs the original profile. Regression reads only the saved sequence.
    meta=json.loads(profile16_path.read_text(encoding='utf8'))['clips'][cfg['source']]
    assert not meta['additive'] and not meta['root_motion']
    assert meta['max_reach_cm']<390 or cfg['shaft']>0
    source=load(meta['path'])
    path=folder16+'AS16_'+key
    copy=load(path) if assets.does_asset_exist(path) else assets.duplicate_asset(meta['path'].split('.')[0],path)
    times=[v for t,i in cfg['knots'] for v in (t,i/30)]
    assert u.MobaAnimTools.retarget_timing(source,copy,times,cfg['shaft']),key
    return save(copy)

def measure16(key,frames):
    hit=actions16[key]['strike']
    limit=360 if key=='Cleave' else 380
    tip='weapon_B_front_r' if key.startswith('Attack') else 'weapon_D_r'
    reach=max(math.hypot(*f[b]) for f in frames for b in tips16)
    arcs=arc16([f for f in frames if f['t']<=hit+.14],tip)
    # Compare the first forward extremum in the attack, before any retraction or second rotation.
    slam=key in ('Leap','Advance','Pillar')
    def projection(f):
        if key=='Pillar':return -f['weapon_r'][2]
        if slam:return -f[tip][2]
        return f[tip][1]
    attack=[f for f in frames if hit-.13<=f['t']<=hit+.115]
    peak=max(attack,key=projection)
    excursion=max(map(projection,attack))-min(map(projection,attack))
    return dict(tip=tip,reach=round(reach,2),swing_arc_deg=max(arcs),peak_time=peak['t'],
                error=round(abs(peak['t']-hit),5),excursion=round(excursion,2),limit=limit)

def verify16():
    summary={}
    for key,cfg in actions16.items():
        seq=load(folder16+'AS16_'+key)
        am=load(folder16+'AM12_LiuEr_'+key)
        assert u.MobaAnimTools.check_strike(am,seq,cfg['event'],cfg['strike'],cfg['duration'],*cfg['blend']),key
        frames=sample16(seq,[i/150 for i in range(round(150*cfg['duration'])+1)])
        summary[key]=dict(cfg,**measure16(key,frames))
        u.log('P16 FIT '+key+' '+str(measure16(key,frames)))
    (path16/'Fitted16.json').write_text(json.dumps(summary,indent=2))
    for key,row in summary.items():
        assert row['reach']<row['limit'] and row['error']<=.03 and row['excursion']>25,(key,row)
        if row['source']=='Q_Slam':assert row['reach']<=330,(key,row)
    u.log('PHASE16 FIT PASS 7/7')
