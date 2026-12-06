// Restyles the in-race HUD (UI_ArtStyle.md §8.4/§8.5) through the editor MCP. Positions keep the existing layout
// (ammo bottom-left, parts bottom-right, timer top centre); only looks, sizes and plates change. Logic untouched.
//   node restyle_hud.mjs
import { connect, set, ref, log, tree, brush, label, tint, canvasSlot, ensureImage, compileAndSave } from './ui_style.mjs';

await connect();

// --- container: plates behind timer, ammo and parts; bone icons; compact slots
const BASE = '/Game/Widgets/BaseWidget.BaseWidget';
const base = await tree(BASE);
const BOTTOM_LEFT = [0, 1, 0, 1];
const BOTTOM_RIGHT = [1, 1, 1, 1];
const TOP_CENTRE = [0.5, 0, 0.5, 0];
const PLATE = (w, h) => brush('Common', 'T_UI_PlateHUD', w, h);
const plates = [
	['TimerPlate', canvasSlot(-85, 24, 170, 66, -1, TOP_CENTRE), PLATE(170, 66)],
	['AmmoPlate', canvasSlot(44, -104, 230, 72, -1, BOTTOM_LEFT), PLATE(230, 72)],
	['PartsPlate', canvasSlot(-330, -104, 310, 72, -1, BOTTOM_RIGHT), PLATE(310, 72)],
];
for (const [name, slot, plateBrush] of plates) {
	const plateSlot = await ensureImage(BASE, base, name, 'CanvasPanel_9', 0);
	log(name, await set(ref(BASE, name), { Brush: plateBrush }));
	log(`${name} slot`, await set(plateSlot, slot));
}
log('timer_scalebox slot', await set(base.slotOf.timer_scalebox, canvasSlot(-70, 34, 140, 46, 0, TOP_CENTRE)));
log('ammo_scalebox slot', await set(base.slotOf.ammo_scalebox, canvasSlot(100, -94, 160, 52, 0, BOTTOM_LEFT)));
log('scrap_scalebox slot', await set(base.slotOf.scrap_scalebox, canvasSlot(-272, -94, 240, 52, 0, BOTTOM_RIGHT)));
log('hp_scalebox slot', await set(base.slotOf.hp_scalebox, canvasSlot(56, -132, 420, 20, 0, BOTTOM_LEFT)));
const ICON_TINT = tint('#D9CEB8');
log('Image_0 ammo icon', await set(ref(BASE, 'Image_0'), { Brush: brush('Icons', 'T_UI_Icon_Ammo', 30, 30, 'Image', ICON_TINT) }));
log('Image_0 slot', await set(base.slotOf.Image_0, canvasSlot(62, -83, 30, 30, 0, BOTTOM_LEFT)));
log('Image_1 parts icon', await set(ref(BASE, 'Image_1'), { Brush: brush('Icons', 'T_UI_Icon_Parts', 30, 30, 'Image', ICON_TINT) }));
log('Image_1 slot', await set(base.slotOf.Image_1, canvasSlot(-312, -83, 30, 30, 0, BOTTOM_RIGHT)));
log('hintText', await set(ref(BASE, 'hintText'), label(15, { color: '#A99F8F', shadowA: 0.8 })));
await compileAndSave(BASE, '/Game/Widgets/BaseWidget');

// --- numbers: bone, compact, equal-width digits where they tick
const TIMER = '/Game/Widgets/WBP_RaceTimer.WBP_RaceTimer';
log('TimerText', await set(ref(TIMER, 'TimerText'), label(30, { mono: 0.62, justify: 'Center', spacing: 20 })));
await compileAndSave(TIMER, '/Game/Widgets/WBP_RaceTimer');

const AMMO = '/Game/Widgets/WBP_GWeaponAmmo.WBP_GWeaponAmmo';
log('ammoText', await set(ref(AMMO, 'ammoText'), label(32, { mono: 0.6 })));
await compileAndSave(AMMO, '/Game/Widgets/WBP_GWeaponAmmo');

const PARTS = '/Game/Widgets/WBP_Resources.WBP_Resources';
log('parts text', await set(ref(PARTS, 'TextBlock_0'), label(22, { upper: true, spacing: 60 })));
await compileAndSave(PARTS, '/Game/Widgets/WBP_Resources');

// --- health: a recessed groove with a bone fill instead of the flat red bar
const HP = '/Game/Widgets/WBP_HealthBar.WBP_HealthBar';
log('ProgressBar_0', await set(ref(HP, 'ProgressBar_0'), {
	WidgetStyle: {
		backgroundImage: brush('Common', 'T_UI_SliderTrack', 304, 12),
		fillImage: { drawAs: 'Box', tintColor: { specifiedColor: { r: 1, g: 1, b: 1, a: 1 }, colorUseRule: 'UseColor_Specified' }, imageType: 'NoImage', imageSize: { x: 8, y: 8 }, resourceObject: 'None', margin: { left: 0, top: 0, right: 0, bottom: 0 } },
	},
	FillColorAndOpacity: linearFill('#CFC4AE'),
}));
await compileAndSave(HP, '/Game/Widgets/WBP_HealthBar');

// --- skill check (variant A): new ring with the original proportions, steel pointer, bone key letter
const QTE = '/Game/Widgets/WBP_RepairQTE.WBP_RepairQTE';
log('Circle', await set(ref(QTE, 'Circle'), { Brush: brush('SkillCheck', 'T_UI_SkillCheck_Ring', 512, 512, 'Image') }));
log('Slider', await set(ref(QTE, 'Slider'), { Brush: brush('SkillCheck', 'T_UI_SkillCheck_Pointer', 10, 50, 'Image') }));
log('key letter', await set(ref(QTE, 'TextBlock_0'), label(50, { color: '#E8DECB', shadowY: 2, shadowA: 0.7, justify: 'Center' })));
await compileAndSave(QTE, '/Game/Widgets/WBP_RepairQTE');

function linearFill(hex) {
	const c = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255).map((x) => (x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4));
	return { r: c[0], g: c[1], b: c[2], a: 1 };
}
