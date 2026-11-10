// OsdOverlay.cpp: see OsdOverlay.h for what this draws and why it lives here
// rather than in one of the display backends.
//
// Everything is rasterised by hand into the emulator's own pixel buffer.  That
// is deliberate: VBA has no vector library, the picture can be 16, 24 or 32
// bits deep, and the seven backends have nothing in common beyond this buffer.
// The shapes are small enough that a 2x2 supersample gives clean edges without
// a full antialiasing pass.

#include <cmath>
#include <cstring>

#include "../Port.h"
#include "OsdOverlay.h"
#include "System.h"
#include "SystemGlobals.h"
#include "inputGlobal.h"

bool osdGraphicalInput = false;

OsdPadStyle osdPadStyle = { 98, 98, 92, 1, 25, 0 };

namespace {

struct Colour
{
	uint8 r, g, b;
};

// The pad's own box, in its design units.  OsdPadStyle::width decides how many
// pixels of the picture that ends up being, and every coordinate below is
// written against this box, so one set of numbers covers the default size and
// anything the user picks.
//
// The box is a little under half of a 240 wide picture, which puts it in a
// corner without eating the middle of the game.
const int PAD_W = 92;
const int PAD_H = 46;

struct Target
{
	uint8 *data;
	int	   pitch;
	int	   width;
	int	   height;
	int	   bytesPerPixel;

	// Set for the on screen overlay layer: 32bpp BGRA with straight alpha,
	// composited over whatever is already in the buffer instead of replacing
	// the pixels of an opaque picture.
	bool straightAlpha;

