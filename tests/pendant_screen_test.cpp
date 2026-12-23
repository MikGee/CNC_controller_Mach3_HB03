// Tests for PendantScreen.h. Run with --send to also put a test screen on a connected pendant.
// Build: cl /nologo /EHsc /W4 pendant_screen_test.cpp
#include <windows.h>
#include <setupapi.h>
extern "C"
{
#include "../mach3_info/SDK/ShuttlePro/hidsdi.h"
}
#include "../mach3_info/SDK/ShuttlePro/PendantScreen.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

#pragma comment(lib, "setupapi.lib")

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static void TestEncoding()
{
	using namespace xhc;
	unsigned char b[SCREEN_MAX];
	int n;

	// examples from the protocol notes
	n = 0;
	PutPosition(b, n, -117.33, false);
	CHECK(n == 3 && b[0] == 117 && b[1] == 0 && b[2] == (33 | 0x80));
	n = 0;
	PutPosition(b, n, -220.334, true);
	CHECK(n == 4 && b[0] == 220 && b[1] == 0 && (b[2] | (b[3] << 8)) == (3340 | 0x8000));

	// rounding carries into the whole part, and there is no minus zero
	n = 0;
	PutPosition(b, n, 9.999, false);
	CHECK(b[0] == 10 && b[2] == 0);
	n = 0;
	PutPosition(b, n, -0.001, false);
	CHECK(b[0] == 0 && b[2] == 0);

	CHECK(StepCode(0.001) == 1 && StepCode(0.01) == 3 && StepCode(0.1) == 8 && StepCode(1.0) == 10);
	CHECK(StepCode(0.25) == 0);

	Screen s = {{1.5, -2.25, 3}, {10, 20, 30}, 100, 80, 1200, 18000, 0.1, true};
	CHECK(BuildScreen(s, false, 23, b) == 31);
	CHECK(b[0] == 0xFE && b[1] == 0xFD && b[2] == 23);
	CHECK(b[3] == 1 && b[5] == 50);            // work X
	CHECK(b[6] == 2 && b[8] == (25 | 0x80));   // work Y
	CHECK(b[12] == 10);                        // machine X
	CHECK(b[21] == 100 && b[23] == 80);        // overrides
	CHECK((b[25] | (b[26] << 8)) == 1200 && (b[27] | (b[28] << 8)) == 18000);
	CHECK(b[29] == 8 && b[30] == STATE_RUNNING);

	unsigned char f[FRAME_SIZE];
	CHECK(Frame(b, 31, 0, f) && f[0] == FRAME_ID && f[1] == 0xFE && f[2] == 0xFD);
	CHECK(Frame(b, 31, 4, f) && f[3] == STATE_RUNNING && f[4] == 0); // last 3 bytes, padded
	CHECK(!Frame(b, 31, 5, f));
	CHECK(BuildScreen(s, true, 23, b) == 37);
}

static int Send()
{
	GUID guid;
	HidD_GetHidGuid(&guid);
	HDEVINFO list = SetupDiGetClassDevsA(&guid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
	SP_DEVICE_INTERFACE_DATA iface;
	iface.cbSize = sizeof(iface);
	int result = 1;

	for (DWORD i = 0; result && SetupDiEnumDeviceInterfaces(list, NULL, &guid, i, &iface); i++)
	{
		char buffer[1024];
		SP_DEVICE_INTERFACE_DETAIL_DATA_A *detail = (SP_DEVICE_INTERFACE_DETAIL_DATA_A *)buffer;
		detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
		if (!SetupDiGetDeviceInterfaceDetailA(list, &iface, detail, sizeof(buffer), NULL, NULL))
			continue;
		HANDLE h = CreateFileA(detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
		if (h == INVALID_HANDLE_VALUE)
			continue;

		HIDD_ATTRIBUTES attributes;
		attributes.Size = sizeof(attributes);
		PHIDP_PREPARSED_DATA preparsed;
		HIDP_CAPS caps;
		memset(&caps, 0, sizeof(caps));
		if (HidD_GetAttributes(h, &attributes) && attributes.VendorID == 0x10CE && HidD_GetPreparsedData(h, &preparsed))
		{
			HidP_GetCaps(preparsed, &caps);
			HidD_FreePreparsedData(preparsed);
		}
		if (caps.FeatureReportByteLength >= xhc::FRAME_SIZE && caps.FeatureReportByteLength <= 64)
		{
			bool isHB04 = attributes.ProductID == 0xEB70;
			xhc::Screen s = {{12.34, -56.78, 9.01}, {100.5, 200.25, -300.75}, 100, 100, 1234, 5678, 0.1, false};
			SYSTEMTIME now;
			GetLocalTime(&now);
			unsigned char data[xhc::SCREEN_MAX];
			int length = xhc::BuildScreen(s, isHB04 || xhc::HB03_LONG_POSITIONS, (unsigned char)now.wDay, data);
			unsigned char frame[64] = {0};
			result = 0;
			for (int f = 0; xhc::Frame(data, length, f, frame); f++)
				if (!HidD_SetFeature(h, frame, caps.FeatureReportByteLength))
				{
					printf("send failed, error %lu\n", GetLastError());
					result = 1;
					break;
				}
			if (!result)
				printf("Sent to %s. The screen should show work 12.34 -56.78 9.01, machine 100.50 200.25 -300.75, F 1234, S 5678.\n", isHB04 ? "HB04" : "HB03");
		}
		CloseHandle(h);
	}
	SetupDiDestroyDeviceInfoList(list);
	if (result)
		printf("No pendant screen written (not connected?).\n");
	return result;
}

int main(int argc, char **argv)
{
	TestEncoding();
	printf(failures ? "%d FAILED\n" : "all tests passed\n", failures);
	if (failures)
		return 1;
	return (argc > 1 && strcmp(argv[1], "--send") == 0) ? Send() : 0;
}
