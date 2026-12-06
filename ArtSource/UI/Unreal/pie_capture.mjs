// Starts PIE on the worktree editor's current level, waits, captures the editor window to a PNG, stops PIE.
//   node pie_capture.mjs <out.png> [waitSeconds] [--keep]
import { writeFileSync } from 'node:fs';
import { connect } from './mcp.mjs';

const URL_MCP = process.env.MCP_URL || 'http://127.0.0.1:8002/mcp';
const [out, wait = '8'] = process.argv.slice(2);
const keep = process.argv.includes('--keep');
let session = null;
let id = 100;

async function raw(name, args) {
	const headers = { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream' };
	if (session) {
		headers['Mcp-Session-Id'] = session;
	}
	const res = await fetch(URL_MCP, { method: 'POST', headers, body: JSON.stringify({ jsonrpc: '2.0', id: id++, method: 'tools/call', params: { name: 'call_tool', arguments: { toolset_name: 'EditorToolset.EditorAppToolset', tool_name: name, arguments: args } } }) });
	session = res.headers.get('mcp-session-id') || session;
	const text = await res.text();
	return text.startsWith('{') ? JSON.parse(text) : JSON.parse(text.split('\n').filter((l) => l.startsWith('data:')).pop().slice(5));
}

async function init() {
	const res = await fetch(URL_MCP, { method: 'POST', headers: { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream' }, body: JSON.stringify({ jsonrpc: '2.0', id: id++, method: 'initialize', params: { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'pie-capture', version: '1' } } }) });
	session = res.headers.get('mcp-session-id');
	await res.text();
}

await init();
void connect;
const running = await raw('IsPIERunning', {});
if (!JSON.stringify(running).includes('true')) {
	console.log('StartPIE', JSON.stringify(await raw('StartPIE', { options: { bSimulate: false, playMode: 'PlayMode_InViewPort', warmupSeconds: 2 } })).slice(0, 200));
}
await new Promise((r) => setTimeout(r, Number(wait) * 1000));
const shot = await raw('CaptureEditorImage', {});
const content = shot.result?.content || [];
let data = content.find((c) => c.type === 'image')?.data;
if (!data && content[0]?.text) {
	data = JSON.parse(content[0].text).returnValue?.data;
}
if (data) {
	writeFileSync(out, Buffer.from(data, 'base64'));
	console.log('saved', out);
} else {
	console.log('no image', JSON.stringify(shot).slice(0, 400));
}
if (!keep) {
	console.log('StopPIE', JSON.stringify(await raw('StopPIE', {})).slice(0, 120));
}
