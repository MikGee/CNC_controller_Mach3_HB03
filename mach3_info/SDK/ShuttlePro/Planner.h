// Planner.h : the only access to Mach3's trajectory planner block.
// The SDK's 2007 TrajectoryControl.h does not match Mach3 3.043, so these go through the
// 2009 struct in ..\MachIncludes2009. Never read MainPlanner through the old class.
#pragma once

namespace planner
{
	double Increment(const void *block);      // jog increment
	int Velocity(const void *block, int axis);     // axis 0..5
	int Acceleration(const void *block, int axis); // axis 0..5
	double Position(const void *block, int axis);  // axis 0..5
	bool NothingQueued(const void *block);
}
