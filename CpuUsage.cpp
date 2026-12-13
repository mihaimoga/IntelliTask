/* Copyright (C) 2012-2026 Stefan-Mihai MOGA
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

#include "stdafx.h"
#include "CpuUsage.h"
#include <algorithm>

namespace
{
	// The capacity of all processors during the shortest interval worth measuring (250 ms)
	ULONGLONG GetMinimumSystemTime()
	{
		static const ULONGLONG nMinimumSystemTime = []
		{
			DWORD dwProcessors = ::GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
			if (dwProcessors == 0)
			{
				dwProcessors = 1;
			}
			return 2500000ULL * dwProcessors;
		}();
		return nMinimumSystemTime;
	}
}

/**
 * @brief Constructor for the CpuUsage class
 * 
 * Initializes CPU usage tracking by zeroing out the previous timing values.
 */
CpuUsage::CpuUsage()
	: m_nPrevProcessTime(0)
	, m_nPrevSystemTime(0)
	, m_nCpuUsage(0)
	, m_bPrimed(false)
{
}

/**
 * @brief Calculate the CPU usage percentage of a process from its times
 * 
 * Returns the percent of the processor time that the process has used since the last
 * time the method measured it. The calculation is based on the difference in
 * system time and process time between measurements.
 * 
 * @param nProcessTime Kernel time plus user time of the process, in 100-nanosecond intervals
 * @param nSystemTime Kernel time plus user time of all the processors, in 100-nanosecond intervals
 * 
 * @return CPU usage as a percentage (0.0-100.0). The first call only sets the baseline and
 *         returns 0. If less than 250 milliseconds passed since the last measurement,
 *         returns the previous measurement.
 */
DOUBLE CpuUsage::Sample(ULONGLONG nProcessTime, ULONGLONG nSystemTime)
{
	// The first sample only sets the baseline, so a new process starts at 0%
	if (!m_bPrimed || (nSystemTime < m_nPrevSystemTime))
	{
		m_nPrevProcessTime = nProcessTime;
		m_nPrevSystemTime = nSystemTime;
		m_bPrimed = true;
		return m_nCpuUsage;
	}

	// Sampling too often only measures noise, so keep the last result and the baseline
	const ULONGLONG nSystemDelta = nSystemTime - m_nPrevSystemTime;
	if (nSystemDelta < GetMinimumSystemTime())
	{
		return m_nCpuUsage;
	}

	const ULONGLONG nProcessDelta = (nProcessTime > m_nPrevProcessTime) ? (nProcessTime - m_nPrevProcessTime) : 0;
	m_nCpuUsage = std::clamp((100.0 * static_cast<DOUBLE>(nProcessDelta)) / static_cast<DOUBLE>(nSystemDelta), 0.0, 100.0);
	m_nPrevProcessTime = nProcessTime;
	m_nPrevSystemTime = nSystemTime;
	return m_nCpuUsage;
}
