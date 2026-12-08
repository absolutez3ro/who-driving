// Every exported texture: name, Content subfolder, visible size, shadow field, Draw As and 9-slice margins.
import { plate, recess, framePanel, pip, solid, ICONS, iconDocument, SPEEDO, speedoLayer, SKILL, skillLayer, logo } from './kit.js';
import { PAD, PAINT, BUTTON, CUT, DUST, HUD_OPACITY, SHADOW, PRESSED_SHADOW, DISABLED_SHADOW, TEXT, DEATH_ZONE } from './style.js';

// UMG Box margins are fractions of the texture; px values are in 1x texture space (visible size + 2 * pad).
function boxMargins(w, h, pad, px) {
	const W = w + 2 * pad;
	const H = h + 2 * pad;
	return { l: px.l / W, t: px.t / H, r: px.r / W, b: px.b / H };
}

const even = (pad, n) => ({ l: pad + n, t: pad + n, r: pad + n, b: pad + n });

// §7: Normal, Hovered, Pressed, Disabled. `size` may carry a lamp (lampX, lampR, labelLeft).
function buttonSet(base, size, paints, o = {}) {
	const { w, h, cut, lampX, lampR, labelLeft } = size;
	const lampAt = (state) => (lampX ? { x: lampX, y: h / 2, r: lampR, state } : null);
	const chipCount = o.chips ?? 1;
	const states = {
		Normal: { paint: paints.normal, chips: chipCount, lamp: lampAt('off'), metal: o.metal },
		Hovered: { paint: paints.hovered, chips: chipCount, lamp: lampAt('on'), metal: Object.assign({}, o.metal, { spec: o.hoverSpec ?? 0.65 }) },
		Pressed: { paint: paints.pressed, chips: chipCount, lamp: lampAt('bright'), metal: Object.assign({}, o.metal, { azimuth: 45, spec: 0.25 }), shadow: PRESSED_SHADOW },
		Disabled: { paint: paints.disabled, rust: o.rust ?? true, wear: false, lamp: lampAt('dead'), dust: DUST.disabledOpacity, metal: Object.assign({}, o.metal, { spec: 0.12, surfaceScale: 3 }), shadow: DISABLED_SHADOW },
	};
	const px = o.marginsPx ?? { l: PAD + (labelLeft ?? cut + 4), t: PAD + cut + 5, r: PAD + cut + 12, b: PAD + cut + 5 };
	return Object.entries(states).map(([state, s]) => ({
		name: `${base}_${state}`,
		folder: 'Common',
		w,
		h,
		pad: PAD,
		cut,
		labelLeft,
		drawAs: o.drawAs ?? 'Box',
		margins: boxMargins(w, h, PAD, px),
		build: () => plate(Object.assign({ w, h, cut, seed: o.seed ?? 23, pad: PAD, extra: o.extra }, s)),
	}));
}

const STEEL_BUTTON = { normal: PAINT.normal, hovered: PAINT.hovered, pressed: PAINT.pressed, disabled: PAINT.disabled };
const RED_BUTTON = { normal: PAINT.primary, hovered: PAINT.primaryHovered, pressed: PAINT.primaryPressed, disabled: PAINT.primaryDisabled };

// Slider thumb grip: three dark grooves with a light lip under each.
const GRIP = [9, 15, 21].map((y) => `<rect x="4" y="${y - 1}" width="10" height="1.6" fill="#0E0C0B" opacity=".7"/><rect x="4" y="${y + 0.6}" width="10" height="0.8" fill="#FFF3DD" opacity=".22"/>`).join('');

function single(name, w, h, pad, build, o = {}) {
	return { name, folder: 'Common', w, h, pad, cut: o.cut, border: o.border, drawAs: o.drawAs ?? 'Box', margins: o.margins, build };
}

