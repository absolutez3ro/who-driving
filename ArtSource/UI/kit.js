// SVG builders for the UI kit. Pure string functions: they run in the browser (render.html) and in Node.
import { LIGHT, SHADOW, BEVEL, SURFACE_SCALE, MOTTLE, GRIME, DUST, WEAR, CHIP, RUST, LAMP, PAD, PAINT, CUT } from './style.js';

const NS = 'http://www.w3.org/2000/svg';
let uid = 0;
const nextId = (prefix) => `${prefix}${uid++}`;

export function rng(seed) {
	let state = (seed >>> 0) || 1;
	return () => (state = (state * 1664525 + 1013904223) >>> 0) / 4294967296;
}

// Plate outline with the top-left and bottom-right corners cut at 45°.
export const cutPath = (w, h, c, x = 0, y = 0) => `M${x + c},${y} H${x + w} V${y + h - c} L${x + w - c},${y + h} H${x} V${y + c} Z`;

// Whole document: plate origin at (0,0), shadow field of `pad` on every side.
export function svgDocument(w, h, pad, defs, body) {
	const W = w + 2 * pad;
	const H = h + 2 * pad;
	return `<svg xmlns="${NS}" width="${W}" height="${H}" viewBox="${-pad} ${-pad} ${W} ${H}"><defs>${defs}</defs>${body}</svg>`;
}

/* ---------- filters ---------- */

// Lit metal: chamfer from the shape alpha, warm specular from the upper left, low-frequency tone inside.
export function metalFilter(id, o = {}) {
	const bevel = o.bevel ?? BEVEL.large;
	const scale = o.surfaceScale ?? SURFACE_SCALE.large;
	const spec = o.spec ?? 0.45;
	const mottle = o.mottle ?? MOTTLE.amount;
	const azimuth = o.azimuth ?? LIGHT.azimuth;
	const flat = 1 / Math.sin(LIGHT.diffuseElevation * Math.PI / 180);
	return `<filter id="${id}" x="-3%" y="-3%" width="106%" height="106%" color-interpolation-filters="sRGB">
		<feMorphology in="SourceAlpha" operator="erode" radius="${bevel}" result="er"/>
		<feGaussianBlur in="er" stdDeviation="${bevel * 0.6}" result="h"/>
		<feDiffuseLighting in="h" surfaceScale="${scale}" diffuseConstant="1" lighting-color="#fff" result="d"><feDistantLight azimuth="${azimuth}" elevation="${LIGHT.diffuseElevation}"/></feDiffuseLighting>
		<feComposite in="SourceGraphic" in2="d" operator="arithmetic" k1="${flat.toFixed(3)}" result="lit"/>
		<feSpecularLighting in="h" surfaceScale="${scale}" specularConstant="1" specularExponent="${LIGHT.specularExponent}" lighting-color="${LIGHT.specularColor}" result="s"><feDistantLight azimuth="${azimuth}" elevation="${LIGHT.specularElevation}"/></feSpecularLighting>
		<feComposite in="s" in2="SourceAlpha" operator="in" result="s2"/>
		<feComposite in="lit" in2="s2" operator="arithmetic" k2="1" k3="${spec}" result="l2"/>
		<feTurbulence type="fractalNoise" baseFrequency="${MOTTLE.frequency}" numOctaves="2" seed="${o.seed ?? 3}" result="n"/>
		<feColorMatrix in="n" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1" result="ng"/>
		<feComposite in="l2" in2="ng" operator="arithmetic" k1="${mottle}" k2="${1 - mottle / 2}" result="m"/>
		<feComposite in="m" in2="SourceAlpha" operator="in"/>
	</filter>`;
}

// Recess: dark inner shadow on the top-left lip, faint warm light on the bottom-right lip.
export function recessFilter(id, depth = 3, blur = 3, opacity = 0.7) {
	return `<filter id="${id}" x="-2%" y="-2%" width="104%" height="104%" color-interpolation-filters="sRGB">
		<feComponentTransfer in="SourceAlpha" result="inv"><feFuncA type="table" tableValues="1 0"/></feComponentTransfer>
		<feOffset in="inv" dx="${depth}" dy="${depth}" result="o1"/><feGaussianBlur in="o1" stdDeviation="${blur}" result="b1"/>
		<feFlood flood-color="${SHADOW.color}" flood-opacity="${opacity}"/><feComposite in2="b1" operator="in" result="sh"/>
		<feComposite in="sh" in2="SourceAlpha" operator="in" result="shIn"/>
		<feOffset in="inv" dx="${-depth * 0.6}" dy="${-depth * 0.6}" result="o2"/><feGaussianBlur in="o2" stdDeviation="${blur * 0.5}" result="b2"/>
		<feFlood flood-color="${LIGHT.specularColor}" flood-opacity=".10"/><feComposite in2="b2" operator="in" result="li"/>
		<feComposite in="li" in2="SourceAlpha" operator="in" result="liIn"/>
		<feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="shIn"/><feMergeNode in="liIn"/></feMerge>
	</filter>`;
}

export function shadowFilter(id, s = SHADOW) {
	return `<filter id="${id}" x="-30%" y="-30%" width="160%" height="180%"><feDropShadow dx="${s.dx}" dy="${s.dy}" stdDeviation="${s.blur}" flood-color="${s.color}" flood-opacity="${s.opacity}"/></filter>`;
}

