// Style constants for every UI texture. Values come from UI_ArtStyle.md §4–§7; change them here only.

// §4: one light for the whole UI — warm key from the upper left, cold shadow to the lower right.
export const LIGHT = {
	azimuth: 225,
	pressedAzimuth: 45,
	diffuseElevation: 55,
	specularElevation: 32,
	specularColor: '#FFE0B8',
	specularExponent: 14,
};

export const SHADOW = { color: '#05070A', opacity: 0.55, dx: 2, dy: 4, blur: 4 };
export const PRESSED_SHADOW = { color: '#05070A', opacity: 0.5, dx: 1, dy: 1, blur: 1.5 };
export const DISABLED_SHADOW = { color: '#05070A', opacity: 0.4, dx: 1, dy: 2, blur: 2 };

export const BEVEL = { large: 3, small: 2 };
export const SURFACE_SCALE = { large: 5, small: 3.5 };
export const MOTTLE = { amount: 0.3, frequency: '.006 .018' };
export const GRIME = { color: '#0B0907', opacity: 0.32 };
export const DUST = { color: '#B8A27F', opacity: 0.1, disabledOpacity: 0.22 };
export const WEAR = { color: '#A39D91' };
export const CHIP = { lip: '#141110', primer: '#A39B8C', steel: '#7B8082' };
export const RUST = { halo: '#93603C', tone: '#8A4A22', core: '#3E2018', opacity: 0.55 };

// §5: palette. Gradients go top -> bottom.
export const PAINT = {
	normal: ['#45403B', '#383431'],
	hovered: ['#544E47', '#46413C'],
	pressed: ['#2A2724', '#2F2B28'],
	disabled: ['#2B2826', '#292624'],
	primary: ['#7E2619', '#6A1E15'],
	primaryHovered: ['#902F20', '#7A2318'],
	primaryPressed: ['#561711', '#5E1A12'],
	primaryDisabled: ['#382422', '#352220'],
	red: ['#86291C', '#6E1F16'],
	teal: ['#5C7672', '#4C6461'],
	panelFace: ['#302C29', '#262321'],
	hud: ['#221E1B', '#191715'],
	steelFrame: ['#55585A', '#434648', '#36393B'],
	cell: ['#191715', '#1F1C1A'],
};

export const TEXT = {
	main: '#E8DECB',
	bright: '#FBF4E6',
	dim: '#A99F8F',
	disabled: '#6A635A',
	reason: '#6F675E',
};

export const RESERVED = { repair: '#F2A922', enemies: '#D9412B', players: '#4CB8B0' };
export const DEATH_ZONE = '#8E2A1C';
export const HUD_OPACITY = 0.88;

export const LAMP = {
	bezel: ['#D6D0C4', '#85898A', '#34373A'],
	glassOff: ['#4A3A2C', '#22190F', '#0E0B08'],
	glassOn: ['#FFF8E8', '#FFD58C', '#D9822C', '#8E4614'],
	glow: '#FFC978',
	glowRadius: 5.2,
};

// §6: geometry.
export const PAD = 10;
export const CUT = { button: 9, small: 7, panel: 18, hud: 7, plate: 8 };
export const BUTTON = {
	large: { w: 340, h: 56, cut: 9, lampX: 22, lampR: 4.4, labelLeft: 44 },
	small: { w: 200, h: 40, cut: 7, lampX: 17, lampR: 3.6, labelLeft: 34 },
};
