"""Unreal Editor Python script; run after compiling the native module."""
import os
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

def main():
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
    material("M_Eye", (.009,.008,.007), .07)
    material("M_Amber", (.9,.26,.035), .4, emission=5.)
    material("M_Green", (.05,.9,.4), .4, emission=5.)
    for name in ("step","lock","ping","switch","scream","drone","impact","static","pulse","whisper"):
        import_asset(os.path.join(LEGACY,"audio",name+".wav"), DEST+"/Audio", name)
    LIB.make_directory("/Game/Maps")
    if not LIB.does_asset_exist("/Game/Maps/Station06"):
        levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        if not levels.new_level("/Game/Maps/Station06"):
            raise RuntimeError("Could not create Station06 map")
        levels.save_current_level()
    unreal.log("Dead Air asset import complete.")

if __name__ == "__main__":
    main()