	uint8 *at(int x, int y) const
	{
		return data + (size_t)y * (size_t)pitch + (size_t)x * (size_t)bytesPerPixel;
	}
};

// VBA stores every depth as 5 bits per channel; getColor32()/setColor32() in
// lua-engine.cpp read and write the 32 bit form the same way, so the picture is
// not 8-8-8 even when the pitch says four bytes.
bool readPixel(const uint8 *p, Colour &c)
{
	switch (systemColorDepth)
	{
	case 16:
	{
		const u16 v = *(const u16 *)p;
		c.b			= (uint8)(((v >> systemBlueShift) & 0x1F) << 3);
		c.g			= (uint8)(((v >> systemGreenShift) & 0x1F) << 3);
		c.r			= (uint8)(((v >> systemRedShift) & 0x1F) << 3);
		return true;
	}
	case 24:
		// The byte order follows the channel shifts, the same test setColor24()
		// makes.
		if (systemRedShift > systemBlueShift)
		{
			c.b = p[0];
			c.g = p[1];
			c.r = p[2];
		}
		else
		{
			c.r = p[0];
			c.g = p[1];
			c.b = p[2];
		}
		return true;
	case 32:
	{
		const u32 v = *(const u32 *)p;
		c.b			= (uint8)(((v >> systemBlueShift) & 0x1F) << 3);
		c.g			= (uint8)(((v >> systemGreenShift) & 0x1F) << 3);
		c.r			= (uint8)(((v >> systemRedShift) & 0x1F) << 3);
		return true;
	}
	default:
		return false;
	}
}

void writePixel(uint8 *p, const Colour &c)
{
	switch (systemColorDepth)
	{
	case 16:
		*(u16 *)p = (u16)(((((u16)c.b >> 3) & 0x1F) << systemBlueShift) |
		                  ((((u16)c.g >> 3) & 0x1F) << systemGreenShift) |
		                  ((((u16)c.r >> 3) & 0x1F) << systemRedShift));
		break;
	case 24:
		if (systemRedShift > systemBlueShift)
		{
			p[0] = c.b;
			p[1] = c.g;
			p[2] = c.r;
		}
		else
		{
			p[0] = c.r;
			p[1] = c.g;
			p[2] = c.b;
		}
		break;
	case 32:
		*(u32 *)p = ((((u32)c.b >> 3) & 0x1F) << systemBlueShift) |
		            ((((u32)c.g >> 3) & 0x1F) << systemGreenShift) |
		            ((((u32)c.r >> 3) & 0x1F) << systemRedShift);
		break;
	default:
		break;
	}
}

// Straight alpha over, for the overlay layer.  That buffer starts out fully
// transparent, so a shape cannot replace what is under it: two buttons whose
// washes overlap have to add up rather than the later one cutting a hole in the
// former.  The channels are in the DIB's order, which is B, G, R, A.
void blendOver(uint8 *p, const Colour &src, int alpha)
{
	const int dstA = p[3];
	const int keep = 255 - alpha;
	const int outA = alpha + dstA * keep / 255;

	if (outA <= 0)
	{
		p[3] = 0;
		return;
	}

	p[0] = (uint8)((src.b * alpha + p[0] * dstA * keep / 255) / outA);
	p[1] = (uint8)((src.g * alpha + p[1] * dstA * keep / 255) / outA);
	p[2] = (uint8)((src.r * alpha + p[2] * dstA * keep / 255) / outA);
	p[3] = (uint8)outA;
}

void blendAt(const Target &t, uint8 *p, const Colour &src, int alpha)
{
	if (alpha <= 0)
		return;

	if (t.straightAlpha)
	{
		blendOver(p, src, alpha);
		return;
	}

	if (alpha >= 255)
	{
		writePixel(p, src);
		return;
	}

	Colour dst;
	if (!readPixel(p, dst))
		return;

	Colour out;
	out.r = (uint8)((src.r * alpha + dst.r * (255 - alpha)) / 255);
	out.g = (uint8)((src.g * alpha + dst.g * (255 - alpha)) / 255);
	out.b = (uint8)((src.b * alpha + dst.b * (255 - alpha)) / 255);
	writePixel(p, out);
}

// A point's distance from the rounded rectangle it is being tested against is
// the distance from the nearest point on the inner rectangle, which is what
// makes the four corners round and everything else square.
bool insideRoundRect(double px, double py, double x, double y, double w, double h, double radius)
{
	if (px < x || py < y || px >= x + w || py >= y + h)
		return false;

	if (radius <= 0.0)
		return true;

	const double clampedX = (px < x + radius) ? x + radius : ((px > x + w - radius) ? x + w - radius : px);
	const double clampedY = (py < y + radius) ? y + radius : ((py > y + h - radius) ? y + h - radius : py);

	const double dx = px - clampedX;
	const double dy = py - clampedY;

	return dx * dx + dy * dy <= radius * radius;
}

// Maps the design box onto the picture: `ox`/`oy` place its top left corner and
// `s` scales every coordinate and length.  The drawing below is written in
// design units and goes through this, so changing the size moves one number.
struct Scale
{
	double ox, oy, s;

