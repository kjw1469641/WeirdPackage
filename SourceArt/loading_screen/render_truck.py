"""Side view of the delivery truck without wheels, and one wheel (loading screen).
blender -b --disable-autoexec E:/ETC/delivery-truck/output/DeliveryTruck_Rigged.blend --python render_truck.py"""
import bpy,math
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view as wc
S=bpy.context.scene; O=bpy.data.objects
arm=O['Armature']; print('BONES',[b.name for b in arm.pose.bones])
wh=[b for b in arm.pose.bones if 'wheel' in b.name.lower()]
t=O['SK_DeliveryTruck']; c=sum((t.matrix_world@Vector(v) for v in t.bound_box),Vector())/8
w=S.world; w.use_nodes=True; bg=[x for x in w.node_tree.nodes if x.type=='BACKGROUND'][0]; bg.inputs[0].default_value=(.75,.82,1,1); bg.inputs[1].default_value=.6
d=bpy.data.lights.new('s','SUN'); d.energy=3; d.angle=.2; o=bpy.data.objects.new('s',d); o.rotation_euler=(math.radians(50),0,math.radians(25)); S.collection.objects.link(o)
cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=8.0; co=bpy.data.objects.new('c',cam); S.collection.objects.link(co); S.camera=co
S.render.engine='BLENDER_EEVEE'; S.render.film_transparent=True; S.view_settings.view_transform='Standard'; S.view_settings.look='None'; S.render.image_settings.file_format='PNG'; S.render.image_settings.color_mode='RGBA'; S.render.resolution_percentage=100
def view(at,sc,rx,ry): cam.ortho_scale=sc; v=Vector((0,-1,0)); co.location=at+v*30; co.rotation_euler=(-v).to_track_quat('-Z','Y').to_euler(); S.render.resolution_x=rx; S.render.resolution_y=ry
def only(names):
    for o in O:
        if o.type in('MESH','CAMERA','LIGHT') and o.name not in ('s','c'): o.hide_render=o.name not in names
for o in O:
    if o.type=='LIGHT' and o.name!='s': o.hide_render=True
P='E:/unreal/WeirdPackage/SourceArt/loading_screen/'
view(c,8.0,1360,680); only(['SK_DeliveryTruck','SM_DeliveryTruck_CargoDoor'])
bpy.context.view_layer.update()
for b in wh:
    p=wc(S,co,arm.matrix_world@b.head); print('WHEEL',b.name,round(p.x*1360,1),round((1-p.y)*680,1))
dg=bpy.context.evaluated_depsgraph_get(); names={g.index:g.name for g in t.vertex_groups}
for b in wh:
    pts=[t.matrix_world@v.co for v in t.data.vertices if v.groups and names[max(v.groups,key=lambda g:g.weight).group]==b.name]
    lo=Vector([min(p[i] for p in pts) for i in range(3)]); hi=Vector([max(p[i] for p in pts) for i in range(3)]); m=(lo+hi)/2; q=wc(S,co,m); print('RIM',b.name,len(pts),round(q.x*1360,1),round((1-q.y)*680,1),'diam_px',round((hi.x-lo.x)/8.0*1360,1),tuple(round(x,2) for x in lo),tuple(round(x,2) for x in hi)); b['lo']=0
near=min(wh,key=lambda b:(arm.matrix_world@b.head).y); 
for b in wh: b.scale=(1e-4,)*3
bpy.context.view_layer.update(); S.render.filepath=P+'T_LoadTruck.png'; bpy.ops.render.render(write_still=True)
# the near front wheel alone: drop every other vertex
import bmesh
for b in wh: b.scale=(1,1,1)
bm=bmesh.new(); bm.from_mesh(t.data); dl=bm.verts.layers.deform.active; gi=t.vertex_groups[near.name].index
bmesh.ops.delete(bm,geom=[v for v in bm.verts if v[dl].get(gi,0)<.5],context='VERTS'); bm.to_mesh(t.data); bm.free()
ps=[t.matrix_world@v.co for v in t.data.vertices]; m=Vector([(min(p[i] for p in ps)+max(p[i] for p in ps))/2 for i in range(3)])
only(['SK_DeliveryTruck']); view(m,1.0,256,256); S.render.filepath=P+'T_LoadWheel.png'; bpy.ops.render.render(write_still=True)
