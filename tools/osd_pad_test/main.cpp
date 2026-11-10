// Standalone raster test for osdDrawInputDisplay().
//
// Stubs the few globals OsdOverlay.cpp reads, renders the pad into a buffer,
// and writes it out as a PPM with a stand-in game picture behind it, so the
// alpha blending is visible.  Not part of the build.
//
// The style is in percentages, so the cases are chosen to show the conversion
// rather than the drawing: the defaults, a centred copy, a copy pressed into
// the top left corner, and the same settings run on a GB sized picture, where
// the pixels have to come out different but the place the same.  Each case
// prints where it landed, so the numbers are checkable without reading them
// off the picture.  ppm2png.py in this directory turns them into PNGs.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>

#include "../../src/Port.h"

// --- stubs for the symbols OsdOverlay.cpp expects -------------------------
int systemColorDepth = 32;
int systemRedShift	 = 11;
int systemGreenShift = 5;
int systemBlueShift	 = 0;

u16 joypadButtons[4];
u16 movieButtons[4];
u32 currentButtons[4];

static u32 g_gamePad = 0;

bool systemIsEmulating()
{
	return true;
}

int systemGetDefaultJoypad()
{
	return 0;
}

u32 systemGetJoypad(int)
{
	return g_gamePad;
}

// What the drawing asks for: the same pad without the speedup/capture/
// gameshark flags, which the cores squeeze onto bits 0-2 (see System.cpp).
u32 systemGetJoypadButtons(int)
{
	return g_gamePad;
}

// The module itself, pulled in by hand so the test does not need a build system.
#include "../../src/common/OsdOverlay.cpp"

namespace {

// The picture being drawn into.  Both sizes VBA has are exercised: 240x160 for
// GBA and 160x144 for GB.
int W = 240;
int H = 160;
int PITCH = W * 4;

std::vector<uint8> g_buffer;

void clearBuffer()
{
	g_buffer.assign((size_t)PITCH * H, 0);

	// A stand-in for a game picture (sky gradient over a floor with a few
	// coloured blocks), so the question "does this hide the game" can be judged
	// instead of guessed.
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			unsigned r, g, b;
			if (y < 110)
			{
				r = 70 + y / 3;
				g = 130 + y / 4;
				b = 230 - y / 3;
			}
			else
			{
				r = 60 + (y - 110) / 3;
				g = 140 - (y - 110) / 4;
				b = 40;
			}
			// A few sprites, so structure is visible under the overlay.
			if ((x / 12 + y / 12) % 6 == 0)
			{
				r += 40;
				g += 30;
				b += 20;
			}
			const unsigned v = (((r >> 3) & 0x1F) << systemRedShift) |
			                   (((g >> 3) & 0x1F) << systemGreenShift) |
			                   (((b >> 3) & 0x1F) << systemBlueShift);
			*(unsigned *)(g_buffer.data() + (size_t)y * PITCH + (size_t)x * 4) = v;
		}
	}
}

void writePpm(const char *path)
{
	FILE *f = fopen(path, "wb");
	if (!f)
	{
		printf("cannot write %s\n", path);
		return;
	}
	fprintf(f, "P6\n%d %d\n255\n", W, H);
	for (int y = 0; y < H; ++y)
	{
		for (int x = 0; x < W; ++x)
		{
			const uint8 *p = g_buffer.data() + (size_t)y * PITCH + (size_t)x * 4;
			const unsigned v = *(const unsigned *)p;
			fputc((int)(((v >> systemRedShift) & 0x1F) << 3), f);
			fputc((int)(((v >> systemGreenShift) & 0x1F) << 3), f);
			fputc((int)(((v >> systemBlueShift) & 0x1F) << 3), f);
		}
	}
	fclose(f);
	printf("wrote %s\n", path);
}

unsigned pixelAt(int x, int y)
{
	return *(const unsigned *)(g_buffer.data() + (size_t)y * PITCH + (size_t)x * 4);
}

void setPicture(int w, int h);

