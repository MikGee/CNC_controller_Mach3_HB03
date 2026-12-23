#pragma once

extern "C"
{

// This file is in the Windows DDK available from Microsoft.
#include "hidsdi.h"
#include <setupapi.h>
#include <dbt.h>
}

#include "PendantDecode.h"
#include "PendantScreen.h"

// ShuttleWin

class ShuttleWin : public CWnd
{
	DECLARE_DYNAMIC(ShuttleWin)

public:
	ShuttleWin();
	virtual ~ShuttleWin();
	void RegisterforNotify();
	LRESULT OnDeviceChange(WPARAM wParam, LPARAM lParam);
	BOOL DeviceNameMatch(LPARAM lParam);
	void TranslateConditions();
	void ReadReports();
	void CloseReader();
	void OpenScreen();
	CString ConnectionStatus();
	void CloseScreen();
	void UpdateScreen();
	void HandlePendantReport(const xhc::Report &report);
	void ApplyHB03Selector(unsigned char selector);
	void ReleaseAllKeys();
	void IncrementalMove(int axis, double distance);
	void PressCode(int code);
	void ReleaseCode(int code);
	bool IsSupportedDevice(USHORT vendorId, USHORT productId);
	double GetAxisPos(int axis, CString *AxisName);
	void CallWheels();
	void CallButtons();
	void SetMachError(CString Message);
	// Conditions..
	int WheelPos;	   // position of wheel from  32bits..
	double WheelSpeed; // 0 - 100 %
	int OuterWheel;
	bool Buttons[15];
	int LastPos;
	int LastOutterPos;
	bool LockWheel;
	bool LockShuttle;
	bool restart;
	int CurrentAxis;
	bool WheelStopped;
	bool WheelJogOn;
	bool Jogging;
	bool IncMode;
	CString DevPath;
	bool WaitForZeroPos;
	bool WasG90;

	void ButtonUp(int button);	 // operate the button
	void ButtonDown(int button); // operate the button
	void OnWheelPos(int Pos);
	void OnOuterPos(int pos);

	// Specific to HID's

	int first, second;

	bool GetHIDDevice();

	DWORD ActualBytesRead;
	DWORD BytesRead;
	HIDP_CAPS Capabilities;
	DWORD cbBytesRead;
	PSP_DEVICE_INTERFACE_DETAIL_DATA detailData;
	HANDLE DeviceHandle;
	DWORD dwError;
	char FeatureReport[256];
	HANDLE hEventObject;
	HDEVINFO hDevInfo;
	GUID HidGuid;
	OVERLAPPED HIDOverlapped;
	DWORD InputReport[2];
	unsigned char ReadBuffer[8];
	bool ReadPending;
	bool InTimer;
	DWORD LastTick;    // tick of the last timer message, for the status line
	DWORD ScreenError; // Windows error from the last failed send
	bool NotifyRegistered;
	DWORD ReconnectTried; // tick of the last look for a missing device
	bool Configuring; // key setup is open: only Stop is acted on
	xhc::Keys PendantKeys;
	xhc::Wheel PendantWheel;
	USHORT ScreenReportLength;
	DWORD ScreenChecked; // tick of the last look at the Mach3 values
	DWORD ScreenSent;    // tick of the last successful send
	DWORD ScreenTried;   // tick of the last attempt to open the screen
	unsigned char ScreenData[xhc::SCREEN_MAX];
	int KeyAction[256]; // Mach3 code for each pendant key code
	ULONG Length;
	LPOVERLAPPED lpOverLap;
	bool MyDeviceDetected;
	bool HB03Family;
	bool IsHB04; // set at detection; the settings dialog can change ProductID later
	unsigned char LastHB03Selector;
	CString MyDevicePathName;
	DWORD NumberOfBytesRead;
	char OutputReport[256];
	HANDLE ReadHandle;
	DWORD ReportType;
	ULONG Required;
	CString ValueToDisplay;
	HANDLE WriteHandle;

protected:
	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnTimer(UINT nIDEvent);
};
