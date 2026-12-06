// Raw JSON-RPC client for the editor MCP server on the worktree editor (port 8002).
// Usage: node mcp.mjs tools | node mcp.mjs call <tool> '<json args>'
const URL_MCP = process.env.MCP_URL || 'http://127.0.0.1:8002/mcp';
let session = null;
let nextId = 1;

async function rpc(method, params) {
	const headers = { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream' };
	if (session) {
		headers['Mcp-Session-Id'] = session;
	}
	const res = await fetch(URL_MCP, { method: 'POST', headers, body: JSON.stringify({ jsonrpc: '2.0', id: nextId++, method, params }) });
	session = res.headers.get('mcp-session-id') || session;
	const text = await res.text();
	const json = text.startsWith('{') ? JSON.parse(text) : JSON.parse(text.split('\n').filter((l) => l.startsWith('data:')).pop().slice(5));
	if (json.error) {
		throw new Error(JSON.stringify(json.error));
	}
	return json.result;
}

export async function connect() {
	await rpc('initialize', { protocolVersion: '2025-03-26', capabilities: {}, clientInfo: { name: 'ui-art-client', version: '1' } });
	await fetch(URL_MCP, { method: 'POST', headers: { 'Content-Type': 'application/json', 'Mcp-Session-Id': session || '' }, body: JSON.stringify({ jsonrpc: '2.0', method: 'notifications/initialized' }) }).catch(() => {});
}

export async function call(name, args = {}) {
	const result = await rpc('tools/call', { name, arguments: args });
	return (result.content || []).map((c) => c.text ?? JSON.stringify(c)).join('\n');
}

export async function tools() {
	return (await rpc('tools/list', {})).tools;
}

if (import.meta.url === `file:///${process.argv[1].replace(/\\/g, '/')}` || process.argv[1].endsWith('mcp.mjs')) {
	await connect();
	const [cmd, name, json] = process.argv.slice(2);
	if (cmd === 'tools') {
		for (const t of await tools()) {
			console.log(`${t.name}: ${JSON.stringify(t.inputSchema?.properties || {})}`);
		}
	} else if (cmd === 'call') {
		console.log(await call(name, json ? JSON.parse(json) : {}));
	}
}