/* ---------- details ---------- */

export function sharedGradients(id) {
	const [b0, b1, b2] = LAMP.bezel;
	const [o0, o1, o2] = LAMP.glassOff;
	const [n0, n1, n2, n3] = LAMP.glassOn;
	return `
		<radialGradient id="${id}rv" cx=".38" cy=".32" r=".75"><stop offset="0" stop-color="${b0}"/><stop offset=".45" stop-color="${b1}"/><stop offset="1" stop-color="${b2}"/></radialGradient>
		<radialGradient id="${id}lo" cx=".42" cy=".38" r=".7"><stop offset="0" stop-color="${o0}"/><stop offset=".6" stop-color="${o1}"/><stop offset="1" stop-color="${o2}"/></radialGradient>
		<radialGradient id="${id}ln" cx=".45" cy=".42" r=".65"><stop offset="0" stop-color="${n0}"/><stop offset=".35" stop-color="${n1}"/><stop offset=".8" stop-color="${n2}"/><stop offset="1" stop-color="${n3}"/></radialGradient>
		<radialGradient id="${id}lg"><stop offset="0" stop-color="${LAMP.glow}" stop-opacity=".55"/><stop offset="1" stop-color="${LAMP.glow}" stop-opacity="0"/></radialGradient>`;
}

function blob(cx, cy, rx, ry, random, k = 26) {
	const phase = [random() * 6.28, random() * 6.28, random() * 6.28];
	const points = [];
	for (let j = 0; j < k; j++) {
		const a = j / k * Math.PI * 2;
		const m = 1 + 0.17 * Math.sin(2 * a + phase[0]) + 0.1 * Math.sin(3 * a + phase[1]) + 0.06 * Math.sin(5 * a + phase[2]);
		points.push([cx + Math.cos(a) * rx * m, cy + Math.sin(a) * ry * m]);
	}
	return 'M' + points.map((p) => `${p[0].toFixed(1)},${p[1].toFixed(1)}`).join(' L') + ' Z';
}

// One chip: dark paint lip, primer ring, bare steel core.
function chip(x, y, radius, random) {
	const outer = blob(x, y, radius * 1.25, radius * 0.8, random);
	const core = blob(x + radius * 0.1, y, radius * 0.6, radius * 0.38, random, 20);
	return `<path d="${outer}" fill="${CHIP.lip}" opacity=".55"/>
		<path d="${outer}" fill="${CHIP.primer}" transform="translate(1.1 1.1)"/>
		<path d="${core}" fill="${CHIP.steel}" transform="translate(1.1 1.1)"/>`;
}

// Chips sit where the plate gets hit: the two cut corners first, then the edges next to them.
export function chips(seed, w, h, c, count) {
	const random = rng(seed * 97 + 13);
	const base = Math.max(6, Math.min(16, Math.min(w, h) * 0.17));
	const spots = [[c * 0.5, c * 0.5], [w - c * 0.5, h - c * 0.5], [w * 0.8, 0], [w * 0.16, h]];
	let out = '';
	for (let i = 0; i < Math.min(count, spots.length); i++) {
		out += chip(spots[i][0] + (random() - 0.5) * base, spots[i][1], base * (0.8 + random() * 0.45), random);
	}
	return out;
}

// Worn edge: a 1–3 px strip of bare metal along the lit top-left cut and the start of the top edge.
export function edgeWear(seed, w, h, c) {
	const random = rng(seed * 41 + 3);
	const path = [[0, c + h * 0.35], [0, c], [c, 0], [c + w * 0.28, 0]];
	const outer = [];
	const inner = [];
	const steps = 26;
	for (let i = 0; i <= steps; i++) {
		const t = i / steps * 3;
		const k = Math.min(2, Math.floor(t));
		const f = t - k;
		const [x0, y0] = path[k];
		const [x1, y1] = path[k + 1];
		const x = x0 + (x1 - x0) * f;
		const y = y0 + (y1 - y0) * f;
		const width = Math.max(0, 1.2 + 1.6 * Math.sin(i * 0.9 + random() * 2) * (1 - Math.abs(i / steps - 0.5)));
		outer.push(`${x.toFixed(1)},${y.toFixed(1)}`);
		inner.push(`${(x + width * 0.75).toFixed(1)},${(y + width * 0.75).toFixed(1)}`);
	}
	return `<path d="M${outer.join(' L')} L${inner.reverse().join(' L')} Z" fill="${WEAR.color}"/>`;
}

// Rust rising from the bottom edge near the left corner: crisp outline, soft inside.
export function rust(id, seed, w, h) {
	const random = rng(seed * 53 + 5);
	const x0 = w * (0.04 + random() * 0.05);
	const x1 = x0 + Math.min(w * 0.28, h * 2.4);
	const top = h * (0.32 + random() * 0.12);
	let d = `M${x0},${h} `;
	for (let i = 0; i <= 12; i++) {
		const t = i / 12;
		const x = x0 + (x1 - x0) * t;
		const y = h - top * Math.sin(Math.PI * t) * (0.75 + 0.25 * Math.sin(t * 9 + random() * 2));
		d += `L${x.toFixed(1)},${y.toFixed(1)} `;
	}
	d += `L${x1},${h} Z`;
	return `<radialGradient id="${id}u" gradientUnits="userSpaceOnUse" cx="${(x0 + x1) / 2}" cy="${h}" r="${(x1 - x0) * 0.6}">
			<stop offset="0" stop-color="${RUST.core}"/><stop offset=".55" stop-color="${RUST.tone}"/><stop offset="1" stop-color="${RUST.halo}"/></radialGradient>
		<path d="${d}" fill="url(#${id}u)" opacity="${RUST.opacity}"/>`;
}

