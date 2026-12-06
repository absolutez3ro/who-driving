// Reads back key properties set by restyle_garage.mjs / restyle_hud.mjs. Exit 0 = all applied.
import { connect, call } from './mcp.mjs';

await connect();
const get = async (bp, name, props) => {
	const out = await call('call_tool', { toolset_name: 'editor_toolset.toolsets.object.ObjectTools', tool_name: 'get_properties', arguments: { instance: { refPath: `${bp}:WidgetTree.${name}` }, properties: props } });
	return JSON.parse(JSON.parse(out).returnValue);
};
const path = (r) => String(r?.refPath ?? r);
const SHOP = '/Game/Widgets/Shop/WBP_Shop.WBP_Shop';
const REPAIR = '/Game/Widgets/Shop/WBP_RepairWidget.WBP_RepairWidget';
const BASE = '/Game/Widgets/BaseWidget.BaseWidget';
const checks = [
	[SHOP, 'nextRideButton', 'WidgetStyle', (v) => path(v.normal.resourceObject).includes('T_UI_ButtonPrimary_Normal')],
	[SHOP, 'upgradeButton_3', 'WidgetStyle', (v) => path(v.disabled.resourceObject).includes('T_UI_ButtonSmall_Disabled')],
	[SHOP, 'carUpgradeButton', 'WidgetStyle', (v) => path(v.hovered.resourceObject).includes('T_UI_Button_Hovered')],
	[SHOP, 'upgradeimage', 'Brush', (v) => path(v.resourceObject).includes('T_UI_PlateTitle_Red')],
	[SHOP, 'repairimage', 'Brush', (v) => path(v.resourceObject).includes('T_UI_PlateTitle_Teal')],
	[SHOP, 'shopkeeperimage', 'Brush', (v) => path(v.resourceObject).includes('T_UI_Garage_Shopkeeper')],
	[SHOP, 'UpgradePanel', 'Brush', (v) => path(v.resourceObject).includes('T_UI_Panel')],
	[REPAIR, 'RepairButton', 'WidgetStyle', (v) => path(v.normal.resourceObject).includes('T_UI_ButtonSmall_Normal')],
	[BASE, 'TimerPlate', 'Brush', (v) => path(v.resourceObject).includes('T_UI_PlateHUD')],
	[BASE, 'Image_0', 'Brush', (v) => path(v.resourceObject).includes('T_UI_Icon_Ammo')],
	['/Game/Widgets/WBP_HealthBar.WBP_HealthBar', 'ProgressBar_0', 'WidgetStyle', (v) => path(v.backgroundImage.resourceObject).includes('T_UI_SliderTrack')],
	['/Game/Widgets/WBP_RepairQTE.WBP_RepairQTE', 'Circle', 'Brush', (v) => path(v.resourceObject).includes('T_UI_SkillCheck_Ring')],
	['/Game/Widgets/WBP_RepairQTE.WBP_RepairQTE', 'Slider', 'Brush', (v) => path(v.resourceObject).includes('T_UI_SkillCheck_Pointer')],
	['/Game/Widgets/WBP_RaceTimer.WBP_RaceTimer', 'TimerText', 'Font', (v) => v.bForceMonospaced === true && v.size === 30],
];
const fails = [];
for (const [bp, name, prop, ok] of checks) {
	const value = (await get(bp, name, [prop]))[prop];
	if (!ok(value)) fails.push(`${name}.${prop}`);
}
console.log(fails.length ? `READBACK FAIL ${fails.join(', ')}` : `READBACK OK ${checks.length}`);
process.exit(fails.length ? 1 : 0);
