// Drives the restyled main menu in PIE through the Slate inspector: hover and press HOST, click it, and check the host
// choice screen appears (the button logic still works). Saves screenshots into <outDir>.
//   node pie_menu_check.mjs <outDir>
import { writeFileSync } from 'node:fs';
import { connect, call } from './mcp.mjs';

const outDir = process.argv[2];
await connect();
const ed = (tool, args) => call('call_tool', { toolset_name: 'EditorToolset.EditorAppToolset', tool_name: tool, arguments: args });
const sl = (tool, args) => call('call_tool', { toolset_name: 'SlateInspectorToolset.SlateInspectorToolset', tool_name: tool, arguments: args });
const pause = (ms) => new Promise((r) => setTimeout(r, ms));

let screenshotRef = '';
async function shot(name) {
	const out = await sl('Screenshot', { ref: screenshotRef });
	let data = null;
	try {
		const j = JSON.parse(out);
		data = j.returnValue?.data ?? j.data;
	} catch {
		const m = out.match(/"data"\s*:\s*"([A-Za-z0-9+/=]+)"/);
		data = m && m[1];
	}
	if (data) {
		writeFileSync(`${outDir}/${name}.png`, Buffer.from(data, 'base64'));
		console.log('shot', name);
	} else {
		console.log('shot failed', name, out.slice(0, 200));
	}
}

// find the ref of the first node whose line mentions `text`
async function findRef(root, text) {
	const raw = await sl('Snapshot', { ref: root, maxDepth: 200, bIncludeSourceLocations: false });
	let snap = raw;
	try {
		snap = JSON.parse(raw).returnValue ?? raw;
	} catch {
		// plain text
	}
	writeFileSync(`${outDir}/snapshot_${text.replace(/\W/g, '')}.txt`, snap);
	const line = snap.split('\n').find((l) => l.includes(text));
	const m = line && line.match(/ref=([\w:-]+)/);
	return { ref: m && m[1], line, snap };
}

if (!(await ed('IsPIERunning', {})).includes('true')) {
	await ed('StartPIE', { options: { bSimulate: false, playMode: 'PlayMode_InViewPort', warmupSeconds: 3 } });
}
await pause(2000);
const top = await sl('Snapshot', { ref: '', maxDepth: 2, bIncludeSourceLocations: false });
writeFileSync(`${outDir}/snapshot_top.txt`, top);
const windowRef = ((JSON.parse(top).returnValue ?? top).match(/ref=([\w:-]+)/) || [])[1];
console.log('window', windowRef);
screenshotRef = windowRef;
console.log('observe', (await sl('Observe', { ref: windowRef, maxDepth: 200 })).slice(0, 120));
const host = await findRef(windowRef, 'button "host"');
console.log('HOST line', host.line, 'ref', host.ref);
await shot('menu_normal');
if (host.ref) {
	console.log('hover', (await sl('Hover', { ref: host.ref })).slice(0, 120));
	await pause(400);
	await shot('menu_hover_host');
	console.log('click', (await sl('Click', { ref: host.ref, button: 'left', doubleClick: false, modifiers: { bShift: false, bCtrl: false, bAlt: false, bCmd: false } })).slice(0, 160));
	await pause(1500);
	await shot('menu_after_click_host');
	const local = await findRef(windowRef, 'local host');
	console.log('host choice screen shows LOCAL:', Boolean(local.line), local.line || '');
}
