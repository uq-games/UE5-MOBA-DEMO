"""Fail on missing client feedback, even when a gameplay assertion succeeded."""
import collections,json,re,sys
from pathlib import Path
log=Path(sys.argv[1])
text=log.read_text(encoding='utf8',errors='replace')
assert 'PHASE15 PIE PASS 3/3' in text and text.count('MOBA3 PIE FINISHED')==3
events=re.findall(r'P15 VOICE (\S+) C15_(\w+) (\S+)',text)
counts=collections.Counter(key for world,key,source in events)
required=set('Pole PoleWind Landing Leap Finisher Pillar Spear SpearHit EchoHit Anchor ToMelee ToStaff Blade BladeHit Domain Stardust Rewind Drone Rotor Split Merge Drop Deploy Charge Shock Implode TurretLockAlert Cannon NexusCannon BushRustle Shop'.split())
missing=required-counts.keys()
assert not missing,(missing,counts)
assert counts['BushRustle']>=2
clients={w for w,k,src in events}
assert len(clients)==2,clients
for client in clients:
    targets=[src for w,k,src in events if w==client and k=='SpearHit']
    assert sum('Minion' in src for src in targets)>=2 and sum('Hero' in src for src in targets)>=2,targets
    assert any(w==client and k=='EchoHit' for w,k,src in events),client
for kind in ('Turret','Nexus'):
    assert any(kind in src for w,k,src in events if k=='TurretLockAlert'),kind
assert 'S10_Hit' not in text and 'P15 VOICE UEDPIE_0_' not in text
assert text.count('CHECK PASS dedicated server has zero audio components')>=7
assert 'CHECK PASS five submissions limited by shared swarm concurrency' in text
(log.parent/'VoiceReport.json').write_text(json.dumps(dict(counts=counts,events=events),indent=2))
print('PHASE15 AUDIO PASS 3/3',len(events),'client spawns')
