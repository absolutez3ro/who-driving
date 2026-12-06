// Prints chosen properties of widgets (and optionally their slots): node probe_props.mjs <bp> <widget>:<Prop,Prop>[:slot] ...
import { connect, call } from './mcp.mjs';

await connect();
const [bp, ...specs] = process.argv.slice(2);
const tool = async (toolset, name, args) => {
	const out = await call('call_tool', { toolset_name: toolset, tool_name: name, arguments: args });
	try {
		return JSON.parse(out);
	} catch {
		return out;
	}
};
const widgets = (await tool('UMGToolSet.UMGToolSet', 'GetWidgets', { widgetBlueprint: bp })).returnValue.widgets;
const slotOf = Object.fromEntries(widgets.map((w) => [w.widgetName, w.slot]));
for (const spec of specs) {
	const [name, props, onSlot] = spec.split(':');
	const instance = onSlot ? slotOf[name] : { refPath: `${bp}:WidgetTree.${name}` };
	const r = await tool('editor_toolset.toolsets.object.ObjectTools', 'get_properties', { instance, properties: props.split(',') });
	const value = typeof r === 'string' ? r : r.returnValue;
	console.log(`${name}${onSlot ? ' (slot)' : ''}: ${String(value).slice(0, 700)}`);
}