	double x(double v) const { return ox + v * s; }
	double y(double v) const { return oy + v * s; }
	double l(double v) const { return v * s; }
};

// The alpha an idle button is filled at when the style's opacity is at the
// value below, and the alpha everything else in the drawing was designed
// against.  They are the numbers the pad had before its opacity was settable,
// and the idle fill is 24% of opaque, i.e. what "25%" means.
const int ALPHA_IDLE_FILL = 62;
const int ALPHA_IDLE_EDGE = 175;
const int ALPHA_BODY_EDGE = 130;
const int ALPHA_HELD_FILL = 205;
const int ALPHA_HELD_EDGE = 235;

// The opacity the drawing was designed at.  At this setting every alpha above
// comes out exactly as written.
const int OSD_PAD_DESIGN_OPACITY = 25;

// One of the designed alphas, moved to the opacity the user picked.
//
// The style's opacity is the alpha of an idle button, so 100 has to be a solid
// button.  Up to the design point the alphas are simply scaled, which fades the
// pad out without changing it.  Above it they are pulled towards opaque instead
// of multiplied: multiplying would saturate the outline and the pressed
// colours while the idle fill was still half transparent, and the pad would
// stop looking like itself long before it was fully solid.  This way every part
// arrives at 255 at exactly 100%.
int scaleAlpha(int alpha, int opacity)
{
	if (opacity <= 0)
		return 0;

	if (opacity <= OSD_PAD_DESIGN_OPACITY)
		return alpha * opacity / OSD_PAD_DESIGN_OPACITY;

	const int t = (opacity - OSD_PAD_DESIGN_OPACITY) * 255 / (100 - OSD_PAD_DESIGN_OPACITY);
	return alpha + (255 - alpha) * t / 255;
}

// Where the pad ends up on a picture of the given size: the scale both axes
// share, its size, and its top left corner in pixels.  Kept apart from the
// drawing so the raster test can ask where a style lands without drawing it.
struct PadLayout
{
	double scale;
	int	   x, y; // top left corner, in pixels of the picture
	int	   w, h; // on-screen size, in pixels
};

// Turns a percentage into a pixel offset by looking at the room the pad has to
// move in - the picture minus the pad - and not at the picture itself.  That is
// what makes 0% the edge, 100% the opposite edge and 50% the pad's own centre
// sitting on the picture's centre, rather than its left edge there.
int placePercent(int percent, int extent, int size)
{
	const int room = extent - size;

	if (room <= 0)
		return 0;

	return (int)lround(percent * room / 100.0);
}

// `zoom` is how many window pixels one emulated pixel is worth.  Drawing into
// the picture passes 1, so the width comes out as the style asks for; the on
// screen placement passes the picture's scale, which is what turns the same
// style into the same apparent size at the window's resolution.
PadLayout layoutPadZoom(const OsdPadStyle &style, int width, int height, double zoom)
{
	PadLayout out = { 1.0, 0, 0, 0, 0 };

	// One scale for both axes, so the pad keeps its shape at every size.  The
	// width is what the user picked; it is only reduced when the picture
	// cannot hold it, which happens when a size chosen on a GBA game is used
	// on a GB one.
	double s = style.width * zoom / (double)PAD_W;
	if (PAD_W * s > width)
		s = width / (double)PAD_W;
	if (PAD_H * s > height)
		s = height / (double)PAD_H;

	out.scale = s;
	out.w	  = (int)lround(PAD_W * s);
	out.h	  = (int)lround(PAD_H * s);

	// A pad that does not fit at all is no pad; the callers decide the smallest
	// one worth drawing, which is a different number on the picture (emulated
	// pixels) and on the screen (window pixels).
	if (out.w < 1 || out.h < 1 || out.w > width || out.h > height)
		return out;

	out.x = placePercent(style.xPercent, width, out.w);
	out.y = placePercent(style.yPercent, height, out.h);

	return out;
}

PadLayout layoutPad(const OsdPadStyle &style, int width, int height)
{
	return layoutPadZoom(style, width, height, 1.0);
}

void fillRoundRect(const Target &t, double x, double y, double w, double h, double radius,
                   const Colour &c, int alpha)
{
	if (w <= 0.0 || h <= 0.0)
		return;

	int x0 = (int)floor(x);
	int y0 = (int)floor(y);
	int x1 = (int)ceil(x + w);
	int y1 = (int)ceil(y + h);

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > t.width)
		x1 = t.width;
	if (y1 > t.height)
		y1 = t.height;

	for (int py = y0; py < y1; ++py)
	{
		for (int px = x0; px < x1; ++px)
		{
			// 2x2 samples per pixel: four coverage levels instead of one, which
			// is enough for edges this small.
			int hits = 0;
			for (int sy = 0; sy < 2; ++sy)
			{
				for (int sx = 0; sx < 2; ++sx)
				{
					if (insideRoundRect(px + 0.25 + sx * 0.5, py + 0.25 + sy * 0.5, x, y, w, h, radius))
						++hits;
				}
			}

			if (hits)
				blendAt(t, t.at(px, py), c, alpha * hits / 4);
		}
	}
}

