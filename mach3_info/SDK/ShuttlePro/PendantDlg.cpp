// PendantDlg.cpp : key setup for the HB03/HB04.
#include "stdafx.h"
#include "PendantDlg.h"

namespace
{
	struct PendantKey
	{
		unsigned char code;
		const char *name; // as printed on the key
		int row, column;
	};

	const PendantKey HB03_KEYS[] = {
		{0x16, "NO", 0, 0}, {0x17, "YES", 0, 1},
		{0x01, "Stop", 1, 0}, {0x02, "Start / Pause", 1, 1}, {0x03, "Bar + play", 1, 2}, {0x04, "Probe tool", 1, 3},
		{0x0C, "Target + arrow", 2, 0}, {0x06, "X / 2", 2, 1}, {0x07, "Y / 2", 2, 2}, {0x08, "Tool S (safe Z)", 2, 3},
		{0x09, "X = 0", 3, 0}, {0x0A, "Y = 0", 3, 1}, {0x0B, "Z = 0", 3, 2}, {0x05, "Origin", 3, 3},
		{0x0D, "Left arrow", 4, 0}, {0x0E, "Right arrow", 4, 1}, {0x0F, "J", 4, 2}, {0x10, "Spindle", 4, 3}};

	const PendantKey HB04_KEYS[] = {
		{0x17, "RESET", 0, 0}, {0x16, "Stop", 0, 1},
		{0x01, "Goto zero", 1, 0}, {0x02, "Start / Pause", 1, 1}, {0x03, "Rewind", 1, 2}, {0x04, "Probe-Z", 1, 3},
		{0x0C, "Spindle", 2, 0}, {0x06, "= 1/2", 2, 1}, {0x07, "= 0", 2, 2}, {0x08, "Safe-Z", 2, 3},
		{0x09, "Goto home", 3, 0}, {0x0A, "Macro-1", 3, 1}, {0x0B, "Macro-2", 3, 2}, {0x05, "Macro-3", 3, 3},
		{0x0D, "Step++", 4, 0}, {0x0E, "MPG mode", 4, 1}, {0x0F, "Macro-6", 4, 2}, {0x10, "Macro-7", 4, 3}};

	const int KEY_COUNT = 18;
}

BEGIN_MESSAGE_MAP(PendantDlg, CDialog)
ON_BN_CLICKED(1002, OnDefaults)
ON_WM_TIMER()
END_MESSAGE_MAP()

PendantDlg::PendantDlg(bool isHB04, int *actions, CString (*status)(), CWnd *pParent)
	: CDialog(IDD_PENDANT, pParent), m_isHB04(isHB04), m_status(status), m_actions(actions)
{
}

BOOL PendantDlg::OnInitDialog()
{
	CDialog::OnInitDialog();
	SetWindowText(m_isHB04 ? "HB04 pendant keys" : "HB03 pendant keys");
	const PendantKey *keys = m_isHB04 ? HB04_KEYS : HB03_KEYS;

	for (int i = 0; i < KEY_COUNT; i++)
	{
		int x = 8 + keys[i].column * 91;
		int y = 6 + keys[i].row * 33;
		CRect label(x, y, x + 83, y + 9), list(x, y + 11, x + 83, y + 150);
		MapDialogRect(label);
		MapDialogRect(list);
		m_labels[i].Create(keys[i].name, WS_CHILD | WS_VISIBLE | SS_CENTER, label, this);
		m_labels[i].SetFont(GetFont());
		m_lists[i].Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, list, this, 2000 + i);
		m_lists[i].SetFont(GetFont());
		m_lists[i].SetDroppedWidth(label.Width() * 3 / 2);

		// 817 is not in the Shuttle list
		int item = m_lists[i].AddString("Start / Pause");
		m_lists[i].SetItemData(item, xhc::ACTION_START_PAUSE);
		for (int n = 0; n < ButtonLabelCount; n++)
		{
			CString line = ButtonLabels[n];
			int code = atoi(line);
			if (code == 812) // velocity mode does not apply to the pendant wheel
				continue;
			CString name = line.Mid(line.Find(",") + 1);
			name.Trim();
			item = m_lists[i].AddString(code == xhc::ACTION_NONE ? CString("(nothing)") : name);
			m_lists[i].SetItemData(item, code);
		}
		Select(i, m_actions[keys[i].code]);
	}

	if (m_status)
	{
		CRect line(8, 165, 364, 174);
		MapDialogRect(line);
		m_statusLine.Create(m_status(), WS_CHILD | WS_VISIBLE | SS_CENTER, line, this);
		m_statusLine.SetFont(GetFont());
		SetTimer(1, 1000, NULL);
	}
	return TRUE;
}

void PendantDlg::Select(int key, int action)
{
	CComboBox &list = m_lists[key];
	for (int item = 0; item < list.GetCount(); item++)
		if ((int)list.GetItemData(item) == action)
		{
			list.SetCurSel(item);
			return;
		}
	// keep a hand-entered code that has no name
	CString name;
	name.Format("Code %d", action);
	int item = list.AddString(name);
	list.SetItemData(item, action);
	list.SetCurSel(item);
}

void PendantDlg::OnTimer(UINT_PTR id)
{
	if (m_status)
		m_statusLine.SetWindowText(m_status());
	CDialog::OnTimer(id);
}

void PendantDlg::OnDefaults()
{
	const PendantKey *keys = m_isHB04 ? HB04_KEYS : HB03_KEYS;
	for (int i = 0; i < KEY_COUNT; i++)
		Select(i, xhc::DefaultAction(keys[i].code, m_isHB04));
}

void PendantDlg::OnOK()
{
	const PendantKey *keys = m_isHB04 ? HB04_KEYS : HB03_KEYS;
	for (int i = 0; i < KEY_COUNT; i++)
		m_actions[keys[i].code] = (int)m_lists[i].GetItemData(m_lists[i].GetCurSel());
	CDialog::OnOK();
}
