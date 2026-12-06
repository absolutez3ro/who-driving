// Shared UMG styling over the editor MCP (worktree editor, port 8002): brushes, button styles, labels, slots.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { connect, call } from './mcp.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
export const MARGINS = JSON.parse(readFileSync(join(HERE, '..', 'Export', 'margins.json'), 'utf8'));
const TEX = '/Game/Assets/Textures/UI';
const OBJ = 'editor_toolset.toolsets.object.ObjectTools';
const UMG = 'UMGToolSet.UMGToolSet';

export { connect };
export async function tool(toolset, name, args) {
	const out = await call('call_tool', { toolset_name: toolset, tool_name: name, arguments: args });
	try {
		return JSON.parse(out);
	} catch {
		return out;
	}
}
export const umg = (name, args) => tool(UMG, name, args);
export const set = (instance, values) => tool(OBJ, 'set_properties', { instance, values: JSON.stringify(values) });
export const ref = (bp, name) => ({ refPath: `${bp}:WidgetTree.${name}` });
export function log(step, result) {
	const text = typeof result === 'string' ? result : JSON.stringify(result);
	console.log(step, text.slice(0, 160));
	return result;
}

export async function tree(bp) {
	const widgets = (await umg('GetWidgets', { widgetBlueprint: bp })).returnValue.widgets;
	return { widgets, slotOf: Object.fromEntries(widgets.map((w) => [w.widgetName, w.slot])), names: new Set(widgets.map((w) => w.widgetName)) };
}

export function linear(hex, a = 1) {
	const c = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255).map((x) => (x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4));
	return { r: c[0], g: c[1], b: c[2], a };
}
const WHITE = { specifiedColor: { r: 1, g: 1, b: 1, a: 1 }, colorUseRule: 'UseColor_Specified' };
export const tint = (hex, a = 1) => ({ specifiedColor: linear(hex, a), colorUseRule: 'UseColor_Specified' });

// Image Size = 1x texture size (visible + shadow field); Box margins from Export/margins.json.
export function brush(folder, name, w, h, drawAs = 'Box', tintColor = WHITE) {
	const m = MARGINS[name];
	return {
		resourceObject: { refPath: `${TEX}/${folder}/${name}.${name}` }, imageSize: { x: w, y: h }, drawAs, tintColor, tiling: 'NoTile', imageType: 'FullColor',
		margin: m && drawAs === 'Box' ? { left: m.l, top: m.t, right: m.r, bottom: m.b } : { left: 0, top: 0, right: 0, bottom: 0 },
	};
}

// §7/§11 with the 10 px shadow field baked in; text sits inside the visible plate.
export function buttonStyle(base, w, h, labelLeft, textHeight = 26) {
	const W = w + 20;
	const H = h + 20;
	const half = (H - textHeight) / 2;
	return {
		normal: brush('Common', `${base}_Normal`, W, H),
		hovered: brush('Common', `${base}_Hovered`, W, H),
		pressed: brush('Common', `${base}_Pressed`, W, H),
		disabled: brush('Common', `${base}_Disabled`, W, H),
		normalPadding: { left: 10 + labelLeft, top: half - 1, right: 22, bottom: half + 1 },
		pressedPadding: { left: 10 + labelLeft, top: half + 1, right: 22, bottom: half - 1 },
	};
}
export const STYLES = {
	primary: buttonStyle('T_UI_ButtonPrimary', 360, 56, 44),
	large: buttonStyle('T_UI_Button', 360, 56, 44),
	small: buttonStyle('T_UI_ButtonSmall', 200, 40, 34, 22),
};

// Labels: Roboto Bold until the project fonts are imported (spec §6).
export function label(size, o = {}) {
	return {
		Font: { fontObject: { refPath: '/Engine/EngineFonts/Roboto.Roboto' }, typefaceFontName: 'Bold', size, letterSpacing: o.spacing ?? 0, bForceMonospaced: Boolean(o.mono), monospacedWidth: o.mono ?? 1 },
		ColorAndOpacity: tint(o.color ?? '#E3D9C6'),
		ShadowOffset: { x: 0, y: o.shadowY ?? 1 },
		ShadowColorAndOpacity: { r: 0, g: 0, b: 0, a: o.shadowA ?? 0.55 },
		TextTransformPolicy: o.upper ? 'ToUpper' : 'None',
		Justification: o.justify ?? 'Left',
	};
}
export const BUTTON_LABEL = label(21, { spacing: 110, upper: true });
export const SMALL_LABEL = label(16, { spacing: 90, upper: true });

// Restyles one UButton: style brushes, its content slot (padding 0, the style padding places the label), the label.
export async function styleButton(bp, slotOf, button, style, labelName, scaleBox = null, labelStyle = null, hAlign = 'HAlign_Left') {
	log(button, await set(ref(bp, button), { WidgetStyle: STYLES[style] }));
	const content = scaleBox || labelName;
	if (content && slotOf[content]) {
		log(`${content} ButtonSlot`, await set(slotOf[content], { Padding: { left: 0, top: 0, right: 0, bottom: 0 }, HorizontalAlignment: hAlign, VerticalAlignment: 'VAlign_Center' }));
	}
	if (scaleBox) {
		log(scaleBox, await set(ref(bp, scaleBox), { Stretch: 'ScaleToFit', StretchDirection: 'DownOnly' }));
	}
	if (labelName) {
		log(labelName, await set(ref(bp, labelName), labelStyle ?? (style === 'small' ? SMALL_LABEL : BUTTON_LABEL)));
	}
}

export const canvasSlot = (x, y, w, h, z = 0, anchors = [0, 0, 0, 0]) => ({
	LayoutData: { offsets: { left: x, top: y, right: w, bottom: h }, anchors: { minimum: { x: anchors[0], y: anchors[1] }, maximum: { x: anchors[2], y: anchors[3] } }, alignment: { x: 0, y: 0 } },
	bAutoSize: false, ZOrder: z,
});

// Adds an Image to a panel if a widget with that name is not there yet; returns its slot ref.
export async function ensureImage(bp, t, name, parent, index) {
	if (t.slotOf[name]) {
		return t.slotOf[name];
	}
	const added = log(`add ${name}`, await umg('AddWidget', { widgetBlueprint: bp, widgetClass: '/Script/UMG.Image', widgetDisplayName: name, parentWidget: ref(bp, parent), childIndex: index }));
	const fresh = await tree(bp);
	t.slotOf = fresh.slotOf;
	t.widgets = fresh.widgets;
	t.names = fresh.names;
	return t.slotOf[name] ?? added.returnValue?.slot;
}

export async function compileAndSave(bp, packagePath) {
	log(`compile ${packagePath}`, await umg('CompileWidgetBlueprint', { widgetBlueprint: bp }));
	log(`save ${packagePath}`, await tool('editor_toolset.toolsets.asset.AssetTools', 'save_assets', { asset_paths: [packagePath] }));
}
