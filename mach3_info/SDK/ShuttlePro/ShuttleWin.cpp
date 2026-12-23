// ShuttleWin.cpp : implementation file
//

#include "stdafx.h"
#include "MachDevice.h"
#include "ShuttleWin.h"
#include ".\shuttlewin.h"
#include "Planner.h"
class TrajectoryControl; // opaque: use planner:: (see Planner.h)
#include "Mach4View.h"
#include "Engine.h"
#include "rs274ngc.h"
#include "math.h"
#include "hidsdi.h"
#include "MachDevImplementation.h"

extern TrajectoryControl *MainPlanner; // used for most planner funcitons and program control
extern CMach4View *MachView;		   // used for most framework and configuration calls.
extern TrajBuffer *Engine;			   // Ring0 memory for printer port control and other device syncronisation
extern setup *_setup;				   // Trajectory planners setup block. Always in effect

extern short m_Macro1;
extern short m_Macro2;
extern short m_OEM1;
extern short m_OEM2;

bool ShuttleOpened = false;
int VendorID = 0x0B33;
int ProductID = 0x0030;
static const USHORT XHC_VENDOR_ID = 0x10CE;
static const USHORT XHC_HB03_PRODUCT_ID = 0xEB6E;
static const USHORT XHC_HB04_PRODUCT_ID = 0xEB70;
extern setup *_setup; // Trajectory planners setup block. Always in effect
extern char *ButtonLabels[];
extern OneShort DoButton; // void DoButton( code )
short ButtonCodes[] = {0, 0, 0, 0, 1, 2, 3, 4, 43, 0, 0, 0, 0, 0, 0, 0};
extern VoidLPCSTR Code; // void    Code( "G0X10Y10" );
extern BoolShort GetLED;
extern DoubleShort GetDRO;
// ShuttleWin

IMPLEMENT_DYNAMIC(ShuttleWin, CWnd)
ShuttleWin::ShuttleWin()
{
	first = 0;
	second = 0;
	InputReport[0] = 0;
	InputReport[1] = 0;
	for (int i = 0; i < 8; i++)
		ReadBuffer[i] = 0;
	ReadPending = false;
	InTimer = false;
	LastTick = ScreenError = 0;
	NotifyRegistered = false;
	ReconnectTried = 0;
	MyDeviceDetected = false;
	Configuring = false;
	ScreenReportLength = 0;
	ScreenChecked = ScreenSent = ScreenTried = 0;
	memset(ScreenData, 0, sizeof(ScreenData));
	ZeroMemory(&HIDOverlapped, sizeof(HIDOverlapped));
	for (int k = 0; k < 256; k++)
		KeyAction[k] = xhc::ACTION_NONE;
	WheelSpeed = 0;
	WheelJogOn = false;
	WheelStopped = false;
	OuterWheel = 0;
	LastOutterPos = 0;
	HB03Family = false;
	IsHB04 = false;
	LastHB03Selector = 0;
	hEventObject = 0;
	for (int x = 0; x < 15; x++)
		Buttons[x] = false;
	LockWheel = false;
	LockShuttle = false;
	restart = false;
	CurrentAxis = 0;
	LastPos = 0;
	Jogging = false;
	IncMode = true;
	WasG90 = true;
	WheelPos = 0;
	WaitForZeroPos = false;
	DeviceHandle = ReadHandle = WriteHandle = INVALID_HANDLE_VALUE;
}

ShuttleWin::~ShuttleWin()
{

	if (DeviceHandle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(DeviceHandle);
	}

	CloseReader();
	CloseScreen();
}

BEGIN_MESSAGE_MAP(ShuttleWin, CWnd)
ON_MESSAGE(WM_DEVICECHANGE, OnDeviceChange)
ON_WM_TIMER()
END_MESSAGE_MAP()

// ShuttleWin message handlers

bool ShuttleWin::IsSupportedDevice(USHORT vendorId, USHORT productId)
{
	if (vendorId == VendorID && productId == ProductID)
		return true;

	if (vendorId == XHC_VENDOR_ID && (productId == XHC_HB03_PRODUCT_ID || productId == XHC_HB04_PRODUCT_ID))
		return true;

	if (vendorId == 0x0B33 && (productId == 0x0010 || productId == 0x0020 || productId == 0x0030 || productId == 0x0011))
		return true;

	if (vendorId == 0x05F3 && productId == 0x0240)
		return true;

	return false;
}

