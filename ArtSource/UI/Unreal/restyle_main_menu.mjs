// Restyles /Game/Widgets/MainMenu/WBP_MainMenu to UI_ArtStyle.md §8.1 through the editor MCP (worktree editor, port 8002).
// Only looks change: widget names, variables, visibility logic and event graphs stay as they are.
//   node restyle_main_menu.mjs            (MCP_URL overrides http://127.0.0.1:8002/mcp)
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { connect, call } from './mcp.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
const MARGINS = JSON.parse(readFileSync(join(HERE, '..', 'Export', 'margins.json'), 'utf8'));
const BP = '/Game/Widgets/MainMenu/WBP_MainMenu.WBP_MainMenu';
const TEX = '/Game/Assets/Textures/UI';
const OBJ = 'editor_toolset.toolsets.object.ObjectTools';
const UMG = 'UMGToolSet.UMGToolSet';

async function tool(toolset, name, args) {
	const out = await call('call_tool', { toolset_name: toolset, tool_name: name, arguments: args });
	try {
		return JSON.parse(out);
	} catch {
		return out;
	}
}
const ref = (name) => ({ refPath: `${BP}:WidgetTree.${name}` });
const set = (instance, values) => tool(OBJ, 'set_properties', { instance, values: JSON.stringify(values) });
const asset = (folder, name) => ({ refPath: `${TEX}/${folder}/${name}.${name}` });

function linear(hex, a = 1) {
	const c = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255).map((x) => (x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4));
	return { r: c[0], g: c[1], b: c[2], a };
}
const WHITE = { specifiedColor: { r: 1, g: 1, b: 1, a: 1 }, colorUseRule: 'UseColor_Specified' };

// Brush: Image Size is the 1x texture size (visible + shadow field), Box margins from Export/margins.json.
function brush(folder, name, w, h, drawAs = 'Box') {
	const m = MARGINS[name];
	return {
		resourceObject: asset(folder, name), imageSize: { x: w, y: h }, drawAs, tintColor: WHITE, tiling: 'NoTile', imageType: 'FullColor',
		margin: m && drawAs === 'Box' ? { left: m.l, top: m.t, right: m.r, bottom: m.b } : { left: 0, top: 0, right: 0, bottom: 0 },
	};
}

// §7/§11 with the 10 px shadow field baked into the texture: content sits inside the visible plate.
function buttonStyle(base, w, h, labelLeft) {
	const W = w + 20;
	const H = h + 20;
	const half = (H - 26) / 2;
	return {
		normal: brush('Common', `${base}_Normal`, W, H),
		hovered: brush('Common', `${base}_Hovered`, W, H),
		pressed: brush('Common', `${base}_Pressed`, W, H),
		disabled: brush('Common', `${base}_Disabled`, W, H),
		normalPadding: { left: 10 + labelLeft, top: half - 1, right: 22, bottom: half + 1 },
		pressedPadding: { left: 10 + labelLeft, top: half + 1, right: 22, bottom: half - 1 },
	};
}

const LABEL = {
	Font: { fontObject: { refPath: '/Engine/EngineFonts/Roboto.Roboto' }, typefaceFontName: 'Bold', size: 21, letterSpacing: 110 },
	ColorAndOpacity: { specifiedColor: linear('#E3D9C6'), colorUseRule: 'UseColor_Specified' },
	ShadowOffset: { x: 0, y: 1 },
	ShadowColorAndOpacity: { r: 0, g: 0, b: 0, a: 0.55 },
	TextTransformPolicy: 'ToUpper',
	Justification: 'Left',
};
const SMALL_LABEL = Object.assign({}, LABEL, { Font: Object.assign({}, LABEL.Font, { size: 17 }) });

// button name -> [style, label TextBlock, ScaleBox or null]
const BUTTONS = {
	host_button: ['primary', 'host_button_text', 'ScaleBox_0'],
	invite_button: ['large', 'InviteSteamMainButtonText', 'ScaleBox_2'],
	join_button: ['large', 'join_button_text', 'ScaleBox_3'],
	settings_button: ['large', 'settings_button_text', 'ScaleBox_4'],
	quitbutton: ['large', 'quit_button_text', 'ScaleBox_5'],
	LanHostButton: ['large', 'LanHostText', 'ScaleBox_6'],
	SteamHostButton: ['large', 'SteamHostText', 'ScaleBox_7'],
	SteamInviteButton: ['large', 'SteamInviteText', 'ScaleBox_8'],
	HostReturnButton: ['large', 'HostReturnText', 'ScaleBox_9'],
	start_alone: ['large', 'start_alone_button_text', null],
	abort_host_button: ['large', 'abort_host_button_text', null],
	abort_search_button: ['small', 'abort_search_button_text', null],
	refreshbutton: ['small', 'refresh_button_text', null],
	BasicSettingsButton: ['large', 'basicSettingsButtonText', 'ScaleBox'],
	GraphicsSettingsButton: ['large', 'graphicsSettingsButtonText', 'ScaleBox_1'],
	AudioSettingsButton: ['large', 'audioSettingsButtonText', 'ScaleBox_10'],
	return_button: ['large', 'returnbutton_text', 'ScaleBox_11'],
};
const STYLES = {
	primary: buttonStyle('T_UI_ButtonPrimary', 360, 56, 44),
	large: buttonStyle('T_UI_Button', 360, 56, 44),
	small: buttonStyle('T_UI_ButtonSmall', 200, 40, 34),
};

