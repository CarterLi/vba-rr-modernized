#include "stdafx.h"
#include "GdiConfig.h"

#if VBA_ENABLE_GDI

#include <cstdio>

#include "resource.h"
#include "MainWnd.h"
#include "Reg.h"
#include "VBA.h"
#include "TextOverlay.h"

#include "../gba/GBAGlobals.h"
#include "../gb/gbGlobals.h"
#include "../common/SystemGlobals.h"
#include "../common/OsdOverlay.h"
#include "../common/Text.h"
#include "../version.h"

extern u32 RGB_LOW_BITS_MASK;
extern int systemSpeed;
extern int Init_2xSaI(u32);

class GDIDisplay : public IDisplay
{
private:
	u8 *filterData;
	u8  info[sizeof(BITMAPINFOHEADER)+256*sizeof(RGBQUAD)];

	// One offscreen surface for the whole frame, so the picture and the on
	// screen text reach the window in a single blit.  Drawing them straight
	// onto the window lets the compositor sample the surface after the
	// picture is there and before the text is drawn on top of it, and the
	// text - nine TextOut calls per line, an outline and a fill - then shows
	// up as a black outline for one refresh and as nothing for the next.
	// See documentation/highres.md 6.12.
	HDC		m_backDC;
	HBITMAP m_backBitmap;
	HBITMAP m_backOld;
	int		m_backWidth;
	int		m_backHeight;

	bool backBuffer(HDC dc, int width, int height);
	void releaseBackBuffer();

public:
	GDIDisplay();
	virtual ~GDIDisplay();

	virtual bool initialize();
	virtual void cleanup();
	virtual void render(const VideoFrame &frame);
	virtual void clear();
	virtual DISPLAY_TYPE getType() { return GDI; };
	virtual void setOption(const char *, int) {}
};

bool GDIDisplay::backBuffer(HDC dc, int width, int height)
{
	if (m_backDC != NULL && m_backWidth == width && m_backHeight == height)
		return true;

	releaseBackBuffer();

	m_backDC = CreateCompatibleDC(dc);
	if (m_backDC == NULL)
		return false;

	m_backBitmap = CreateCompatibleBitmap(dc, width, height);
	if (m_backBitmap == NULL)
	{
		releaseBackBuffer();
		return false;
	}

	m_backOld	 = (HBITMAP)SelectObject(m_backDC, m_backBitmap);
	m_backWidth	 = width;
	m_backHeight = height;
	return true;
}

void GDIDisplay::releaseBackBuffer()
{
	if (m_backDC != NULL)
	{
		if (m_backOld != NULL)
			SelectObject(m_backDC, m_backOld);
		DeleteDC(m_backDC);
	}
	if (m_backBitmap != NULL)
		DeleteObject(m_backBitmap);

	m_backDC	 = NULL;
	m_backBitmap = NULL;
	m_backOld	 = NULL;
	m_backWidth	 = 0;
	m_backHeight = 0;
}

// Coarse "is there a picture at all" probe: samples a 16x16 grid of the source
// image and counts the samples that are not pure black. Returns -1 on bad input.
static int countVisibleSamples(const u8 *bits, int pitch, int width, int height, int bytesPerPixel)
{
	if (bits == NULL || pitch <= 0 || width <= 0 || height <= 0)
		return -1;

	int visible = 0;

	for (int gy = 0; gy < 16; gy++)
	{
		const u8 *row = bits + (size_t)(gy * (height - 1) / 15) * (size_t)pitch;

		for (int gx = 0; gx < 16; gx++)
		{
			const u8 *pixel = row + (size_t)(gx * (width - 1) / 15) * (size_t)bytesPerPixel;

			if (pixel[0] || pixel[1] || pixel[2])
				visible++;
		}
	}

	return visible;
}

static int calculateShift(u32 mask)
{
	int m = 0;

	while (mask)
	{
		m++;
		mask >>= 1;
	}

	return m-5;
}

