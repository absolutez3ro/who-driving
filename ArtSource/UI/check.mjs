// Checks the exported PNGs. Exit code 0 means every check passed.
import { existsSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { readPng, pixelAt } from './png.mjs';

const ROOT = dirname(fileURLToPath(import.meta.url));
const EXPORT = join(ROOT, 'Export');
const failures = [];
let passed = 0;

function check(name, condition, detail) {
	if (condition) {
		passed++;
	} else {
		failures.push(`${name}: ${detail}`);
	}
}

function load(folder, name) {
	const path = join(EXPORT, folder, `${name}.png`);
	if (!existsSync(path)) {
		failures.push(`${name}: missing ${path}`);
		return null;
	}
	return readPng(path);
}

function meanLuminance(image, cx, cy, radius) {
	let sum = 0;
	let count = 0;
	for (let y = cy - radius; y <= cy + radius; y++) {
		for (let x = cx - radius; x <= cx + radius; x++) {
			if ((x - cx) ** 2 + (y - cy) ** 2 > radius * radius) {
				continue;
			}
			const p = pixelAt(image, x, y);
			sum += 0.2126 * p.r + 0.7152 * p.g + 0.0722 * p.b;
			count++;
		}
	}
	return sum / count;
}

// Semi-transparent pixels outside the plate (2 px clear of its box) must be shadow, not a light fringe.
function shadowFieldIsDark(image, pad, w, h) {
	const x0 = 2 * pad - 2;
	const x1 = 2 * (pad + w) + 2;
	const y0 = 2 * pad - 2;
	const y1 = 2 * (pad + h) + 2;
	for (let y = 0; y < image.height; y++) {
		for (let x = 0; x < image.width; x++) {
			if (x >= x0 && x < x1 && y >= y0 && y < y1) {
				continue;
			}
			const p = pixelAt(image, x, y);
			if (p.a > 0 && p.a < 255 && (p.r >= 40 || p.g >= 40 || p.b >= 40)) {
				return `(${x},${y}) rgba ${p.r},${p.g},${p.b},${p.a}`;
			}
		}
	}
	return null;
}

function checkButtonSet(base, w, h, pad, lampX) {
	const states = {};
	for (const state of ['Normal', 'Hovered', 'Pressed', 'Disabled']) {
		const name = `${base}_${state}`;
		const image = load('Common', name);
		if (!image) {
			continue;
		}
		states[state] = image;
		const tw = 2 * (w + 2 * pad);
		const th = 2 * (h + 2 * pad);
		check(name, image.width === tw && image.height === th, `size ${image.width}x${image.height}, want ${tw}x${th}`);
		check(name, image.colorType === 6, `colorType ${image.colorType}, want 6 (RGBA)`);
		check(name, pixelAt(image, 0, 0).a === 0, 'corner pixel is not transparent');
		check(name, pixelAt(image, tw >> 1, th >> 1).a === 255, 'center pixel is not opaque');
		const fringe = shadowFieldIsDark(image, pad, w, h);
		check(name, fringe === null, `light pixel in the shadow field at ${fringe}`);
	}
	if (states.Normal && states.Hovered) {
		const cx = 2 * (pad + lampX);
		const cy = 2 * (pad + h / 2);
		const normal = meanLuminance(states.Normal, cx, cy, 8);
		const hovered = meanLuminance(states.Hovered, cx, cy, 8);
		check(`${base} lamp`, hovered - normal >= 60, `hovered lamp ${hovered.toFixed(1)} vs normal ${normal.toFixed(1)}, want +60`);
	}
}

checkButtonSet('T_UI_Button', 340, 56, 10, 22);

// §9 "New common assets": every one must be in the manifest and exported.
const STATES = ['Normal', 'Hovered', 'Pressed', 'Disabled'];
const EXPECTED_COMMON = [
	...['T_UI_Button', 'T_UI_ButtonPrimary', 'T_UI_ButtonSmall', 'T_UI_ButtonSquare', 'T_UI_SliderThumb'].flatMap((b) => STATES.map((s) => `${b}_${s}`)),
	'T_UI_Panel', 'T_UI_PlateTitle_Red', 'T_UI_PlateTitle_Teal', 'T_UI_Cell', 'T_UI_PlateHUD',
	'T_UI_Field_Normal', 'T_UI_Field_Focused', 'T_UI_SliderTrack', 'T_UI_ScrollTrack', 'T_UI_ScrollThumb',
	'T_UI_Pip_On', 'T_UI_Pip_Off', 'T_UI_Dim',
];
const { ASSETS } = await import('./manifest.js');
const byName = new Map(ASSETS.map((a) => [a.name, a]));
for (const name of EXPECTED_COMMON) {
	check(name, byName.has(name) && byName.get(name).folder === 'Common', 'not in the manifest under Common');
}

// Every manifest asset: exported at 2x of (visible + 2 * pad); Box margins inside (0, 0.5);
// lamp buttons keep lamp and cut out of the stretched middle.
for (const asset of ASSETS) {
	const image = load(asset.folder, asset.name);
	if (!image) {
		continue;
	}
	const tw = 2 * (asset.w + 2 * asset.pad);
	const th = 2 * (asset.h + 2 * asset.pad);
	check(asset.name, image.width === tw && image.height === th, `size ${image.width}x${image.height}, want ${tw}x${th}`);
	if (asset.drawAs === 'Box') {
		const m = asset.margins;
		check(asset.name, m && ['l', 't', 'r', 'b'].every((k) => m[k] > 0 && m[k] < 0.5), `Box margins ${JSON.stringify(m)} outside (0, 0.5)`);
		if (m && asset.cut) {
			check(asset.name, m.r * tw >= 2 * (asset.pad + asset.cut), `right margin ${(m.r * tw).toFixed(1)} px < pad + cut`);
		}
		if (m && asset.labelLeft) {
			check(asset.name, m.l * tw >= 2 * (asset.pad + asset.labelLeft), `left margin ${(m.l * tw).toFixed(1)} px < pad + ${asset.labelLeft}`);
		}
	}
}

// T_UI_Panel: rivets only near the corners, so the middle third of every frame side stretches cleanly.
const panelAsset = byName.get('T_UI_Panel');
const panel = panelAsset && load('Common', 'T_UI_Panel');
if (panel) {
	const { w, h, pad, border } = panelAsset;
	const lum = (x, y) => {
		const p = pixelAt(panel, x, y);
		return 0.2126 * p.r + 0.7152 * p.g + 0.0722 * p.b;
	};
	const sides = {
		top: (t) => [2 * (pad + w * t), 2 * (pad + border / 2)],
		bottom: (t) => [2 * (pad + w * t), 2 * (pad + h - border / 2)],
		left: (t) => [2 * (pad + border / 2), 2 * (pad + h * t)],
		right: (t) => [2 * (pad + w - border / 2), 2 * (pad + h * t)],
	};
	for (const [side, at] of Object.entries(sides)) {
		const values = [];
		for (let i = 0; i <= 200; i++) {
			const [x, y] = at(1 / 3 + i / 600);
			values.push(lum(Math.round(x), Math.round(y)));
		}
		const sorted = [...values].sort((a, b) => a - b);
		const median = sorted[sorted.length >> 1];
		const peak = sorted[sorted.length - 1];
		check(`T_UI_Panel ${side}`, peak - median < 25, `bright spot ${(peak - median).toFixed(1)} above the frame in the middle third (rivet?)`);
	}
}

// Task 4: icons, speedometer layers, skill check layers.
const ICON_NAMES = ['Ammo', 'Parts', 'Engine', 'Door', 'Wheel', 'SteeringWheel', 'Electrics', 'MaxSpeed', 'Acceleration',
	'Pistol', 'Rifle', 'Damage', 'Magazine', 'Time', 'Kills', 'ArrowLeft', 'ArrowRight'];
function coverage(image) {
	let opaque = 0;
	for (let i = 3; i < image.pixels.length; i += 4) {
		if (image.pixels[i] > 127) {
			opaque++;
		}
	}
	return opaque / (image.width * image.height);
}
for (const icon of ICON_NAMES) {
	const name = `T_UI_Icon_${icon}`;
	check(name, byName.get(name)?.folder === 'Icons', 'not in the manifest under Icons');
	const image = byName.has(name) && load('Icons', name);
	if (image) {
		check(name, image.width === 64 && image.height === 64, `size ${image.width}x${image.height}, want 64x64`);
		const share = coverage(image);
		check(name, share >= 0.1 && share <= 0.7, `opaque share ${(share * 100).toFixed(1)}%, want 10–70%`);
	}
}

function layerSet(folder, names, size) {
	const images = {};
	for (const name of names) {
		check(name, byName.get(name)?.folder === folder, `not in the manifest under ${folder}`);
		const image = byName.has(name) && load(folder, name);
		if (image) {
			images[name] = image;
			check(name, image.width === size && image.height === size, `size ${image.width}x${image.height}, want ${size}x${size}`);
		}
	}
	return images;
}
const speedo = layerSet('HUD', ['Bezel', 'Face', 'DeathZone', 'Needle', 'DeathMark'].map((n) => `T_UI_Speedo_${n}`), 420);
const needle = speedo.T_UI_Speedo_Needle;
if (needle) {
	let sum = 0;
	let weight = 0;
	for (let y = 0; y < needle.height; y++) {
		for (let x = 0; x < needle.width; x++) {
			const a = pixelAt(needle, x, y).a;
			sum += a * x;
			weight += a;
		}
	}
	const cx = sum / weight;
	check('T_UI_Speedo_Needle', Math.abs(cx - needle.width / 2) <= 2, `alpha centroid x ${cx.toFixed(1)}, want ${needle.width / 2} ± 2`);
}
const skill = layerSet('SkillCheck', ['Ring', 'Zone', 'Needle'].map((n) => `T_UI_SkillCheck_${n}`), 512);
const ring = skill.T_UI_SkillCheck_Ring;
if (ring) {
	let clear = true;
	for (let y = 256 - 60; y <= 256 + 60 && clear; y++) {
		for (let x = 256 - 60; x <= 256 + 60; x++) {
			if ((x - 256) ** 2 + (y - 256) ** 2 <= 3600 && pixelAt(ring, x, y).a !== 0) {
				clear = false;
				break;
			}
		}
	}
	check('T_UI_SkillCheck_Ring', clear, 'center (r = 60 px) is not transparent');
}

if (failures.length) {
	console.log(`FAIL ${failures.length} (passed ${passed})`);
	for (const line of failures) {
		console.log(`  ${line}`);
	}
	process.exit(1);
}
console.log(`PASS ${passed} checks`);