export function rivet(id, x, y, r) {
	return `<circle cx="${x + 0.6}" cy="${y + 1.2}" r="${r + 0.7}" fill="${SHADOW.color}" opacity=".55"/>
		<circle cx="${x}" cy="${y}" r="${r}" fill="url(#${id}rv)"/>`;
}

export function screw(id, x, y, r, angle) {
	return rivet(id, x, y, r)
		+ `<line x1="${x - r * 0.72}" y1="${y}" x2="${x + r * 0.72}" y2="${y}" stroke="#1A1B1C" stroke-width="${r * 0.32}" transform="rotate(${angle} ${x} ${y})"/>`
		+ `<line x1="${x - r * 0.72}" y1="${y + r * 0.2}" x2="${x + r * 0.72}" y2="${y + r * 0.2}" stroke="#FFF" stroke-opacity=".18" stroke-width="${r * 0.14}" transform="rotate(${angle} ${x} ${y})"/>`;
}

// Indicator lamp. `clip` keeps the glow on the plate it shines on.
export function lamp(id, x, y, r, state, clip) {
	let out = `<circle cx="${x}" cy="${y}" r="${r + 2.6}" fill="url(#${id}rv)"/><circle cx="${x}" cy="${y}" r="${r + 0.6}" fill="#0C0A09"/>`;
	const lit = state === 'on' || state === 'bright';
	if (lit) {
		const strength = state === 'bright' ? 1 : 0.75;
		out += `<g clip-path="url(#${clip})"><circle cx="${x}" cy="${y}" r="${r * LAMP.glowRadius}" fill="url(#${id}lg)" opacity="${strength}" style="mix-blend-mode:screen"/></g>`;
		out += `<circle cx="${x}" cy="${y}" r="${r}" fill="url(#${id}ln)"/>`;
	} else {
		out += `<circle cx="${x}" cy="${y}" r="${r}" fill="url(#${id}lo)"/>`;
	}
	out += `<ellipse cx="${x - r * 0.35}" cy="${y - r * 0.4}" rx="${r * 0.38}" ry="${r * 0.26}" fill="#FFF" opacity="${lit ? 0.6 : 0.28}"/>`;
	if (state === 'dead') {
		out += `<path d="M${x - r * 0.7},${y - r * 0.1} L${x - r * 0.1},${y + r * 0.15} L${x + r * 0.2},${y - r * 0.5} M${x - r * 0.1},${y + r * 0.15} L${x + r * 0.3},${y + r * 0.7}" stroke="#C9C1B2" stroke-width=".8" fill="none" opacity=".6"/>`;
	}
	return out;
}

/* ---------- elements ---------- */

// Painted steel plate. o: {w, h, cut, paint: [top, bottom], seed, chips, wear, rust, dust, grime,
// metal: {...metalFilter options}, shadow: SHADOW-like | false, opacity, lamp: {x, y, r, state}, screws, screwR, rivets, rivetR, pad}
export function plate(o) {
	const id = nextId('p');
	const { w, h } = o;
	const c = o.cut ?? 8;
	const pad = o.pad ?? PAD;
	const seed = o.seed ?? 1;
	const outline = cutPath(w, h, c);
	const [top, bottom] = o.paint;
	let defs = sharedGradients(id)
		+ `<clipPath id="${id}c"><path d="${outline}"/></clipPath>`
		+ `<linearGradient id="${id}g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${top}"/><stop offset="1" stop-color="${bottom}"/></linearGradient>`
		+ `<linearGradient id="${id}gr" x1="0" y1="0" x2="0" y2="1"><stop offset=".5" stop-color="${GRIME.color}" stop-opacity="0"/><stop offset="1" stop-color="${GRIME.color}" stop-opacity="${o.grime ?? GRIME.opacity}"/></linearGradient>`
		+ `<linearGradient id="${id}du" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${DUST.color}" stop-opacity="${o.dust ?? DUST.opacity}"/><stop offset=".22" stop-color="${DUST.color}" stop-opacity="0"/></linearGradient>`
		+ metalFilter(`${id}m`, Object.assign({ seed: (seed % 50) + 1 }, o.metal || {}));
	if (o.shadow !== false) {
		defs += shadowFilter(`${id}s`, o.shadow || SHADOW);
	}
	let layer = `<path d="${outline}" fill="url(#${id}g)"${o.opacity ? ` fill-opacity="${o.opacity}"` : ''}/><g clip-path="url(#${id}c)">`;
	if (!o.opacity) {
		layer += `<rect width="${w}" height="${h}" fill="url(#${id}gr)"/><rect width="${w}" height="${h}" fill="url(#${id}du)"/>`;
		if (o.rust) {
			layer += rust(id, seed, w, h);
		}
		if (o.wear !== false) {
			layer += edgeWear(seed, w, h, c);
		}
		if (o.chips) {
			layer += chips(seed, w, h, c, o.chips);
		}
	}
	layer += '</g>';
	let body = `<g filter="url(#${id}m)">${layer}</g>`;
	if (o.shadow !== false) {
		body = `<g filter="url(#${id}s)">${body}</g>`;
	}
	if (o.lamp) {
		body += lamp(id, o.lamp.x, o.lamp.y, o.lamp.r, o.lamp.state, `${id}c`);
	}
	(o.screws || []).forEach(([x, y], i) => {
		body += screw(id, x, y, o.screwR ?? 4.6, (seed * 37 + i * 71) % 180);
	});
	(o.rivets || []).forEach(([x, y]) => {
		body += rivet(id, x, y, o.rivetR ?? 2.6);
	});
	if (o.extra) {
		body += `<g clip-path="url(#${id}c)">${o.extra}</g>`;
	}
	return svgDocument(w, h, pad, defs, body);
}

