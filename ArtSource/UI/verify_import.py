# Checks every T_UI_* texture under /Game/Assets/Textures/UI for the §10 settings. Prints "UI_VERIFY OK <n>" or the violations.
import unreal

EXPECTED = {
    "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
    "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    "srgb": True,
    "never_stream": True,
}
COMPRESSION = {"T_UI_Menu_Background": unreal.TextureCompressionSettings.TC_BC7}

problems = []
count = 0
for path in unreal.EditorAssetLibrary.list_assets("/Game/Assets/Textures/UI", recursive=True, include_folder=False):
    name = path.split(".")[-1]
    if not name.startswith("T_UI_"):
        continue
    texture = unreal.load_asset(path)
    if not isinstance(texture, unreal.Texture2D):
        continue
    count += 1
    for prop, value in EXPECTED.items():
        if texture.get_editor_property(prop) != value:
            problems.append(f"{name}: {prop} = {texture.get_editor_property(prop)}")
    want = COMPRESSION.get(name, unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    if texture.get_editor_property("compression_settings") != want:
        problems.append(f"{name}: compression = {texture.get_editor_property('compression_settings')}")

if problems:
    unreal.log_warning("UI_VERIFY FAIL " + "; ".join(problems))
else:
    unreal.log(f"UI_VERIFY OK {count}")
