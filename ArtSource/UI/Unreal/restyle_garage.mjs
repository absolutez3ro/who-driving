// Restyles the garage (WBP_Shop, WBP_RepairWidget) to UI_ArtStyle.md §8.3 through the editor MCP.
// Widget names, variables and graphs stay; only images, brushes, fonts, wrappers for plates/cells and slots change.
//   node restyle_garage.mjs
import { connect, set, ref, log, tree, umg, brush, label, canvasSlot, ensureImage, styleButton, compileAndSave } from './ui_style.mjs';

await connect();
const BP = '/Game/Widgets/Shop/WBP_Shop.WBP_Shop';
let t = await tree(BP);

// --- panels behind the two columns (visible 580 x 592)
const LEFT = [0, 0, 0, 0];
const RIGHT = [1, 0, 1, 0];
const panel = brush('Common', 'T_UI_Panel', 600, 612);
for (const [name, slot] of [['UpgradePanel', canvasSlot(6, 96, 600, 612, -1, LEFT)], ['RepairPanel', canvasSlot(-606, 96, 600, 612, -1, RIGHT)]]) {
	const s = await ensureImage(BP, t, name, 'CanvasPanel_14', 0);
	log(name, await set(ref(BP, name), { Brush: panel }));
	log(`${name} slot`, await set(s, slot));
}

