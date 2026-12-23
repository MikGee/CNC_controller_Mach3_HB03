// MachDevImplementation.cpp
// This is the place where the implementor puts his/her code to actually implement the plugin
//
// -----------------------------------------------------------------------------------------------------
// Revision History:
// 7 June 2006 - Separated from MachDevice by JAP
// -----------------------------------------------------------------------------------------------------

//                    Blank Device

#include "stdafx.h"
#include "resource.h"
#include "TrajectoryControl.h"
#include "Mach4View.h"
#include "Engine.h"
#include "rs274ngc.h"
#include "XMLProfile.h"
#include <wtypes.h>
#include <initguid.h>

#include "MachDevImplementation.h"
#include "shuttlewin.h"
#include "propertiesdlg.h"
#include "PendantDlg.h"

extern bool ShuttleOpened;
extern short ButtonCodes[15];
extern CXMLProfile *DevProf;
extern int ProductID;
extern short m_Macro1;
extern short m_Macro2;
extern short m_OEM1;
extern short m_OEM2;

// --------------------------------------->>>>>>> See this file for the Mach functions that can be
//												called and the pointers to the variable blocks.
// #include "xxxxxxxx.h"					// add includes for code you call here

#include <mmsystem.h>
#include <math.h>

// ==================================================================================================
//
// Global variables for this code
//
// ===================================================================================================

extern CMach4View *MachView;

ShuttleWin *Shuttle;

// Templates of control routines.

// ==================================================================================================
//
// Declare helper routines for your code - more obvious here than in your header
//
//====================================================================================================

//  Routines.

#include "hidsdi.h"
#include <setupapi.h>
#include <dbt.h>

// Pendant keys: defaults from PendantDecode.h, each can be overridden in the Mach3 profile with
// <Shuttle><HB03KEYxx> (or HB04KEYxx), xx = key code in hex, value = Mach3 button code (899 = none).
static void LoadPendantKeys(CXMLProfile *profile, bool isHB04)
{
	CString name;
	for (int key = 1; key < 256; key++)
	{
		int action = xhc::DefaultAction((unsigned char)key, isHB04);
		if (key <= 0x17)
		{
			name.Format("%sKEY%02X", isHB04 ? "HB04" : "HB03", key);
			action = profile->GetProfileInt("Shuttle", name, action);
		}
		Shuttle->KeyAction[key] = action;
	}
}

// Key setup for the HB03/HB04. Changes are saved in the profile and used at once.
static CString PendantStatus()
{
	return Shuttle->ConnectionStatus();
}

static void ConfigurePendant(CXMLProfile *profile, bool isHB04)
{
	LoadPendantKeys(profile, isHB04);
	int actions[256];
	for (int key = 0; key < 256; key++)
		actions[key] = Shuttle->KeyAction[key];

	PendantDlg dlg(isHB04, actions, PendantStatus);
	Shuttle->Configuring = true;
	bool accepted = dlg.DoModal() == IDOK;
	Shuttle->Configuring = false;
	if (!accepted)
		return;

	CString name;
	for (int key = 1; key <= 0x17; key++)
	{
		Shuttle->KeyAction[key] = actions[key];
		name.Format("%sKEY%02X", isHB04 ? "HB04" : "HB03", key);
		profile->WriteProfileInt("Shuttle", name, actions[key]);
	}
}

//======================================================================================================
//
// Here are the routines which are called by Mach3 via MachDevice. They are the "meat" of every plugin
//
//====================================================================================================

void myCleanUp() // used for destrcution of variables prior to exit..  Called as MAch3 shuts down.
{
	delete Shuttle;
}

CString myProfileInit(CString name, CXMLProfile *DevProf)
// initial access to Mach profile when enumerating available plugins
// Returns the second half on the "pluging id" for the list in Operator
// MachDevice adds the file name at the start of the string

{
	// this gets the default directory DefDir in which Mach3 is located.  and the profile name ex. "Mach3Mill"
	// DefDir = DevProf->GetProfileString("Preferences","DefDir","C:\\Mach3\\");
	// Profile = DevProf->GetProfileString("Preferences","Profile","Mach3Mill");
	return " Contour Shuttle/HB03 Pendants - A.Fenerty + HB03 Adaptation";
} // myProfileInit