/* ---------- icons ---------- */

function gearPath(cx, cy, teeth, outerR, innerR, hole) {
	let d = '';
	for (let i = 0; i < teeth; i++) {
		const a0 = i / teeth * Math.PI * 2;
		const a2 = a0 + Math.PI / teeth;
		const points = [[innerR, a0], [outerR, a0 + Math.PI / teeth * 0.14], [outerR, a0 + Math.PI / teeth * 0.62], [innerR, a2], [innerR, a2 + Math.PI / teeth * 0.45]];
		points.forEach(([r, a], j) => {
			d += `${i === 0 && j === 0 ? 'M' : 'L'}${(cx + Math.cos(a) * r).toFixed(2)},${(cy + Math.sin(a) * r).toFixed(2)} `;
		});
	}
	return `${d}Z M${cx + hole},${cy} A${hole},${hole} 0 1,0 ${cx - hole},${cy} A${hole},${hole} 0 1,0 ${cx + hole},${cy} Z`;
}
const circle = (cx, cy, r, sweep = 1) => `M${cx + r},${cy} A${r},${r} 0 1,${sweep} ${cx - r},${cy} A${r},${r} 0 1,${sweep} ${cx + r},${cy} Z`;
function burst(cx, cy, spikes, outerR, innerR) {
	const points = [];
	for (let i = 0; i < spikes * 2; i++) {
		const r = i % 2 ? innerR : outerR;
		const a = i / (spikes * 2) * Math.PI * 2 - Math.PI / 2;
		points.push(`${(cx + Math.cos(a) * r).toFixed(2)},${(cy + Math.sin(a) * r).toFixed(2)}`);
	}
	return `M${points.join(' L')} Z`;
}

