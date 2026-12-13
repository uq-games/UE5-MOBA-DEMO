def liuer(server,clients,pcs):
 b,r=pcs['Blue'],pcs['Red']
 blue,red=[next(h for h in units(server,H) if side(h)==s) for s in ('Blue','Red')]
 def at(h,x,y,z=115):assert h.teleport(u.Vector(x,y,z),u.Rotator())
 def cast(key,target=red):
  assert aim(b,pos(target) if isinstance(target,u.Actor) else target)
  press(b,key)
 def aura(pc,kind):
  return [a for a in units(pc,cls('GCN_Neutral')) if kind in a.get_class().get_name() and not a.get_editor_property('hidden') and a.get_editor_property('aura').is_active()]
 def clones(w=server):return units(w,cls('SummonCharacter'))
 def reset():
  t=u.GameplayTagContainer()
  t.import_text('(GameplayTags=((TagName="Cooldown.Skill.W")))')
  asc(blue).remove_active_effects_with_granted_tags(t)
 def buff(k):return tagged(blue,'State.Buff.LiuEr'+k)
 # Hold the 300 cm range test between the two beds, clear of the earlier minion wave.
 at(blue,-150,1000)
 at(red,150,1000)
 yield .6
 check('4 granted skills per hero, ABP and QWE HUD',all(len(asc(h).get_all_abilities())==4 and 'ABP_MobaLiuEr' in h.get_editor_property('mesh').get_anim_instance().get_class().get_name() for h in (blue,red,b.get_controlled_pawn(),r.get_controlled_pawn())) and all(str(widget(ui(pc),u.TextBlock,'Slot'+k).get_text()).startswith(k) for pc in (b,r) for k in 'QWE'))
 ad=attr(blue,'AttackDamage')
 armor=1+attr(red,'Armor')/100
 before=hp(red)
 cast('BasicAttack')
 yield .82
 check('normal swing misses at 300',hp(red)==before,(str(pos(blue)),str(pos(red))))
 speed=attr(blue,'MoveSpeed')
 mp=attr(blue,'Mana')
 cast('SkillQ')
 yield .36
 check('Q mana cooldown guard speed and passive',buff('ShieldReactive') and buff('EnhancedAttack') and approx(attr(blue,'Shield'),140+.8*ad) and approx(attr(blue,'MoveSpeed'),1.25*speed) and tagged(blue,'Cooldown.Skill.Q') and attr(blue,'Mana')<mp,(attr(blue,'Shield'),attr(blue,'MoveSpeed'),attr(blue,'Mana')))
 check('guard GameplayCue on both clients',all(aura(pc,'LiuEr_Shield') for pc in (b,r)))
 shot(b,'MobaGuard')
 dmg(red,blue,35)
 boosted=attr(blue,'MoveSpeed')
 yield .5
 dmg(red,blue,35)
 check('counter triggers once on two hits',buff('Counter') and boosted>1.25*speed and approx(attr(blue,'MoveSpeed'),boosted),boosted)
 cast('BasicAttack')
 yield .38
 check('heavy swing connects at 300 and consumes buff',not buff('EnhancedAttack') and approx((before-hp(red))*armor,1.65*ad),(before,hp(red),armor))
 yield .28
 check('second hit did not refresh counter',not buff('Counter') and approx(attr(blue,'MoveSpeed'),speed*1.25))
 yield 2.35
 check('remaining guard removed on expiry',attr(blue,'Shield')==0 and attr(blue,'MoveSpeed')==speed and not buff('ShieldReactive'))
 z=pos(red).z
 before=hp(red)
 cast('SkillE')
 t0=None
 high=z
 for _ in range(53):
  yield .035
  high=max(high,pos(red).z)
  if tagged(red,'State.CrowdControl.Stun'):
   if not t0:
    t0=G.get_time_seconds(server)
    shot(b,'MobaSlam')
  elif t0:break
 dt=G.get_time_seconds(server)-(t0 or 0)
 check('E damage launch 1s stun mark',t0 and .88<dt<1.14 and high-z>40 and tagged(red,'State.Mark.LiuEr') and hp(red)<before,(z,high,dt,hp(red),before,tagged(red,'State.Mark.LiuEr')))
 yield .26
 before=hp(red)
 cast('BasicAttack')
 yield .94
 check('marked heavy hit consumes mark and deals 110 bonus',not tagged(red,'State.Mark.LiuEr') and approx((before-hp(red))*armor,ad*1.65+110),(before,hp(red)))
 c=asc(red)
 ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_RespawnRestore.GE_RespawnRestore_C')
 c.apply_gameplay_effect_spec_to_self(c.make_outgoing_spec(ge,1,c.make_effect_context()))
 at(blue,-850,-430)
 at(red,-710,-430)
 yield .4
 before=hp(red)
 origin=pos(blue)
 cast('SkillW',around(blue,-480,0))
 yield .47
 distance=(pos(blue)-origin).length()
 check('W sweep in open lane; one clone at origin',430<=distance<=482 and len(clones())==1 and (pos(clones()[0])-origin).length()<100,(distance,str(pos(blue)),[str(pos(a)) for a in clones()]))
 shot(b,'MobaClone')
 yield .9
 check('clone team, 45% AD, autonomous strike',len(clones())==1 and side(clones()[0])=='Blue' and approx(attr(clones()[0],'AttackDamage'),ad*.45) and hp(red)<before,(before,hp(red)))
 prev=xp(red)
 yield 2.6
 check('clone expires without reward',not clones() and xp(red)==prev)
 bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
 bp=pos(bush)
 at(blue,bp.x,bp.y-330)
 at(red,bp.x+640,bp.y-430)
 reset()
 yield .5
 cast('SkillW',around(blue,-450,0))
 yield .6
 clone=clones()[0]
 check('clone visible outside grass',len(clones(r))==1,(str(pos(red)),hp(red),str(pos(clone)),len(clones(r)),tagged(clone,'State.InBush')))
 clone.get_component_by_class(u.CharacterMovementComponent).disable_movement()
 clone.teleport(bp,u.Rotator())
 yield .42
 check('clone disappears in grass',not clones(r) and tagged(clone,'State.InBush') and clones(b))
 clone.teleport(bp+u.Vector(0,-330,0),u.Rotator())
 yield .42
 check('clone re-enters on exit',len(clones(r))==1 and not tagged(clone,'State.InBush'),(str(pos(red)),hp(red),str(pos(clone)),len(clones(r)),tagged(clone,'State.InBush')))
 tower=structs(server,T,'Blue')
 at(blue,pos(tower).x+300,pos(tower).y)
 reset()
 yield .45
 origin=pos(blue)
 cast('SkillW',pos(tower))
 yield .61
 delta=pos(blue)-origin
 check('tower blocks dash on near side, no fall',pos(blue).x>pos(tower).x and delta.x<0 and delta.length()<300 and abs(delta.z)<45,(str(delta),str(pos(tower)),str(pos(blue))))
 check('two casts within lifetime evict oldest',len(clones())==1 and not u.SystemLibrary.is_valid(clone))
 prev=gold(red)
 dmg(red,clones()[0],9999)
 check('enemy killing clone gets 12 gold',gold(red)==prev+12,gold(red)-prev)