// --- top bar: title plates over the columns, money on a plate between them
log('top bar slot', await set(t.slotOf.HorizontalBox_69, { LayoutData: { offsets: { left: 6, top: 22, right: 6, bottom: 78 }, anchors: { minimum: { x: 0, y: 0 }, maximum: { x: 1, y: 0 } }, alignment: { x: 0, y: 0 } }, ZOrder: 1 }));
if (!t.names.has('UpgradeTitle')) {
	log('wrap titles', await umg('WrapWidgets', { widgetBlueprint: BP, widgets: [ref(BP, 'upgradeimage'), ref(BP, 'repairimage')], wrapperClass: '/Script/UMG.Overlay' }));
	t = await tree(BP);
	const overlays = ['upgradeimage', 'repairimage'].map((n) => t.widgets.find((w) => w.widgetName === n).parent);
	for (const [overlay, name] of [[overlays[0], 'UpgradeTitle'], [overlays[1], 'RepairTitle']]) {
		log(`add ${name}`, await umg('AddWidget', { widgetBlueprint: BP, widgetClass: '/Script/UMG.TextBlock', widgetDisplayName: name, parentWidget: overlay, childIndex: 1 }));
	}
	t = await tree(BP);
}
log('upgradeimage', await set(ref(BP, 'upgradeimage'), { Brush: brush('Common', 'T_UI_PlateTitle_Red', 600, 78) }));
log('repairimage', await set(ref(BP, 'repairimage'), { Brush: brush('Common', 'T_UI_PlateTitle_Teal', 600, 78) }));
for (const [name, text] of [['UpgradeTitle', 'Upgrades'], ['RepairTitle', 'Repair']]) {
	log(name, await set(ref(BP, name), Object.assign({ Text: text }, label(30, { upper: true, spacing: 80, color: '#EFE6D4', shadowY: 2, shadowA: 0.45 }))));
	log(`${name} slot`, await set(t.slotOf[name], { Padding: { left: 40, top: 0, right: 0, bottom: 4 }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Center' }));
}
for (const name of ['upgradeimage', 'repairimage']) {
	const overlaySlot = t.widgets.find((w) => w.widgetName === t.widgets.find((x) => x.widgetName === name).parent.refPath.split('.').pop())?.slot;
	if (overlaySlot) {
		log(`${name} overlay slot`, await set(overlaySlot, { Size: { value: 0, sizeRule: 'Automatic' }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Fill' }));
	}
}
if (!t.widgets.find((w) => w.widgetName === 'moneyText').parent.refPath.includes('Border')) {
	log('wrap money', await umg('WrapWidgets', { widgetBlueprint: BP, widgets: [ref(BP, 'moneyText')], wrapperClass: '/Script/UMG.Border' }));
	t = await tree(BP);
}
const moneyBorder = t.widgets.find((w) => w.widgetName === 'moneyText').parent;
const moneyBorderName = moneyBorder.refPath.split('.').pop();
log('money plate', await set(moneyBorder, { Background: brush('Common', 'T_UI_PlateHUD', 170, 66), Padding: { left: 34, top: 14, right: 34, bottom: 16 }, HorizontalAlignment: 'HAlign_Center', VerticalAlignment: 'VAlign_Center' }));
log('money plate slot', await set(t.slotOf[moneyBorderName], { Size: { value: 1, sizeRule: 'Fill' }, HorizontalAlignment: 'HAlign_Right', VerticalAlignment: 'VAlign_Center', Padding: { left: 0, top: 0, right: 24, bottom: 0 } }));
log('moneyText', await set(ref(BP, 'moneyText'), label(28, { color: '#E8DECB', spacing: 40 })));

// --- columns inside the panels
for (const name of ['mainUpgradeVB', 'CarUpgradeScrollBox', 'CharUpgradeScrollBox']) {
	log(`${name} slot`, await set(t.slotOf[name], canvasSlot(40, 128, 532, 556, 0, LEFT)));
}
log('RepairScrollBox slot', await set(t.slotOf.RepairScrollBox, canvasSlot(-572, 128, 532, 466, 0, RIGHT)));
log('repairAllButton slot', await set(t.slotOf.repairAllButton, canvasSlot(-572, 606, 532, 76, 0, RIGHT)));
log('nextRideButton slot', await set(t.slotOf.nextRideButton, canvasSlot(-446, -118, 420, 88, 0, [1, 1, 1, 1])));
log('shopkeeper', await set(ref(BP, 'shopkeeperimage'), { Brush: brush('Garage', 'T_UI_Garage_Shopkeeper', 300, 300, 'Image') }));
log('shopkeeper slot', await set(t.slotOf.shopkeeperimage, canvasSlot(16, -316, 300, 300, 0, [0, 1, 0, 1])));

// --- buttons
for (const [button, labelName] of [['carUpgradeButton', 'carUpgradeButtonText'], ['WeaponUpgradeButton', 'weaponUpgradeText']]) {
	await styleButton(BP, t.slotOf, button, 'large', labelName);
	log(`${button} slot`, await set(t.slotOf[button], { Padding: { left: 0, top: 0, right: 0, bottom: 12 }, Size: { value: 1, sizeRule: 'Automatic' }, HorizontalAlignment: 'HAlign_Fill', VerticalAlignment: 'VAlign_Top' }));
}
for (const [button, labelName] of [['CarUpgradeReturnButton', 'CarUpgradeReturnButtonText'], ['WeaponUpgradesReturnButton', 'WeaponUpgradesReturnButtonText'], ['repairAllButton', 'repairAllText']]) {
	await styleButton(BP, t.slotOf, button, 'large', labelName);
}
await styleButton(BP, t.slotOf, 'nextRideButton', 'primary', 'nextRideText', null, label(26, { spacing: 120, upper: true }));
const SMALL = [
	['upgradeButton', 'ScaleBox_10', 'CarModuleUpgradeButtonText'], ['upgradeButton_1', 'ScaleBox_9', 'CarModuleUpgradeButtonText_1'],
	['upgradeButton_2', 'ScaleBox_11', 'CarModuleUpgradeButtonText_2'], ['upgradeButton_3', 'ScaleBox_12', 'CarModuleUpgradeButtonText_3'],
	['upgradeButton_4', 'ScaleBox_13', 'CarModuleUpgradeButtonText_4'], ['upgradeButton_6', 'ScaleBox_14', 'CarPerformanceUpgradeButtonText'],
	['upgradeButton_7', 'ScaleBox_15', 'CarPerformanceUpgradeButtonText_1'], ['upgradeButton_5', null, 'upgradeButtonText_5'],
	['PistolDamageUpgradeButton', 'ScaleBox_18', 'PistolDamageUpgradeButtonText'], ['PistolMagazineUpgradeButton', 'ScaleBox_19', 'PistolMagazineUpgradeButtonText'],
	['RifleDamageUpgradeButton', 'ScaleBox_20', 'RifleDamageUpgradeButtonText'], ['RifleMagazineUpgradeButton', 'ScaleBox_21', 'RifleMagazineUpgradeButtonText'],
];
for (const [button, scaleBox, labelName] of SMALL) {
	await styleButton(BP, t.slotOf, button, 'small', labelName, scaleBox);
	log(`${button} slot`, await set(t.slotOf[button], { Padding: { left: 8, top: 0, right: 0, bottom: 0 }, Size: { value: 1, sizeRule: 'Automatic' }, HorizontalAlignment: 'HAlign_Right', VerticalAlignment: 'VAlign_Center' }));
}

// --- item texts and section headers
const ITEM = label(18, { color: '#E8DECB' });
for (const [scaleBox, text] of [['ScaleBox_80', 'CarUpgradeText'], ['ScaleBox', 'CarUpgradeText_1'], ['ScaleBox_1', 'CarUpgradeText_2'], ['ScaleBox_2', 'CarUpgradeText_3'],
	['ScaleBox_3', 'CarUpgradeText_4'], ['ScaleBox_4', 'CarUpgradeText_6'], ['ScaleBox_5', 'CarUpgradeText_7'], ['ScaleBox_0', 'PistolDamageUpgradeText'],
	['ScaleBox_6', 'PistolMagazineUpgradeText'], ['ScaleBox_7', 'RifleDamageUpgradeText'], ['ScaleBox_8', 'RifleMagazineUpgradeText']]) {
	log(scaleBox, await set(ref(BP, scaleBox), { Stretch: 'ScaleToFit', StretchDirection: 'DownOnly' }));
	log(`${scaleBox} slot`, await set(t.slotOf[scaleBox], { Padding: { left: 0, top: 0, right: 0, bottom: 0 }, Size: { value: 1, sizeRule: 'Fill' }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Center' }));
	log(text, await set(ref(BP, text), ITEM));
}
log('CarUpgradeText_5', await set(ref(BP, 'CarUpgradeText_5'), ITEM));
for (const header of ['TextPistolUpgrades', 'TextRifleUpgrades']) {
	log(header, await set(ref(BP, header), label(20, { upper: true, spacing: 80, color: '#A99F8F' })));
}

// --- upgrade rows become recessed cells
const ROWS = ['HorizontalBox_81', 'HorizontalBox', 'HorizontalBox_1', 'HorizontalBox_2', 'HorizontalBox_3', 'HorizontalBox_5', 'HorizontalBox_6',
	'HorizontalBoxPistolDamage', 'HorizontalBoxPistolMagazine', 'HorizontalBoxRifleDamage', 'HorizontalBoxRifleMagazine'];
const unwrapped = ROWS.filter((row) => !t.widgets.find((w) => w.widgetName === row).parent.refPath.includes('.Border'));
if (unwrapped.length) {
	log('wrap rows', await umg('WrapWidgets', { widgetBlueprint: BP, widgets: unwrapped.map((row) => ref(BP, row)), wrapperClass: '/Script/UMG.Border' }));
	t = await tree(BP);
}
for (const row of ROWS) {
	const border = t.widgets.find((w) => w.widgetName === row).parent;
	const borderName = border.refPath.split('.').pop();
	log(`${row} cell`, await set(border, { Background: brush('Common', 'T_UI_Cell', 476, 144), Padding: { left: 18, top: 10, right: 12, bottom: 10 } }));
	log(`${row} cell slot`, await set(t.slotOf[borderName], { Padding: { left: 0, top: 0, right: 0, bottom: 8 }, HorizontalAlignment: 'HAlign_Fill', VerticalAlignment: 'VAlign_Fill' }));
	log(`${row} slot`, await set(t.slotOf[row], { Padding: { left: 0, top: 0, right: 0, bottom: 0 }, HorizontalAlignment: 'HAlign_Fill', VerticalAlignment: 'VAlign_Fill' }));
}
await compileAndSave(BP, '/Game/Widgets/Shop/WBP_Shop');

// --- repair rows (created per module at runtime)
const RW = '/Game/Widgets/Shop/WBP_RepairWidget.WBP_RepairWidget';
let r = await tree(RW);
if (!r.widgets.find((w) => w.widgetName === 'VerticalBox_31').parent?.refPath?.includes('Border')) {
	log('wrap repair row', await umg('WrapWidgets', { widgetBlueprint: RW, widgets: [ref(RW, 'VerticalBox_31')], wrapperClass: '/Script/UMG.Border' }));
	r = await tree(RW);
}
const rowBorder = r.widgets.find((w) => w.widgetName === 'VerticalBox_31').parent;
if (rowBorder && rowBorder.refPath) {
	log('repair cell', await set(rowBorder, { Background: brush('Common', 'T_UI_Cell', 476, 144), Padding: { left: 18, top: 10, right: 14, bottom: 12 } }));
}
log('ItemName', await set(ref(RW, 'ItemName'), Object.assign(label(18, { color: '#E8DECB' }), { AutoWrapText: true })));
await styleButton(RW, r.slotOf, 'RepairButton', 'small', 'RepairButtonText', 'ScaleBox_0');
log('RepairButton slot', await set(r.slotOf.RepairButton, { Padding: { left: 0, top: 6, right: 0, bottom: 0 }, HorizontalAlignment: 'HAlign_Right', VerticalAlignment: 'VAlign_Center' }));
await compileAndSave(RW, '/Game/Widgets/Shop/WBP_RepairWidget');