// §8.1 geometry (1920x1080): panel visible 440x560 at (96,150); logo plate visible 380x110 on top; buttons 360x56, step 12.
const PANEL = { x: 86, y: 140, w: 460, h: 580 };
const LOGO = { x: 116, y: 170, w: 400, h: 130 };
const COLUMN = { x: 126, y: 310, w: 380 };

const canvasSlot = (x, y, w, h, z = 0) => ({ LayoutData: { offsets: { left: x, top: y, right: w, bottom: h }, anchors: { minimum: { x: 0, y: 0 }, maximum: { x: 0, y: 0 } }, alignment: { x: 0, y: 0 } }, bAutoSize: false, ZOrder: z });

await connect();
const widgets = (await tool(UMG, 'GetWidgets', { widgetBlueprint: BP })).returnValue.widgets;
const slotOf = Object.fromEntries(widgets.map((w) => [w.widgetName, w.slot]));
const log = (step, result) => console.log(step, typeof result === 'string' ? result.slice(0, 160) : JSON.stringify(result).slice(0, 160));

// background: full screen, stretched with the screen
log('Background', await set(ref('Background'), { Brush: brush('Menu', 'T_UI_Menu_Background', 1920, 1080, 'Image') }));
log('Background slot', await set(slotOf.Background, { LayoutData: { offsets: { left: 0, top: 0, right: 0, bottom: 0 }, anchors: { minimum: { x: 0, y: 0 }, maximum: { x: 1, y: 1 } }, alignment: { x: 0, y: 0 } }, ZOrder: -2 }));

// panel behind the button columns
if (!slotOf.MenuPanel) {
	const added = await tool(UMG, 'AddWidget', { widgetBlueprint: BP, widgetClass: '/Script/UMG.Image', widgetDisplayName: 'MenuPanel', parentWidget: ref('CanvasPanel_16'), childIndex: 1 });
	log('AddWidget MenuPanel', added);
	slotOf.MenuPanel = added.returnValue?.slot ?? added.returnValue?.Slot;
}
log('MenuPanel', await set(ref('MenuPanel'), { Brush: brush('Common', 'T_UI_Panel', PANEL.w, PANEL.h) }));
log('MenuPanel slot', await set(slotOf.MenuPanel, canvasSlot(PANEL.x, PANEL.y, PANEL.w, PANEL.h, -1)));

// logo plate on top of the panel
log('GameTitle', await set(ref('GameTitle'), { Brush: brush('Menu', 'T_UI_Menu_Logo', LOGO.w, LOGO.h, 'Image') }));
log('GameTitle slot', await set(slotOf.GameTitle, canvasSlot(LOGO.x, LOGO.y, LOGO.w, LOGO.h, 1)));
log('GameTitle transform', await set(ref('GameTitle'), { RenderTransform: { translation: { x: 0, y: 0 }, scale: { x: 1, y: 1 }, shear: { x: 0, y: 0 }, angle: 0 }, RenderTransformPivot: { x: 0.5, y: 0.5 } }));

// nickname line (top right): bone text instead of the default white
const INFO = Object.assign({}, LABEL, { Font: Object.assign({}, LABEL.Font, { size: 20, letterSpacing: 60 }), ColorAndOpacity: { specifiedColor: linear('#A99F8F'), colorUseRule: 'UseColor_Specified' } });
log('TextBlock_1', await set(ref('TextBlock_1'), INFO));
log('player_nick_text', await set(ref('player_nick_text'), Object.assign({}, INFO, { ColorAndOpacity: { specifiedColor: linear('#E8DECB'), colorUseRule: 'UseColor_Specified' }, TextTransformPolicy: 'None' })));

// the three left-hand button columns sit inside the panel
for (const vb of ['main_buttons_vb', 'host_choice_vb', 'SettingsButtonsVB']) {
	const count = widgets.filter((w) => w.parent?.refPath === ref(vb).refPath).length;
	// buttons fill the column evenly: each slot is 76 px (56 visible + 20 shadow field); the shadow fields leave a 20 px gap between plates
	log(`${vb} slot`, await set(slotOf[vb], canvasSlot(COLUMN.x, COLUMN.y, COLUMN.w, count * 76)));
}

// buttons, their labels and scale boxes
for (const [button, [style, label, scaleBox]] of Object.entries(BUTTONS)) {
	log(button, await set(ref(button), { WidgetStyle: STYLES[style] }));
	const inColumn = ['main_buttons_vb', 'host_choice_vb', 'SettingsButtonsVB', 'host_waiting_vb'].some((vb) => widgets.find((w) => w.widgetName === button)?.parent?.refPath === ref(vb).refPath);
	if (inColumn) {
		log(`${button} slot`, await set(slotOf[button], { Padding: { left: 0, top: 0, right: 0, bottom: 0 }, Size: { value: 1, sizeRule: 'Fill' }, HorizontalAlignment: 'HAlign_Fill', VerticalAlignment: 'VAlign_Fill' }));
	}
	// the button's own content slot had 20 px padding on every side: the style padding alone places the label now
	const content = scaleBox || label;
	log(`${content} ButtonSlot`, await set(slotOf[content], { Padding: { left: 0, top: 0, right: 0, bottom: 0 }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Center' }));
	log(label, await set(ref(label), style === 'small' ? SMALL_LABEL : LABEL));
	if (scaleBox) {
		log(scaleBox, await set(ref(scaleBox), { Stretch: 'ScaleToFit', StretchDirection: 'DownOnly' }));
	}
}

log('compile', await tool(UMG, 'CompileWidgetBlueprint', { widgetBlueprint: BP }));
log('save', await tool('editor_toolset.toolsets.asset.AssetTools', 'save_assets', { asset_paths: ['/Game/Widgets/MainMenu/WBP_MainMenu'] }));
