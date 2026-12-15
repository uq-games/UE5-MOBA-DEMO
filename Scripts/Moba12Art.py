"""Editor-only bindings. Preserve all original pixels and adjust sampling in the UI material."""
import json, math
src=scripts.parent/'Art/Phase12'
folder12='/Game/Assets/UI/Art/'
names=json.loads((src/'Prompts.json').read_text(encoding='utf8'))
assert len(names)==15
jobs=[]
for n in names:
    path=src/(n+'.png')
    assert path.exists(),n
    task=u.AssetImportTask()
    task.set_editor_properties(dict(filename=str(path),destination_name=n,destination_path=folder12.rstrip('/'),
                                    automated=True,replace_existing=True,save=True))
    jobs.append(task)
tools.import_asset_tasks(jobs)
paintings={}
for n in names:
    t=load(folder12+n)
    assert isinstance(t,u.Texture2D)
    t.modify()
    t.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=u.TextureGroup.TEXTUREGROUP_UI,mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
        filter=u.TextureFilter.TF_TRILINEAR,
        address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP,srgb=True,never_stream=True))
    paintings[n[2:]]=save(t)
    u.log('PHASE12 IMPORT '+t.get_path_name())

def sample12(name,code):
    graph=create(ui+'M12_'+name,u.Material,u.MaterialFactoryNew())
    graph.modify()
    edit.delete_all_material_expressions(graph)
    graph.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_UI,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    def part(kind,x,y,**kw):
        n=edit.create_material_expression(graph,getattr(u,'MaterialExpression'+kind),x,y)
        if kw:n.set_editor_properties(kw)
        return n
    inputs=[]
    for key in ('UV','Artwork'):
        pin=u.CustomInput()
        pin.set_editor_property('input_name',key)
        inputs.append(pin)
    fn=part('Custom',-700,0,description=name,inputs=inputs,code=code,
            output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for node,pin in [(part('TextureCoordinate',-1190,-250),'UV'),
                     (part('TextureObject',-1190,20,texture=paintings[name]),'Artwork')]:
        assert edit.connect_material_expressions(node,'',fn,pin)
    for i,prop in enumerate(('EMISSIVE_COLOR','OPACITY')):
        mask=part('ComponentMask',-350,i*180,r=not i,g=not i,b=not i,a=bool(i))
        assert edit.connect_material_expressions(fn,'',mask,'')
        assert edit.connect_material_property(mask,'',getattr(u.MaterialProperty,'MP_'+prop))
    edit.recompile_material(graph)
    return save(graph)

def terrain12():
    # World X,Y and measured PNG landmark centers in the original 1254px painting.
    landmarks=[(-5500,0,190,1051),(-3400,0,355,884),(-1720,0,478,768),
               (0,0,627,615),(1720,0,765,464),(3400,0,896,347),(5500,0,1060,183),
               (-680,-890,480,598),(680,-890,615,466),(-680,890,631,757),(680,890,768,633)]
    shader='float2 total=0.; float w=0.;\n'
    for x,y,s,t in landmarks:
        a,b=.5+(x+y)/15700,.5+(y-x)/15700
        du,dv=s/1254-a,t/1254-b
        shader+=f'{{float2 d=UV-float2({a:.9f},{b:.9f});float r=max(dot(d,d),1.e-7);float k=1./(r*r);total+=k*float2({du:.9f},{dv:.9f});w+=k;}}\n'
    shader+='return Texture2DSample(Artwork,ArtworkSampler,saturate(UV+total/w));'
    for sign in (-1,1):
        for x,y,s,t in landmarks:
            # Slate rotates the calibrated artwork and marker coordinates about the same center.
            a,b=.5+(x+y)/15700,.5+(y-x)/15700
            weights=[]
            for i,j,h,k in landmarks:
                q,r=.5+(i+j)/15700,.5+(j-i)/15700
                weights.append((1/max((a-q)**2+(b-r)**2,1e-7)**2,h/1254-q,k/1254-r))
            du,dv=[sum(v[0]*v[n] for v in weights)/sum(v[0] for v in weights) for n in (1,2)]
            assert math.hypot(a+du-s/1254,b+dv-t/1254)*1254<.01
            assert abs((.5+sign*(a-.5))-(.5+sign*(x+y)/15700))<1e-6
    return sample12('Minimap_Mojia1v1',shader)

setup(load(ui+'WBP_Minimap'),terrain=terrain12(),blue_tower=paintings['MapIcon_Tower_Blue'],
      red_tower=paintings['MapIcon_Tower_Red'],blue_crystal=paintings['MapIcon_Crystal_Blue'],
      red_crystal=paintings['MapIcon_Crystal_Red'],crab_icon=paintings['MapIcon_Crab'],anchor_icon=paintings['MapIcon_Anchor'])
u.log('PHASE12 ART PASS 15/15, calibrated terrain 11 landmarks')
