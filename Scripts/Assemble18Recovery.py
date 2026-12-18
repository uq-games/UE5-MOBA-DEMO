"""Author or verify the D input, shared ability, persistent cue and both mint preview bars."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'MobaHeroes.py').read_text(encoding='utf8'))
build18='Readback18' not in u.SystemLibrary.get_command_line()
recovery='Ability.Utility.Recovery'
cue18='GameplayCue.Utility.Recovery'
buff18='State.Ability.Recovery'
cd18='Cooldown.Utility.Recovery'
def recovery_input():
    action=create(player+'IA_Recovery',u.InputAction,None) if build18 else load(player+'IA_Recovery')
    imc=load(player+'IMC_MobaDefault')
    config=load(player+'DA_MobaInputConfig')
    if build18:
        action.modify()
        action.set_editor_property('value_type',u.InputActionValueType.BOOLEAN)
        save(action)
        imc.modify()
        imc.unmap_key(action,key('D'))
        imc.map_key(action,key('D'))
        save(imc)
        binding=u.MobaAbilityInputBinding()
        binding.set_editor_properties(dict(input_action=action,input_tag=tag(recovery),preview_on_hold_activate_on_release=False))
        config.modify()
        config.set_editor_property('ability_bindings',[v for v in config.get_editor_property('ability_bindings')
            if v.get_editor_property('input_action')!=action]+[binding])
        save(config)
    mappings=imc.get_editor_property('default_key_mappings').get_editor_property('mappings')
    assert [m.get_editor_property('action') for m in mappings if m.get_editor_property('key').export_text()=='D']==[action]
    entry,=[v for v in config.get_editor_property('ability_bindings') if recovery in v.get_editor_property('input_tag').export_text()]
    assert entry.get_editor_property('input_action')==action and not entry.get_editor_property('preview_on_hold_activate_on_release')
    u.log('P18 IA_Recovery / IMC_MobaDefault / DA_MobaInputConfig D verified')

def recovery_effects():
    palette=load(base+'Presentation/CombatFX/DA_CombatEffects')
    gcn=gas+'GameplayCues/GCN_Recovery'
    if build18:
        styles={k:v for k,v in palette.get_editor_property('styles').items() if cue18 not in k.export_text()}
        source=next(v for k,v in styles.items() if 'Hainuo.Recall' in k.export_text())
        ground=source.get_editor_property('ground')
        style=u.MobaCueStyle()
        style.set_editor_properties(dict(ground=ground,seconds=4.,particle_scale=.18,particle_offset=u.Vector(0,0,18),
            repeat_interval=1.,loop_particle=source.get_editor_property('loop_particle'),dark_rim_color=u.LinearColor(.01,.16,.12,1),
            primary_color=u.LinearColor(.04,1.,.38,1),core_color=u.LinearColor(.64,1.,.78,1)))
        styles[tag(cue18)]=style
        palette.modify()
        palette.set_editor_property('styles',styles)
        save(palette)
        b=bp(gcn,'MobaGCN_Sigil')
        for n in ('inner','outer_ring'):comp(defaults(b),n).set_editor_property('decal_material',ground)
        setup(b,gameplay_cue_tag=tag(cue18),ring_material=ground,radius=102.,double_ring=False)
        active=timed(gas+'GE_Recovery_Active',0,buff18,cue18)
        cd=timed(gas+'GE_CD_Recovery',45,cd18)
        setup(bp(gas+'GA_Recovery','MobaGA_Recovery'),startup_input_tag=tag(recovery),active_effect=active,
              cooldown_gameplay_effect_class=cd,cooldown_base=45.,cooldown_step=0.)
    cue=defaults(load(gcn))
    style,=[v for k,v in palette.get_editor_property('styles').items() if cue18 in k.export_text()]
    assert cue18 in cue.get_editor_property('gameplay_cue_tag').export_text()
    assert style.get_editor_property('ground')==cue.get_editor_property('ring_material') and style.get_editor_property('loop_particle')
    ability=load(gas+'GA_Recovery')
    cdo=defaults(ability)
    assert isinstance(cdo,u.MobaGA_Recovery) and recovery in cdo.get_editor_property('startup_input_tag').export_text()
    assert cdo.get_editor_property('cooldown_base')==45.
    for name18,field,state in [('GE_Recovery_Active','active_effect',buff18),('GE_CD_Recovery','cooldown_gameplay_effect_class',cd18)]:
        effect=load(gas+name18)
        assert cdo.get_editor_property(field)==effect.generated_class()
        tc,=[v for v in defaults(effect).get_editor_property('ge_components') if v.get_class().get_name()=='TargetTagsGameplayEffectComponent']
        assert state in tc.get_editor_property('InheritableGrantedTagsContainer').export_text()
        if state==buff18:
            assert defaults(effect).get_editor_property('duration_policy')==u.GameplayEffectDurationType.INFINITE
            assert any(cue18 in c.export_text() for c in defaults(effect).get_editor_property('gameplay_cues'))
        else:assert defaults(effect).get_editor_property('duration_policy')==u.GameplayEffectDurationType.HAS_DURATION
    u.log('P18 GA_Recovery / GE_CD_Recovery / GE_Recovery_Active / GCN_Recovery / palette verified')
    return ability.generated_class()

def bind_heroes(ability):
    texpath=ui+'Icons/T_Skill_Recovery'
    if build18 and not assets.does_asset_exist(texpath):
        task=u.AssetImportTask()
        task.set_editor_properties(dict(filename=str(scripts.parent/'Art/Phase18/Skill_Recovery.png'),
            destination_path=ui+'Icons',destination_name='T_Skill_Recovery',automated=True,replace_existing=False,save=True))
        tools.import_asset_tasks([task])
        if not assets.does_asset_exist(texpath) and assets.does_asset_exist(ui+'Icons/Skill_Recovery'):
            assert assets.rename_asset(ui+'Icons/Skill_Recovery',texpath)
        tex=load(texpath)
        tex.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
            lod_group=u.TextureGroup.TEXTUREGROUP_UI,mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            srgb=True,max_texture_size=256))
        save(tex)
    tex=load(texpath)
    for hero in ('LiuEr','Hainuo','Milady'):
        data=load(heroes+'DA_Hero_'+hero)
        if build18:
            info=u.MobaAbilityDisplayInfo()
            info.set_editor_properties(dict(icon=tex,name='恢复',
                description='4 秒内每秒回复 7% 最大生命和 5% 最大法力。可移动。\n受到敌方英雄、召唤物或防御建筑伤害时中断。冷却 45 秒。'))
            labels={k:v for k,v in data.get_editor_property('ability_display_map').items() if recovery not in k.export_text()}
            labels[tag(recovery)]=info
            startup=[v for v in data.get_editor_property('startup_abilities') if v!=ability]+[ability]
            data.modify()
            data.set_editor_properties(dict(startup_abilities=startup,ability_display_map=labels))
            save(data)
        startup=list(data.get_editor_property('startup_abilities'))
        assert len(startup)==6 and startup.count(ability)==1,hero
        assert [v.get_editor_property('icon') for k,v in data.get_editor_property('ability_display_map').items()
                if recovery in k.export_text()]==[tex]
    u.log('P18 three hero startup sets 3x6 and T_Skill_Recovery verified')

def recovery_bars():
    for asset,root,main in [('WBP_BattleHUD','BattleCanvas','HealthBar'),
                            ('WBP_OverheadHealthBar','OverheadTracks','HealthProgressBar')]:
        hud=load(ui+asset)
        tree={v.widget.get_name():v.widget for v in widgets.get_widgets(hud).widgets if v.widget}
        hp=tree[main]
        slot=hp.get_editor_property('slot')
        lag=tree['DamageLagBar'].get_editor_property('slot')
        if build18:
            hud.modify()
            bar=add(hud,u.ProgressBar,'PendingHealBar',tree[root])
            bar.modify()
            # A dark unfilled track keeps the mint segment legible against both teams' colors.
            lag_bar=tree['DamageLagBar']
            lag_bar.modify()
            lag_style=lag_bar.get_editor_property('widget_style')
            def flat(col):
                return u.SlateBrush(draw_as=u.SlateBrushDrawType.IMAGE,tint_color=u.SlateColor(specified_color=col))
            lag_style.set_editor_property('background_image',flat(u.LinearColor(.009,.019,.024,1)))
            lag_bar.set_editor_property('widget_style',lag_style)
            preview=hp.get_editor_property('widget_style')
            preview.set_editor_property('fill_image',flat(u.LinearColor(1,1,1,1)))
            bar.set_editor_property('widget_style',preview)
            bar.set_editor_property('border_padding',u.Vector2D(0,0))
            bar.set_fill_color_and_opacity(u.LinearColor(.39,1.,.74,.80))
            bar.set_percent(0.)
            bar.set_visibility(u.SlateVisibility.COLLAPSED)
            where=bar.get_editor_property('slot')
            where.modify()
            where.set_anchors(slot.get_anchors())
            where.set_alignment(slot.get_alignment())
            where.set_position(slot.get_position())
            where.set_size(slot.get_size())
            where.set_z_order(2)
            slot.modify()
            slot.set_z_order(3)
            if main=='HealthBar':
                tree['HealthBarShine'].get_editor_property('slot').set_z_order(4)
                mount_skills(hud,tree)
            else:
                tree['ShieldProgressBar'].get_editor_property('slot').set_z_order(4)
                tree['HealthSegmentOverlay'].get_editor_property('slot').set_z_order(5)
            widgets.compile_widget_blueprint(hud)
            if main=='HealthBar':
                setup(hud,tracked_skill_input_tags=[tag('Ability.Skill.'+k) for k in 'QWE']+
                      [tag('Ability.Utility.Recall'),tag(recovery)])
            else:save(hud)
            tree={v.widget.get_name():v.widget for v in widgets.get_widgets(hud).widgets if v.widget}
        bar=tree['PendingHealBar']
        w=bar.get_editor_property('slot')
        assert abs(bar.get_editor_property('fill_color_and_opacity').a-.80)<.001
        assert w.get_position()==slot.get_position() and w.get_size()==slot.get_size()
        assert lag.get_z_order()<w.get_z_order()<slot.get_z_order() and bar.get_visibility()==u.SlateVisibility.COLLAPSED
        assert bar.get_editor_property('widget_style').get_editor_property('background_image').get_editor_property('draw_as')==u.SlateBrushDrawType.NO_DRAW_TYPE
        if main=='HealthBar':
            for name in ['KeyPlate','Key','CD','SkillFrame','Icon','Carving','Sweep']:assert name+'D' in tree
            assert str(tree['KeyD'].get_text())=='D'
            assert recovery in defaults(hud).get_editor_property('tracked_skill_input_tags')[-1].export_text()
        u.log(f'P18 {asset} PendingHealBar z={w.get_z_order()} geometry={w.get_size()}')

def mount_skills(hud,tree):
    for i,k in enumerate('QWETD'):
        x=72*(i-2)
        for name,kind,dx,y,w,h,z in [
            ('SkillFrame',u.Border,0,-105,68,68,1),('Icon',u.Image,0,-105,64,64,2),
            ('Sweep',u.Image,0,-105,64,64,3),('Carving',u.Image,0,-105,71,71,3),
            ('CD',u.TextBlock,0,-105,64,43,4),('KeyPlate',u.Border,23,-82,21,21,4),
            ('Key',u.TextBlock,23,-82,21,21,5)]:
            obj=add(hud,kind,name+k,tree['BattleCanvas'])
            obj.modify()
            position(obj,(.5,1),(x+dx,y),(w,h),(.5,.5))
            s=obj.get_editor_property('slot')
            s.set_z_order(z)
            if kind==u.TextBlock:s.set_auto_size(True)
            if k!='D':continue
            template=tree[name+'T']
            if kind==u.Border:obj.set_brush_color(template.get_editor_property('brush_color'))
            elif kind==u.Image:
                if name!='Icon':obj.set_brush(template.get_editor_property('brush'))
                else:obj.set_brush_from_texture(load(ui+'Icons/T_Skill_Recovery'))
            else:
                obj.set_font(template.get_editor_property('font'))
                obj.set_color_and_opacity(template.get_editor_property('color_and_opacity'))
                obj.set_shadow_offset(u.Vector2D(1,1))
                obj.set_shadow_color_and_opacity(u.LinearColor(.001,.004,.009,1))
                obj.set_text(k if name=='Key' else '')
            obj.set_visibility(u.SlateVisibility.VISIBLE if name=='SkillFrame' else u.SlateVisibility.HIT_TEST_INVISIBLE)

recovery_input()
bind_heroes(recovery_effects())
recovery_bars()
u.log('PHASE18 RECOVERY PASS')
