gold=(1,.79,.4)
white=(.94,.97,1.)
bottom=(.5,1)
top=(.5,0)
corner=(0,0)
hidden=u.SlateVisibility.COLLAPSED
def opening(asset,root):
    global bp,tree,canvas
    bp=load(ui+asset)
    bp.modify()
    tree={e.widget.get_name():e.widget for e in widgets.get_widgets(bp).widgets if e.widget}
    canvas=tree[root]
def hide(*items):
    for n in items:
        if n in tree:
            w=tree[n]
            w.modify()
            w.set_visibility(hidden)
            if isinstance(w,u.TextBlock):w.set_text('')
def place(n,x,y,w,h,z=1,a=bottom,kind=None,root=None,hit=False):
    obj=tree.get(n) or add(bp,kind,n,root or canvas)
    tree[n]=obj
    obj.modify()
    position(obj,a,(x,y),(w,h),(.5,.5))
    obj.get_editor_property('slot').set_z_order(z)
    obj.set_visibility(u.SlateVisibility.VISIBLE if hit else u.SlateVisibility.HIT_TEST_INVISIBLE)
    return obj
def image(n,m,x,y,w,h,z=1,a=bottom,root=None):
    obj=place(n,x,y,w,h,z,a,u.Image,root)
    obj.set_color_and_opacity(u.LinearColor(1,1,1,1))
    obj.set_brush_from_material(m)
    return obj
def label(n,size,x,y,w,h,z=3,a=bottom,color=white,txt=''):
    obj=place(n,x,y,w,h,z,a,u.TextBlock)
    text_style(obj,txt,size,color)
    obj.set_shadow_color_and_opacity(u.LinearColor(.001,.004,.009,1))
    obj.set_shadow_offset(u.Vector2D(1,1))
def meter(n,x,y,w,h,z,a=bottom,clear=False):
    bar=place(n,x,y,w,h,z,a,u.ProgressBar)
    bar.set_editor_property('border_padding',u.Vector2D(0,0))
    if clear:
        style=bar.get_editor_property('widget_style')
        brush=style.get_editor_property('background_image')
        brush.set_editor_property('draw_as',u.SlateBrushDrawType.NO_DRAW_TYPE)
        style.set_editor_property('background_image',brush)
        bar.set_editor_property('widget_style',style)
    if n=='DamageLagBar':
        bar.set_percent(0.)
        bar.set_fill_color_and_opacity(u.LinearColor(1,.81,.63,1))
def finish():
    widgets.compile_widget_blueprint(bp)
    save(bp)
