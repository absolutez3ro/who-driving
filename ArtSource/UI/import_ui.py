# Imports ArtSource/UI/Export/<folder>/T_UI_*.png into /Game/Assets/Textures/UI/<folder> with the UI settings
# from UI_ArtStyle.md §10. Old textures in the folder root are never touched.
# Run in the worktree's editor:  UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<this file>"
import os

import unreal

EXPORT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Export")
DEST_ROOT = "/Game/Assets/Textures/UI"
FOLDERS = ["Common", "Icons", "HUD", "SkillCheck", "Menu", "Garage"]
# A full-screen photo-like render: UserInterface2D would keep it uncompressed (33 MB at 4K); BC7 keeps the sky smooth.
COMPRESSED = {"T_UI_Menu_Background": unreal.TextureCompressionSettings.TC_BC7}

tasks = []
for folder in FOLDERS:
    source_dir = os.path.join(EXPORT, folder)
    if not os.path.isdir(source_dir):
        continue
    for file_name in sorted(os.listdir(source_dir)):
        if not (file_name.startswith("T_UI_") and file_name.endswith(".png")):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(source_dir, file_name)
        task.destination_path = f"{DEST_ROOT}/{folder}"
        task.destination_name = file_name[:-4]
        task.replace_existing = True
        task.automated = True
        task.save = False
        tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

imported = 0
for task in tasks:
    for path in task.imported_object_paths:
        texture = unreal.load_asset(path)
        name = texture.get_name()
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("compression_settings", COMPRESSED.get(name, unreal.TextureCompressionSettings.TC_EDITOR_ICON))
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("never_stream", True)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        imported += 1
unreal.log(f"UI_IMPORT done: {imported} textures from {len(tasks)} files")
