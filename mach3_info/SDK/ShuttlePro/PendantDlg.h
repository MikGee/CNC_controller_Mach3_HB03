// PendantDlg.h : key setup for the HB03/HB04, laid out like the pendant's keypad.
#pragma once
#include "PendantDecode.h"
#include "PendantDlgId.h"

extern char *ButtonLabels[];       // "code,name" entries, propertiesdlg.cpp
extern const int ButtonLabelCount;

class PendantDlg : public CDialog
{
public:
	// actions holds one Mach3 code per key code and is changed only if OK is pressed
	// status, if given, is asked once a second for the connection line
	PendantDlg(bool isHB04, int *actions, CString (*status)() = NULL, CWnd *pParent = NULL);

protected:
	virtual BOOL OnInitDialog();
	virtual void OnOK();
	afx_msg void OnDefaults();
	afx_msg void OnTimer(UINT_PTR id);
	DECLARE_MESSAGE_MAP()

private:
	void Select(int key, int action);

	bool m_isHB04;
	CString (*m_status)();
	CStatic m_statusLine;
	int *m_actions;
	CStatic m_labels[20];
	CComboBox m_lists[20];
};