bool ShuttleWin::GetHIDDevice()
{
	HIDD_ATTRIBUTES Attributes;
	SP_DEVICE_INTERFACE_DATA devInfoData;
	bool LastDevice = FALSE;
	int MemberIndex = 0;
	LONG Result;
	CString UsageDescription;

	if (ProductID == 0x240)
		VendorID = 0x5f3;
	else if (ProductID == XHC_HB03_PRODUCT_ID || ProductID == XHC_HB04_PRODUCT_ID)
		VendorID = XHC_VENDOR_ID;
	else
		VendorID = 0x0B33;
	Length = 0;
	detailData = NULL;
	DeviceHandle = NULL;
	HidD_GetHidGuid(&HidGuid);
	hDevInfo = SetupDiGetClassDevs(&HidGuid,
								   NULL,
								   NULL,
								   DIGCF_PRESENT | DIGCF_INTERFACEDEVICE);
	devInfoData.cbSize = sizeof(devInfoData);
	MemberIndex = 0;
	LastDevice = FALSE;
	do
	{
		Result = SetupDiEnumDeviceInterfaces(hDevInfo,
											 0,
											 &HidGuid,
											 MemberIndex,
											 &devInfoData);

		if (Result != 0)
		{
			Result = SetupDiGetDeviceInterfaceDetail(hDevInfo,
													 &devInfoData,
													 NULL,
													 0,
													 &Length,
													 NULL);
			detailData = (PSP_DEVICE_INTERFACE_DETAIL_DATA)malloc(Length);
			detailData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);
			Result = SetupDiGetDeviceInterfaceDetail(hDevInfo,
													 &devInfoData,
													 detailData,
													 Length,
													 &Required,
													 NULL);
			DeviceHandle = CreateFile(detailData->DevicePath,
									  0,
									  FILE_SHARE_READ | FILE_SHARE_WRITE,
									  (LPSECURITY_ATTRIBUTES)NULL,
									  OPEN_EXISTING,
									  0,
									  NULL);
			Attributes.Size = sizeof(Attributes);

			Result = HidD_GetAttributes(DeviceHandle,
										&Attributes);
			MyDeviceDetected = FALSE;
			bool usable = DeviceHandle != INVALID_HANDLE_VALUE && Result && IsSupportedDevice(Attributes.VendorID, Attributes.ProductID);
			if (usable && Attributes.VendorID == XHC_VENDOR_ID)
			{
				PHIDP_PREPARSED_DATA preparsed;
				HIDP_CAPS caps;
				memset(&caps, 0, sizeof(caps));
				if (HidD_GetPreparsedData(DeviceHandle, &preparsed))
				{
					HidP_GetCaps(preparsed, &caps);
					HidD_FreePreparsedData(preparsed);
				}
				usable = caps.InputReportByteLength == xhc::REPORT_SIZE;
			}
			if (usable)
			{
				MyDeviceDetected = TRUE;
				HB03Family = (Attributes.VendorID == XHC_VENDOR_ID && (Attributes.ProductID == XHC_HB03_PRODUCT_ID || Attributes.ProductID == XHC_HB04_PRODUCT_ID));
				IsHB04 = (HB03Family && Attributes.ProductID == XHC_HB04_PRODUCT_ID);
				VendorID = Attributes.VendorID;
				ProductID = Attributes.ProductID;
				MyDevicePathName = detailData->DevicePath;
				if (!NotifyRegistered)
					RegisterforNotify();
				NotifyRegistered = true;
				if (hEventObject == 0)
				{
					hEventObject = CreateEvent(NULL,
											   TRUE,
											   TRUE,
											   "");
					HIDOverlapped.hEvent = hEventObject;
					HIDOverlapped.Offset = 0;
					HIDOverlapped.OffsetHigh = 0;
				}
				// this sets up the file handle to poll the control bytes in the refresh timer..
				ReadHandle = CreateFile(detailData->DevicePath,
										GENERIC_READ,
										FILE_SHARE_READ | FILE_SHARE_WRITE,
										(LPSECURITY_ATTRIBUTES)NULL,
										OPEN_EXISTING,
										FILE_FLAG_OVERLAPPED,
										NULL);
				MyDeviceDetected = ReadHandle != INVALID_HANDLE_VALUE;
				DevPath = detailData->DevicePath;
				CloseHandle(DeviceHandle);
				DeviceHandle = INVALID_HANDLE_VALUE;
			}
			else
			{
				if (DeviceHandle != INVALID_HANDLE_VALUE)
					CloseHandle(DeviceHandle);
				DeviceHandle = INVALID_HANDLE_VALUE;
			}
			free(detailData);
		} // if (Result != 0)
		else
			LastDevice = TRUE;
		MemberIndex = MemberIndex + 1;
	} while ((LastDevice == FALSE) && (MyDeviceDetected == FALSE)); // do..

	SetupDiDestroyDeviceInfoList(hDevInfo);
	SetTimer(1, 50, NULL);

	if (!MyDeviceDetected)
		SetMachError(" No supported Shuttle/HB03/HB04 HID device detected.");
	else if (HB03Family)
		SetMachError("HB03/HB04 HID pendant detected and enabled.");
	else
		SetMachError("Shuttle Plugin Enabled.");
	return MyDeviceDetected;
}