// 24-unit grid, filled silhouettes. Exported white: UMG Brush Tint gives bone, repair yellow or disabled grey.
export const ICONS = {
	Ammo: `<path d="M8.3,8.6 C8.3,4.9 10,2.6 12,1.4 C14,2.6 15.7,4.9 15.7,8.6 Z"/><path d="M7.6,10 H16.4 V18.6 H7.6 Z"/><path d="M6.4,20 H17.6 V22.6 H6.4 Z"/>`,
	Parts: `<path fill-rule="evenodd" d="${gearPath(12, 12, 8, 11.2, 8.4, 3.6)}"/>`,
	Engine: `<path d="M8,4 H15 V6 H12.6 V7.4 H16.2 L18.4,9.6 H20 V8 H22.5 V17 H20 V15.4 H18.4 L16.2,19.5 H8.6 L6.2,16.6 H4.2 V13.6 H1.5 V10 H4.2 V7.4 H10.4 V6 H8 Z"/>`,
	Door: `<path fill-rule="evenodd" d="M3.5,8 L10,2.5 H20.5 V21.5 H3.5 Z M7.6,8.6 L11,5.6 H17.6 V11 H7.6 Z M13.6,13.4 H17.6 V15 H13.6 Z"/>`,
	Wheel: `<path fill-rule="evenodd" d="${circle(12, 12, 10.5)} ${circle(12, 12, 6.5, 0)}"/><path d="${circle(12, 12, 3.4)}"/>`,
	SteeringWheel: `<path fill-rule="evenodd" d="${circle(12, 12, 10.6)} ${circle(12, 12, 7.8, 0)}"/><path d="${circle(12, 12, 3.2)}"/><path d="M4,10.9 H9.4 V13.1 H4 Z M14.6,10.9 H20 V13.1 H14.6 Z M10.9,14.6 H13.1 V20 H10.9 Z"/>`,
	Electrics: `<path d="M13.6,1.5 L5,13.2 H10.8 L8.8,22.5 L19,9.6 H13.2 L15.6,1.5 Z"/>`,
	MaxSpeed: `<path fill-rule="evenodd" d="M12,5 A10,10 0 0,1 22,15 V18 H2 V15 A10,10 0 0,1 12,5 Z M12,8.2 A6.8,6.8 0 0,0 5.2,15 H18.8 A6.8,6.8 0 0,0 12,8.2 Z"/><path d="M11.2,14 L19.6,13.2 L19.6,14.8 L11.2,16 Z"/><path d="${circle(12, 15, 1.9)}"/>`,
	Acceleration: `<path d="M2.5,4 L9.5,12 L2.5,20 H7.2 L14.2,12 L7.2,4 Z"/><path d="M10.5,4 L17.5,12 L10.5,20 H15.2 L22.2,12 L15.2,4 Z"/>`,
	Pistol: `<path fill-rule="evenodd" d="M2.5,5.5 H21.5 V10.5 H18 L19.8,20.5 H14.4 L13.2,14.6 H11.6 C11.2,16.4 9.2,16.6 8.6,14.8 V10.5 H2.5 Z M10.2,10.5 V13.6 C10.4,14.2 11.2,14.2 11.6,13.6 L12.2,10.5 Z"/>`,
	Rifle: `<path d="M1,9.2 H9 V11 H1 Z"/><path d="M8.6,7.6 H16.8 L23,8.8 V13.6 L19.6,13.6 L18.4,12.2 H16.4 V14.4 H8.6 Z"/><path d="M10.4,14 H13.6 L14.6,19.6 H11.6 Z"/><path d="M14.8,14 H16.4 L17.2,17.6 H15.4 Z"/>`,
	Damage: `<path d="${burst(12, 12, 8, 11.2, 4.8)}"/>`,
	Magazine: `<path d="M8.2,6.6 H15.2 L17.4,21.8 H10.4 Z"/><path d="M9,1.8 C9.6,2.6 9.9,3.6 10,5.4 H8.2 C8.2,3.6 8.5,2.6 9,1.8 Z"/><path d="M12.2,1.8 C12.8,2.6 13.1,3.6 13.2,5.4 H11.4 C11.4,3.6 11.7,2.6 12.2,1.8 Z"/>`,
	Time: `<path fill-rule="evenodd" d="${circle(12, 13.4, 8.6)} ${circle(12, 13.4, 5.6, 0)}"/><path d="M10,1.4 H14 V4 H10 Z"/><path d="M11.1,9 H12.9 V13.8 H11.1 Z"/>`,
	Kills: `<path fill-rule="evenodd" d="M11.2,1.5 H12.8 V5 H17.5 C19,5 20,6 20,7.5 V17 L17,20.5 H7 L4,17 V7.5 C4,6 5,5 6.5,5 H11.2 Z M7,9.5 H10.6 V12.8 H7 Z M13.4,9.5 H17 V12.8 H13.4 Z M8.4,15.4 H15.6 V16.8 H8.4 Z M14.2,5 L12.4,9.2 L14.4,12.6 L12.6,20.5 H11.4 L13.2,12.6 L11.2,9.2 L13,5 Z"/>`,
	ArrowLeft: `<path d="M15.6,3 L19.2,6.4 L13.4,12 L19.2,17.6 L15.6,21 L6.4,12 Z"/>`,
	ArrowRight: `<path d="M8.4,3 L4.8,6.4 L10.6,12 L4.8,17.6 L8.4,21 L17.6,12 Z"/>`,
};

// Icon document: white silhouette over a dark 1 px lip (offset in icon units).
export function iconDocument(name, size) {
	const shape = ICONS[name];
	if (!shape) {
		throw new Error(`unknown icon ${name}`);
	}
	return `<svg xmlns="${NS}" width="${size}" height="${size}" viewBox="0 0 24 24"><g transform="translate(.35 .45)" fill="#050403" opacity=".7">${shape}</g><g fill="#FFFFFF">${shape}</g></svg>`;
}

/* ---------- speedometer layers (one canvas, stacked in an Overlay) ---------- */

const polar = (cx, cy, deg, r) => [cx + Math.sin(deg * Math.PI / 180) * r, cy - Math.cos(deg * Math.PI / 180) * r];
function arcPath(cx, cy, a0, a1, r) {
	const [x0, y0] = polar(cx, cy, a0, r);
	const [x1, y1] = polar(cx, cy, a1, r);
	return `M${x0.toFixed(2)},${y0.toFixed(2)} A${r},${r} 0 ${a1 - a0 > 180 ? 1 : 0},1 ${x1.toFixed(2)},${y1.toFixed(2)}`;
}
const ringPath = (cx, cy, r1, r2) => `${circle(cx, cy, r2)} ${circle(cx, cy, r1, 0)}`;

// Symmetric soft shadow for parts that rotate at runtime: a directional one would turn with them.
const ROTATING_SHADOW = { color: SHADOW.color, opacity: 0.6, dx: 0, dy: 0, blur: 1.6 };

export const SPEEDO = { size: 210, bezelOuter: 98, bezelInner: 85, sweep: 270, ticks: 16, major: 4 };

