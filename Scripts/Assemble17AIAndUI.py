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
u.log('PHASE17 ASSEMBLY PASS' if build else 'PHASE17 READBACK PASS')
