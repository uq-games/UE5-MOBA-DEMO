import unreal as u
from pathlib import Path

assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
tools=u.AssetToolsHelpers.get_asset_tools()
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
widgets=u.get_editor_subsystem(u.WidgetBlueprintEditorSubsystem)
base='/Game/Blueprints/'
gas=base+'AbilitySystem/'
minions=base+'Minions/'
structures=base+'Structures/'
combat=base+'Combat/'
player=base+'Player/'
ui=base+'UI/'
art='/Game/Assets/Minions/ParagonMinions/Characters/Minions/'
fx='/Game/Assets/Maps/ParagonProps/FX/Particles/'
def load(path):
    obj=assets.load_asset(path)
    if not obj: raise RuntimeError('Missing '+path)
    return obj
def cls(name): return u.load_class(None,'/Script/MobaDemo.'+name)
def save(obj):
    if not assets.save_loaded_asset(obj,False): raise RuntimeError('Save failed '+obj.get_name())
    return obj
def create(path,typ,factory):
    if assets.does_asset_exist(path): return load(path)
    folder,name=path.rsplit('/',1)
    return tools.create_asset(name,folder,typ,factory)
def bp(path,parent):
    f=u.BlueprintFactory()
    f.set_editor_property('parent_class', cls(parent) if isinstance(parent,str) else parent)
    return create(path,u.Blueprint,f)
def defaults(b): return u.get_default_object(b.generated_class())
def setup(b,**props):
    obj=defaults(b)
    obj.modify()
    obj.set_editor_properties(props)
    return save(b).generated_class()
def tag(name):
    t=u.GameplayTag()
    t.import_text(f'(TagName="{name}")')
    return t
def attrs(name,values):
    mods=[]
    for attr,v in values.items():
        prop='/Script/MobaDemo.MobaAttributeSet'
        m=u.GameplayModifierInfo()
        m.import_text(f'(Attribute=(AttributeName="{attr}",Attribute={prop}:{attr},AttributeOwner="/Script/CoreUObject.Class\'{prop}\'"),ModifierOp=Override,ModifierMagnitude=(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value={v})))')
        mods.append(m)
    return setup(bp(gas+name,u.GameplayEffect),modifiers=mods)
def comp(obj,name):
    c=obj.get_editor_property(name)
    c.modify()
    return c
def asset_class(path): return load(path).generated_class()
def widget_bp(name,parent):
    if assets.does_asset_exist(ui+name): return load(ui+name)
    return widgets.create_widget_blueprint(ui.rstrip('/'),name,cls(parent))
def add(b,typ,name,parent=None):
    existing=[e.widget for e in widgets.get_widgets(b).widgets if e.widget and e.widget.get_name()==name]
    return existing[0] if existing else widgets.create_and_add_widget(b,typ,name,parent).widget
def position(widget,anchor,offset,size,alignment):
    slot=widget.get_editor_property('slot')
    point=u.Vector2D(*anchor)
    slot.set_anchors(u.Anchors(point,point))
    slot.set_alignment(u.Vector2D(*alignment))
    slot.set_position(u.Vector2D(*offset))
    slot.set_size(u.Vector2D(*size))
def text_style(w,txt,size,color):
    w.set_text(txt)
    font=w.get_editor_property('font')
    font.set_editor_property('size',size)
    font.set_editor_property('typeface_font_name','Bold')
    w.set_font(font)
    w.set_color_and_opacity(u.SlateColor(specified_color=u.LinearColor(*color,1)))
    w.set_editor_property('justification',u.TextJustify.CENTER)
    w.set_shadow_offset(u.Vector2D(1,2))
def key(name):
    val=u.Key()
    # FKey::ImportTextItem reads a single token, not a (KeyName=...) struct.
    val.import_text(name)
    if not u.InputLibrary.key_is_valid(val) or val.export_text()!=name:
        raise ValueError(f'Invalid input key {name!r} parsed as {val.export_text()!r}')
    return val
def place(label,typ,loc,rot):
    a=by.get(label)
    if a and a.get_class()!=typ: raise RuntimeError('Unexpected actor '+label)
    if not a: a=actors.spawn_actor_from_class(typ,loc,rot)
    a.modify()
    a.set_actor_label(label)
    a.set_folder_path(phase)
    by[label]=a
    return a