// One window-sized picture of a 240x160 game shown at 4x, with the pad drawn
// either into the picture - where it is blown up with the game and turns into
// blocks - or on the screen, where it is rasterised at the window's resolution.
// The two files are what the setting is for; look at them side by side.
void renderWindow(const char *path, bool onScreen)
{
	const int picW = 240, picH = 160;
	const int zoom = 4;
	const int destX = 24, destY = 24;
	const int destW = picW * zoom, destH = picH * zoom;
	const int winW = destW + 48, winH = destH + 48;

	osdPadStyle.screen = onScreen ? 1 : 0;

	setPicture(picW, picH);
	clearBuffer();

	if (!onScreen)
		osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);

	// The game, as a nearest-neighbour window upscale shows it.
	std::vector<uint8> screen((size_t)winW * winH * 3, 20);
	for (int y = 0; y < destH; ++y)
	{
		for (int x = 0; x < destW; ++x)
		{
			const unsigned v = *(const unsigned *)(g_buffer.data() +
			                                       (size_t)(y / zoom) * PITCH + (size_t)(x / zoom) * 4);
			uint8 *d = screen.data() + ((size_t)(y + destY) * winW + (x + destX)) * 3;
			d[0] = (uint8)(((v >> systemRedShift) & 0x1F) << 3);
			d[1] = (uint8)(((v >> systemGreenShift) & 0x1F) << 3);
			d[2] = (uint8)(((v >> systemBlueShift) & 0x1F) << 3);
		}
	}

	int px = 0, py = 0, pw = 0, ph = 0;

	if (onScreen)
	{
		// The overlay the renderers keep: window sized, straight alpha.
		std::vector<uint8> argb((size_t)winW * winH * 4, 0);
		osdDrawInputDisplayOverlay(argb.data(), winW * 4, winW, winH,
		                           destX, destY, destW, destH, picW, picH);

		osdScreenPadRect(destX, destY, destW, destH, picW, picH, &px, &py, &pw, &ph);

		for (int y = 0; y < winH; ++y)
		{
			for (int x = 0; x < winW; ++x)
			{
				const uint8 *s = argb.data() + ((size_t)y * winW + x) * 4;
				const int a = s[3];
				if (a == 0)
					continue;
				uint8 *d = screen.data() + ((size_t)y * winW + x) * 3;
				d[0] = (uint8)((s[2] * a + d[0] * (255 - a)) / 255);
				d[1] = (uint8)((s[1] * a + d[1] * (255 - a)) / 255);
				d[2] = (uint8)((s[0] * a + d[2] * (255 - a)) / 255);
			}
		}
	}
	else
	{
		const PadLayout p = layoutPad(osdPadStyle, picW, picH);
		px = destX + p.x * zoom;
		py = destY + p.y * zoom;
		pw = p.w * zoom;
		ph = p.h * zoom;
	}

	FILE *f = fopen(path, "wb");
	if (!f)
	{
		printf("cannot write %s\n", path);
		return;
	}
	fprintf(f, "P6\n%d %d\n255\n", winW, winH);
	fwrite(screen.data(), 1, screen.size(), f);
	fclose(f);

	printf("%-26s zoom %d  pad %3d,%3d %3dx%d  (window %dx%d)\n",
	       path, zoom, px, py, pw, ph, winW, winH);
}

void setPicture(int w, int h)
{
	W	  = w;
	H	  = h;
	PITCH = w * 4;
}

// Where the style puts the pad on the picture in use.  Asks the drawing itself
// rather than repeating the arithmetic, so the test cannot drift from it.
PadLayout place(const OsdPadStyle &style)
{
	return layoutPad(style, W, H);
}

void report(const char *name, const OsdPadStyle &style)
{
	const PadLayout p = place(style);
	printf("%-22s picture %3dx%3d  x=%3d%% y=%3d%%  ->  %3d,%3d  %3dx%3d  scale %.2f\n",
	       name, W, H, style.xPercent, style.yPercent, p.x, p.y, p.w, p.h, p.scale);
}

} // namespace