export function speedoLayer(layer, palette) {
	const id = nextId('g');
	const S = SPEEDO.size;
	const c = S / 2;
	const R = SPEEDO.bezelOuter;
	const face = SPEEDO.bezelInner;
	let defs = sharedGradients(id);
	let body = '';
	if (layer === 'Bezel') {
		defs += metalFilter(`${id}m`, { bevel: 3, surfaceScale: 6, spec: 0.7, mottle: 0.3, seed: 9 }) + shadowFilter(`${id}s`, Object.assign({}, SHADOW, { dx: 3, dy: 4, blur: 4, opacity: 0.6 }))
			+ `<linearGradient id="${id}bz" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#4A4541"/><stop offset="1" stop-color="#2E2A27"/></linearGradient>`
			+ `<linearGradient id="${id}gl" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#FFF" stop-opacity=".10"/><stop offset=".5" stop-color="#FFF" stop-opacity="0"/></linearGradient>`;
		body += `<g filter="url(#${id}s)"><g filter="url(#${id}m)"><path d="${ringPath(c, c, face, R)}" fill="url(#${id}bz)" fill-rule="evenodd"/>`
			+ `<path d="${arcPath(c, c, -60, -20, R - 1.5)}" stroke="${WEAR.color}" stroke-width="2.2" fill="none"/></g></g>`;
		[45, 135, 225, 315].forEach((deg, i) => {
			const [x, y] = polar(c, c, deg, (R + face) / 2);
			body += screw(id, x, y, 3.4, i * 47);
		});
		const inner = face - 5;
		body += `<path d="M${c - inner + 4},${c - 6} A${inner - 4},${inner - 4} 0 0,1 ${c + 8},${c - inner + 4} L${c + 4},${c - inner + 16} A${inner - 16},${inner - 16} 0 0,0 ${c - inner + 16},${c - 4} Z" fill="url(#${id}gl)"/>`;
	} else if (layer === 'Face') {
		defs += recessFilter(`${id}r`, 4, 5, 0.85)
			+ `<radialGradient id="${id}fc" cx=".5" cy=".42" r=".6"><stop offset="0" stop-color="#2A2622"/><stop offset="1" stop-color="#110F0D"/></radialGradient>`;
		body += `<g filter="url(#${id}r)"><path d="${circle(c, c, face)}" fill="url(#${id}fc)"/></g>`;
		for (let i = 0; i <= SPEEDO.ticks; i++) {
			const deg = -SPEEDO.sweep / 2 + SPEEDO.sweep * i / SPEEDO.ticks;
			const isMajor = i % SPEEDO.major === 0;
			const [x1, y1] = polar(c, c, deg, face - 5);
			const [x2, y2] = polar(c, c, deg, face - (isMajor ? 19 : 12));
			body += `<line x1="${x1.toFixed(2)}" y1="${y1.toFixed(2)}" x2="${x2.toFixed(2)}" y2="${y2.toFixed(2)}" stroke="${isMajor ? palette.main : '#8E867A'}" stroke-width="${isMajor ? 2.6 : 1.4}"/>`;
		}
		body += `<g filter="url(#${id}r)"><path d="${cutPath(58, 24, 4, c - 29, c + 38)}" fill="#0E0C0B"/></g>`;
	} else if (layer === 'DeathZone') {
		body += `<path d="${arcPath(c, c, -SPEEDO.sweep / 2, SPEEDO.sweep / 2, face - 23.5)}" stroke="${palette.deathZone}" stroke-width="7" fill="none"/>`;
		body += `<path d="${arcPath(c, c, -SPEEDO.sweep / 2, SPEEDO.sweep / 2, face - 27.5)}" stroke="#5E1A12" stroke-width="1.2" fill="none"/>`;
	} else if (layer === 'DeathMark') {
		const [x0, y0] = polar(c, c, 0, face - 3);
		const [xl, yl] = polar(c, c, -3.2, face - 15);
		const [xr, yr] = polar(c, c, 3.2, face - 15);
		body += `<path d="M${x0},${y0} L${xl},${yl} L${xr},${yr} Z" fill="${palette.deathZone}" stroke="${palette.main}" stroke-width="1"/>`;
	} else if (layer === 'Needle') {
		defs += shadowFilter(`${id}s`, ROTATING_SHADOW);
		const [tx, ty] = polar(c, c, 0, face - 14);
		const [lx, ly] = polar(c, c, -90, 3.6);
		const [rx, ry] = polar(c, c, 90, 3.6);
		const [ex, ey] = polar(c, c, 180, 14);
		body += `<g filter="url(#${id}s)"><path d="M${tx},${ty} L${rx},${ry} L${ex},${ey} L${lx},${ly} Z" fill="${palette.main}" stroke="#1A1715" stroke-width="1.2"/></g>`;
		body += screw(id, c, c, 7, 0);
	}
	return `<svg xmlns="${NS}" width="${S}" height="${S}" viewBox="0 0 ${S} ${S}"><defs>${defs}</defs>${body}</svg>`;
}

/* ---------- skill check layers (§8.5, variant A) ---------- */

// Proportions of the original Circle_Skillcheck (the zone material M_Skillcheck_Good is drawn for them):
// the ring nearly touches the canvas edge and its inner radius is 0.86 of the outer one.
export const SKILL = { size: 256, radius: 115.3, ringHalf: 8.7, zoneHalf: 6.5 };

