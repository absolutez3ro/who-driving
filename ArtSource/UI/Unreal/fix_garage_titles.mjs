// WrapWidgets put both title images into one Overlay. Split them: [Upgrade overlay][money][Repair overlay].
import { connect, set, ref, log, tree, umg } from './ui_style.mjs';

await connect();
const BP = '/Game/Widgets/Shop/WBP_Shop.WBP_Shop';
let t = await tree(BP);
const parentName = (name) => t.widgets.find((w) => w.widgetName === name).parent.refPath.split('.').pop();
if (parentName('repairimage') === parentName('upgradeimage')) {
	if (!t.names.has('RepairTitleOverlay')) {
		log('add RepairTitleOverlay', await umg('AddWidget', { widgetBlueprint: BP, widgetClass: '/Script/UMG.Overlay', widgetDisplayName: 'RepairTitleOverlay', parentWidget: ref(BP, 'HorizontalBox_69'), childIndex: 2 }));
	}
	log('move repairimage', await umg('MoveWidget', { widgetBlueprint: BP, widget: ref(BP, 'repairimage'), newParent: ref(BP, 'RepairTitleOverlay'), childIndex: 0 }));
	log('move RepairTitle', await umg('MoveWidget', { widgetBlueprint: BP, widget: ref(BP, 'RepairTitle'), newParent: ref(BP, 'RepairTitleOverlay'), childIndex: 1 }));
	t = await tree(BP);
}
const upgradeOverlay = parentName('upgradeimage');
const repairOverlay = parentName('repairimage');
const moneyBorder = parentName('moneyText');
console.log('top bar:', upgradeOverlay, moneyBorder, repairOverlay);
for (const overlay of [upgradeOverlay, repairOverlay]) {
	log(`${overlay} slot`, await set(t.slotOf[overlay], { Size: { value: 0, sizeRule: 'Automatic' }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Fill', Padding: { left: 0, top: 0, right: 0, bottom: 0 } }));
}
for (const image of ['upgradeimage', 'repairimage']) {
	log(`${image} slot`, await set(t.slotOf[image], { HorizontalAlignment: 'HAlign_Fill', VerticalAlignment: 'VAlign_Fill', Padding: { left: 0, top: 0, right: 0, bottom: 0 } }));
}
for (const title of ['UpgradeTitle', 'RepairTitle']) {
	log(`${title} slot`, await set(t.slotOf[title], { Padding: { left: 40, top: 0, right: 0, bottom: 4 }, HorizontalAlignment: 'HAlign_Left', VerticalAlignment: 'VAlign_Center' }));
}
log('money slot', await set(t.slotOf[moneyBorder], { Size: { value: 1, sizeRule: 'Fill' }, HorizontalAlignment: 'HAlign_Center', VerticalAlignment: 'VAlign_Center', Padding: { left: 0, top: 0, right: 0, bottom: 0 } }));
log('compile', await umg('CompileWidgetBlueprint', { widgetBlueprint: BP }));
const { tool } = await import('./ui_style.mjs');
log('save', await tool('editor_toolset.toolsets.asset.AssetTools', 'save_assets', { asset_paths: ['/Game/Widgets/Shop/WBP_Shop'] }));