int main()
{
	osdGraphicalInput = true;
	osdPadStyleDefaults(osdPadStyle);

	// Buttons for the picture: the user holds A and Right, the game also
	// receives B (turned on by something else), and the movie cancels L.
	joypadButtons[0] = BUTTON_MASK_A | BUTTON_MASK_RIGHT | BUTTON_MASK_L;
	g_gamePad		 = BUTTON_MASK_A | BUTTON_MASK_RIGHT | BUTTON_MASK_B;

	// --- 1. the defaults --------------------------------------------------
	// 98% of the room left over is the bottom right corner with a couple of
	// pixels of margin: 240 - 92 = 148, of which 98% is 145.
	clearBuffer();
	report("defaults", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_default.ppm");

	// Probe points: one per control, so the test says what each one came out
	// as instead of relying on someone looking at the picture.  The defaults
	// are at scale 1, so the design offsets apply as they are.
	const PadLayout home = place(osdPadStyle);
	const int ox		 = home.x;
	const int oy		 = home.y;
	struct Probe { const char *name; int x, y; };
	const Probe probes[] = {
		{ "L shoulder",   ox + 13, oy + 6  },
		{ "R shoulder",   ox + 79, oy + 6  },
		{ "dpad up",      ox + 26, oy + 13 },
		{ "dpad down",    ox + 26, oy + 34 },
		{ "dpad left",    ox + 16, oy + 24 },
		{ "dpad right",   ox + 35, oy + 24 },
		{ "dpad centre",  ox + 26, oy + 24 },
		{ "A",            ox + 79, oy + 19 },
		{ "B",            ox + 67, oy + 30 },
		{ "select",       ox + 42, oy + 40 },
		{ "start",        ox + 58, oy + 40 },
		// Edge of the cross: a couple of pixels in from its left end.  This is
		// the one that says the D-pad has an outline at all.
		{ "dpad edge",    ox + 12, oy + 24 },
	};

	for (int i = 0; i < (int)(sizeof(probes) / sizeof(probes[0])); ++i)
	{
		const unsigned v = pixelAt(probes[i].x, probes[i].y);
		const int b = ((v >> systemBlueShift) & 0x1F) << 3;
		const int g = ((v >> systemGreenShift) & 0x1F) << 3;
		const int r = ((v >> systemRedShift) & 0x1F) << 3;
		printf("%-12s rgb(%3d,%3d,%3d)\n", probes[i].name, r, g, b);
	}

	// --- 2. centred, bigger, thicker outline ------------------------------
	// 50% means the pad's own middle sits on the picture's middle: the room is
	// 240 - 138 = 102, half of which is 51, not 120.
	clearBuffer();
	osdPadStyle.xPercent = 50;
	osdPadStyle.yPercent = 50;
	osdPadStyle.width	 = 138;
	osdPadStyle.outline	 = 2;
	report("centred 138 wide", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_large.ppm");

	// --- 3. top left corner, small, faint, no outline ----------------------
	clearBuffer();
	osdPadStyle.xPercent = 0;
	osdPadStyle.yPercent = 0;
	osdPadStyle.width	 = 60;
	osdPadStyle.outline	 = 0;
	osdPadStyle.opacity	 = 12;
	report("corner 60 wide", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_faint.ppm");

	// --- 4. the same percentages on a GB picture ---------------------------
	// The place is the same - bottom right corner - but the pixels are not:
	// the room is 160 - 92 = 68 wide, so 98% is 67 rather than 145.  The
	// second line runs the centred style on the same picture.
	setPicture(160, 144);
	clearBuffer();
	osdPadStyleDefaults(osdPadStyle);
	report("GB, defaults", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_gb.ppm");

	clearBuffer();
	osdPadStyle.xPercent = 50;
	osdPadStyle.yPercent = 50;
	report("GB, centred", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_gb_centre.ppm");

	// --- 5. a size chosen on a GBA game, shown on a GB picture -------------
	// 240 wide cannot fit in 160, so the drawing has to shrink itself and stay
	// inside; there is no room left to move in, so the position collapses to
	// the picture's own corner instead of running off it.
	osdPadStyleDefaults(osdPadStyle);
	osdPadStyle.width = 240;
	report("GB, 240 wide", osdPadStyle);
	clearBuffer();
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_gb_wide.ppm");

	// --- 6. what the opacity setting actually produces ---------------------
	// It is the alpha of an idle button rather than a multiplier, so the
	// numbers below are the whole of that promise: 25 has to reproduce the
	// alphas the drawing was designed with, 100 has to be solid, and nothing
	// in between may saturate early.
	setPicture(240, 160);
	printf("\nopacity  idle fill  idle edge  body edge  held fill  held edge\n");
	const int steps[] = { 0, 12, 25, 50, 75, 100 };
	for (int i = 0; i < (int)(sizeof(steps) / sizeof(steps[0])); ++i)
	{
		printf("%7d%%  %9d  %9d  %9d  %9d  %9d\n", steps[i],
		       scaleAlpha(ALPHA_IDLE_FILL, steps[i]), scaleAlpha(ALPHA_IDLE_EDGE, steps[i]),
		       scaleAlpha(ALPHA_BODY_EDGE, steps[i]), scaleAlpha(ALPHA_HELD_FILL, steps[i]),
		       scaleAlpha(ALPHA_HELD_EDGE, steps[i]));
	}

	// And one render at the top of the range, where the pad covers the game
	// completely: the point is to see that the buttons are still buttons (the
	// fill/outline arrangement survives) and that the frame around them is
	// white rather than the near-black it was.
	osdPadStyleDefaults(osdPadStyle);
	osdPadStyle.opacity = 100;
	clearBuffer();
	report("opacity 100", osdPadStyle);
	osdDrawInputDisplay(g_buffer.data(), PITCH, W, H);
	writePpm("pad_solid.ppm");

	// --- 7. where the pad is drawn -----------------------------------------
	// The same style, the same window, the same 4x picture; only the placement
	// differs.  A width of 60 is the setting that made the in-picture drawing
	// look like blocks: at 4x, one emulated pixel is a 4x4 square on the
	// monitor, and the pad is only 60 of them across.
	osdPadStyleDefaults(osdPadStyle);
	osdPadStyle.width = 60;
	report("60 wide, in picture", osdPadStyle);
	renderWindow("pad_window_picture.ppm", false);
	renderWindow("pad_window_screen.ppm", true);

	return 0;
}
