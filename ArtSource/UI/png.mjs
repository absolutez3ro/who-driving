// Minimal PNG reader for the export checks: 8-bit RGB / RGBA, non-interlaced.
import { readFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';

const SIGNATURE = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);

function paeth(left, up, upLeft) {
	const estimate = left + up - upLeft;
	const distLeft = Math.abs(estimate - left);
	const distUp = Math.abs(estimate - up);
	const distUpLeft = Math.abs(estimate - upLeft);
	if (distLeft <= distUp && distLeft <= distUpLeft) {
		return left;
	}
	return distUp <= distUpLeft ? up : upLeft;
}

export function readPng(path) {
	const file = readFileSync(path);
	if (!file.subarray(0, 8).equals(SIGNATURE)) {
		throw new Error(`${path}: not a PNG`);
	}
	let offset = 8;
	let width = 0;
	let height = 0;
	let bitDepth = 0;
	let colorType = 0;
	let interlace = 0;
	const idat = [];
	while (offset < file.length) {
		const length = file.readUInt32BE(offset);
		const type = file.toString('latin1', offset + 4, offset + 8);
		const data = file.subarray(offset + 8, offset + 8 + length);
		if (type === 'IHDR') {
			width = data.readUInt32BE(0);
			height = data.readUInt32BE(4);
			bitDepth = data[8];
			colorType = data[9];
			interlace = data[12];
		} else if (type === 'IDAT') {
			idat.push(data);
		} else if (type === 'IEND') {
			break;
		}
		offset += 12 + length;
	}
	if (bitDepth !== 8 || (colorType !== 2 && colorType !== 6) || interlace !== 0) {
		throw new Error(`${path}: unsupported PNG (depth ${bitDepth}, color ${colorType}, interlace ${interlace})`);
	}
	const channels = colorType === 6 ? 4 : 3;
	const stride = width * channels;
	const raw = inflateSync(Buffer.concat(idat));
	const rows = Buffer.alloc(stride * height);
	for (let y = 0; y < height; y++) {
		const filter = raw[y * (stride + 1)];
		const source = raw.subarray(y * (stride + 1) + 1, (y + 1) * (stride + 1));
		const rowStart = y * stride;
		for (let x = 0; x < stride; x++) {
			const left = x >= channels ? rows[rowStart + x - channels] : 0;
			const up = y > 0 ? rows[rowStart - stride + x] : 0;
			const upLeft = x >= channels && y > 0 ? rows[rowStart - stride + x - channels] : 0;
			let value = source[x];
			switch (filter) {
				case 0:
					break;
				case 1:
					value += left;
					break;
				case 2:
					value += up;
					break;
				case 3:
					value += (left + up) >> 1;
					break;
				case 4:
					value += paeth(left, up, upLeft);
					break;
				default:
					throw new Error(`${path}: bad filter ${filter} on row ${y}`);
			}
			rows[rowStart + x] = value & 0xff;
		}
	}
	const pixels = new Uint8Array(width * height * 4);
	for (let i = 0; i < width * height; i++) {
		pixels[i * 4] = rows[i * channels];
		pixels[i * 4 + 1] = rows[i * channels + 1];
		pixels[i * 4 + 2] = rows[i * channels + 2];
		pixels[i * 4 + 3] = channels === 4 ? rows[i * channels + 3] : 255;
	}
	return { width, height, colorType, pixels };
}

export function pixelAt(image, x, y) {
	const i = (y * image.width + x) * 4;
	return { r: image.pixels[i], g: image.pixels[i + 1], b: image.pixels[i + 2], a: image.pixels[i + 3] };
}