// Outline only.  The whole point of this one is that it leaves the inside
// alone, so an unpressed button costs a couple of pixels of the game's picture
// instead of a filled shape.
void strokeRoundRect(const Target &t, double x, double y, double w, double h, double radius,
                     double lineWidth, const Colour &c, int alpha)
{
	if (w <= 0.0 || h <= 0.0 || lineWidth <= 0.0)
		return;

	const double innerX = x + lineWidth;
	const double innerY = y + lineWidth;
	const double innerW = w - lineWidth * 2.0;
	const double innerH = h - lineWidth * 2.0;
	const double innerR = (radius > lineWidth) ? radius - lineWidth : 0.0;

	int x0 = (int)floor(x);
	int y0 = (int)floor(y);
	int x1 = (int)ceil(x + w);
	int y1 = (int)ceil(y + h);

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > t.width)
		x1 = t.width;
	if (y1 > t.height)
		y1 = t.height;

	for (int py = y0; py < y1; ++py)
	{
		for (int px = x0; px < x1; ++px)
		{
			int hits = 0;
			for (int sy = 0; sy < 2; ++sy)
			{
				for (int sx = 0; sx < 2; ++sx)
				{
					const double fx = px + 0.25 + sx * 0.5;
					const double fy = py + 0.25 + sy * 0.5;

					if (!insideRoundRect(fx, fy, x, y, w, h, radius))
						continue;

					if (innerW > 0.0 && innerH > 0.0 && insideRoundRect(fx, fy, innerX, innerY, innerW, innerH, innerR))
						continue;

					++hits;
				}
			}

			if (hits)
				blendAt(t, t.at(px, py), c, alpha * hits / 4);
		}
	}
}

void strokeCircle(const Target &t, double cx, double cy, double radius, double lineWidth,
                  const Colour &c, int alpha)
{
	if (radius <= 0.0 || lineWidth <= 0.0)
		return;

	const double inner = (radius > lineWidth) ? radius - lineWidth : 0.0;

	int x0 = (int)floor(cx - radius);
	int y0 = (int)floor(cy - radius);
	int x1 = (int)ceil(cx + radius);
	int y1 = (int)ceil(cy + radius);

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > t.width)
		x1 = t.width;
	if (y1 > t.height)
		y1 = t.height;

	for (int py = y0; py < y1; ++py)
	{
		for (int px = x0; px < x1; ++px)
		{
			int hits = 0;
			for (int sy = 0; sy < 2; ++sy)
			{
				for (int sx = 0; sx < 2; ++sx)
				{
					const double dx	 = px + 0.25 + sx * 0.5 - cx;
					const double dy	 = py + 0.25 + sy * 0.5 - cy;
					const double dist = dx * dx + dy * dy;

					if (dist > radius * radius)
						continue;
					if (dist <= inner * inner)
						continue;

					++hits;
				}
			}

			if (hits)
				blendAt(t, t.at(px, py), c, alpha * hits / 4);
		}
	}
}

void fillCircle(const Target &t, double cx, double cy, double radius, const Colour &c, int alpha)
{
	if (radius <= 0.0)
		return;

	int x0 = (int)floor(cx - radius);
	int y0 = (int)floor(cy - radius);
	int x1 = (int)ceil(cx + radius);
	int y1 = (int)ceil(cy + radius);

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > t.width)
		x1 = t.width;
	if (y1 > t.height)
		y1 = t.height;

	for (int py = y0; py < y1; ++py)
	{
		for (int px = x0; px < x1; ++px)
		{
			int hits = 0;
			for (int sy = 0; sy < 2; ++sy)
			{
				for (int sx = 0; sx < 2; ++sx)
				{
					const double dx = px + 0.25 + sx * 0.5 - cx;
					const double dy = py + 0.25 + sy * 0.5 - cy;
					if (dx * dx + dy * dy <= radius * radius)
						++hits;
				}
			}

			if (hits)
				blendAt(t, t.at(px, py), c, alpha * hits / 4);
		}
	}
}

