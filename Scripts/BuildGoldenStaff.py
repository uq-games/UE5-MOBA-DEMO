"""Build the shared W/E prop in-editor. One baked mesh, one opaque surface."""
import math
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
folder=base+'Presentation/CombatFX/'

def turned_mesh():
    # (radius, distance from end). The cap has a raised lip, recessed field
    # and a central boss. Use separate corner normals across machined bevels.
    end=[(0,0),(8,0),(10,1.3),(11,2.7),(26,2.7),(28,1),(30,1),(31,3.2),
         (34,3.2),(36,.5),(41,.5),(45,2),(47,5),(47,10),(45,12),(42,12),
         (42,15),(44,16),(44,42),(45,43),(47,45),(47,50),(45,52),(41,52),
         (40,54),(40,59),(43,60),(44,62),(44,66),(42,68),(39,68),(38,70),
         (38,79),(40,80),(40,83),(38,84),(37,86),(37,95),(35,118),(34.8,175)]
    profile=end+[(r,644-z) for r,z in reversed(end)]
    vs,ns,uv,ts=[],[],[],[]
    n=64
    for (r,z),(s,h) in zip(profile,profile[1:]):
        length=math.hypot(h-z,s-r)
        top=max(z,h)<=3.2 or min(z,h)>=640.8
        base_i=len(vs)
        for i in range(n+1):
            f=i/n
            x,y=math.cos(f*math.tau),math.sin(f*math.tau)
            for radius,height in [(r,z),(s,h)]:
                vs.append(u.Vector(x*radius,y*radius,height))
                ns.append(u.Vector(x*(h-z)/length,y*(h-z)/length,(r-s)/length))
                # Separate planar cap coordinates avoid the singularity at the pole.
                uv.append(u.Vector2D(.5+x*radius/100,2.5+y*radius/100) if top else u.Vector2D(f,height/644))
            if i:
                a=base_i+2*(i-1)
                if r:ts.append(u.IntVector(a,a+1,a+2))
                if s:ts.append(u.IntVector(a+2,a+1,a+3))
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.set_editor_properties(dict(vertices=vs,triangles=ts,normals=ns,uv0=uv))
    dyn=u.DynamicMesh()
    u.GeometryScript_MeshEdits.append_buffers_to_mesh(dyn,buf)
    path=folder+'SM_CinnabarStaff'
    if assets.does_asset_exist(path):
        obj=load(path)
        opts=u.GeometryScriptCopyMeshToAssetOptions()
        opts.set_editor_properties(dict(enable_recompute_normals=False,enable_recompute_tangents=True))
        _,result=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn,obj,opts,u.GeometryScriptMeshWriteLOD())
    else:
        opts=u.GeometryScriptCreateNewStaticMeshAssetOptions()
        opts.set_editor_properties(dict(enable_collision=False,enable_recompute_tangents=True))
        obj,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opts)
    assert obj and 'SUCCESS' in str(result),result
    u.log(f'STAFF GEOMETRY {len(ts)} triangles {obj.get_bounds()}')
    return obj

