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

#pragma once

#include "ProcessList.h"

// CSortHeaderCtrl

// The list view does not pass the right click on its header to the parent window, so it is forwarded from here
class CSortHeaderCtrl : public CMFCHeaderCtrl
{
protected:
	afx_msg void OnContextMenu(CWnd* pWnd, CPoint point);

	DECLARE_MESSAGE_MAP()
};

// CSortListCtrl

class CSortListCtrl : public CMFCListCtrl
{
	DECLARE_DYNAMIC(CSortListCtrl)

public:
	CSortListCtrl();
	virtual ~CSortListCtrl();

public:
	virtual CMFCHeaderCtrl& GetHeaderCtrl() { return m_wndSortHeader; }

	// Orders the rows again by the current sort column, after the values of some rows changed
	void Resort();

protected:
	virtual int OnCompareItems(LPARAM lParam1, LPARAM lParam2, int iColumn);

public:
	CSystemSnapshot* m_pSystemSnapshot;

	// The process column (ProcessColumn) shown at each column index, kept up to date by the view
	std::vector<int> m_arrColumnIDs;

protected:
	CSortHeaderCtrl m_wndSortHeader;

	DECLARE_MESSAGE_MAP()
};
