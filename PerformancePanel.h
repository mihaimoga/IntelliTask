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

#include "CpuUsage.h"

class CPerformanceLabel;

// The ribbon panel with the CPU usage and the used and total physical memory of the whole computer.
// It has no timer of its own: Update() is called at each refresh of the process list.
class CPerformancePanel
{
public:
	CPerformancePanel();

	// Adds the panel at the end of the category; the ribbon owns the panel and its labels
	void Create(CMFCRibbonCategory& pCategory);
	void Update();

private:
	CPerformanceLabel* m_pCpuLabel;
	CPerformanceLabel* m_pMemoryLabel;
	CpuUsage m_pCpuUsage;
};