export function skillLayer(layer, palette) {
	const id = nextId('q');
	const S = SKILL.size;
	const c = S / 2;
	const R = SKILL.radius;
	let defs = '';
	let body = '';
	if (layer === 'Ring') {
		defs += metalFilter(`${id}m`, { bevel: 2, surfaceScale: 4, spec: 0.55, mottle: 0.2, seed: 4 }) + shadowFilter(`${id}s`, Object.assign({}, SHADOW, { dx: 1, dy: 1.5, blur: 1.2, opacity: 0.6 }))
			+ `<linearGradient id="${id}st" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#3E3A36"/><stop offset="1" stop-color="#211E1C"/></linearGradient>`;
		body += `<g filter="url(#${id}s)"><g filter="url(#${id}m)"><path d="${ringPath(c, c, R - SKILL.ringHalf, R + SKILL.ringHalf)}" fill="url(#${id}st)" fill-rule="evenodd"/></g></g>`;
		body += `<path d="${ringPath(c, c, R + SKILL.ringHalf + 0.6, R + SKILL.ringHalf + 1.6)}" fill="${palette.main}" fill-opacity=".28" fill-rule="evenodd"/>`;
	} else if (layer === 'Zone') {
		defs += metalFilter(`${id}m`, { bevel: 2, surfaceScale: 3.5, spec: 0.5, mottle: 0.15, seed: 6 });
		body += `<g filter="url(#${id}m)"><path d="${ringPath(c, c, R - SKILL.zoneHalf, R + SKILL.zoneHalf)}" fill="${palette.zone}" fill-rule="evenodd"/></g>`;
	} else if (layer === 'Pointer') {
		// the widget's own 10x50 pointer (Slider image), rotated by WBP_RepairQTE
		return `<svg xmlns="${NS}" width="10" height="50" viewBox="0 0 10 50"><path d="M2,1 H8 L9,49 H1 Z" fill="#14110F"/><path d="M3,2.2 H7 L7.8,47.8 H2.2 Z" fill="${palette.bright}"/><path d="M3.4,3 V47" stroke="#FFFFFF" stroke-opacity=".55" stroke-width=".8"/></svg>`;
	} else if (layer === 'Needle') {
		defs += shadowFilter(`${id}s`, ROTATING_SHADOW);
		const r1 = R - 20;
		const r2 = R + 20;
		body += `<g filter="url(#${id}s)"><path d="M${c - 3},${c - r1} L${c + 3},${c - r1} L${c + 2},${c - r2} L${c - 2},${c - r2} Z" fill="${palette.bright}" stroke="#14110F" stroke-width="1.4"/></g>`;
	}
	return `<svg xmlns="${NS}" width="${S}" height="${S}" viewBox="0 0 ${S} ${S}"><defs>${defs}</defs>${body}</svg>`;
}

/* ---------- logo (§12) ---------- */

// Stencil-painted Alumni 800 on a red plate with a few paint bites at the letter feet; "?" punched through a riveted steel tab.
export function logo(w = 380, h = 110, pad = PAD) {
	const random = rng(77);
	const base = plate({ w, h, cut: CUT.plate, paint: PAINT.red, seed: 8, chips: 2, pad, screws: [[14, 14], [w - 14, 14], [14, h - 14], [w - 14, h - 14]], screwR: 4.2 });
	let bites = '';
	for (let i = 0; i < 6; i++) {
		const x = 38 + random() * 220;
		const y = (i % 2 ? 98 : 50) - random() * 4;
		const rx = 1.6 + random() * 2.6;
		const ry = 1 + random() * 1.6;
		bites += `<ellipse cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" rx="${rx.toFixed(1)}" ry="${ry.toFixed(1)}" transform="rotate(${(random() * 180).toFixed(0)} ${x.toFixed(1)} ${y.toFixed(1)})" fill="#000"/>`;
	}
	const lettering = `<g font-family="Alumni Sans" font-weight="800" font-size="54" letter-spacing="1.5" fill="#EFE6D4"><text x="34" y="52">WHO'S</text><text x="34" y="100">DRIVING</text></g>`;
	const tx = w - 112;
	const ty = 14;
	const tab = `<g transform="rotate(7 ${tx + 40} ${ty + 44})">
		<path d="${cutPath(80, 88, 8, tx, ty)}" fill="${SHADOW.color}" opacity=".5" transform="translate(2 4)"/>
		<path d="${cutPath(80, 88, 8, tx, ty)}" fill="#6F7577"/>
		<path d="M${tx + 8},${ty} H${tx + 80} M${tx},${ty + 8} L${tx + 8},${ty}" stroke="#C9C4B8" stroke-width="1.6" opacity=".7"/>
		<path d="M${tx + 80},${ty} V${ty + 80} L${tx + 72},${ty + 88} H${tx}" stroke="#000" stroke-width="2" opacity=".45" fill="none"/>
		<text x="${tx + 40}" y="${ty + 74}" text-anchor="middle" font-family="Alumni Sans" font-weight="800" font-size="78" fill="#0C0A09">?</text>
		<text x="${tx + 41}" y="${ty + 75.5}" text-anchor="middle" font-family="Alumni Sans" font-weight="800" font-size="78" fill="#2A2421" opacity=".55">?</text>
		<circle cx="${tx + 12}" cy="${ty + 14}" r="3" fill="#9EA2A3"/><circle cx="${tx + 68}" cy="${ty + 76}" r="3" fill="#9EA2A3"/>
	</g>`;
	const W = w + 2 * pad;
	const H = h + 2 * pad;
	const plateBody = base.replace(/^<svg[^>]*>/, '').replace(/<\/svg>$/, '');
	return `<svg xmlns="${NS}" width="${W}" height="${H}" viewBox="${-pad} ${-pad} ${W} ${H}">
		<defs><mask id="logoPaint"><rect x="${-pad}" y="${-pad}" width="${W}" height="${H}" fill="#fff"/>${bites}</mask></defs>
		<svg x="${-pad}" y="${-pad}" width="${W}" height="${H}" viewBox="${-pad} ${-pad} ${W} ${H}">${plateBody}</svg>
		<g mask="url(#logoPaint)">${lettering}</g>${tab}</svg>`;
}