void ShuttleWin::RegisterforNotify()
{
	// Register to receive device notifications.
	DEV_BROADCAST_DEVICEINTERFACE DevBroadcastDeviceInterface;
	HDEVNOTIFY DeviceNotificationHandle;
	DevBroadcastDeviceInterface.dbcc_size = sizeof(DevBroadcastDeviceInterface);
	DevBroadcastDeviceInterface.dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE;
	DevBroadcastDeviceInterface.dbcc_classguid = HidGuid;
	DeviceNotificationHandle =
		RegisterDeviceNotification(m_hWnd, &DevBroadcastDeviceInterface, DEVICE_NOTIFY_WINDOW_HANDLE);
}

// this will take care of removal and replugging in the device..
LRESULT ShuttleWin::OnDeviceChange(WPARAM wParam, LPARAM lParam)
{

	// DisplayData("Device change detected.");

	PDEV_BROADCAST_HDR lpdb = (PDEV_BROADCAST_HDR)lParam;

	switch (wParam)
	{
		// Find out if a device has been attached or removed.
		// If yes, see if the name matches the device path name of the device we want to access.

	case DBT_DEVICEARRIVAL:

		// any HID device raises this, so only reopen if we are not already reading
		if (ReadHandle == INVALID_HANDLE_VALUE && !DevPath.IsEmpty())
		{
			ReadHandle = CreateFile(DevPath,
									GENERIC_READ,
									FILE_SHARE_READ | FILE_SHARE_WRITE,
									(LPSECURITY_ATTRIBUTES)NULL,
									OPEN_EXISTING,
									FILE_FLAG_OVERLAPPED,
									NULL);
			if (ReadHandle != INVALID_HANDLE_VALUE)
				MyDeviceDetected = true;
		}

		return TRUE;

	case DBT_DEVICEREMOVECOMPLETE:
		if (DeviceNameMatch(lParam))
		{
			CloseReader();
			CloseScreen();
			MyDeviceDetected = false; // just got unplugged..
			ReleaseAllKeys();
			Engine->Axis[CurrentAxis].Dec = true;
			Code("ENDJOG");
		}
		return TRUE;

	default:
		return TRUE;
	}
}

BOOL ShuttleWin::DeviceNameMatch(LPARAM lParam)
{

	// Compare the device path name of a device recently attached or removed
	// with the device path name of the device we want to communicate with.

	PDEV_BROADCAST_HDR lpdb = (PDEV_BROADCAST_HDR)lParam;
	if (lpdb->dbch_devicetype == DBT_DEVTYP_DEVICEINTERFACE)
	{

		PDEV_BROADCAST_DEVICEINTERFACE lpdbi = (PDEV_BROADCAST_DEVICEINTERFACE)lParam;
		CString DeviceNameString;
		DeviceNameString = lpdbi->dbcc_name;
		if ((DeviceNameString.CompareNoCase(MyDevicePathName)) == 0)
		{
			return true;
		}
		else
		{
			return false;
		}
	}
	else
	{
		return false;
	}
}

void ShuttleWin::TranslateConditions()
{
	if (first != InputReport[0])
	{
		first = InputReport[0];
		if (!Engine->EStop)
			CallWheels();
	}
	if (second != InputReport[1])
	{
		second = InputReport[1];
		CallButtons();
	}
	static int ticks = GetTickCount();
	static int OldWheel = 0;
	double diff = GetTickCount() - ticks;

	if (diff > 355)
	{
		ticks = GetTickCount();
		int total = abs(WheelPos - OldWheel);
		WheelSpeed = ((double)total / 12);
		if (WheelSpeed > 1)
			WheelSpeed = 1.0;
		// MainPlanner->OEMDROs[79] = WheelSpeed;
		OldWheel = WheelPos;
	}
	if (WheelSpeed == 0 && WheelJogOn)
	{
		WheelStopped = true;
		WheelJogOn = false;
		Engine->Axis[CurrentAxis].Dec = true;
		Code("ENDJOG");
	}
}