void myInitControl()
// called during Mach initialisation. You can influence subsequent init by actions here

{

	Shuttle = new ShuttleWin();
	// Our own hidden window, for the timer and USB notices. It must not be a child of
	// MachView: this MFC looks for m_hWnd at a different place than Mach3's does, so
	// creating the child fails and no timer message ever arrives.
	Shuttle->CreateEx(0, AfxRegisterWndClass(0), "ShuttlePro pendant", WS_POPUP, 0, 0, 0, 0, NULL, NULL);
	return;
} // myInitControl

void myPostInitControl()
// called when mach fully set up so all data can be used but initialization  outcomes not affected

{

	CString form;
	for (int x = 0; x < 15; x++)
	{
		form.Format("BUTTON%d", x);
		ButtonCodes[x] = DevProf->GetProfileInt("Shuttle", form, 0);
	}
	ProductID = DevProf->GetProfileInt("Shuttle", "Product", 0xEB6E);
	ShuttleOpened = Shuttle->GetHIDDevice(); // sets ProductID to the device found
	LoadPendantKeys(DevProf, Shuttle->IsHB04);

	m_Macro1 = DevProf->GetProfileInt("Shuttle", "Macro1", 00);
	m_Macro2 = DevProf->GetProfileInt("Shuttle", "Macro2", 00);
	m_OEM1 = DevProf->GetProfileInt("Shuttle", "OEM1", 00);
	m_OEM2 = DevProf->GetProfileInt("Shuttle", "OEM2", 00);

	return;
} // myPostInitControl

void myConfig(CXMLProfile *DevProf)
// Called to configure the device
// Has read/write access to Mach XML profile to remember what it needs to.

{
	int product = DevProf->GetProfileInt("Shuttle", "Product", 0xEB6E);
	if (Shuttle->HB03Family || product == 0xEB6E || product == 0xEB70)
	{
		ConfigurePendant(DevProf, Shuttle->HB03Family ? Shuttle->IsHB04 : product == 0xEB70);
		return;
	}


	CString form;
	for (int x = 0; x < 15; x++)
	{
		form.Format("BUTTON%d", x);
		ButtonCodes[x] = DevProf->GetProfileInt("Shuttle", form, 0);
	}
	ProductID = DevProf->GetProfileInt("Shuttle", "Product", 0xEB6E);
	propertiesdlg *dlg = new propertiesdlg();
	dlg->DoModal();
	delete dlg;
	for (int x = 0; x < 15; x++)
	{
		form.Format("BUTTON%d", x);
		DevProf->WriteProfileInt("Shuttle", form, ButtonCodes[x]);
	}
	DevProf->WriteProfileInt("Shuttle", "Product", ProductID);
	DevProf->WriteProfileInt("Shuttle", "Macro1", m_Macro1);
	DevProf->WriteProfileInt("Shuttle", "Macro2", m_Macro2);
	DevProf->WriteProfileInt("Shuttle", "OEM1", m_OEM1);
	DevProf->WriteProfileInt("Shuttle", "OEM2", m_OEM2);

} // myConfig

void myUpdate()
// 10Hz update loop
// Updates the G100 10 times a second.
{

	// Check here for disconnection for G100. If more than 1/2 second has passed and no ethernet message, trigger an EStop
	// Inputs to InActive..

} // myUpdate

void myHighSpeedUpdate()
// called at 40Hz. This is used for Higher Res timing needs.
// only use as required, it can use alot of system reosurces.
// not really required in the G100, so Ill leave it blank for now..

{

} // myHighSpeed Update

// ======================================================================================================
//
// The Helpers follow
//
//=======================================================================================================

// put your helper routines here

// This is a helper for Debug Messages. Mach3's MainPlanner->DebugRun var makes messages fill the file up during a run.

// All the following code runs th evarious phases of the G100.

/// PHASE Code. The thing to remember about phase fucntions below, is they are all called 10 times a second whan their phase is active;

// Discovery. This guys job is to open the G100 in the event of boot, attach, or reflash timeouts. It allows for an asyncronous way
//            to attach to a G100 thats on the network. Furture work: Attach to selection of devices.
