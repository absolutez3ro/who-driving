"""Build /Game/Materials/PaintedScrap/M_Sunline_PP with UE's PythonScript commandlet.

Sunline: bright sunny road-trip comic grade in a single after-tonemap pass.
SceneDepth discontinuities give graphic silhouette ink, local luma contrast adds
restrained detail lines, luma is grouped into soft value bands, and a restrained
screen-print halftone lives in selected mid-shadows. Strength == 0 bypasses exactly.
"""
import unreal as u

mel = u.MaterialEditingLibrary
folder = '/Game/Materials/PaintedScrap'

code = """
// Sunline: bright road-trip comic grade, one after-tonemap pass.
float3 src = Source.rgb;
if (Strength <= 0.0)
{
    return src;
}

const float3 LumaW = float3(0.2126, 0.7152, 0.0722);

// SceneDepth silhouette ink. SceneTextureFetchFunc(Parameters, 1, ...) is
// already LINEAR world depth in cm (CalcSceneDepth) - no ConvertFromDeviceZ.
// The centre sample arrives through the connected PPI_SCENE_DEPTH input so
// the material references it explicitly. Far-plane (sky) samples are capped
// to stay finite and guardable.
float distC = min(max(DepthCenter.r, 0.0), SkyDistance * 2.0);
float sky = step(SkyDistance, distC);

// Relative second difference of reciprocal depth: 4 cardinals + centre.
// Opposite samples of a smoothly slanted surface cancel to ~0, true depth
// discontinuities keep a large residual, and the ratio form is scale-free
// so distant road never inks just for being far away.
float distL = min(SceneTextureFetchFunc(Parameters, 1, float2(-1, 0)).r, SkyDistance * 2.0);
float distR = min(SceneTextureFetchFunc(Parameters, 1, float2(1, 0)).r, SkyDistance * 2.0);
float distU = min(SceneTextureFetchFunc(Parameters, 1, float2(0, 1)).r, SkyDistance * 2.0);
float distD = min(SceneTextureFetchFunc(Parameters, 1, float2(0, -1)).r, SkyDistance * 2.0);
float zc = max(distC, 1.0);
float dMetric = abs(zc / max(distL, 1.0) + zc / max(distR, 1.0) - 2.0)
              + abs(zc / max(distU, 1.0) + zc / max(distD, 1.0) - 2.0);

// One further neighbour is enough to draw inside the silhouette. Requiring
// all four neighbours to be further away would only outline isolated pixels.
float farN = max(max(distL, distR), max(distU, distD));
float fgW = smoothstep(0.012, 0.09, (farN - distC) / zc);
float distFade = 1.0 - smoothstep(SkyDistance * 0.05, SkyDistance * 0.25, distC);
float dAA = clamp(fwidth(dMetric) * 0.35, 0.025, 0.12);
float dEdge = smoothstep(InkThreshold, InkThreshold + dAA, dMetric) * fgW * distFade * (1.0 - sky);

// Restrained local-luma detail lines (thinner than silhouette ink).
float lC = dot(src, LumaW);
float lMin = lC;
float lMax = lC;
{
    const float2 loffs[4] = {float2(1,1),float2(-1,1),float2(1,-1),float2(-1,-1)};
    [unroll] for (int i = 0; i < 4; ++i)
    {
        float l = dot(SceneTextureFetchFunc(Parameters, 14, loffs[i]).rgb, LumaW);
        lMin = min(lMin, l);
        lMax = max(lMax, l);
    }
}
float lRange = lMax - lMin;
float lAA = max(min(fwidth(lRange), 0.25), 0.0001);
float det = smoothstep(DetailThreshold, DetailThreshold + lAA, lRange);
det *= (1.0 - dEdge) * (1.0 - sky);
det *= smoothstep(0.02, 0.12, lC) * (1.0 - smoothstep(0.80, 0.95, lC));

// A hand-graded value ramp for the road, sunlit enamel and paper-white
// glints. Retain some continuous shading between the printed bands.
float g = saturate(lC);
float3 ramp = float3(0.047, 0.067, 0.15);
ramp = lerp(ramp, float3(0.13, 0.21, 0.34), smoothstep(0.075, 0.215, g));
ramp = lerp(ramp, float3(0.27, 0.42, 0.51), smoothstep(0.27, 0.405, g));
ramp = lerp(ramp, float3(0.51, 0.60, 0.64), smoothstep(0.465, 0.565, g));
ramp = lerp(ramp, float3(0.97, 0.745, 0.48), smoothstep(0.605, 0.745, g));
ramp = lerp(ramp, float3(1.0, 0.91, 0.725), smoothstep(0.77, 0.89, g));
ramp = lerp(ramp, float3(1.0, 0.99, 0.90), smoothstep(0.92, 1.0, g));
float3 pigment = src - g;
float chroma = max(src.r,max(src.g,src.b)) - min(src.r,min(src.g,src.b));
float vivid = smoothstep(0.14, 0.66, chroma);
// Keep the original hue of bright signs, lights and primary paint colours.
float3 tint = ramp - dot(ramp, LumaW);
float3 graded = lerp(g.xxx, ramp - tint * vivid * 0.80, saturate(ValueGroups));
graded += pigment * lerp(Saturation, 1.04, vivid);
graded = max(0.0, graded);

// Subtle anti-aliased screen-print halftone in mid-shadows.
float htMask = (1.0 - smoothstep(0.30, 0.55, g)) * smoothstep(0.03, 0.14, g) * (1.0 - sky);
float2 p = Parameters.SvPosition.xy / max(HalftoneScale, 2.0);
float2 hp = frac(float2(p.x+p.y,p.x-p.y) * 0.707107) - 0.5;
float hr = 0.34 * htMask * saturate(Halftone);
float hd = length(hp);
float hAA = 0.65 / max(HalftoneScale, 2.0);
float dots = 1.0 - smoothstep(hr - hAA, hr + hAA, hd);
graded *= 1.0 - dots * 0.32 * saturate(Halftone) * htMask;

// Navy keyline on the object side, with secondary marks in the darker ink.
float3 key = float3(0.038, 0.054, 0.12) + 0.055 * src;
float detailInk = det * Detail * smoothstep(0.01,0.18,lMax-lC);
graded = lerp(graded, key, saturate(dEdge * Ink + detailInk));

// Keep the sky readable, then apply the master blend.
graded = lerp(graded, src, smoothstep(0.60 * SkyDistance, SkyDistance, distC) * 0.8);
return lerp(src, graded, saturate(Strength));
"""