void ShuttleWin::ApplyHB03Selector(unsigned char selector)
{
	int axis = xhc::AxisFor(selector, IsHB04);

	// never leave a continuous jog running while the selector moves
	if (Jogging)
	{
		Engine->Axis[CurrentAxis].Dec = true;
		Code("ENDJOG");
		Jogging = false;
	}

	if (axis >= 0)
	{
		static const char *names[] = {"X", "Y", "Z", "A"};
		CString message;
		message.Format(" Pendant selector: %s axis.", names[axis]);
		CurrentAxis = axis;
		SetMachError(message);
	}
	else if (selector == 0x14)
		SetMachError(" Pendant selector: Feed (wheel disabled).");
	else if (selector == 0x15)
		SetMachError(" Pendant selector: Spindle (wheel disabled).");
	else
		SetMachError(" Pendant selector: wheel disabled.");
}

void ShuttleWin::HandlePendantReport(const xhc::Report &report)
{
	if (report.selector != LastHB03Selector)
	{
		LastHB03Selector = report.selector;
		ApplyHB03Selector(report.selector);
	}

	unsigned char pressed[2], released[2];
	int nPressed, nReleased;
	PendantKeys.Update(report.key1, report.key2, pressed, nPressed, released, nReleased);
	for (int i = 0; i < nReleased; i++)
		ReleaseCode(KeyAction[released[i]]);
	for (int i = 0; i < nPressed; i++)
		PressCode(KeyAction[pressed[i]]);

	PendantWheel.Add(report.selector, report.wheel);
}

void ShuttleWin::ReleaseAllKeys()
{
	unsigned char pressed[2], released[2];
	int nPressed, nReleased;
	PendantKeys.Update(0, 0, pressed, nPressed, released, nReleased);
	for (int i = 0; i < nReleased; i++)
		ReleaseCode(KeyAction[released[i]]);
	PendantWheel.Take();
	LastHB03Selector = 0;
}

void ShuttleWin::CloseReader()
{
	if (ReadHandle == INVALID_HANDLE_VALUE)
		return;
	if (ReadPending)
	{
		// wait for the cancelled read so nothing writes into ReadBuffer later
		DWORD ignored;
		CancelIo(ReadHandle);
		GetOverlappedResult(ReadHandle, &HIDOverlapped, &ignored, TRUE);
		ReadPending = false;
	}
	CloseHandle(ReadHandle);
	ReadHandle = INVALID_HANDLE_VALUE;
}

// The screen is written through the HID collection that has the feature report,
// which is not necessarily the one the buttons are read from.
void ShuttleWin::OpenScreen()
{
	CloseScreen();
	ScreenTried = GetTickCount();

	HDEVINFO list = SetupDiGetClassDevs(&HidGuid, NULL, NULL, DIGCF_PRESENT | DIGCF_INTERFACEDEVICE);
	SP_DEVICE_INTERFACE_DATA iface;
	iface.cbSize = sizeof(iface);

	for (DWORD i = 0; WriteHandle == INVALID_HANDLE_VALUE && SetupDiEnumDeviceInterfaces(list, NULL, &HidGuid, i, &iface); i++)
	{
		BYTE buffer[1024];
		PSP_DEVICE_INTERFACE_DETAIL_DATA detail = (PSP_DEVICE_INTERFACE_DETAIL_DATA)buffer;
		detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);
		if (!SetupDiGetDeviceInterfaceDetail(list, &iface, detail, sizeof(buffer), NULL, NULL))
			continue;

		HANDLE handle = CreateFile(detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
								   NULL, OPEN_EXISTING, 0, NULL);
		if (handle == INVALID_HANDLE_VALUE)
			continue;

		HIDD_ATTRIBUTES attributes;
		attributes.Size = sizeof(attributes);
		PHIDP_PREPARSED_DATA preparsed;
		HIDP_CAPS caps;
		memset(&caps, 0, sizeof(caps));
		if (HidD_GetAttributes(handle, &attributes) && attributes.VendorID == VendorID && attributes.ProductID == ProductID &&
			HidD_GetPreparsedData(handle, &preparsed))
		{
			HidP_GetCaps(preparsed, &caps);
			HidD_FreePreparsedData(preparsed);
		}

		if (caps.FeatureReportByteLength >= xhc::FRAME_SIZE && caps.FeatureReportByteLength <= 64)
		{
			WriteHandle = handle;
			ScreenReportLength = caps.FeatureReportByteLength;
		}
		else
			CloseHandle(handle);
	}
	SetupDiDestroyDeviceInfoList(list);
}

