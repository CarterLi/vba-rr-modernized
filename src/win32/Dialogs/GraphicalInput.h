#if !defined(AFX_GRAPHICALINPUT_H__6A1D5E20_4F3C_4B7A_9C21_0D8E5A3B7C41__INCLUDED_)
#define AFX_GRAPHICALINPUT_H__6A1D5E20_4F3C_4B7A_9C21_0D8E5A3B7C41__INCLUDED_

#pragma once

#include "../resource.h"

// Where the graphical input display is drawn, where it sits, how big it is, how
// thick its outline is and how opaque it is.  All of that lives in OsdPadStyle
// (common/OsdOverlay.h); this dialog is only the way to type it.
//
// "In the picture" draws the pad into the emulated frame, which means it scales
// and filters with the game and reaches an AVI dump - and, at the smaller width
// settings, arrives on the monitor as a handful of blocks.  "On the screen"
// draws it at the window's resolution instead: the shapes stay smooth at any
// size and under any filter, at the cost of not being part of a recording.
//
// The position is a percentage of the picture: 0% is the left/top edge, 100%
// the right/bottom one and 50% centres the pad.  Pixels are worked out from the
// picture in use - 240 x 160 for GBA, 160 x 144 for GB - so one setting puts the
// pad in the same relative place on either, and in a window or in fullscreen at
// any scale.  There is no dragging on the picture: the values are recorded here
// and applied on OK.
class CGraphicalInputDlg : public CDialog
{
public:
	CGraphicalInputDlg(CWnd *parent = NULL);

	enum { IDD = IDD_PAD_SETTINGS };

protected:
	virtual void DoDataExchange(CDataExchange *pDX);
	virtual BOOL OnInitDialog();

	afx_msg void OnOk();
	afx_msg void OnReset();

	DECLARE_MESSAGE_MAP()

private:
	// Fills one edit box and sets the range of the up-down control next to it.
	void setField(int edit, int spin, int value, int low, int high);

	// Reads one box back.  An empty or unreadable box keeps `fallback`, which is
	// what the style already held, so a half-typed number cannot move anything.
	int getField(int edit, int fallback) const;

	// Selects one of the two placement buttons.
	void setPlacement(int screen);
};

#endif // AFX_GRAPHICALINPUT_H__6A1D5E20_4F3C_4B7A_9C21_0D8E5A3B7C41__INCLUDED_
