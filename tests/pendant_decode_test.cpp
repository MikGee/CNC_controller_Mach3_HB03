// Tests for PendantDecode.h. Pass hb03_monitor.csv to also replay the captured reports.
// Build: cl /nologo /EHsc /W4 pendant_decode_test.cpp
#include "../mach3_info/SDK/ShuttlePro/PendantDecode.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

int main(int argc, char **argv)
{
	using namespace xhc;
	unsigned char p[2], r[2];
	int np, nr;
	Report rep;

	// Stop must stop, never start
	CHECK(DefaultAction(0x01, false) == 1003);
	CHECK(DefaultAction(0x16, true) == 1003);
	for (int k = 0; k < 256; k++)
	{
		CHECK(DefaultAction((unsigned char)k, false) != 1000);
		CHECK(DefaultAction((unsigned char)k, true) != 1000);
	}

	// one key is one press and one release; holding does not repeat
	Keys keys;
	keys.Update(0x17, 0, p, np, r, nr);
	CHECK(np == 1 && p[0] == 0x17 && nr == 0);
	keys.Update(0x17, 0, p, np, r, nr);
	CHECK(np == 0 && nr == 0);
	// second key, then first released and second moves into slot 1
	keys.Update(0x17, 0x02, p, np, r, nr);
	CHECK(np == 1 && p[0] == 0x02 && nr == 0);
	keys.Update(0x02, 0, p, np, r, nr);
	CHECK(np == 0 && nr == 1 && r[0] == 0x17);
	keys.Update(0, 0, p, np, r, nr);
	CHECK(np == 0 && nr == 1 && r[0] == 0x02);

	// only axis positions jog
	CHECK(AxisFor(0x11, false) == 0 && AxisFor(0x12, false) == 1 && AxisFor(0x13, false) == 2);
	CHECK(AxisFor(0x00, false) == -1 && AxisFor(0x14, false) == -1 && AxisFor(0x15, false) == -1);
	CHECK(AxisFor(0x18, false) == -1 && AxisFor(0x18, true) == 3);

	// wheel: signed, summed, limited, taken once, not carried across selector positions
	Wheel w;
	w.Add(0x11, 2);
	w.Add(0x11, -5);
	CHECK(w.Take() == -3);
	CHECK(w.Take() == 0);
	w.Add(0x11, 9);
	w.Add(0x11, 9);
	CHECK(w.Take() == MAX_WHEEL);
	w.Add(0x11, 4);
	w.Add(0x12, 1);
	CHECK(w.Take() == 1);

	const unsigned char good[6] = {0x04, 0, 0, 0x11, 0xFF, 0x1E};
	CHECK(Parse(good, 6, rep) && rep.wheel == -1 && rep.selector == 0x11);
	CHECK(!Parse(good, 5, rep));
	const unsigned char wrongId[6] = {0x06, 1, 0, 0x11, 1, 0};
	CHECK(!Parse(wrongId, 6, rep));

	if (argc > 1)
	{
		std::ifstream in(argv[1]);
		std::string line;
		std::getline(in, line); // header
		Keys replay;
		int reports = 0, presses = 0, releases = 0, clicks = 0;
		while (std::getline(in, line))
		{
			std::stringstream hex(line.substr(line.rfind(',') + 1));
			unsigned char data[6];
			unsigned int v;
			int n = 0;
			while (n < 6 && (hex >> std::hex >> v))
				data[n++] = (unsigned char)v;
			CHECK(Parse(data, n, rep));
			replay.Update(rep.key1, rep.key2, p, np, r, nr);
			reports++;
			presses += np;
			releases += nr;
			if (AxisFor(rep.selector, false) >= 0)
				clicks += abs(rep.wheel);
			else
				CHECK(rep.wheel == 0 || rep.selector != 0);
		}
		printf("replayed %d reports: %d key presses, %d releases, %d jog clicks\n", reports, presses, releases, clicks);
		CHECK(reports > 0 && presses == releases);
	}

	printf(failures ? "%d FAILED\n" : "all tests passed\n", failures);
	return failures ? 1 : 0;
}
