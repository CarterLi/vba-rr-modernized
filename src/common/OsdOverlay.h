// OsdOverlay.h: the optional on-screen graphics VBA draws over the finished
// picture, shared by every display backend.
//
// The one item so far is the graphical input display: a top-down drawing of the
// pad with the buttons lit according to what the user is holding and what the
// game is actually receiving.  It is drawn into the emulator's own frame, after
// the Lua canvas has been composited, so it appears in every backend (GDI,
// DirectDraw, D3D9, D3D11, OpenGL, OpenGL3, WGPU) without any of them knowing
// about it.  That also means it is scaled and filtered along with the game, the
// same trade the Lua canvas makes.
//
// The three colours are DeSmuME's and mean the same thing here:
//
//   black  the button went to the game and the user is holding it
//   red    only the game got it (a movie or a script turned it on)
//   green  only the user is holding it (a movie turned it off again)
//
// The difference from DeSmuME is how "what the game got" is derived: it XORS
// the movie input onto the physical pad rather than replacing it, so a button
// the movie cancels reads as green rather than merely absent.
#ifndef VBA_OSD_OVERLAY_H
#define VBA_OSD_OVERLAY_H

#include "../Port.h"

// Set from the Tools menu; kept in the config as hud_graphicalInput.
extern bool osdGraphicalInput;

// Smallest width the pad may be given.  Below this the buttons are a couple of
// pixels across and stop reading as a pad, so both the drawing and the settings
// dialog hold the width to it.
#define OSD_PAD_MIN_WIDTH 24

// Where the pad goes and how it is drawn.
//
// The position is a percentage rather than a pixel count because the picture
// is not always the same size: 240x160 for GBA, 160x144 for GB, and a backend
// may blow either up by any factor.  0% puts the pad against the left/top edge
// of the picture, 100% against the right/bottom one and 50% centres it, so one
// setting means "the corner" or "the middle" on either system.  The pixels it
// works out to are computed per frame from the picture actually in use.
//
// `width` fixes the size of the whole pad in pixels of that picture and the
// height follows from the shape it is drawn at (92:46), so the drawing never
// stretches.  `outline` is the stroke width in the same units the 92 pixel wide
// pad was designed in - 0 leaves every button as a wash with no edge.
//
// `opacity` is how solid an unpressed button is, as a percentage: 100 is a
// solid button, 0 hides the pad.  The other parts of the drawing keep the
// relation they have with it, so the whole pad fades together; at the 25% the
// defaults use, the picture shows through an idle button about three quarters,
// which is what keeps the pad from hiding the game.  Note this is the alpha of
// the *fill*: the outline is always a little stronger than that, as it should
// be to read at all.
struct OsdPadStyle
{
	int xPercent; // 0 = left edge, 100 = right edge, 50 = centred
	int yPercent; // 0 = top edge, 100 = bottom edge, 50 = centred
	int width;    // pixels of the picture; 92 is the designed size
	int outline;  // 1 is the designed stroke
	int opacity;  // percent, 0..100: alpha of an idle button
	int screen;   // 0 = into the picture, 1 = on the screen
};

extern OsdPadStyle osdPadStyle;

// The values a fresh install starts with: bottom right corner, designed size,
// designed stroke, the faint wash the pad is meant to be.  Called once from
// VBAApp::loadSettings and by the dialog's Reset button.
void osdPadStyleDefaults(OsdPadStyle &style);

// Clamps a style to the ranges the dialog and the drawing both accept, so a
// hand-edited config file cannot ask for a negative width or a 500% opacity.
void osdPadStyleClamp(OsdPadStyle &style);

// Draws the pad over the frame.  `data` points at the first pixel of the
// emulator's picture - the same buffer and pitch systemRenderLua() is handed -
// and `width`/`height` are its size in pixels.  Does nothing when the display
// is turned off, when the ROM is not running, when the pad was moved to the
// screen (see osdPadOnScreen()), or when the depth is one the pixel reader does
// not know (which is only possible if a backend sets systemColorDepth to
// something other than 16, 24 or 32).
void osdDrawInputDisplay(uint8 *data, int pitch, int width, int height);

// True when the pad is turned on and asked to be drawn on the screen rather
// than into the picture.  Those two placements differ in exactly one way that
// matters: a pad drawn into the picture is a handful of emulated pixels blown
// up with the rest of the game, so at the smaller width settings it arrives on
// the monitor as blocks; one drawn on the screen is laid out in window pixels
// and stays smooth at every size.  The cost is the same one the "On Screen"
// text mode pays: it is not part of the emulated picture, so it does not reach
// an AVI dump.
bool osdPadOnScreen();

// Draws the pad into an overlay layer instead of into the picture: `bgra` is a
// top-down 32bpp buffer - the DIB every backend already keeps for the On
// Screen text - and `destX/Y/W/H` is where the picture sits in it, with
// `picW/picH` the emulated picture's own size.  The style's percentages and its
// width are in emulated pixels, so destW/picW is what turns them into window
// pixels: the pad ends up the same apparent size as the in-picture drawing, only
// resolved at the window's resolution rather than the picture's.
//
// The buffer is composited, not overwritten: callers clear it first and may
// draw other things into it as well.
void osdDrawInputDisplayOverlay(uint8 *bgra, int pitch, int width, int height,
                                int destX, int destY, int destW, int destH,
                                int picW, int picH);

// Where osdDrawInputDisplayOverlay() puts the pad, i.e. the rectangle it paints
// in the same coordinates `destX/Y` are given in.  False when the pad is off,
// on the picture, or too small to draw.  The renderers that composite the
// overlay themselves need this to blit only the part that changed.
bool osdScreenPadRect(int destX, int destY, int destW, int destH, int picW, int picH,
                      int *x, int *y, int *w, int *h);

#endif // VBA_OSD_OVERLAY_H