export const ASSETS = [
	...buttonSet('T_UI_Button', BUTTON.large, STEEL_BUTTON, { seed: 23 }),
	...buttonSet('T_UI_ButtonPrimary', BUTTON.large, RED_BUTTON, { seed: 11, chips: 2, metal: { spec: 0.3 }, hoverSpec: 0.5 }),
	...buttonSet('T_UI_ButtonSmall', BUTTON.small, STEEL_BUTTON, { seed: 37 }),
	...buttonSet('T_UI_ButtonSquare', { w: 40, h: 40, cut: CUT.small }, STEEL_BUTTON, { seed: 41, rust: false, marginsPx: even(PAD, CUT.small + 6) }),
	...buttonSet('T_UI_SliderThumb', { w: 18, h: 30, cut: 4 }, STEEL_BUTTON, { seed: 43, chips: 0, rust: false, drawAs: 'Image', extra: GRIP, metal: { bevel: 2, surfaceScale: 3.5 } }),

	single('T_UI_Panel', 440, 600, PAD,
		() => framePanel({ w: 440, h: 600, cut: CUT.panel, border: 14, seed: 5, steel: PAINT.steelFrame, face: PAINT.panelFace }),
		{ cut: CUT.panel, border: 14, margins: boxMargins(440, 600, PAD, even(PAD, 80)) }),
	single('T_UI_PlateTitle_Red', 380, 58, PAD,
		() => plate({ w: 380, h: 58, cut: CUT.plate, paint: PAINT.red, seed: 74, chips: 2, screws: [[12, 29], [368, 29]], screwR: 4 }),
		{ cut: CUT.plate, margins: boxMargins(380, 58, PAD, { l: PAD + 26, t: PAD + 14, r: PAD + 26, b: PAD + 14 }) }),
	single('T_UI_PlateTitle_Teal', 380, 58, PAD,
		() => plate({ w: 380, h: 58, cut: CUT.plate, paint: PAINT.teal, seed: 112, chips: 2, screws: [[12, 29], [368, 29]], screwR: 4 }),
		{ cut: CUT.plate, margins: boxMargins(380, 58, PAD, { l: PAD + 26, t: PAD + 14, r: PAD + 26, b: PAD + 14 }) }),
	single('T_UI_Cell', 472, 140, 2,
		() => recess({ w: 472, h: 140, cut: 8, paint: PAINT.cell }),
		{ cut: 8, margins: boxMargins(472, 140, 2, even(2, 14)) }),
	single('T_UI_PlateHUD', 150, 46, PAD,
		() => plate({ w: 150, h: 46, cut: CUT.hud, paint: PAINT.hud, seed: 201, wear: false, opacity: HUD_OPACITY,
			metal: { bevel: 2, surfaceScale: 3.5, spec: 0.35, mottle: 0.18 }, shadow: Object.assign({}, SHADOW, { dx: 1, dy: 3, blur: 3, opacity: 0.45 }) }),
		{ cut: CUT.hud, margins: boxMargins(150, 46, PAD, even(PAD, 12)) }),
	single('T_UI_Field_Normal', 360, 48, 2,
		() => recess({ w: 360, h: 48, cut: 6, paint: PAINT.cell }),
		{ cut: 6, margins: boxMargins(360, 48, 2, even(2, 12)) }),
	single('T_UI_Field_Focused', 360, 48, 2,
		() => recess({ w: 360, h: 48, cut: 6, paint: PAINT.cell, underline: '#E8DECB' }),
		{ cut: 6, margins: boxMargins(360, 48, 2, even(2, 12)) }),
	single('T_UI_SliderTrack', 300, 8, 2,
		() => recess({ w: 300, h: 8, cut: 2, paint: PAINT.cell, depth: 2, blur: 1.5, opacity: 0.8 }),
		{ cut: 2, margins: boxMargins(300, 8, 2, { l: 6, t: 4, r: 6, b: 4 }) }),
	single('T_UI_ScrollTrack', 8, 200, 2,
		() => recess({ w: 8, h: 200, cut: 2, paint: PAINT.cell, depth: 2, blur: 1.5, opacity: 0.8 }),
		{ cut: 2, margins: boxMargins(8, 200, 2, { l: 4, t: 6, r: 4, b: 6 }) }),
	single('T_UI_ScrollThumb', 8, 200, PAD,
		() => plate({ w: 8, h: 200, cut: 3, paint: PAINT.normal, seed: 61, wear: false, metal: { bevel: 1.5, surfaceScale: 3 }, shadow: Object.assign({}, SHADOW, { dx: 1, dy: 2, blur: 2 }) }),
		{ cut: 3, margins: boxMargins(8, 200, PAD, { l: PAD + 3, t: PAD + 8, r: PAD + 3, b: PAD + 8 }) }),
	single('T_UI_Pip_On', 24, 7, 2, () => pip(24, 7, true), { drawAs: 'Image' }),
	single('T_UI_Pip_Off', 24, 7, 2, () => pip(24, 7, false), { drawAs: 'Image' }),
	single('T_UI_Dim', 8, 8, 0, () => solid(8, 8, SHADOW.color), { drawAs: 'Image' }),

	// Icons: 32 px at 1x (64 px PNG), shown at 22–26 px; colour comes from Brush Tint.
	...Object.keys(ICONS).map((icon) => ({
		name: `T_UI_Icon_${icon}`, folder: 'Icons', w: 32, h: 32, pad: 0, drawAs: 'Image', build: () => iconDocument(icon, 32),
	})),

	// Speedometer: same 210 px canvas for every layer; Overlay order Face, DeathZone, DeathMark, Needle, Bezel.
	...['Bezel', 'Face', 'DeathZone', 'Needle', 'DeathMark'].map((layer) => ({
		name: `T_UI_Speedo_${layer}`, folder: 'HUD', w: SPEEDO.size, h: SPEEDO.size, pad: 0, drawAs: 'Image',
		build: () => speedoLayer(layer, { main: TEXT.main, deathZone: DEATH_ZONE }),
	})),

	// Menu logo (§12). Background and shopkeeper are Blender renders (Blender/*.py), not in this manifest.
	{ name: 'T_UI_Menu_Logo', folder: 'Menu', w: 380, h: 110, pad: PAD, drawAs: 'Image', build: () => logo(380, 110, PAD) },

	// Skill check (§8.5, variant A): Ring under Zone (angle-masked in M_Skillcheck_Good) under Needle.
	{ name: 'T_UI_SkillCheck_Pointer', folder: 'SkillCheck', w: 10, h: 50, pad: 0, drawAs: 'Image', build: () => skillLayer('Pointer', { bright: '#EFE6D4' }) },
	...['Ring', 'Zone', 'Needle'].map((layer) => ({
		name: `T_UI_SkillCheck_${layer}`, folder: 'SkillCheck', w: SKILL.size, h: SKILL.size, pad: 0, drawAs: 'Image',
		build: () => skillLayer(layer, { main: TEXT.main, zone: '#D9CEB8', bright: '#EFE6D4' }),
	})),
];
