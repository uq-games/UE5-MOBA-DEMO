"""Run with UE Python. Readback uses a new editor process with no asset writes."""
import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
build='Readback17' not in u.SystemLibrary.get_command_line()
def tree(bb,bt,assemble,pawns):
    folder=base+'AI/'
    board=create(folder+bb,u.BlackboardData,u.BlackboardDataFactory()) if build else load(folder+bb)
    behavior=create(folder+bt,u.BehaviorTree,u.BehaviorTreeFactory()) if build else load(folder+bt)
    assert assemble(behavior,board,build),bt
    if build:
        save(board)
        save(behavior)
    for name in pawns:
        pawn=load(minions+'BP_'+name)
        if build:setup(pawn,behavior_tree_asset=behavior)
        assert defaults(pawn).get_editor_property('behavior_tree_asset')==behavior,name
    u.log(f'P17 {bb} {bt} nodes, observers and defaults OK {pawns}')
tree('BB_MobaMinion','BT_MobaLaneMinion',u.MobaTreeTools.lane_tree,
     ['Minion_Melee','Minion_Ranged','Summon_MiladyMech','Summon_LiuErClone'])
tree('BB_MobaNeutral','BT_MobaNeutralCreep',u.MobaTreeTools.neutral_tree,
     ['Neutral_RiverCrab','Neutral_Elite'])
asset=load(ui+'WBP_OverheadHealthBar')
parts={w.widget.get_name():w.widget for w in widgets.get_widgets(asset).widgets if w.widget}
name='PatienceProgressBar'
if build:
    asset.modify()
    bar=add(asset,u.ProgressBar,name,parts['OverheadTracks'])
    position(bar,(0,0),(116,104),(128,4),(.5,.5))
    bar.get_editor_property('slot').set_z_order(5)
    assert u.MobaTreeTools.patience_style(bar,True)
    widgets.compile_widget_blueprint(asset)
    save(asset)
else:
    bar=parts[name]
    assert bar.get_parent()==parts['OverheadTracks'] and u.MobaTreeTools.patience_style(bar,False)
    slot=bar.get_editor_property('slot')
    assert slot.get_position()==u.Vector2D(116,104) and slot.get_size()==u.Vector2D(128,4)
camps=[a for a in actors.get_all_level_actors() if isinstance(a,u.MobaNeutralCampSpawner)]
radii=[a.get_editor_property('leash_radius') for a in camps]
u.log(f'P17 overhead {name} and camp radii {radii}')
assert len(radii)==2 and all(r==520 for r in radii)
u.log('PHASE17 ASSEMBLY PASS' if build else 'PHASE17 READBACK PASS')
