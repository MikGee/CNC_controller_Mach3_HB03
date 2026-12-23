// Planner.cpp : built without the precompiled header, because the 2009 SDK headers
// cannot be mixed with the 2007 ones used by the rest of the plugin.
#include <afxwin.h>
#include <stddef.h>
#include "../MachIncludes2009/_TrajectoryControl.h"
#include "Planner.h"

// Offsets checked against the 2014 ShuttlePro.dll that runs correctly on this Mach3.
static_assert(sizeof(_TrajectoryControl) == 2800816, "planner block size");
static_assert(offsetof(_TrajectoryControl, m_Increment) == 0xC3C50, "m_Increment offset");
static_assert(offsetof(_TrajectoryControl, XPosition) == 0x11DC40, "XPosition offset");

namespace planner
{
	static const _TrajectoryControl *Block(const void *block)
	{
		return static_cast<const _TrajectoryControl *>(block);
	}

	double Increment(const void *block) { return Block(block)->m_Increment; }
	int Velocity(const void *block, int axis) { return Block(block)->Vels[axis]; }
	int Acceleration(const void *block, int axis) { return Block(block)->Accs[axis]; }

	double Position(const void *block, int axis)
	{
		const _TrajectoryControl *p = Block(block);
		const double *positions[] = {&p->XPosition, &p->YPosition, &p->ZPosition, &p->APosition, &p->BPosition, &p->CPosition};
		return (axis >= 0 && axis < 6) ? *positions[axis] : 0;
	}

	bool NothingQueued(const void *block)
	{
		const _TrajectoryControl *p = Block(block);
		return p->CannonBuffer.nCommands == 0 && p->CommandBuffer.head == p->CommandBuffer.tail;
	}
}
