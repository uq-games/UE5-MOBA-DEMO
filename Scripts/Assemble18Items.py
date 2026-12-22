"""UE Python. Build once and run again with Readback18 in the command line, without saving."""
from pathlib import Path
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
build18='Readback18' not in u.SystemLibrary.get_command_line()
items18=base+'Items/'
def icon18(key):
    folder=ui+'Icons'
    path=folder+'/T_'+key
    if build18 and not assets.does_asset_exist(path):
        job=u.AssetImportTask()
        job.set_editor_properties(dict(filename=str(scripts.parent/'Art/Phase18'/(key+'.png')),
            destination_path=folder,destination_name='T_'+key,automated=True,replace_existing=False,save=True))
        tools.import_asset_tasks([job])
        if not assets.does_asset_exist(path) and assets.does_asset_exist(folder+'/'+key):
            assert assets.rename_asset(folder+'/'+key,path)
        tex=load(path)
        tex.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
            lod_group=u.TextureGroup.TEXTUREGROUP_UI,mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            srgb=True,max_texture_size=256))
        save(tex)
    tex=load(path)
    assert isinstance(tex,u.Texture2D) and tex.get_editor_property('srgb')
    return tex

def modifier18(name,value):
    prop='/Script/MobaDemo.MobaAttributeSet'
    m=u.GameplayModifierInfo()
    m.import_text(f"""(Attribute=(AttributeName="{name}",Attribute={prop}:{name},AttributeOwner="/Script/CoreUObject.Class'{prop}'"),ModifierOp=AddBase,ModifierMagnitude=(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value={value})))""")
    return m

def catalogue18():
    spec=[
        ('IronSword','铁剑',300,'攻击 +20',dict(AttackDamage=20),None),
        ('SpellBook','秘典',300,'法强 +35',dict(AbilityPower=35),None),
        ('ClothArmor','布甲',280,'护甲 +25  生命 +150',dict(Armor=25,MaxHealth=150),None),
        ('SwiftBoots','疾行靴',300,'移速 +45',dict(MoveSpeed=45),None),
        ('WarBoots','锋刃战靴',750,'移速 +70  攻击 +35',dict(MoveSpeed=70,AttackDamage=35),0),
        ('ArcaneBoots','星纹法靴',750,'移速 +70  法强 +60  法力 +150',dict(MoveSpeed=70,AbilityPower=60,MaxMana=150),1),
        ('GuardBoots','磐石战靴',730,'移速 +70  护甲 +45  生命 +300',dict(MoveSpeed=70,Armor=45,MaxHealth=300),2)]
    catalog=[]
    for key18,label18,price,stats,values,part in spec:
        ident='Item_'+key18
        mods=[modifier18(*entry) for entry in values.items()]
        effect=items18+'GE_'+key18
        ge=bp(effect,u.GameplayEffect) if build18 else load(effect)
        if build18 and (part is not None or key18=='ClothArmor'):
            setup(ge,duration_policy=u.GameplayEffectDurationType.INFINITE,modifiers=mods)
        cdo=defaults(ge)
        assert cdo.get_editor_property('duration_policy')==u.GameplayEffectDurationType.INFINITE
        got=[m.export_text() for m in cdo.get_editor_property('modifiers')]
        assert got==[m.export_text() for m in mods],(key18,got,[m.export_text() for m in mods])
        recipe=[] if part is None else ['Item_SwiftBoots','Item_'+spec[part][0]]
        components='' if part is None else '疾行靴 + '+spec[part][1]
        desc=f'{label18}   {price} G\n{stats}'
        if components:desc+='\n合成材料   '+components
        factory=u.DataAssetFactory()
        factory.set_editor_property('data_asset_class',cls('MobaItemDefinition'))
        data=create(items18+ident,cls('MobaItemDefinition'),factory) if build18 else load(items18+ident)
        tex=icon18(ident)
        if build18:
            data.modify()
            data.set_editor_properties(dict(item_id=ident,display_name=label18,cost=price,recipe_components=recipe,
                stat_summary=stats,description=desc,icon=tex,item_effect_class=ge.generated_class(),sell_refund_ratio=.7))
            save(data)
        get=data.get_editor_property
        assert str(get('item_id'))==ident and get('cost')==price and str(get('display_name'))==label18
        assert list(map(str,get('recipe_components')))==recipe and get('icon')==tex and str(get('description'))==desc
        assert get('item_effect_class')==ge.generated_class() and abs(get('sell_refund_ratio')-.7)<.0001
        catalog.append(data)
        u.log(f'P18 {ident} {price} {recipe} {values} {tex.get_name()}')
    economy=load(items18+'DA_Economy')
    if build18:
        economy.modify()
        economy.set_editor_property('catalog',catalog)
        save(economy)
    assert list(economy.get_editor_property('catalog'))==catalog
    for hero,upgrade in [('LiuEr','WarBoots'),('Hainuo','ArcaneBoots'),('Milady','ArcaneBoots')]:
        entry=load(base+'Heroes/DA_Hero_'+hero)
        if build18:
            entry.modify()
            entry.set_editor_property('recommended_boots','Item_'+upgrade)
            save(entry)
        assert str(entry.get_editor_property('recommended_boots'))=='Item_'+upgrade
    return catalog

