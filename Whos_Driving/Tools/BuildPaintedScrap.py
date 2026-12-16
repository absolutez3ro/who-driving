"""Rebuild the two /Game/Materials/PaintedScrap materials with UE's PythonScript commandlet."""
import unreal as u

mel = u.MaterialEditingLibrary
folder = '/Game/Materials/PaintedScrap'

# Keep soft variations inside a painted surface, reject samples across contrast edges.
smooth = """
float3 base = Source.rgb;
float3 sum = base;
float weight = 1.0;
const float2 offsets[4] = {float2(1,1),float2(-1,1),float2(1,-1),float2(-1,-1)};
[unroll] for (int i = 0; i < 4; ++i)
{
    float3 tap = SceneTextureFetchFunc(Parameters, 14, offsets[i]).rgb;
    float3 delta = tap - base;
    float w = 1.0 - smoothstep(0.002, 0.034, dot(delta,delta));
    sum += tap*w;
    weight += w;
}
float3 paint = lerp(base, sum/weight, 0.65);
"""

# Retainers supply premultiplied alpha. Grade straight colour, then premultiply again.
ui = """
float3 base = Source.rgb / max(Source.a, 0.0001);
float3 paint = base;
"""

grade = """
float luma = dot(paint, float3(0.2126, 0.7152, 0.0722));
float peak = max(paint.r, max(paint.g, paint.b));
float chroma = peak - min(paint.r, min(paint.g, paint.b));
float signal = smoothstep(0.30, 0.65, chroma);
float shade = 1.0 - smoothstep(0.04, 0.46, luma);
float sun = smoothstep(0.24, 0.78, luma);
float3 pigment = lerp(luma.xxx, paint, 0.85);
pigment += shade * float3(0.010, 0.024, 0.037);
pigment += sun * (1.0 - saturate(luma)) * float3(0.12, 0.045, -0.082);
float3 result = lerp(base, max(pigment, 0.0), saturate(Strength) * (1.0 - 0.85 * signal));
"""


def build(is_ui):
    name = 'M_PaintedScrap_UI' if is_ui else 'M_PaintedScrap_PP'
    path = folder + '/' + name
    if u.EditorAssetLibrary.does_asset_exist(path):
        mat = u.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_UI if is_ui else u.MaterialDomain.MD_POST_PROCESS)
    if is_ui:
        mat.set_editor_property('blend_mode', u.BlendMode.BLEND_ALPHA_COMPOSITE)
        source = mel.create_material_expression(mat, u.MaterialExpressionTextureSampleParameter2D, -800, -200)
        source.set_editor_property('parameter_name', 'Texture')
        source.set_editor_property('texture', u.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
        rgba = mel.create_material_expression(mat, u.MaterialExpressionAppendVector, -520, -200)
        assert mel.connect_material_expressions(source, 'RGB', rgba, 'A')
        assert mel.connect_material_expressions(source, 'A', rgba, 'B')
        assert mel.connect_material_property(source, 'A', u.MaterialProperty.MP_OPACITY)
    else:
        mat.set_editor_property('blendable_location', u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
        rgba = mel.create_material_expression(mat, u.MaterialExpressionSceneTexture, -520, -200)
        rgba.set_editor_property('scene_texture_id', u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    strength = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -520, 100)
    strength.set_editor_property('parameter_name', 'Strength')
    strength.set_editor_property('default_value', 0.65 if is_ui else 1.0)
    custom = mel.create_material_expression(mat, u.MaterialExpressionCustom, -220, -150)
    custom.set_editor_property('description', 'Painted Scrap')
    pins = []
    for name in ('Source', 'Strength'):
        pin = u.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    custom.set_editor_property('inputs', pins)
    custom.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property('code', (ui if is_ui else smooth) + grade + ('return result * Source.a;' if is_ui else 'return result;'))
    assert mel.connect_material_expressions(rgba, '', custom, 'Source')
    assert mel.connect_material_expressions(strength, '', custom, 'Strength')
    assert mel.connect_material_property(custom, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    assert u.EditorAssetLibrary.save_loaded_asset(mat)
    u.log('Built ' + path)


build(False)
build(True)