void ShuttleWin::CloseScreen()
{
	if (WriteHandle != INVALID_HANDLE_VALUE)
		CloseHandle(WriteHandle);
	WriteHandle = INVALID_HANDLE_VALUE;
	ScreenSent = 0;
}

// Called every timer tick. Looks at Mach3 five times a second and sends when something changed,
// and once a second anyway so a pendant that has just woken up gets a picture.
void ShuttleWin::UpdateScreen()
{
	DWORD now = GetTickCount();
	if (GetDRO == NULL || now - ScreenChecked < 200)
		return;
	ScreenChecked = now;

	if (WriteHandle == INVALID_HANDLE_VALUE)
	{
		if (now - ScreenTried < 2000)
			return;
		OpenScreen();
		if (WriteHandle == INVALID_HANDLE_VALUE)
			return;
	}

	xhc::Screen screen;
	for (int i = 0; i < 3; i++)
	{
		screen.work[i] = GetDRO((short)(800 + i));
		screen.machine[i] = GetDRO((short)(83 + i));
	}
	if (IsHB04 && LastHB03Selector == 0x18)
	{
		// the HB04 labels its first row "A" in this position
		screen.work[0] = GetDRO(803);
		screen.machine[0] = GetDRO(86);
	}
	screen.feedOverride = GetDRO(821);
	screen.spindleOverride = GetDRO(74);
	screen.feed = GetDRO(818);
	screen.spindle = GetDRO(817);
	screen.step = planner::Increment(MainPlanner);
	screen.running = GetLED != NULL && GetLED(804);

	SYSTEMTIME today;
	GetLocalTime(&today);
	unsigned char data[xhc::SCREEN_MAX] = {0};
	int length = xhc::BuildScreen(screen, IsHB04 || xhc::HB03_LONG_POSITIONS, (unsigned char)today.wDay, data);
	if (ScreenSent != 0 && now - ScreenSent < 1000 && memcmp(data, ScreenData, sizeof(data)) == 0)
		return;

	unsigned char frame[64] = {0};
	for (int f = 0; xhc::Frame(data, length, f, frame); f++)
	{
		if (!HidD_SetFeature(WriteHandle, frame, ScreenReportLength))
		{
			ScreenError = GetLastError();
			CloseScreen(); // try again in a moment
			ScreenTried = now;
			return;
		}
	}
	memcpy(ScreenData, data, sizeof(data));
	ScreenSent = now;
	ScreenError = 0;
}

CString ShuttleWin::ConnectionStatus()
{
	if (!MyDeviceDetected || ReadHandle == INVALID_HANDLE_VALUE)
		return "Pendant NOT connected (check the USB receiver)";
	if (!HB03Family)
		return "Connected to a Shuttle, not a pendant";
	CString text = IsHB04 ? "HB04 receiver connected" : "HB03 receiver connected";
	if (WriteHandle != INVALID_HANDLE_VALUE && ScreenSent != 0 && GetTickCount() - ScreenSent < 3000)
		text += ", screen data sending";
	else
	{
		// say which step is failing
		CString reason;
		if (LastTick == 0 || GetTickCount() - LastTick > 2000)
			reason = "plugin timer not running";
		else if (GetDRO == NULL)
			reason = "Mach3 gave no readout function";
		else if (ScreenError != 0)
			reason.Format("send error %lu", ScreenError);
		else if (WriteHandle == INVALID_HANDLE_VALUE)
			reason = "screen interface not open";
		else
			reason = "nothing sent yet";
		text += ", screen NOT sending: " + reason;
	}
	return text;
}

// Handle every report that has arrived, each exactly once. Only one read is ever outstanding.
void ShuttleWin::ReadReports()
{
	for (int i = 0; i < 32 && ReadHandle != INVALID_HANDLE_VALUE; i++)
	{
		if (!ReadPending)
		{
			if (!ReadFile(ReadHandle, ReadBuffer, xhc::REPORT_SIZE, NULL, &HIDOverlapped) && GetLastError() != ERROR_IO_PENDING)
			{
				CloseReader();
				MyDeviceDetected = false;
				return;
			}
			ReadPending = true;
		}

		DWORD count = 0;
		if (!GetOverlappedResult(ReadHandle, &HIDOverlapped, &count, FALSE))
		{
			if (GetLastError() != ERROR_IO_INCOMPLETE)
			{
				ReadPending = false;
				CloseReader();
				MyDeviceDetected = false;
			}
			return;
		}
		ReadPending = false;

		if (HB03Family)
		{
			xhc::Report report;
			if (xhc::Parse(ReadBuffer, count, report))
				HandlePendantReport(report);
		}
		else if (count == xhc::REPORT_SIZE)
		{
			memcpy(InputReport, ReadBuffer, count);
			TranslateConditions();
		}
	}
}

