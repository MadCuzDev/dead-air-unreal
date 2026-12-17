extends SceneTree
# Run the unmodified, pinned original generator in a disposable Godot project.
class ExportWorld extends Node3D:
 var footholds=null
 func group(parent,pos=Vector3.ZERO):
  var g=Node3D.new()
  parent.add_child(g)
  g.position=pos
  return g

func _initialize():
 call_deferred("_export")

func write_mesh(out_dir:String,key:String,mesh:Mesh)->bool:
 var a=mesh.get_mesh_arrays() if mesh is PrimitiveMesh else mesh.surface_get_arrays(0)
 if a.size()!=Mesh.ARRAY_MAX:
  push_error("Missing surface arrays: "+key)
  return false
 var v:PackedVector3Array=a[Mesh.ARRAY_VERTEX]
 var n:PackedVector3Array=a[Mesh.ARRAY_NORMAL]
 var col:PackedColorArray=PackedColorArray() if a[Mesh.ARRAY_COLOR]==null else a[Mesh.ARRAY_COLOR]
 var uv:PackedVector2Array=PackedVector2Array() if a[Mesh.ARRAY_TEX_UV]==null else a[Mesh.ARRAY_TEX_UV]
 var ix:PackedInt32Array=PackedInt32Array() if a[Mesh.ARRAY_INDEX]==null else a[Mesh.ARRAY_INDEX]
 if v.is_empty() or n.size()!=v.size():
  push_error("Invalid vertex/normal arrays: "+key)
  return false
 if col.is_empty():
  col.resize(v.size()); col.fill(Color.WHITE)
 if uv.is_empty():
  uv.resize(v.size()); uv.fill(Vector2.ZERO)
 if ix.is_empty():
  ix.resize(v.size())
  for i in v.size(): ix[i]=i
 if col.size()!=v.size() or uv.size()!=v.size() or ix.size()%3!=0:
  push_error("Invalid attributes: "+key)
  return false
 var f=FileAccess.open(out_dir.path_join(key+".meshdata"),FileAccess.WRITE)
 if f==null:
  push_error("Cannot write "+key)
  return false
 f.store_32(v.size());f.store_32(ix.size())
 f.store_buffer(v.to_byte_array());f.store_buffer(n.to_byte_array())
 f.store_buffer(col.to_byte_array());f.store_buffer(uv.to_byte_array())
 f.store_buffer(ix.to_byte_array());f.close()
 print("Exported original ",key," ",v.size()," vertices / ",ix.size()/3," triangles")
 return true

func _export():
 var args=OS.get_cmdline_user_args()
 if args.size()!=1:
  push_error("Pass output directory after --")
  quit(2);return
 var out_dir=args[0]
 var world=ExportWorld.new()
 root.add_child(world)
 var spider=load("res://weaver.gd").new()
 world.add_child(spider)
 spider.build(world)
 var shell:MeshInstance3D=null
 for node in spider.body.get_children():
  if node is MeshInstance3D and not node.name.begins_with("Cornea"):
   shell=node
 if shell==null or spider.eyes.size()!=8 or spider.jaws.size()!=2 or spider.legs.size()!=8:
  push_error("Unexpected Weaver structure")
  quit(3);return
 var ok=write_mesh(out_dir,"weaver_body",shell.mesh)
 ok=write_mesh(out_dir,"weaver_eye",spider.eyes[0].mesh) and ok
 for i in 2:
  ok=write_mesh(out_dir,"weaver_jaw_"+str(i),spider.jaws[i][0].get_child(0).mesh) and ok
 for i in 6:
  ok=write_mesh(out_dir,"weaver_link_"+str(i),spider.legs[0][2][i].mesh) and ok
 quit(0 if ok else 4)