# Angular UV and true centimetres keep the inlays registered to the moving mesh.
pattern="""
float z = min(UV.y, 1.-UV.y)*644.;
float a = UV.x*6.2831853;
float d = max(.6,min(fwidth(z),4.));
float metal = 1.-smoothstep(68.-d,68.+d,z);
float recess = max(1.-smoothstep(1.,2.8,abs(z-13.5)),1.-smoothstep(2.,3.5,abs(z-55.5)));
float trim = 1.-smoothstep(1.,2.+d,abs(z-81.5));
float crest = 0.;
if(UV.y>1.5)
{
    float2 p = (UV-float2(.5,2.5))*100.;
    float r = length(p);
    float petal = cos(8.*atan2(p.y,p.x+.0001))*.5+.5;
    float curveDist = abs(r-14.-petal*9.);
    recess = max(1.-smoothstep(1.,2.,abs(r-32.)),smoothstep(10.,12.,r)*(1.-smoothstep(25.,27.,r))*.85);
    crest = max(1.-smoothstep(.8,2.2,curveDist),1.-smoothstep(1.,2.,abs(r-39.)));
}
else
{
    // Engraved interlocking cloud heads on the bronze collar.
    float wave = cos(8.*a);
    float border = abs(z-29.-7.*wave);
    float echo = abs(z-29.+7.*wave);
    float eye = length(float2(sin(8.*a)*6.,z-29.));
    recess=max(recess,(1.-smoothstep(.75,1.85,min(min(border,echo),eye)))*.84);
    // Paired lobes and a fine inner contour on each pointed petal.
    // Fold around the petal axis so the pattern joins at the UV seam.
    float x = abs(frac(4.*UV.x+.5)-.5)*56.;
    float y = z-84.;
    float outer = y-10.-46.*exp(-.055*x*x)-15.*exp(-.049*(x-11.)*(x-11.));
    float slope = 5.06*x*exp(-.055*x*x)+1.47*(x-11.)*exp(-.049*(x-11.)*(x-11.));
    float dist = outer*max(.26,rsqrt(1.+slope*slope));
    float edging = 1.-smoothstep(.55,1.85,abs(dist));
    float spine = (1.-smoothstep(.35,1.6,abs(x-.094*(46.-y))));
    float inlay = max(edging,max(spine*(1.-smoothstep(43.,48.,y)),1.-smoothstep(-7.,-4.,dist)));
    crest = max(trim,inlay*smoothstep(82.,86.,z));
    recess=max(recess,(1.-smoothstep(.5,2.,abs(dist-1.65)))*.74*smoothstep(84.,88.,z));
}
metal=max(metal,crest);
float grain=sin(121.*a+2.*sin(31.*a+z*.035)+z*.055)*.024+sin(z*1.5+6.*a)*.014;
return float4(metal, saturate(recess-crest), crest, grain);
"""

def staff_surface():
    edit=u.MaterialEditingLibrary
    mat=create(folder+'M_CinnabarStaff',u.Material,u.MaterialFactoryNew())
    mat.modify()
    edit.delete_all_material_expressions(mat)
    mat.set_editor_properties(dict(shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT,
                                    blend_mode=u.BlendMode.BLEND_OPAQUE,two_sided=False))
    def node(kind,x,y,**props):
        n=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        if props:n.set_editor_properties(props)
        return n
    def fn(label,code,x,y,size,**pins):
        args=[]
        for key in pins:
            arg=u.CustomInput()
            arg.set_editor_property('input_name',key)
            args.append(arg)
        n=node('Custom',x,y,description=label,inputs=args,code=code,
               output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(size)))
        for k,v in pins.items():assert edit.connect_material_expressions(v,'',n,k)
        return n
    mask=fn('Collars / chasing / lacquer',pattern,-1050,-200,4,UV=node('TextureCoordinate',-1420,-210))
    def output(prop,y,code,size=1,**pins):
        n=fn(prop,code,-540,y,size,K=mask,**pins)
        assert edit.connect_material_property(n,'',getattr(u.MaterialProperty,'MP_'+prop))
    output('BASE_COLOR',-520,"""
float3 red=float3(.166,.006,.004);
float3 gilt=lerp(float3(.61,.315,.074),float3(.83,.475,.125),K.z);
return lerp(red,gilt,K.x)*(1.+K.w)*(1.-K.y*.925);
""",3)
    output('METALLIC',-260,'return K.x*.86;')
    output('ROUGHNESS',0,'return saturate(.29+.055*K.x+.23*K.y+K.w);')
    # A very small stylized reflection supplements the arena's diffuse skylight.
    output('EMISSIVE_COLOR',250,"""
float3 R=reflect(-normalize(V),normalize(N));
float x=dot(R,normalize(float3(.62,.7,.32)));
float lobe=pow(saturate(1.-abs(x-.21)*1.65),5.);
float rim=pow(1.-saturate(dot(V,N)),3.);
float3 warm=float3(1.,.65,.26);
float3 coat=float3(.022,.0008,.0004)+float3(.26,.085,.046)*lobe+float3(.06,.045,.05)*rim;
float3 bronze=warm*(.045+.56*lobe+.13*rim+.045*K.z);
return lerp(coat,bronze,K.x)*(1.-.93*K.y);
""",3,N=node('PixelNormalWS',-1070,230),V=node('CameraVectorWS',-1070,435))
    edit.recompile_material(mat)
    return save(mat)

obj=turned_mesh()
mat=staff_surface()
obj.set_material(0,mat)
save(obj)
staff=bp(combat+'BP_LiuErGoldenStaff','MobaGoldenStaffActor')
setup(staff,staff_mesh=obj)
assert obj.get_material(0)==mat and defaults(staff).get_editor_property('staff_mesh')==obj
u.log('STAFF ASSEMBLY PASS')
