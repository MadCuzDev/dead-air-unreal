"""Unreal Editor Python script; run after compiling the native module."""
import os
import math
import random
import struct
import tempfile
import wave
import shutil
import unreal

ROOT = os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEGACY = os.path.join(ROOT, "Legacy", "game")
DEST = "/Game/DeadAirImported"
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
LIB = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

def import_asset(filename, dest, name):
    path = dest + "/" + name
    if LIB.does_asset_exist(path):
        return LIB.load_asset(path)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("replace_existing", False)
    TOOLS.import_asset_tasks([task])
    imported = task.get_editor_property("imported_object_paths")
    if not imported:
        raise RuntimeError("Import failed: " + filename)
    return LIB.load_asset(imported[0])

def scalar(mat, value, prop, x, y):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    node.set_editor_property("r", value)
    MEL.connect_material_property(node, "", prop)

def material(name, color, roughness, metal=0., texture=None, normal=None, emission=0.):
    path = DEST + "/Materials/" + name
    if LIB.does_asset_exist(path):
        return LIB.load_asset(path)
    mat = TOOLS.create_asset(name, DEST + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    c = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
    c.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
    if texture:
        t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -180)
        t.set_editor_property("texture", texture)
        MEL.connect_material_property(t, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if normal:
        n = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 180)
        n.set_editor_property("texture", normal)
        n.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)
    scalar(mat, roughness, unreal.MaterialProperty.MP_ROUGHNESS, -200, 300)
    scalar(mat, metal, unreal.MaterialProperty.MP_METALLIC, -200, 400)
    if emission:
        mult = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -100, -100)
        MEL.connect_material_expressions(c, "", mult, "A")
        mult.set_editor_property("const_b", emission)
        MEL.connect_material_property(mult, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    LIB.save_loaded_asset(mat)
    return mat

def patina_material():
    name = "M_Patina"
    path = DEST+"/Materials/"+name
    if LIB.does_asset_exist(path):
        return LIB.load_asset(path)
    mat = TOOLS.create_asset(name, DEST+"/Materials", unreal.Material, unreal.MaterialFactoryNew())
    colors = MEL.create_material_expression(mat, unreal.MaterialExpressionVertexColor,-500,0)
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate,-500,260)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask,-300,240)
    rough.set_editor_property("r",True)
    rough.set_editor_property("g",False)
    metal = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask,-300,380)
    metal.set_editor_property("r",False)
    metal.set_editor_property("g",True)
    MEL.connect_material_expressions(uv,"",rough,"Input")
    MEL.connect_material_expressions(uv,"",metal,"Input")
    sat = MEL.create_material_expression(mat,unreal.MaterialExpressionSaturate,-100,240)
    MEL.connect_material_expressions(rough,"",sat,"Input")
    MEL.connect_material_property(sat,"",unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(metal,"",unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(colors,"RGB",unreal.MaterialProperty.MP_BASE_COLOR)
    # Negative legacy roughness values encode emission intensity.
    neg = MEL.create_material_expression(mat,unreal.MaterialExpressionMultiply,-100,500)
    MEL.connect_material_expressions(rough,"",neg,"A")
    neg.set_editor_property("const_b",-1.)
    nonnegative = MEL.create_material_expression(mat,unreal.MaterialExpressionMax,80,500)
    MEL.connect_material_expressions(neg,"",nonnegative,"A")
    nonnegative.set_editor_property("const_b",0.)
    glow = MEL.create_material_expression(mat,unreal.MaterialExpressionMultiply,260,500)
    MEL.connect_material_expressions(colors,"RGB",glow,"A")
    MEL.connect_material_expressions(nonnegative,"",glow,"B")
    MEL.connect_material_property(glow,"",unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(mat)
    LIB.save_loaded_asset(mat)
    return mat

def import_claws():
    # Port the deterministic eight staggered mono claw contacts from Godot.
    rng = random.Random(51629)
    delays = [0,399,991,1890,69,644,1420,1680]
    with tempfile.TemporaryDirectory() as tmp:
        for i, delay in enumerate(delays):
            pair = i % 4
            tone = [1.07,.77,1.28,.91][pair]*rng.uniform(.96,1.04)
            split = rng.uniform(.006,.014)
            body = [.78,1.,.36,.57][pair]
            bite = [.93,.52,.74,1.][pair]
            noise = slow = 0.
            data = bytearray(delay*2)
            for j in range(3600):
                t = j/24000
                white = rng.uniform(-1,1)
                noise += .31*(white-noise)
                grit = white-noise
                slow += .064*(noise-slow)
                hit = math.exp(-t*515)+.32*math.exp(-abs(t-split)*860)
                rasp = (noise-slow+grit*.034)*math.exp(-t*53)*(.47+.29*math.sin(920*tone*t))
                phase = math.tau*t*tone
                shell = math.sin(phase*1070)*.32*math.exp(-t*230)+math.sin(phase*3000)*.26*math.exp(-t*318)
                knock = math.sin(phase*227+2.1*(1-math.exp(-t*340)))*body*.47*math.exp(-t*86)
                ring = (math.sin(phase*498)+.44*math.sin(phase*1473))*.073*math.exp(-t*30)
                sample = ((grit*.74+noise)*hit+shell)*bite+rasp+knock+ring
                data.extend(struct.pack("<h",int(30000*math.tanh(sample*1.54))))
            name = "claw_%d"%i
            path = os.path.join(tmp,name+".wav")
            with wave.open(path,"wb") as wav:
                wav.setparams((1,2,24000,0,"NONE","not compressed"))
                wav.writeframes(data)
            import_asset(path,DEST+"/Audio",name)

def main():
    # Keep the original SIL-licensed UI typefaces as staged runtime font data.
    fonts = os.path.join(ROOT,"Content","LegacyRaw","fonts")
    os.makedirs(fonts,exist_ok=True)
    for filename in ("DMMono_400Regular.ttf","BarlowCondensed_700Bold.ttf","BebasNeue_400Regular.ttf","dm-mono.txt","barlow-condensed.txt","bebas-neue.txt"):
        shutil.copyfile(os.path.join(LEGACY,"fonts",filename),os.path.join(fonts,filename))
    for suffix in ("/Textures", "/Materials", "/Audio"):
        LIB.make_directory(DEST + suffix)
    textures = {}
    for name in ("plate", "plate_nr", "hull", "hull_nr", "hull2", "hull2_nr", "patina"):
        asset = import_asset(os.path.join(LEGACY,"art",name+".jpg"), DEST+"/Textures", name)
        if name.endswith("_nr"):
            asset.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            asset.set_editor_property("srgb", False)
            LIB.save_loaded_asset(asset)
        textures[name] = asset
    material("M_Floor", (.13,.15,.16), .62, .65, textures["plate"], textures["plate_nr"])
    material("M_Wall", (.12,.15,.16), .73, .55, textures["hull"], textures["hull_nr"])
    material("M_Metal", (.12,.15,.16), .65, .7)
    material("M_Coat", (.011,.009,.008), .92)
    hair = material("M_CoatHair", (.035,.031,.028), .94)
    hair.set_editor_property("two_sided",True)
    MEL.recompile_material(hair)
    LIB.save_loaded_asset(hair)
    patina_material()
    material("M_DeckWet", (.13,.15,.16), .30, .34, textures["plate"], textures["plate_nr"])
    material("M_HullCold", (.12,.15,.16), .66, .18, textures["hull"], textures["hull_nr"])
    material("M_HullWarm", (.12,.15,.16), .67, .18, textures["hull2"], textures["hull2_nr"])
    material("M_Eye", (.009,.008,.007), .07)
    material("M_Amber", (.9,.26,.035), .4, emission=5.)
    material("M_Green", (.05,.9,.4), .4, emission=5.)
    for name in ("step","lock","ping","switch","scream","drone","impact","static","pulse","whisper"):
        import_asset(os.path.join(LEGACY,"audio",name+".wav"), DEST+"/Audio", name)
    import_claws()
    LIB.make_directory("/Game/Maps")
    if not LIB.does_asset_exist("/Game/Maps/Station06"):
        levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if not levels.new_level("/Game/Maps/Station06"):
            raise RuntimeError("Could not create Station06 map")
        levels.save_current_level()
    unreal.log("Dead Air asset import complete.")

if __name__ == "__main__":
    main()