# name, default, slider_min, slider_max
params = [
    ('Strength', 1.0, 0.0, 1.0),
    ('Ink', 1.0, 0.0, 2.0),
    ('InkThreshold', 0.08, 0.01, 0.3),
    ('Detail', 0.55, 0.0, 2.0),
    ('DetailThreshold', 0.32, 0.05, 1.0),
    ('ValueGroups', 0.80, 0.0, 1.0),
    ('Halftone', 0.62, 0.0, 1.0),
    ('HalftoneScale', 5.0, 2.0, 16.0),
    ('Saturation', 1.42, 0.5, 2.0),
    ('SkyDistance', 150000.0, 10000.0, 2000000.0),
]


def build():
    name = 'M_Sunline_PP'
    path = folder + '/' + name
    if u.EditorAssetLibrary.does_asset_exist(path):
        mat = u.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('material_domain', u.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property('blendable_location', u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

    rgba = mel.create_material_expression(mat, u.MaterialExpressionSceneTexture, -1200, -200)
    rgba.set_editor_property('scene_texture_id', u.SceneTextureId.PPI_POST_PROCESS_INPUT0)

    depth = mel.create_material_expression(mat, u.MaterialExpressionSceneTexture, -1200, -600)
    depth.set_editor_property('scene_texture_id', u.SceneTextureId.PPI_SCENE_DEPTH)

    custom = mel.create_material_expression(mat, u.MaterialExpressionCustom, -300, -200)
    custom.set_editor_property('description', 'Sunline')
    pins = []
    source = u.CustomInput()
    source.set_editor_property('input_name', 'Source')
    pins.append(source)
    depth_in = u.CustomInput()
    depth_in.set_editor_property('input_name', 'DepthCenter')
    pins.append(depth_in)
    for pname, _, _, _ in params:
        pin = u.CustomInput()
        pin.set_editor_property('input_name', pname)
        pins.append(pin)
    custom.set_editor_property('inputs', pins)
    custom.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property('code', code)

    assert mel.connect_material_expressions(rgba, '', custom, 'Source')
    assert mel.connect_material_expressions(depth, '', custom, 'DepthCenter')

    y = 100
    for pname, default, slider_min, slider_max in params:
        s = mel.create_material_expression(mat, u.MaterialExpressionScalarParameter, -700, y)
        s.set_editor_property('parameter_name', pname)
        s.set_editor_property('default_value', default)
        s.set_editor_property('slider_min', slider_min)
        s.set_editor_property('slider_max', slider_max)
        assert mel.connect_material_expressions(s, '', custom, pname)
        y += 90

    assert mel.connect_material_property(custom, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    assert u.EditorAssetLibrary.save_loaded_asset(mat)
    u.log('Built ' + path)


build()
