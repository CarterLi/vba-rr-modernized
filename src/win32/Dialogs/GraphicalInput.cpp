// GraphicalInput.cpp: the settings dialog for the pad VBA draws over the
// picture (see common/OsdOverlay.h).
//
// It only edits OsdPadStyle.  There is no live preview and nothing to re-lay
// out when it closes: the drawing happens inside the emulated frame, so the
// next frame after OK already shows the new place, size, outline and opacity.
#include "../stdafx.h"
#include "../resource.h"
#include "GraphicalInput.h"
#include "../../common/OsdOverlay.h"

namespace {

// What the up-down controls offer.  The position is a percentage of the room
// the pad has to move in: at 0% it is against the left/top edge of the picture,
// at 100% against the right/bottom one, and at 50% the pad itself is centred,
// so the same number means the same thing on a 240x160 GBA picture and on a
// 160x144 GB one.
const int PERCENT_MIN = 0;
const int PERCENT_MAX = 100;

const int WIDTH_MIN = OSD_PAD_MIN_WIDTH;
const int WIDTH_MAX = 240;

// Outline is in the pad's own design units, so 1 is the width every button was
// drawn with before this dialog existed and 0 turns the edges off.
const int OUTLINE_MIN = 0;
const int OUTLINE_MAX = 4;

// How solid the pad is, as the alpha of an idle button: 100 is a solid button,
// 25 is the wash it was designed at (see OsdOverlay.cpp), 0 hides it.
const int OPACITY_MIN = 0;
const int OPACITY_MAX = 100;

} // namespace

CGraphicalInputDlg::CGraphicalInputDlg(CWnd *parent)
	: CDialog(CGraphicalInputDlg::IDD, parent)
{
}

void CGraphicalInputDlg::DoDataExchange(CDataExchange*pDX)
{
	CDialog::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CGraphicalInputDlg, CDialog)
	ON_BN_CLICKED(IDOK, OnOk)
	ON_BN_CLICKED(IDC_PAD_RESET, OnReset)
END_MESSAGE_MAP()

BOOL CGraphicalInputDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	OsdPadStyle style = osdPadStyle;
	osdPadStyleClamp(style);

	// The box is filled before the up-down control is positioned, not the other
	// way round: an up-down control sets its buddy to the bottom of its range
	// when it is created, so whatever is in the box first is lost.
	setField(IDC_PAD_X, IDC_PAD_X_SPIN, style.xPercent, PERCENT_MIN, PERCENT_MAX);
	setField(IDC_PAD_Y, IDC_PAD_Y_SPIN, style.yPercent, PERCENT_MIN, PERCENT_MAX);
	setField(IDC_PAD_WIDTH, IDC_PAD_WIDTH_SPIN, style.width, WIDTH_MIN, WIDTH_MAX);
	setField(IDC_PAD_OUTLINE, IDC_PAD_OUTLINE_SPIN, style.outline, OUTLINE_MIN, OUTLINE_MAX);
	setField(IDC_PAD_OPACITY, IDC_PAD_OPACITY_SPIN, style.opacity, OPACITY_MIN, OPACITY_MAX);

	setPlacement(style.screen);

	return TRUE;
}

void CGraphicalInputDlg::setPlacement(int screen)
{
	CheckRadioButton(IDC_PAD_INPICTURE, IDC_PAD_ONSCREEN,
	                 screen ? IDC_PAD_ONSCREEN : IDC_PAD_INPICTURE);
}

void CGraphicalInputDlg::setField(int edit, int spin, int value, int low, int high)
{
	SetDlgItemInt(edit, (UINT)value, FALSE);

	CSpinButtonCtrl *control = (CSpinButtonCtrl *)GetDlgItem(spin);
	if (control != NULL)
	{
		control->SetRange32(low, high);
		control->SetPos32(value);
	}
}

int CGraphicalInputDlg::getField(int edit, int fallback) const
{
	BOOL ok = FALSE;
	const UINT value = GetDlgItemInt(edit, &ok, FALSE);

	// An empty box is not an error worth a message: leaving the setting where
	// it was is what the dialog means by an untyped field.
	if (!ok)
		return fallback;

	return (int)value;
}

void CGraphicalInputDlg::OnOk()
{
	OsdPadStyle style = osdPadStyle;

	style.xPercent = getField(IDC_PAD_X, style.xPercent);
	style.yPercent = getField(IDC_PAD_Y, style.yPercent);
	style.width    = getField(IDC_PAD_WIDTH, style.width);
	style.outline  = getField(IDC_PAD_OUTLINE, style.outline);
	style.opacity  = getField(IDC_PAD_OPACITY, style.opacity);
	style.screen   = (IsDlgButtonChecked(IDC_PAD_ONSCREEN) == BST_CHECKED) ? 1 : 0;

	// A hand-typed number can be anything; the drawing only knows these ranges.
	osdPadStyleClamp(style);
	osdPadStyle = style;

	EndDialog(TRUE);
}

void CGraphicalInputDlg::OnReset()
{
	// Reset only refills the boxes.  Cancelling afterwards must leave the pad
	// where it is, so the style itself is not touched until OK.
	OsdPadStyle style;
	osdPadStyleDefaults(style);

	setField(IDC_PAD_X, IDC_PAD_X_SPIN, style.xPercent, PERCENT_MIN, PERCENT_MAX);
	setField(IDC_PAD_Y, IDC_PAD_Y_SPIN, style.yPercent, PERCENT_MIN, PERCENT_MAX);
	setField(IDC_PAD_WIDTH, IDC_PAD_WIDTH_SPIN, style.width, WIDTH_MIN, WIDTH_MAX);
	setField(IDC_PAD_OUTLINE, IDC_PAD_OUTLINE_SPIN, style.outline, OUTLINE_MIN, OUTLINE_MAX);
	setField(IDC_PAD_OPACITY, IDC_PAD_OPACITY_SPIN, style.opacity, OPACITY_MIN, OPACITY_MAX);

	setPlacement(style.screen);
}