def shop18(catalog):
    hud=load(ui+'WBP_BattleHUD')
    tree={v.widget.get_name():v.widget for v in widgets.get_widgets(hud).widgets if v.widget}
    panel=tree['ShopPanel']
    if build18:
        hud.modify()
        def mount(w,x,y,width,height,z):
            w.modify()
            position(w,(0,0),(x,y),(width,height),(.5,.5))
            w.get_editor_property('slot').set_z_order(z)
            w.set_visibility(u.SlateVisibility.HIT_TEST_INVISIBLE)
        def caption(n,x,y,value,size,c):
            w=add(hud,u.TextBlock,n,panel)
            mount(w,x,y,260,30,4)
            text_style(w,value,size,c)
            w.get_editor_property('slot').set_auto_size(True)
        panel.modify()
        position(panel,(0,1),(114,-198),(728,426),(0,1))
        mount(tree['ShopGlass'],364,213,728,426,1)
        caption('ShopTitle',364,34,'装备商店     /     点击购买    ·    点击背包出售，返还 70%',16,(1,.8,.42))
        caption('BasicCaption',162,78,'基础装备',14,(.62,.87,1.))
        caption('BootsCaption',507,78,'进阶鞋履    ·    已抵扣持有材料',14,(.62,.87,1.))
        for i,obj in enumerate(catalog):
            basic=i<4
            x,y,width,height=(91,137+76*i,208,68) if basic else (375,149+102*(i-4),328,91)
            buy=tree['Buy'+str(i)]
            mount(buy,x+width/2,y,width,height,2)
            buy.set_visibility(u.SlateVisibility.VISIBLE)
            icon=tree['ShopIcon'+str(i)]
            mount(icon,x-34,y,54,54,3)
            icon.set_brush_from_texture(obj.get_editor_property('icon'))
            if not basic:
                caption('Recipe'+str(i),x+width*.5,y+31,
                    '疾行靴 + '+str(catalog[i-4].get_editor_property('display_name')),11,(.44,.84,.88))
        for i in (7,8):
            for key18 in ('ShopIcon','Buy'):
                old=tree[key18+str(i)]
                old.modify()
                old.set_visibility(u.SlateVisibility.COLLAPSED)
                if isinstance(old,u.Image):old.set_brush_from_texture(None)
        widgets.compile_widget_blueprint(hud)
        save(hud)
    for i in range(9):
        for name in ('ShopIcon','Buy'):
            w=tree[name+str(i)]
            assert (w.get_visibility()!=u.SlateVisibility.COLLAPSED)==(i<7)
        if i<7:
            brush=tree['ShopIcon'+str(i)].get_editor_property('brush')
            assert brush.get_editor_property('resource_object')==catalog[i].get_editor_property('icon')
    assert panel.get_visibility()==u.SlateVisibility.COLLAPSED

shop18(catalogue18())
u.log('PHASE18 ITEMS PASS 7/7')