// Outline of the D-pad's cross, which is one shape and not four buttons: the
// two bars are tested as a union so no seam is drawn where they meet, and the
// inner test shrinks each bar by the stroke width so only the edge is painted.
// Stroking the four arms separately would draw a line through the middle of the
// cross, which is exactly what the press fills are laid out to avoid.
void strokeCross(const Target &t, double cx, double cy, double span, double arm, double corner,
                 double lineWidth, const Colour &c, int alpha)
{
	if (span <= 0.0 || arm <= 0.0 || lineWidth <= 0.0)
		return;

	const double halfArm = arm * 0.5;

	// Horizontal bar, vertical bar, then the same two shrunk by the stroke.
	const double hx = cx - span, hy = cy - halfArm;
	const double vx = cx - halfArm, vy = cy - span;
	const double outW = span * 2.0, outH = arm;
	const double inW = outW - lineWidth * 2.0;
	const double inH = outH - lineWidth * 2.0;
	const double inCorner = (corner > lineWidth) ? corner - lineWidth : 0.0;
	const bool hasInner = (inW > 0.0 && inH > 0.0);

	int x0 = (int)floor(cx - span);
	int y0 = (int)floor(cy - span);
	int x1 = (int)ceil(cx + span);
	int y1 = (int)ceil(cy + span);

	if (x0 < 0)
		x0 = 0;
	if (y0 < 0)
		y0 = 0;
	if (x1 > t.width)
		x1 = t.width;
	if (y1 > t.height)
		y1 = t.height;

	for (int py = y0; py < y1; ++py)
	{
		for (int px = x0; px < x1; ++px)
		{
			int hits = 0;
			for (int sy = 0; sy < 2; ++sy)
			{
				for (int sx = 0; sx < 2; ++sx)
				{
					const double fx = px + 0.25 + sx * 0.5;
					const double fy = py + 0.25 + sy * 0.5;

					const bool outer = insideRoundRect(fx, fy, hx, hy, outW, outH, corner) ||
					                   insideRoundRect(fx, fy, vx, vy, outH, outW, corner);

					if (!outer)
						continue;

					if (hasInner &&
					    (insideRoundRect(fx, fy, hx + lineWidth, hy + lineWidth, inW, inH, inCorner) ||
					     insideRoundRect(fx, fy, vx + lineWidth, vy + lineWidth, inH, inW, inCorner)))
						continue;

					++hits;
				}
			}

			if (hits)
				blendAt(t, t.at(px, py), c, alpha * hits / 4);
		}
	}
}

// What one button is doing, from the pair of pads.
enum PressState
{
	PRESS_NONE,
	PRESS_GAME_ONLY,
	PRESS_USER_ONLY,
	PRESS_BOTH
};

PressState stateFor(u32 userPad, u32 gamePad, u32 mask)
{
	const bool user = (userPad & mask) != 0;
	const bool game = (gamePad & mask) != 0;

	if (user && game)
		return PRESS_BOTH;
	if (game)
		return PRESS_GAME_ONLY;
	if (user)
		return PRESS_USER_ONLY;
	return PRESS_NONE;
}

Colour faceColour(PressState state)
{
	Colour c;

	switch (state)
	{
	case PRESS_BOTH:
		c.r = 26;
		c.g = 26;
		c.b = 30;      // black: held and received
		break;
	case PRESS_GAME_ONLY:
		c.r = 226;
		c.g = 48;
		c.b = 44;      // red: the game got it, the user is not holding it
		break;
	case PRESS_USER_ONLY:
		c.r = 44;
		c.g = 208;
		c.b = 92;      // green: the user holds it, the game is not getting it
		break;
	default:
		c.r = 232;
		c.g = 234;
		c.b = 238;     // idle
		break;
	}

	return c;
}

