// PendantDecode.h : decoding of XHC HB03/HB04 input reports.
// No Mach3 or MFC dependencies, so it can be tested on its own (see tests\pendant_decode_test.cpp).
//
// Report (6 bytes): 04, key code 1, key code 2, selector, signed wheel, day XOR key code 1
#pragma once

namespace xhc
{
	const int REPORT_SIZE = 6;
	const unsigned char REPORT_ID = 0x04;
	const int MAX_WHEEL = 10; // largest click count the pendant reports

	// Actions are Mach3 OEM button codes, or one of the plugin's own 800-series codes.
	const int ACTION_NONE = 899;
	const int ACTION_START_PAUSE = 817;

	struct Report
	{
		unsigned char key1;
		unsigned char key2;
		unsigned char selector;
		int wheel;
	};

	inline bool Parse(const unsigned char *data, unsigned long length, Report &report)
	{
		if (length < (unsigned long)REPORT_SIZE || data[0] != REPORT_ID)
			return false;
		report.key1 = data[1];
		report.key2 = data[2];
		report.selector = data[3];
		report.wheel = (signed char)data[4];
		if (report.wheel > MAX_WHEEL || report.wheel < -MAX_WHEEL)
			report.wheel = 0;
		return true;
	}

	// Axis to jog for a selector position, or -1 if the wheel must not move anything.
	inline int AxisFor(unsigned char selector, bool isHB04)
	{
		switch (selector)
		{
		case 0x11:
			return 0;
		case 0x12:
			return 1;
		case 0x13:
			return 2;
		case 0x18:
			return isHB04 ? 3 : -1; // on the HB03 this position is not an axis
		default:
			return -1; // off, feed, spindle, unknown
		}
	}

	// Tracks which key codes are held. A key may move between the two slots while held.
	class Keys
	{
	public:
		Keys() { held[0] = held[1] = 0; }

		void Update(unsigned char key1, unsigned char key2,
					unsigned char pressed[2], int &nPressed,
					unsigned char released[2], int &nReleased)
		{
			unsigned char now[2] = {key1, (unsigned char)(key2 == key1 ? 0 : key2)};
			nPressed = nReleased = 0;
			for (int i = 0; i < 2; i++)
			{
				if (now[i] && now[i] != held[0] && now[i] != held[1])
					pressed[nPressed++] = now[i];
				if (held[i] && held[i] != now[0] && held[i] != now[1])
					released[nReleased++] = held[i];
			}
			held[0] = now[0];
			held[1] = now[1];
		}

	private:
		unsigned char held[2];
	};

	// Sums wheel clicks between two timer ticks. Clicks never carry over to another selector position.
	class Wheel
	{
	public:
		Wheel() : selector(0), clicks(0) {}

		void Add(unsigned char newSelector, int delta)
		{
			if (newSelector != selector)
			{
				selector = newSelector;
				clicks = 0;
			}
			clicks += delta;
		}

		// Returns the clicks to move (limited to MAX_WHEEL) and clears the total.
		int Take()
		{
			int result = clicks;
			if (result > MAX_WHEEL)
				result = MAX_WHEEL;
			if (result < -MAX_WHEEL)
				result = -MAX_WHEEL;
			clicks = 0;
			return result;
		}

	private:
		unsigned char selector;
		int clicks;
	};

	// Default action for each key code. Keys that are not listed do nothing.
	inline int DefaultAction(unsigned char key, bool isHB04)
	{
		if (isHB04)
		{
			switch (key)
			{
			case 0x17: return 1021; // Reset
			case 0x16: return 1003; // Stop
			case 0x01: return 1017; // Goto zero
			case 0x02: return ACTION_START_PAUSE;
			case 0x03: return 1002; // Rewind
			case 0x08: return 104;  // Safe Z
			case 0x0C: return 110;  // Spindle
			case 0x0D: return 171;  // Step++
			default: return ACTION_NONE;
			}
		}
		switch (key)
		{
		case 0x01: return 1003; // Stop
		case 0x02: return ACTION_START_PAUSE;
		case 0x03: return 1002; // Rewind
		case 0x08: return 104;  // Safe Z
		case 0x09: return 1008; // X=0
		case 0x0A: return 1009; // Y=0
		case 0x0B: return 1010; // Z=0
		case 0x0C: return 1017; // Goto zero
		case 0x0D: return 101;  // Step left
		case 0x0E: return 100;  // Step right
		case 0x10: return 110;  // Spindle
		default: return ACTION_NONE;
		}
	}
}
