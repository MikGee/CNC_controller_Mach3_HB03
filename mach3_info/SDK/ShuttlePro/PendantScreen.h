// PendantScreen.h : builds the XHC HB03/HB04 screen data.
// No Mach3 or MFC dependencies, so it can be tested on its own (see tests\pendant_screen_test.cpp).
// Layout from openxhc's xhc_mpg_hid_format.pdf. The data goes to the pendant as
// HID feature reports of 8 bytes: report ID 06 followed by 7 bytes of it.
#pragma once

#include <math.h>
#include <string.h>

namespace xhc
{
	const int SCREEN_MAX = 37; // long positions; 31 with short ones

	// The protocol notes give the HB03 short (3 byte) positions, but our HB03 (10CE:EB6E)
	// reads the long (4 byte) HB04 ones, confirmed from photos of its screen.
	const bool HB03_LONG_POSITIONS = true;
	const int FRAME_SIZE = 8;
	const unsigned char FRAME_ID = 0x06;
	const unsigned char STATE_RUNNING = 0x01;

	struct Screen
	{
		double work[3];
		double machine[3];
		double feedOverride;
		double spindleOverride;
		double feed;
		double spindle;
		double step; // jog increment in Mach3 units
		bool running;
	};

	// The pendant shows the step as a multiple of 0.001. Returns 0 if it has no code for this increment.
	inline unsigned char StepCode(double step)
	{
		static const int multiples[] = {1, 5, 10, 20, 30, 40, 50, 100, 500, 1000};
		for (int i = 0; i < 10; i++)
			if (fabs(step * 1000.0 - multiples[i]) < 0.01)
				return (unsigned char)(i + 1);
		return 0;
	}

	inline void Put16(unsigned char *out, int &n, unsigned int value)
	{
		out[n++] = (unsigned char)(value & 0xFF);
		out[n++] = (unsigned char)((value >> 8) & 0xFF);
	}

	inline unsigned int Whole(double value)
	{
		if (!(value > 0)) // also catches NaN
			return 0;
		if (value > 65535.0)
			return 65535;
		return (unsigned int)(value + 0.5);
	}

	// Integer part, then the fraction with the sign in its top bit:
	// HB03 one byte of hundredths, HB04 two bytes of ten-thousandths.
	inline void PutPosition(unsigned char *out, int &n, double value, bool isHB04)
	{
		const unsigned int scale = isHB04 ? 10000 : 100;
		double magnitude = fabs(value);
		if (!(magnitude >= 0))
			magnitude = 0;
		if (magnitude > 65535.0)
			magnitude = 65535.0;

		unsigned long whole = (unsigned long)magnitude;
		unsigned long fraction = (unsigned long)((magnitude - whole) * scale + 0.5);
		if (fraction >= scale) // rounded up to the next whole number
		{
			fraction -= scale;
			whole++;
		}
		bool negative = value < 0 && (whole || fraction);

		Put16(out, n, whole > 65535 ? 65535 : whole);
		if (isHB04)
			Put16(out, n, fraction | (negative ? 0x8000 : 0));
		else
			out[n++] = (unsigned char)(fraction | (negative ? 0x80 : 0));
	}

	// Writes the screen data into out (SCREEN_MAX bytes) and returns its length.
	inline int BuildScreen(const Screen &screen, bool isHB04, unsigned char day, unsigned char *out)
	{
		int n = 0;
		Put16(out, n, 0xFDFE);
		out[n++] = day;
		for (int i = 0; i < 3; i++)
			PutPosition(out, n, screen.work[i], isHB04);
		for (int i = 0; i < 3; i++)
			PutPosition(out, n, screen.machine[i], isHB04);
		Put16(out, n, Whole(screen.feedOverride));
		Put16(out, n, Whole(screen.spindleOverride));
		Put16(out, n, Whole(screen.feed));
		Put16(out, n, Whole(screen.spindle));
		out[n++] = StepCode(screen.step);
		out[n++] = screen.running ? STATE_RUNNING : 0;
		return n;
	}

	// Fills feature report number index (0, 1, ...). Returns false when the data is used up.
	inline bool Frame(const unsigned char *data, int length, int index, unsigned char frame[FRAME_SIZE])
	{
		const int chunk = FRAME_SIZE - 1;
		int offset = index * chunk;
		if (offset >= length)
			return false;
		int count = length - offset < chunk ? length - offset : chunk;
		memset(frame, 0, FRAME_SIZE);
		frame[0] = FRAME_ID;
		memcpy(frame + 1, data + offset, count);
		return true;
	}
}