GDIDisplay::GDIDisplay()
{
	filterData = (u8 *)malloc(4*16*256*256); // sufficient for 4x filters @ 32bit color depth

	m_backDC	 = NULL;
	m_backBitmap = NULL;
	m_backOld	 = NULL;
	m_backWidth	 = 0;
	m_backHeight = 0;
}

GDIDisplay::~GDIDisplay()
{
	cleanup();
}

void GDIDisplay::cleanup()
{
	releaseBackBuffer();

	if (filterData)
	{
		free(filterData);
		filterData = NULL;
	}
}

bool GDIDisplay::initialize()
{
	CWnd *pWnd = theApp.m_pMainWnd;

	HDC         dc  = GetDC(NULL);
	HBITMAP     hbm = CreateCompatibleBitmap(dc, 1, 1);
	BITMAPINFO *bi  = (BITMAPINFO *)info;
	ZeroMemory(bi, sizeof(info));
	bi->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	GetDIBits(dc, hbm, 0, 1, NULL, (LPBITMAPINFO)info, DIB_RGB_COLORS);
	GetDIBits(dc, hbm, 0, 1, NULL, (LPBITMAPINFO)info, DIB_RGB_COLORS);
	DeleteObject(hbm);
	ReleaseDC(NULL, dc);

	if (bi->bmiHeader.biCompression == BI_BITFIELDS)
	{
		systemColorDepth = bi->bmiHeader.biBitCount;
		if (systemColorDepth == 15)
			systemColorDepth = 16;
		systemRedShift   = calculateShift(*((DWORD *)&bi->bmiColors[0]));
		systemGreenShift = calculateShift(*((DWORD *)&bi->bmiColors[1]));
		systemBlueShift  = calculateShift(*((DWORD *)&bi->bmiColors[2]));
		if (systemColorDepth == 16)
		{
			if (systemGreenShift == 6)
			{
				Init_2xSaI(565);
				RGB_LOW_BITS_MASK = 0x821;
			}
			else
			{
				Init_2xSaI(555);
				RGB_LOW_BITS_MASK = 0x421;
			}
		}
		else if (systemColorDepth == 32)
			Init_2xSaI(32);
	}
	else
	{
		systemColorDepth = 32;
		systemRedShift   = 19;
		systemGreenShift = 11;
		systemBlueShift  = 3;

		Init_2xSaI(32);
	}
	theApp.fsColorDepth = systemColorDepth;
	if (systemColorDepth == 24)
		theApp.filterFunction = NULL;
	systemUpdateColorMaps();

	theApp.updateFilter();
	theApp.updateIFB();

	pWnd->DragAcceptFiles(TRUE);

	winlog(_T("GDI: initialized, colour depth %d, shifts %d/%d/%d, filter %hs, frame %dx%d, visible rect %dx%d"),
	       systemColorDepth, systemRedShift, systemGreenShift, systemBlueShift,
	       theApp.filterFunction ? "on" : "off",
	       theApp.filterWidth, theApp.filterHeight,
	       theApp.rect.right - theApp.rect.left, theApp.rect.bottom - theApp.rect.top);

	return TRUE;
}

void GDIDisplay::clear()
{}