// A button face.  At rest it is a faint wash plus an outline, which costs the
// game underneath very little; once it is pressed the fill goes nearly solid so
// the state still reads at a glance.  Colouring every button solid all the time
// would hide a quarter of the picture for no reason, since most of them are up
// most of the time.
void drawButton(const Target &t, double x, double y, double w, double h, double radius,
                PressState state, double lineWidth, int opacity)
{
	const Colour idle = faceColour(PRESS_NONE);

	if (state == PRESS_NONE)
	{
		fillRoundRect(t, x, y, w, h, radius, idle, scaleAlpha(ALPHA_IDLE_FILL, opacity));
		strokeRoundRect(t, x, y, w, h, radius, lineWidth, idle, scaleAlpha(ALPHA_IDLE_EDGE, opacity));
		return;
	}

	fillRoundRect(t, x, y, w, h, radius, faceColour(state), scaleAlpha(ALPHA_HELD_FILL, opacity));
	strokeRoundRect(t, x, y, w, h, radius, lineWidth, faceColour(state), scaleAlpha(ALPHA_HELD_EDGE, opacity));
}

void drawRoundButton(const Target &t, double cx, double cy, double radius, PressState state,
                     double lineWidth, int opacity)
{
	const Colour idle = faceColour(PRESS_NONE);

	if (state == PRESS_NONE)
	{
		fillCircle(t, cx, cy, radius, idle, scaleAlpha(ALPHA_IDLE_FILL, opacity));
		strokeCircle(t, cx, cy, radius, lineWidth, idle, scaleAlpha(ALPHA_IDLE_EDGE, opacity));
		return;
	}

	fillCircle(t, cx, cy, radius, faceColour(state), scaleAlpha(ALPHA_HELD_FILL, opacity));
	strokeCircle(t, cx, cy, radius, lineWidth, faceColour(state), scaleAlpha(ALPHA_HELD_EDGE, opacity));
}

} // namespace

