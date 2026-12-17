extends "res://world.gd"
# Invoke the original build_deck, wall and fixture functions. Override only
# creation of render nodes so their precise transforms and metadata can be
# serialized without making hundreds of expensive meshes in headless mode.
class ExportFootholds extends RefCounted:
 func add(_node,_station=false): pass

var export_props=[]
var export_shapes=[]
var export_lights=[]
var export_labels=[]

func prop(g,k,p=Vector3.ZERO,style="cast"):
 var node=MeshInstance3D.new()
 g.add_child(node)
 node.position=p
 export_props.append([node,k,style])
 return node

func mesh(g,shape,xyz,size,key):
 var node=MeshInstance3D.new()
 g.add_child(node)
 node.position=xyz
 node.scale=size
 node.material_override=mat(key)
 export_shapes.append([node,shape])
 return node

func mat(key):
 var m=StandardMaterial3D.new()
 m.set_meta("kind","color")
 m.set_meta("key",key)
 return m

func panel(key):
 var m=StandardMaterial3D.new()
 m.set_meta("kind","panel")
 m.set_meta("key",key)
 return m

func bright(col,amount):
 var m=StandardMaterial3D.new()
 m.set_meta("kind","emission")
 m.set_meta("key",col)
 m.set_meta("energy",amount)
 return m

func label3(g,txt,x,y,z,s,key,font=BOLD,lit=false):
 var node=Node3D.new()
 g.add_child(node)
 node.position=Vector3(x,y,z)
 export_labels.append([node,txt,s,key,font==MONO,lit])
 return node

func light(g,pos,key,strength,dist):
 var node=OmniLight3D.new()
 g.add_child(node)
 node.position=pos
 node.light_color=Color(key)
 node.light_energy=strength
 node.omni_range=dist
 export_lights.append(node)
 return node

func halo(g,xyz,_size,_col,_power):
 var node=Node3D.new()
 g.add_child(node)
 node.position=xyz
 return node

func vapor(_g,_where,_dimensions,_amount,_color): pass

func packed(v:Vector3):
 return [v.x,v.y,v.z]

func pose(node:Node3D):
 var t=node.global_transform
 return {"position":packed(t.origin),"x":packed(t.basis.x),"y":packed(t.basis.y),"z":packed(t.basis.z)}

func export_layout(out_dir:String)->bool:
 # Use the exact seed from world.setup, not an Unreal RNG approximation.
 rng.seed=10822
 footholds=ExportFootholds.new()
 build_deck()
 var end=group(self,v(Sim.START+Vector2(0,1.69)))
 end.rotation.y=PI
 prop(end,"lift")
 label3(end,"E X T R A C T      /      L I F T",0,2.965,.278,.19,"d1ffed")
 for j in [-1,1]:
  label3(end,"06",j*.69,1.4,.224,.292,"e7b271",BOLD,true)
 light(end,Vector3(0,2,.8),"ffa164",1.8,5)
 var records=[]
 for row in export_props:
  var p=pose(row[0])
  p["name"]=row[1];p["style"]=row[2]
  p["trace"]=row[1] in ["overhead","loops","flex","bulkhead","trim","fan_case","switches","oxygen","valves","louvre","locker","sconce","troffer","lift","console"]
  records.append(p)
 var shapes=[]
 for row in export_shapes:
  var p=pose(row[0]);var m=row[0].material_override
  p["shape"]=row[1];p["kind"]=m.get_meta("kind");p["key"]=m.get_meta("key")
  p["energy"]=m.get_meta("energy",0.0)
  shapes.append(p)
 var lights_out=[]
 for node in export_lights:
  var p=pose(node)
  p["color"]=[node.light_color.r,node.light_color.g,node.light_color.b]
  p["energy"]=node.light_energy;p["range"]=node.omni_range
  lights_out.append(p)
 var labels=[]
 for row in export_labels:
  var p=pose(row[0]);p["text"]=row[1];p["size"]=row[2];p["color"]=row[3];p["mono"]=row[4];p["lit"]=row[5]
  labels.append(p)
 if records.is_empty() or shapes.is_empty() or lights_out.is_empty():
  push_error("Original deck did not generate its expected layout")
  return false
 var output=FileAccess.open(out_dir.path_join("station_layout.json"),FileAccess.WRITE)
 if output==null:return false
 output.store_string(JSON.stringify({"props":records,"shapes":shapes,"lights":lights_out,"labels":labels},"  "))
 output.close()
 print("Original station layout: ",records.size()," props, ",shapes.size()," shapes, ",lights_out.size()," lights, ",labels.size()," labels")
 return true