void ShuttleWin::CallWheels()
{
	// lets measure the time taken..
	// diff is now total ticks since last time..
	// first inner wheel
	signed int newcount = (first & 0x00ff0000) >> 16;
	int diff = WheelPos - newcount;
	if (abs(diff) > 128)
	{
		if (diff > 128)
		{
			diff = 256 - diff; // rollover of the counter..
			LastPos = (newcount - diff);
		}
		else if (diff < -128)
		{
			diff = -(256 + diff);
			LastPos = (newcount - diff);
		}
	}

	double Speed = abs(diff); // number of counts change from last reading..

	if (WheelPos != newcount)
	{
		WheelPos = (signed int)newcount;
		OnWheelPos(WheelPos);
	}

	newcount = (first & 0x0000ff00) >> 8;
	if (OuterWheel != newcount)
	{
		OuterWheel = (signed int)newcount;
		OnOuterPos(OuterWheel);
		// call any code specific to when outer wheel is turned here..
	}
}

void ShuttleWin::CallButtons()
{
	for (int x = 0; x < 15; x++)
	{
		bool check = (((second >> x) & 0x01) ? 1 : 0);
		if (Buttons[x] != check)
		{
			Buttons[x] = check;
			if (check)
				ButtonDown(x);
			else
				ButtonUp(x);
		}
	}
}

void ShuttleWin::OnTimer(UINT nIDEvent)
{
	LastTick = GetTickCount();
	if (!MyDeviceDetected)
	{
		// not there at startup, or lost since: look again every two seconds
		if (!InTimer && GetTickCount() - ReconnectTried >= 2000)
		{
			ReconnectTried = GetTickCount();
			CloseReader();
			CloseScreen();
			GetHIDDevice();
		}
		return;
	}

	if (planner::NothingQueued(MainPlanner) && Engine->TrajHead == Engine->TrajIndex)
		WasG90 = _setup->distance_mode == MODE_ABSOLUTE;

	// this makes it wait if the Probe was used as a shutoff for a jog move;
	if (Engine->InSigs[DIGITIZE].Active && Engine->Axis[0].Memory[6] == 2 && Engine->InSigs[DIGITIZE].Activated)
		restart = true; // ignore jogs till wheels are zeroed.

	// a button action can pump messages, so guard against re-entry
	if (!InTimer)
	{
		InTimer = true;
		ReadReports();
		if (HB03Family)
		{
			// one move per tick; clicks arriving while the machine is still moving are dropped
			int clicks = PendantWheel.Take();
			int axis = xhc::AxisFor(LastHB03Selector, IsHB04);
			if (clicks != 0 && axis >= 0 && !Configuring && !Engine->EStop && !LockWheel && !Jogging && Engine->TrajHead == Engine->TrajIndex)
				IncrementalMove(axis, clicks * planner::Increment(MainPlanner));
			UpdateScreen();
		}
		else
			TranslateConditions(); // the Shuttle wheel also needs this when nothing new arrived
		InTimer = false;
	}
	CWnd::OnTimer(nIDEvent);
}

void ShuttleWin::ButtonUp(int button) // operate the button
{
	CString ThisBut = ButtonLabels[ButtonCodes[button]];
	ReleaseCode(atoi(ThisBut));
}

void ShuttleWin::ReleaseCode(int code)
{
	switch (code)
	{
	case (810):
	case (811):
		Engine->Axis[CurrentAxis].Dec = true; // turn off the axis if it is jogging
		Code("ENDJOG");
		Jogging = false;
		break;
	}
}

void ShuttleWin::ButtonDown(int button) // operate the button
{
	CString ThisBut = ButtonLabels[ButtonCodes[button]];
	PressCode(atoi(ThisBut));
}