// The drawing itself: one set of shapes in design units, mapped onto whichever
// target is handed in.  Both placements call it - the picture, and the on
// screen overlay - so the pad cannot end up as two different drawings.
static void drawPad(const Target &t, const OsdPadStyle &style, const PadLayout &layout)
{
	// What the user is holding, and what the game receives.  The latter has to
	// come from systemGetJoypadButtons() rather than systemGetJoypad(): the
	// cores put their speedup/capture/gameshark flags through the same global
	// the buttons use, shifted down to bits 0-2, so the plain accessor reports
	// A held for as long as speedup is (see System.cpp).
	const int pad		   = systemGetDefaultJoypad();
	const u32 userPad	   = joypadButtons[pad];
	const u32 gamePad	   = systemGetJoypadButtons(pad);

	const Scale m = { (double)layout.x, (double)layout.y, layout.scale };
	const double lineWidth = style.outline * layout.scale;
	const int opacity	   = style.opacity;

	// Outline only, no fill: the plate used to darken the whole box, and that
	// hid more of the game than the buttons ever did.  The edge is the same
	// white the buttons rest at rather than the near-black it started as: over
	// a dark scene a black frame simply disappeared, and it read as a picture
	// border rather than as part of the pad.
	const Colour body = { 232, 234, 238 };

	strokeRoundRect(t, m.x(0.0), m.y(0.0), m.l(PAD_W), m.l(PAD_H), m.l(9.0),
	                lineWidth, body, scaleAlpha(ALPHA_BODY_EDGE, opacity));

	// Shoulder buttons: L on the left, R on the right.
	drawButton(t, m.x(3.0), m.y(3.0), m.l(20.0), m.l(6.0), m.l(3.0),
	           stateFor(userPad, gamePad, BUTTON_MASK_L), lineWidth, opacity);
	drawButton(t, m.x(69.0), m.y(3.0), m.l(20.0), m.l(6.0), m.l(3.0),
	           stateFor(userPad, gamePad, BUTTON_MASK_R), lineWidth, opacity);

	// D-pad.  The whole cross is laid down first and each direction is painted
	// over it, which is what keeps the middle from turning into a different
	// colour from all four arms when one of them lights up.  The outline is
	// drawn once around the union of the two bars, after the fills, so the arms
	// gain an edge here exactly like every other button has.
	const double dpadX  = 21.5;
	const double dpadY  = 20.0;
	const double arm    = 9.0;
	const double reach  = 10.0;
	const double corner = 2.0;

	const Colour idleDpad = faceColour(PRESS_NONE);

	fillRoundRect(t, m.x(dpadX), m.y(dpadY - reach), m.l(arm), m.l(reach), m.l(corner),
	              idleDpad, scaleAlpha(ALPHA_IDLE_FILL, opacity));
	fillRoundRect(t, m.x(dpadX), m.y(dpadY + arm), m.l(arm), m.l(reach), m.l(corner),
	              idleDpad, scaleAlpha(ALPHA_IDLE_FILL, opacity));
	fillRoundRect(t, m.x(dpadX - reach), m.y(dpadY), m.l(reach), m.l(arm), m.l(corner),
	              idleDpad, scaleAlpha(ALPHA_IDLE_FILL, opacity));
	fillRoundRect(t, m.x(dpadX + arm), m.y(dpadY), m.l(reach), m.l(arm), m.l(corner),
	              idleDpad, scaleAlpha(ALPHA_IDLE_FILL, opacity));
	fillRoundRect(t, m.x(dpadX), m.y(dpadY), m.l(arm), m.l(arm), m.l(1.0),
	              idleDpad, scaleAlpha(ALPHA_IDLE_FILL, opacity));

	struct Arm
	{
		double x, y, w, h;
		u32    mask;
	};

	const Arm arms[4] = {
		{ dpadX, dpadY - reach, arm, reach, BUTTON_MASK_UP },
		{ dpadX, dpadY + arm, arm, reach, BUTTON_MASK_DOWN },
		{ dpadX - reach, dpadY, reach, arm, BUTTON_MASK_LEFT },
		{ dpadX + arm, dpadY, reach, arm, BUTTON_MASK_RIGHT }
	};

	for (int i = 0; i < 4; ++i)
	{
		const PressState state = stateFor(userPad, gamePad, arms[i].mask);
		if (state != PRESS_NONE)
			fillRoundRect(t, m.x(arms[i].x), m.y(arms[i].y), m.l(arms[i].w), m.l(arms[i].h),
			              m.l(corner), faceColour(state), scaleAlpha(ALPHA_HELD_FILL, opacity));
	}

	// Outline of the cross.  26, 24.5 is its middle: the cross runs from
	// dpadX - reach to dpadX + arm + reach (11.5 to 40.5), so the centre is 26
	// and half the span is 14.5; the same sums in y give 24.5.
	strokeCross(t, m.x(26.0), m.y(24.5), m.l(14.5), m.l(arm), m.l(corner),
	            lineWidth, idleDpad, scaleAlpha(ALPHA_IDLE_EDGE, opacity));

	// A and B, at GBA positions: A up and to the right, B below and left.
	drawRoundButton(t, m.x(79.0), m.y(19.0), m.l(5.5),
	                stateFor(userPad, gamePad, BUTTON_MASK_A), lineWidth, opacity);
	drawRoundButton(t, m.x(67.0), m.y(30.0), m.l(5.5),
	                stateFor(userPad, gamePad, BUTTON_MASK_B), lineWidth, opacity);

	// Select on the left, Start on the right, like the real thing.
	drawButton(t, m.x(36.0), m.y(38.0), m.l(12.0), m.l(4.0), m.l(2.0),
	           stateFor(userPad, gamePad, BUTTON_MASK_SELECT), lineWidth, opacity);
	drawButton(t, m.x(52.0), m.y(38.0), m.l(12.0), m.l(4.0), m.l(2.0),
	           stateFor(userPad, gamePad, BUTTON_MASK_START), lineWidth, opacity);
}

bool osdPadOnScreen()
{
	return osdGraphicalInput && osdPadStyle.screen != 0;
}

