// Dumps the widget tree (name : class [var]) of the given widget blueprints.
import { writeFileSync } from 'node:fs';
import { connect, call } from './mcp.mjs';
await connect();
const out = [];
for (const bp of process.argv.slice(3)) {
	const raw = await call('call_tool', { toolset_name: 'UMGToolSet.UMGToolSet', tool_name: 'GetWidgets', arguments: { widgetBlueprint: bp } });
	const widgets = JSON.parse(raw).returnValue.widgets;
	const byRef = Object.fromEntries(widgets.map((w) => [w.widget.refPath, w]));
	const depth = (w) => { let d = 0; let p = w.parent; while (p && p.refPath && byRef[p.refPath]) { d++; p = byRef[p.refPath].parent; } return d; };
	out.push(`=== ${bp}`);
	for (const w of widgets) out.push(`${'  '.repeat(depth(w))}${w.widgetName} : ${String(w.widgetClassPath?.refPath ?? w.widgetClassPath).split('.').pop()}${w.bIsVariable ? ' [var]' : ''}`);
}
writeFileSync(process.argv[2], out.join('\n'));
console.log('lines', out.length);
