// Reads back what restyle_main_menu.mjs set, so a silently ignored property shows up. Exit 0 = all applied.
import { connect, call } from './mcp.mjs';

const BP = '/Game/Widgets/MainMenu/WBP_MainMenu.WBP_MainMenu';
const OBJ = 'editor_toolset.toolsets.object.ObjectTools';
const get = async (name, props) => {
	const out = await call('call_tool', { toolset_name: OBJ, tool_name: 'get_properties', arguments: { instance: { refPath: `${BP}:WidgetTree.${name}` }, properties: props } });
	return JSON.parse(JSON.parse(out).returnValue);
};
const path = (resource) => String(resource?.refPath ?? resource);

await connect();
const fails = [];
const host = (await get('host_button', ['WidgetStyle'])).WidgetStyle;
if (!path(host.normal.resourceObject).includes('T_UI_ButtonPrimary_Normal')) fails.push(`host_button normal brush ${path(host.normal.resourceObject)}`);
if (host.normal.drawAs !== 'Box') fails.push(`host_button drawAs ${host.normal.drawAs}`);
if (Math.abs(host.normalPadding.left - 54) > 0.01) fails.push(`host_button normalPadding ${JSON.stringify(host.normalPadding)}`);
const join = (await get('join_button', ['WidgetStyle'])).WidgetStyle;
if (!path(join.disabled.resourceObject).includes('T_UI_Button_Disabled')) fails.push('join_button disabled brush');
const label = await get('join_button_text', ['Font', 'TextTransformPolicy']);
if (label.Font.size !== 21 || label.Font.letterSpacing !== 110 || label.TextTransformPolicy !== 'ToUpper') {
	fails.push(`join label ${JSON.stringify({ size: label.Font.size, spacing: label.Font.letterSpacing, transform: label.TextTransformPolicy })}`);
}
if (!path((await get('Background', ['Brush'])).Brush.resourceObject).includes('T_UI_Menu_Background')) fails.push('background brush');
if (!path((await get('MenuPanel', ['Brush'])).Brush.resourceObject).includes('T_UI_Panel')) fails.push('panel brush');
if (!path((await get('GameTitle', ['Brush'])).Brush.resourceObject).includes('T_UI_Menu_Logo')) fails.push('logo brush');
console.log(fails.length ? `READBACK FAIL\n${fails.join('\n')}` : 'READBACK OK');
process.exit(fails.length ? 1 : 0);