void osdDrawInputDisplay(uint8 *data, int pitch, int width, int height)
{
	if (!osdGraphicalInput)
		return;

	// The other placement draws into the overlay layer instead.
	if (osdPadStyle.screen)
		return;

	if (!data || !systemIsEmulating())
		return;

	if (systemColorDepth != 16 && systemColorDepth != 24 && systemColorDepth != 32)
		return;

	Target t;
	t.data		  = data;
	t.pitch		  = pitch;
	t.width		  = width;
	t.height	  = height;
	t.bytesPerPixel = systemColorDepth / 8;
	t.straightAlpha = false;

	OsdPadStyle style = osdPadStyle;
	osdPadStyleClamp(style);

	// The percentages are turned into pixels here, against the picture this
	// frame is being drawn into, so the same setting lands in the same relative
	// place on a 240x160 GBA picture and a 160x144 GB one.
	const PadLayout layout = layoutPad(style, width, height);

	if (layout.w < OSD_PAD_MIN_WIDTH || layout.h < 1)
		return;

	drawPad(t, style, layout);
}

bool osdScreenPadRect(int destX, int destY, int destW, int destH, int picW, int picH,
                      int *x, int *y, int *w, int *h)
{
	if (!osdPadOnScreen() || destW <= 0 || destH <= 0 || picW <= 0 || picH <= 0)
		return false;

	OsdPadStyle style = osdPadStyle;
	osdPadStyleClamp(style);

	const PadLayout layout = layoutPadZoom(style, destW, destH, destW / (double)picW);

	if (layout.w < 1 || layout.h < 1)
		return false;

	if (x != NULL)
		*x = destX + layout.x;
	if (y != NULL)
		*y = destY + layout.y;
	if (w != NULL)
		*w = layout.w;
	if (h != NULL)
		*h = layout.h;

	return true;
}

void osdDrawInputDisplayOverlay(uint8 *bgra, int pitch, int width, int height,
                                int destX, int destY, int destW, int destH,
                                int picW, int picH)
{
	if (!osdPadOnScreen())
		return;

	if (!bgra || width <= 0 || height <= 0)
		return;

	if (destW <= 0 || destH <= 0 || picW <= 0 || picH <= 0)
		return;

	if (!systemIsEmulating())
		return;

	OsdPadStyle style = osdPadStyle;
	osdPadStyleClamp(style);

	// One emulated pixel is destW/picW window pixels here, which is what keeps
	// the pad the same apparent size as the picture it is drawn over - the
	// difference is only that the shapes are resolved on the window's grid
	// instead of the 240x160 one.
	const double zoom = destW / (double)picW;

	PadLayout layout = layoutPadZoom(style, destW, destH, zoom);

	if (layout.w < 1 || layout.h < 1)
		return;

	layout.x += destX;
	layout.y += destY;

	Target t;
	t.data		  = bgra;
	t.pitch		  = pitch;
	t.width		  = width;
	t.height	  = height;
	t.bytesPerPixel = 4;
	t.straightAlpha = true;

	drawPad(t, style, layout);
}

void osdPadStyleDefaults(OsdPadStyle &style)
{
	// Bottom right corner.  98 rather than 100 leaves the box's own outline a
	// pixel or two clear of the picture's edge, where half of it would
	// otherwise be clipped away.
	style.xPercent = 98;
	style.yPercent = 98;
	style.width	   = PAD_W;
	style.outline  = 1;
	style.opacity  = OSD_PAD_DESIGN_OPACITY;
	style.screen   = 0;
}

void osdPadStyleClamp(OsdPadStyle &style)
{
	if (style.width < OSD_PAD_MIN_WIDTH)
		style.width = OSD_PAD_MIN_WIDTH;
	if (style.width > 240)
		style.width = 240;

	if (style.outline < 0)
		style.outline = 0;
	if (style.outline > 4)
		style.outline = 4;

	if (style.opacity < 0)
		style.opacity = 0;
	if (style.opacity > 100)
		style.opacity = 100;

	if (style.screen != 0)
		style.screen = 1;

	// Any percentage is a place on the picture, so there is nothing to pull
	// back into view: out of range simply means the ends of the travel.
	if (style.xPercent < 0)
		style.xPercent = 0;
	if (style.xPercent > 100)
		style.xPercent = 100;
	if (style.yPercent < 0)
		style.yPercent = 0;
	if (style.yPercent > 100)
		style.yPercent = 100;
}
