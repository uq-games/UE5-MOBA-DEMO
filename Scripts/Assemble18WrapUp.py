"""Run using RunPhase.ps1 18 Bind18, then Readback18 in a fresh editor, never by file I/O."""
from pathlib import Path
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('Assemble18Items','Assemble18Recovery'):
    file=scripts/(module+'.py')
    exec(compile(file.read_text(encoding='utf8'),str(file),'exec'),{})
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
build='Readback18' not in u.SystemLibrary.get_command_line()
folder=base+'AI/'
bb=folder+'BB_MobaHeroBot'
bt=folder+'BT_MobaHeroBot'
board=create(bb,u.BlackboardData,u.BlackboardDataFactory()) if build else load(bb)
tree=create(bt,u.BehaviorTree,u.BehaviorTreeFactory()) if build else load(bt)
mode=load(base+'Game/BP_MobaGamemode')
assert u.MobaTreeTools.hero_tree(tree,board,build)
if build:
    save(board)
    save(tree)
    setup(mode,hero_bot_tree=tree)
assert defaults(mode).get_editor_property('hero_bot_tree')==tree
u.log('P18 BB_MobaHeroBot BT_MobaHeroBot 10 keys / 4 branches / Both abort / BP_MobaGamemode')
# Animated crystal physics extends ~274 cm from its center. Combat and movement
# use the placed nexus capsule and explicit static nav blocker on both teams.
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_name()=='L_Mojia1v1'
actors={a.get_actor_label():a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()}
dirty=False
for side in ('Blue','Red'):
    actor=actors[side+'_Crystal_Core']
    part=actor.get_component_by_class(u.SkeletalMeshComponent)
    if build and part.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION:
        actor.modify()
        part.modify()
        part.set_collision_profile_name('NoCollision')
        part.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        dirty=True
    assert part.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION
    blocker=actors[side+'_Crystal_NavBlocker'].get_component_by_class(u.StaticMeshComponent)
    body=actors['CombatNexus_'+side].get_component_by_class(u.CapsuleComponent)
    assert blocker.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION and body.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION
    assert abs(body.get_scaled_capsule_radius()-125)<.1
    u.log(f'P18 {side} core mesh cosmetic / static blocker live / combat radius 125')
if dirty:assert u.get_editor_subsystem(u.LevelEditorSubsystem).save_current_level()
u.log('PHASE18 ASSEMBLY PASS' if build else 'PHASE18 READBACK PASS')
