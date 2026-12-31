/* Copyright (C) 2012-2027 Stefan-Mihai MOGA
This file is part of IntelliTask application developed by Stefan-Mihai MOGA.
IntelliTask is an alternative Windows version to the famous Task Manager!

IntelliTask is free software: you can redistribute it and/or modify it
under the terms of the GNU General Public License as published by the Open
Source Initiative, either version 3 of the License, or any later version.

IntelliTask is distributed in the hope that it will be useful, but
WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
IntelliTask. If not, see <http://www.opensource.org/licenses/gpl-3.0.html>*/

#pragma once

#include <windows.h>

// Share of the whole machine's CPU capacity used by one process between two samples.
// The times come from the system process snapshot, so no process handle is needed.
// With the busy time of all the processors as the process time, it is the usage of the whole machine.
class CpuUsage
{
public:
	CpuUsage();

	// Both times are in 100 ns units: the kernel + user time of the process and of the whole system.
	DOUBLE Sample(ULONGLONG nProcessTime, ULONGLONG nSystemTime);
	DOUBLE GetUsage() const { return m_nCpuUsage; }
	// False until the first sample has set the baseline
	bool IsPrimed() const { return m_bPrimed; }

private:
	ULONGLONG m_nPrevProcessTime;
	ULONGLONG m_nPrevSystemTime;
	DOUBLE m_nCpuUsage;
	bool m_bPrimed;
};