void GDIDisplay::render(const VideoFrame &frame)
{
	void (*filterFunction)(u8 *, u32, u8 *, u8 *, u32, int, int) = theApp.filterFunction;
	int  filterWidth = frame.width, filterHeight = frame.height;

	int rectWidth = theApp.rect.right - theApp.rect.left, rectHeight = theApp.rect.bottom - theApp.rect.top;
	int filterPitch = rectWidth * (systemColorDepth / 8);
	int bytesPerPixel = systemColorDepth / 8;

	const u8 *data = (const u8 *)frame.data;
	int		   dataPitch = frame.stride;

	if (textMethod != 0) // do not draw Lua HUD to a video dump
	{
		systemClonePixBuffer(osd);
		const VideoFrame osdFrame = systemPixFrameIn(osd);
		data	  = (const u8 *)osdFrame.data;
		dataPitch = osdFrame.stride;
		systemRenderLua((u8 *)data, dataPitch);
	}

	if (filterFunction)
	{
		(*filterFunction)((u8 *)data,
						  dataPitch,
						  (u8 *)theApp.delta,
						  (u8 *)filterData,
						  filterPitch,
						  filterWidth,
						  filterHeight);

		data	  = filterData;
		dataPitch = filterPitch;
	}

	if (theApp.showSpeed && isFullscreenOption(theApp.videoOption))
	{
		char buffer[30];
		if (theApp.showSpeed == 1)
			sprintf(buffer, "%3d%%", systemSpeed);
		else
			sprintf(buffer, "%3d%%(%d, %d fps)", systemSpeed,
			        systemFrameSkip,
			        theApp.showRenderedFrames);

		if (theApp.showSpeedTransparent)
			drawTextTransp((u8 *)data,
				           dataPitch,
				           theApp.rect.left + 10,
				           theApp.rect.bottom - 10,
				           buffer);
		else
			drawText((u8 *)data,
				     dataPitch,
			         theApp.rect.left + 10,
			         theApp.rect.bottom - 10,
				     buffer);
	}

	// The descriptor already points at the first visible row, and the filtered
	// image starts at the beginning of filterData.  Blitting filterData
	// unconditionally (which is what this used to do) shows uninitialised
	// memory whenever no CPU filter is selected, i.e. a black picture.
	u8 *source = filterFunction ? filterData : (u8 *)data;
	int sourcePitch = dataPitch;
	// StretchDIBits has no pitch parameter, so the DIB width has to absorb the
	// per-row padding; the source rectangle then copies only the visible part.
	int sourceDibWidth = filterFunction ? rectWidth : dataPitch / bytesPerPixel;

	if (textMethod == 1)
	{
		DrawTextMessages((u8 *)source, sourcePitch, theApp.rect.left, theApp.rect.bottom);
	}

	// The picture child is what every renderer draws into, and it covers the
	// main window's client area: a blit to the main window's DC would end up
	// underneath it and never be seen.  Full screen uses the same child, so
	// this one path covers both cases.
	CWnd *pWnd = theApp.winRenderWnd();
	if (pWnd == NULL)
		return;

	POINT p;
	p.x = theApp.dest.left;
	p.y = theApp.dest.top;
	pWnd->ScreenToClient(&p);
	POINT p2;
	p2.x = theApp.dest.right;
	p2.y = theApp.dest.bottom;
	pWnd->ScreenToClient(&p2);

	CDC *dc = pWnd->GetDC();
	if (dc == NULL)
		return;

	const int destW = p2.x - p.x;
	const int destH = p2.y - p.y;
	if (destW <= 0 || destH <= 0)
	{
		pWnd->ReleaseDC(dc);
		return;
	}

	// Everything from here on goes into the offscreen surface when one could be
	// made, so the window is updated once per frame instead of once per drawing
	// step; see backBuffer().
	const bool buffered = backBuffer((HDC)*dc, destW, destH);
	CDC		   backCDC;
	CDC		  *target	= dc;
	HDC		   hdcTarget = (HDC)*dc;
	if (buffered)
	{
		backCDC.Attach(m_backDC);
		target	  = &backCDC;
		hdcTarget = m_backDC;
	}
	const int drawX = buffered ? 0 : p.x;
	const int drawY = buffered ? 0 : p.y;

	BITMAPINFO *bi = (BITMAPINFO *)info;
	bi->bmiHeader.biWidth = sourceDibWidth;
	bi->bmiHeader.biHeight = -rectHeight;

	int copied = StretchDIBits(hdcTarget,
	              drawX,
	              drawY,
	              destW,
	              destH,
	              0,
	              0,
	              theApp.rect.right,
	              theApp.rect.bottom,
	              source,
	              bi,
	              DIB_RGB_COLORS,
	              SRCCOPY);

	static int renderCount = 0;
	renderCount++;

	if (renderCount <= 3 || (renderCount % 600) == 0)
		winlog(_T("GDI: frame %d, textMethod %d, source %hs (%dx%d, dib width %d, pitch %d, %d/256 non-black samples), "
		       "dest (%d,%d)-(%d,%d), dc %p, StretchDIBits -> %d"),
		       renderCount, textMethod,
		       filterFunction ? "filterData" : "pix",
		       theApp.rect.right, theApp.rect.bottom, sourceDibWidth, sourcePitch,
		       countVisibleSamples(source, sourcePitch, theApp.rect.right, theApp.rect.bottom, bytesPerPixel),
		       p.x, p.y, p2.x, p2.y, (void *)(HDC)*dc, copied);

	if (copied <= 0)
		winlog(_T("GDI: StretchDIBits failed with %d, GetLastError %lu"), copied, GetLastError());

	// The graphical input display, when it is placed on the screen rather than
	// into the picture.  This renderer has no overlay texture, so the pad is
	// blended onto the same surface the picture was just stretched into.
	if (osdPadOnScreen())
	{
		int picW = 0, picH = 0;
		systemGetLCDResolution(picW, picH);
		drawScreenPadOnDC(hdcTarget, drawX, drawY, destW, destH, picW, picH);
	}

	// The status bar carries the messages while it is shown, so drawing them
	// here as well would print every line twice.
	if (textMethod == 2 && !theApp.statusBarActive())
	{
		HFONT font = createScreenTextFont();
		HFONT oldFont = (HFONT)target->SelectObject(font);
		const int lineHeight = screenTextLineHeight();
		const int textLeft   = drawX + 10 + theApp.textMarginLeft;
		const int textBottom = drawY + destH - theApp.textMarginBottom;

		for (int slot = 0; slot < SCREEN_MESSAGE_SLOTS; slot++)
		{
			if (theApp.screenMessage[slot])
			{
				if ((theApp.screenMessageDuration[slot] < 0 || 
					(int)(GetTickCount() - theApp.screenMessageTime[slot]) < theApp.screenMessageDuration[slot]) &&
				    (!theApp.disableStatusMessage || slot == 1 || slot == 2))
				{
					target->SetBkMode(TRANSPARENT);

					if (outlinedText)
					{
						target->SetTextColor(textColor != 7 ? RGB(0, 0, 0) : RGB(255, 255, 255));

						// draw black outline
						const static int xd [8] = {-1, 0, 1, 1, 1, 0, -1, -1};
						const static int yd [8] = {-1, -1, -1, 0, 1, 1, 1, 0};
						for (int i = 0; i < 8; i++)
						{
							target->TextOut(textLeft+xd[i], textBottom - lineHeight*(slot+1)+yd[i], theApp.screenMessageBuffer[slot]);
						}
					}

					COLORREF color;
					switch (textColor)
					{
					case 0:
						color = RGB(255, 255, 255); break;
					case 1:
						color = RGB(255, 0, 0); break;
					case 2:
						color = RGB(255, 255, 0); break;
					case 3:
						color = RGB(0, 255, 0); break;
					case 4:
						color = RGB(0, 255, 255); break;
					case 5:
						color = RGB(0, 0, 255); break;
					case 6:
						color = RGB(255, 0, 255); break;
					case 7:
						color = RGB(0, 0, 0); break;
					}
					target->SetTextColor(color);

					// draw center text
					target->TextOut(textLeft, textBottom - lineHeight*(slot+1), theApp.screenMessageBuffer[slot]);
				}
				else
				{
					theApp.screenMessage[slot] = false;
				}
			}
		}

		target->SelectObject(oldFont);
		DeleteObject(font);
	}

	// One blit: the window never shows the picture without the text on it.
	if (buffered)
	{
		dc->BitBlt(p.x, p.y, destW, destH, &backCDC, 0, 0, SRCCOPY);
		backCDC.Detach();
	}

	pWnd->ReleaseDC(dc);
}

IDisplay *newGDIDisplay()
{
	return new GDIDisplay();
}

#else // ndef VBA_ENABLE_GDI

#include "Display.h"

// The renderer is not built, so there is nothing to create.  The menu does
// not offer it either, see the switch in GdiConfig.h.
IDisplay *newGDIDisplay()
{
	return NULL;
}

#endif // !VBA_ENABLE_GDI