void ShuttleWin::PressCode(int code)
{
	CString Mac;
	if (code == xhc::ACTION_NONE)
		return;
	if (Configuring && code != 1003)
		return;
	if (code != 809 && LockShuttle)
	{
		MessageBeep(MB_ICONEXCLAMATION);
		return;
	}
	// no continuous jog from the pendant unless its selector is on an axis
	if (HB03Family && (code == 810 || code == 811) && xhc::AxisFor(LastHB03Selector, IsHB04) < 0)
		return;
	MessageBeep(MB_OK);
	if (code < 800 || code >= 900)
		DoButton(code); // do the function...
	else
	{
		// special button processing here.any 800 series command
		switch (code)
		{
		case (806):
			LockWheel = true;

			SetMachError(" Shuttle Wheel Locked. ");
			Engine->Axis[CurrentAxis].Dec = true; // turn off the axis if it is jogging
			Code("ENDJOG");
			break;
		case (807):
			LockWheel = false;
			SetMachError(" Shuttle Wheel Unlocked. ");
			restart = true;
			break;
		case (800):
			if (CurrentAxis != 0)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				CurrentAxis = 0;
				SetMachError(" X Shuttle Axis selected. ");
				restart = true;
			}
			break;
		case (801):
			if (CurrentAxis != 1)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				CurrentAxis = 1;
				SetMachError(" Y Shuttle Axis selected. ");
				restart = true;
			}
			break;
		case (802):
			if (CurrentAxis != 2)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				SetMachError(" Z Shuttle Axis selected. ");
				CurrentAxis = 2;
				restart = true;
			}
			break;
		case (803):
			if (CurrentAxis != 3)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				SetMachError(" A Shuttle Axis selected. ");
				CurrentAxis = 3;
				restart = true;
			}
			break;
		case (804):
			if (CurrentAxis != 4)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				SetMachError(" B Shuttle Axis selected. ");
				CurrentAxis = 4;
				restart = true;
			}
			break;
		case (805):
			if (CurrentAxis != 5)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
				SetMachError(" C Shuttle Axis selected. ");
				CurrentAxis = 5;
				restart = true;
			}
			break;
		case (808):
			LockWheel = !LockWheel;
			if (LockWheel)
			{
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
			}
			if (LockWheel)
				SetMachError(" Shuttle Wheel Locked. ");
			else
			{
				SetMachError(" Shuttle Wheel Unlocked. ");
				restart = true;
			}
			break;
		case (809):
			LockShuttle = !LockShuttle;
			if (LockShuttle)
			{
				LockWheel = true;
				SetMachError(" Shuttle Locked. ");
				Engine->Axis[CurrentAxis].Dec = true;
				Code("ENDJOG");
			}
			else
			{
				SetMachError("Shuttle Unlocked. ");
				LockWheel = false;
				restart = true;
			}
			break;
		case (810):
			if (LockWheel)
			{
				SetMachError(" Wheel Locked. Unlock first. ");
				break;
			}
			Jogging = true;
			Engine->Axis[CurrentAxis].MaxVelocity = planner::Velocity(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].Acceleration = planner::Acceleration(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].MasterVelocity = planner::Velocity(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].Dec = false;
			Engine->Axis[CurrentAxis].Jogging = true;
			Engine->Axis[CurrentAxis].JoggDir = 0;
			Code("DOJOG");
			break;
		case (811):
			if (LockWheel)
			{
				SetMachError(" Wheel Locked. Unlock first. ");
				break;
			}
			Jogging = true;
			Engine->Axis[CurrentAxis].MaxVelocity = planner::Velocity(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].Acceleration = planner::Acceleration(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].MasterVelocity = planner::Velocity(MainPlanner, CurrentAxis);
			Engine->Axis[CurrentAxis].Dec = false;
			Engine->Axis[CurrentAxis].Jogging = true;
			Engine->Axis[CurrentAxis].JoggDir = 1;
			Code("DOJOG");
			break;
		case (812):

			IncMode = !IncMode;
			if (IncMode)
				SetMachError(" Center Wheel Incremental. ");
			else
				SetMachError("Center Wheel Velocity mode");
			break;
		case (813):

			Mac.Format("M%d", m_Macro1);
			Code(Mac);
			SetMachError(" Custom Macro #1 executed. ");
			break;
		case (814):
			Mac.Format("M%d", m_Macro2);
			Code(Mac);
			SetMachError(" Custom Macro #2 executed. ");
			break;
		case (815):

			DoButton(m_OEM1);
			SetMachError(" OEM Function #1 executed. ");
			break;
		case (816):

			DoButton(m_OEM2);
			SetMachError("OEM Function #2 executed.");
			break;
		case (xhc::ACTION_START_PAUSE):
			// LED 804 is Mach3's Start LED. Without GetLED, pause: the safe choice.
			if (GetLED == NULL || GetLED(804))
				DoButton(1001);
			else
				DoButton(1000);
			break;
		}
	}
}

