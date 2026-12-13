import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
character=base+'Character/'
def art_for(hero,mesh_path,anim_path,clips,actions):
    mesh=load(mesh_path)
    skeleton=mesh.get_editor_property('skeleton')
    sequences={}
    for keyname,name in clips.items():
        seq=load(anim_path+name)
        assert seq.get_editor_property('skeleton')==skeleton and seq.get_play_length()>.01,name
        sequences[keyname]=seq
        u.log('ART '+hero+' '+name+' '+str(seq.get_play_length()))
    f=u.AnimBlueprintFactory()
    f.set_editor_properties(dict(target_skeleton=skeleton,parent_class=cls('MobaHeroAnimInstance')))
    abp=create(character+'ABP_Moba'+hero,u.AnimBlueprint,f)
    assert u.MobaAnimTools.configure_locomotion(abp,sequences['idle'],sequences['run'])
    save(abp)
    montages={}
    for action,(seq,seconds) in actions.items():
        f=u.AnimMontageFactory()
        f.set_editor_properties(dict(target_skeleton=skeleton,source_animation=sequences[seq]))
        am=create(character+hero+'/AM_'+hero+'_'+action,u.AnimMontage,f)
        am.set_editor_property('rate_scale',sequences[seq].get_play_length()/seconds)
        save(am)
        montages[action]=am
    u.log('ART ABP_Moba'+hero+' compiled')
    return mesh,abp.generated_class(),sequences,montages
def liuer_art():
    folder='/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/'
    return art_for('LiuEr',folder+'Skins/Infernal/Meshes/Wukong_Infernal',folder+'Animations/',
        dict(idle='Idle',run='Jog_Fwd',attack='Primary_Melee_A_Slow',heavy='Primary_Melee_C_Slow',cast='Cast',death='Death',slam='Q_Slam',dash='Primary_Melee_Air'),
        dict(Attack=('attack',.67),Heavy=('heavy',.79),Q=('cast',.56),W=('dash',.46),E=('slam',.9),Death=('death',1.6)))
