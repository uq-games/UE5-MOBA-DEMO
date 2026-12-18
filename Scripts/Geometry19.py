"""Parametric meshes and compact material graphs. Invoke only from the UE editor."""
from math import tau,cos,sin,pi,sqrt,hypot
import math

def add19(a,b):return tuple(x+y for x,y in zip(a,b))
def sub19(a,b):return tuple(x-y for x,y in zip(a,b))
def mul19(a,s):return tuple(x*s for x in a)
def cross19(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def dot19(a,b):return sum(x*y for x,y in zip(a,b))
def norm19(a):return mul19(a,1/max(1e-8,sqrt(dot19(a,a))))
def polar19(a,r,z):return r*cos(a),r*sin(a),z
def lerp19(a,b,t):return a+(b-a)*t

class Mesh19:
    def __init__(self):
        self.v=[];self.n=[];self.uv=[];self.tri=[]
    def grid(self,n,m,fn):
        # fn returns a point, a normal and UV. Keep seam vertices independent.
        start=len(self.v)
        def face(a,b,c):
            e=cross19(sub19(self.v[b],self.v[a]),sub19(self.v[c],self.v[a]))
            if dot19(e,e)<1.e-13:return
            if dot19(e,self.n[a])>0:b,c=c,b
            self.tri.append(u.IntVector(a,b,c))
        for i in range(n+1):
            for j in range(m+1):
                p,normal,uv=fn(i/n,j/m)
                self.v.append(p)
                self.n.append(norm19(normal))
                self.uv.append(u.Vector2D(*uv))
                if i and j:
                    a=start+(i-1)*(m+1)+j-1
                    face(a,a+1,a+m+1)
                    face(a+m+1,a+1,a+m+2)
        return self
    def lathe(self,profile,zone=0,n=32,facets=False):
        # U runs around the turn. V's integer part selects a band of enamelling.
        for (z,r),(h,s) in zip(profile,profile[1:]):
            def surface(f,t):
                a=tau*f
                y=lerp19(z,h,t)
                return polar19(a,lerp19(r,s,t),y),polar19(a,h-z,r-s),(f,zone+.42+y/320)
            if not facets:self.grid(n,1,surface)
            else:
                for i in range(n):
                    def facet(f,t):
                        p,_,uv=surface((i+f)/n,t)
                        return p,polar19(tau*(i+.5)/n,h-z,(r-s)*cos(pi/n)),uv
                    self.grid(1,1,facet)
        return self
    def wire(self,fn,width,zone=1,n=32,m=6):
        # Parallel transport keeps the decorative filaments from twisting at the poles.
        path=[fn(i/n) for i in range(n+1)]
        frames=[]
        prev=None
        for i,p in enumerate(path):
            tangent=norm19(sub19(path[min(n,i+1)],path[max(0,i-1)]))
            if prev is None:prev=(0,0,1) if abs(tangent[2])<.85 else (0,1,0)
            side=norm19(cross19(tangent,prev))
            prev=cross19(side,tangent)
            frames.append((prev,side))
        def point(f,t):
            i=round(f*n)
            a,b=frames[i]
            d=add19(mul19(a,cos(t*tau)),mul19(b,sin(t*tau)))
            v=add19(path[i],mul19(d,width(f) if callable(width) else width))
            return v,d,(t,zone+.42+v[2]/320)
        return self.grid(n,m,point)
    def bake(self,path,mat):
        buf=u.GeometryScriptSimpleMeshBuffers()
        buf.set_editor_properties(dict(vertices=[u.Vector(*p) for p in self.v],triangles=self.tri,
            normals=[u.Vector(*p) for p in self.n],uv0=self.uv))
        dyn=u.DynamicMesh()
        u.GeometryScript_MeshEdits.append_buffers_to_mesh(dyn,buf)
        if assets.does_asset_exist(path):
            mesh=load(path)
            opt=u.GeometryScriptCopyMeshToAssetOptions()
            opt.set_editor_properties(dict(enable_recompute_normals=False,enable_recompute_tangents=True))
            _,result=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn,mesh,opt,u.GeometryScriptMeshWriteLOD())
        else:
            opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
            opt.set_editor_properties(dict(enable_collision=False,enable_recompute_tangents=True))
            mesh,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opt)
        assert mesh and 'SUCCESS' in str(result),(path,result)
        subsystem=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        settings=subsystem.get_nanite_settings(mesh)
        if settings.get_editor_property('enabled'):
            settings.set_editor_property('enabled',False)
            subsystem.set_nanite_settings(mesh,settings,True)
        mesh.set_material(0,mat)
        u.log(f'P19 MESH {path} vertices={len(self.v)} triangles={len(self.tri)} {mesh.get_bounds()}')
        return save(mesh)

class Shader19:
    def __init__(self,path,mode='ADDITIVE',lit=False):
        self.mat=create(path,u.Material,u.MaterialFactoryNew())
        self.mat.modify()
        self.api=u.MaterialEditingLibrary
        self.api.delete_all_material_expressions(self.mat)
        self.mat.set_editor_properties(dict(shading_model=u.MaterialShadingModel.MSM_DEFAULT_LIT if lit else u.MaterialShadingModel.MSM_UNLIT,
            blend_mode=getattr(u.BlendMode,'BLEND_'+mode),two_sided=mode!='OPAQUE',
            used_with_instanced_static_meshes='/SlashFX/' in path))
        self.inputs={}
        self.pin('UV','TextureCoordinate')
    def node(self,kind,x,y,**props):
        obj=self.api.create_material_expression(self.mat,getattr(u,'MaterialExpression'+kind),x,y)
        if props:obj.set_editor_properties(props)
        return obj
    def pin(self,key,kind,**props):
        self.inputs[key]=self.node(kind,-1480,len(self.inputs)*178-450,**props)
        return self
    def scalar(self,**fields):
        for name,value in fields.items():self.pin(name,'ScalarParameter',parameter_name=name,default_value=value)
        return self
    def colors(self,**fields):
        for name,value in fields.items():self.pin(name,'VectorParameter',parameter_name=name,default_value=u.LinearColor(*value,1))
        return self
    def fn(self,title,x,y,code,size,**pins):
        args=[]
        for name in pins:
            arg=u.CustomInput()
            arg.set_editor_property('input_name',name)
            args.append(arg)
        out=self.node('Custom',x,y,description=title,inputs=args,code=code,
                      output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(size)))
        for k,v in pins.items():assert self.api.connect_material_expressions(v,'',out,k)
        return out
    def put(self,prop,y,code,size=1,**pins):
        out=self.fn(prop,-472,y,code,size,**pins)
        assert self.api.connect_material_property(out,'',getattr(u.MaterialProperty,'MP_'+prop))
    def luminous(self,title,code):
        signal=self.fn(title,-911,20,code,4,**self.inputs)
        self.put('EMISSIVE_COLOR',-144,'return K.xyz;',3,K=signal)
        self.put('OPACITY',180,'return saturate(K.w);',K=signal)
        return self.finish()
    def finish(self):
        self.api.recompile_material(self.mat)
        return save(self.mat)