void ShuttleWin::OnWheelPos(int Pos)
{

	if (LockWheel || Jogging)
		return;
	if (Engine->TrajHead != Engine->TrajIndex)
		return;
	WheelJogOn = true;
	int dir = (Pos < LastPos) ? 1 : 0;
	LastPos = Pos;
	if (IncMode)
	{
		IncrementalMove(CurrentAxis, dir == 0 ? planner::Increment(MainPlanner) : -planner::Increment(MainPlanner));
		return;
	}

	double tVel = ((double)planner::Velocity(MainPlanner, CurrentAxis)) * (_setup->JogPercent / 100); // get current Jog Speed.
	tVel *= fabs((WheelSpeed / 1));														 // percentage of speed..
	if (WheelSpeed > .75)
		int g = 1;
	if (tVel != 0)
	{
		Engine->Axis[CurrentAxis].MaxVelocity = (int)tVel;
		Engine->Axis[CurrentAxis].Acceleration = planner::Acceleration(MainPlanner, CurrentAxis);
		Engine->Axis[CurrentAxis].MasterVelocity = planner::Velocity(MainPlanner, CurrentAxis);
		Engine->Axis[CurrentAxis].Dec = false;
		Engine->Axis[CurrentAxis].Jogging = true;
		Engine->Axis[CurrentAxis].JoggDir = dir;
		Code("DOJOG");
	}
	else
	{
		Engine->Axis[CurrentAxis].Dec = true;
		Code("ENDJOG");
	}
}

void ShuttleWin::IncrementalMove(int axis, double distance)
{
	CString Block, name;

	if (_setup->Rotation == 0 || axis > 1)
	{
		GetAxisPos(axis, &name);
		Block.Format("G91G1 %s %.4f", (LPCTSTR)name, distance);
	}
	else
	{
		// rotated incremental jog.
		double ang = _setup->Rotation * .017453293; // convert to Radians
		double dx = (axis == 0) ? distance : 0;
		double dy = (axis == 1) ? distance : 0;
		// all axis incrmented, just rotate x,y back.
		double rotx = (dx * cos(ang) - dy * sin(-ang));
		double roty = (dy * cos(ang) + dx * sin(-ang));
		Block.Format("G91G1 X%.4f Y%.4f ", rotx, roty);
	}
	Code(Block);
	if (WasG90)
		Code("G90");
}

void ShuttleWin::OnOuterPos(int pos)
{
	double dJogRates[] = {0.0, 0.01, 0.02, 0.05, 0.1, 0.25, 0.5, 1.0};

	if (pos > 100)
		pos = -(256 - pos);
	if (LockWheel || WheelJogOn || Jogging)
		return;						   // no usage if wheel is locked..
	if (restart && LastOutterPos != 0) // THis is to make sure that the dial has gone back to "0" before we start to jog a new axis
	{
		if (pos == 0)
		{
			restart = false;
		}
		else
		{
			LastOutterPos = pos;
		}
		return;
	}
	LastOutterPos = pos;
	if (Engine->TrajHead != Engine->TrajIndex)
		return;
	int dir = (pos < 0) ? 1 : 0;
	if (Engine->Axis[CurrentAxis].Jogging && Engine->Axis[CurrentAxis].JoggDir != dir)
		pos = 0; // stop this axis first..

	double tVel1 = ((double)planner::Velocity(MainPlanner, CurrentAxis)) * (_setup->JogPercent / 100); // get current Jog Speed.
	double tVel = dJogRates[abs(pos)] * tVel1;											  // percentage of speed..
	if (tVel != 0)
	{
		Engine->Axis[CurrentAxis].MaxVelocity = (int)tVel;
		Engine->Axis[CurrentAxis].Acceleration = planner::Acceleration(MainPlanner, CurrentAxis);
		Engine->Axis[CurrentAxis].MasterVelocity = planner::Velocity(MainPlanner, CurrentAxis);
		Engine->Axis[CurrentAxis].Dec = false;
		Engine->Axis[CurrentAxis].Jogging = true;
		Engine->Axis[CurrentAxis].JoggDir = dir;
		restart = false;
		Code("DOJOG");
	}
	else
	{
		Engine->Axis[CurrentAxis].Dec = true;
		Code("ENDJOG");
	}
}
double ShuttleWin::GetAxisPos(int Axis, CString *AxisName)
{
	static const char *names[] = {"X", "Y", "Z", "A", "B", "C"};
	if (Axis < 0 || Axis > 5)
		return 0;
	*AxisName = names[Axis];
	return planner::Position(MainPlanner, Axis);
}

// Status messages only go to the debugger. Writing Mach3's LastError string from a
// plugin built with a different compiler is not worth the crash risk.
void ShuttleWin::SetMachError(CString Message)
{
	OutputDebugString("ShuttlePro: " + Message + "\n");
}