// Level pip: a skewed bar, lit (bone paint) or empty (outline only).
export function pip(w, h, on, pad = 2) {
	const skew = h * 0.36;
	const shape = `M${skew},0 H${w} L${w - skew},${h} H0 Z`;
	const body = on
		? `<path d="${shape}" fill="#CFC4AE"/><path d="M${skew},0.6 H${w - 0.6}" stroke="#FFF6E4" stroke-opacity=".6" stroke-width="1.2"/><path d="M0,${h - 0.5} H${w - skew}" stroke="#000" stroke-opacity=".45" stroke-width="1"/>`
		: `<path d="${shape}" fill="none" stroke="#5E574F" stroke-width="1.5"/>`;
	return svgDocument(w, h, pad, '', body);
}

export function solid(w, h, color) {
	return svgDocument(w, h, 0, '', `<rect width="${w}" height="${h}" fill="${color}"/>`);
}

// Recessed area of a panel (list cell, slot, field).
export function recess(o) {
	const id = nextId('r');
	const { w, h } = o;
	const c = o.cut ?? 6;
	const [top, bottom] = o.paint;
	const defs = recessFilter(`${id}f`, o.depth ?? 3, o.blur ?? 3, o.opacity ?? 0.7)
		+ `<linearGradient id="${id}g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${top}"/><stop offset="1" stop-color="${bottom}"/></linearGradient>`;
	let body = `<path d="${cutPath(w, h, c)}" fill="url(#${id}g)" filter="url(#${id}f)"/>`;
	if (o.underline) {
		body += `<rect x="${c}" y="${h - 3}" width="${w - 2 * c}" height="2" fill="${o.underline}"/>`;
	}
	return svgDocument(w, h, o.pad ?? 2, defs, body);
}

// Panel: bare steel frame with rivets near the corners only (stretches as 9-slice), recessed painted face inside.
export function framePanel(o) {
	const id = nextId('f');
	const { w, h } = o;
	const c = o.cut ?? 18;
	const border = o.border ?? 14;
	const pad = o.pad ?? PAD;
	const seed = o.seed ?? 1;
	const outer = cutPath(w, h, c);
	const inner = cutPath(w - 2 * border, h - 2 * border, Math.max(4, c - border * 0.5), border, border);
	const [s0, s1, s2] = o.steel;
	const [f0, f1] = o.face;
	const defs = sharedGradients(id)
		+ metalFilter(`${id}m`, { bevel: 3, surfaceScale: 6, spec: 0.45, mottle: 0.36, seed })
		+ shadowFilter(`${id}s`, Object.assign({}, SHADOW, { dx: 3, dy: 6, blur: 7, opacity: 0.6 }))
		+ recessFilter(`${id}r`, 4, 4, 0.75)
		+ `<linearGradient id="${id}st" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="${s0}"/><stop offset=".6" stop-color="${s1}"/><stop offset="1" stop-color="${s2}"/></linearGradient>`
		+ `<linearGradient id="${id}fc" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${f0}"/><stop offset="1" stop-color="${f1}"/></linearGradient>`
		+ `<linearGradient id="${id}gr" x1="0" y1="0" x2="0" y2="1"><stop offset=".55" stop-color="${GRIME.color}" stop-opacity="0"/><stop offset="1" stop-color="${GRIME.color}" stop-opacity=".35"/></linearGradient>`
		+ `<clipPath id="${id}ci"><path d="${inner}"/></clipPath><clipPath id="${id}co"><path d="${outer}"/></clipPath>`;
	const frame = `<path d="${outer}" fill="url(#${id}st)"/><g clip-path="url(#${id}co)">${edgeWear(seed, w, h, c)}${chips(seed + 3, w, h, c, 2)}</g>`;
	let body = `<g filter="url(#${id}s)"><g filter="url(#${id}m)">${frame}</g></g>`;
	body += `<g filter="url(#${id}r)"><path d="${inner}" fill="url(#${id}fc)"/></g>`;
	body += `<g clip-path="url(#${id}ci)"><rect width="${w}" height="${h}" fill="url(#${id}gr)"/></g>`;
	const b = border / 2;
	const near = o.rivetOffset ?? 24;
	const rivets = [
		[c + near, b], [c + near + 30, b], [w - near - 8, b], [w - near - 38, b],
		[c + near, h - b], [c + near + 30, h - b], [w - near - 8, h - b], [w - near - 38, h - b],
		[b, c + near], [b, c + near + 30], [b, h - near - 8], [b, h - near - 38],
		[w - b, near + 8], [w - b, near + 38], [w - b, h - c - near], [w - b, h - c - near - 30],
	];
	rivets.forEach(([x, y]) => {
		body += rivet(id, x, y, 2.4);
	});
	return svgDocument(w, h, pad, defs, body);
}
