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

// SortListCtrl.cpp : implementation file
//

#include "stdafx.h"
#include "IntelliTask.h"
#include "SortListCtrl.h"

// CSortHeaderCtrl

BEGIN_MESSAGE_MAP(CSortHeaderCtrl, CMFCHeaderCtrl)
	ON_WM_CONTEXTMENU()
END_MESSAGE_MAP()

void CSortHeaderCtrl::OnContextMenu(CWnd* /*pWnd*/, CPoint point)
{
	// The header belongs to the list, and the list belongs to the view
	CWnd* pList = GetParent();
	CWnd* pView = (pList != nullptr) ? pList->GetParent() : nullptr;
	if (pView != nullptr)
	{
		pView->SendMessage(WM_CONTEXTMENU, reinterpret_cast<WPARAM>(m_hWnd), MAKELPARAM(point.x, point.y));
	}
}

// CSortListCtrl

IMPLEMENT_DYNAMIC(CSortListCtrl, CMFCListCtrl)

CSortListCtrl::CSortListCtrl()
{
	m_pSystemSnapshot = nullptr;
}

CSortListCtrl::~CSortListCtrl()
{
}

BEGIN_MESSAGE_MAP(CSortListCtrl, CMFCListCtrl)
END_MESSAGE_MAP()

// CSortListCtrl message handlers

void CSortListCtrl::Resort()
{
	SortItems(CompareProc, reinterpret_cast<DWORD_PTR>(this));
}

int CSortListCtrl::OnCompareItems(LPARAM lParam1, LPARAM lParam2, int iColumn)
{
	if (m_pSystemSnapshot == nullptr)
	{
		return 0;
	}

	// The item data of a row is the identifier of its process
	const CProcessData* pParam1 = m_pSystemSnapshot->GetProcessID(static_cast<DWORD>(lParam1));
	const CProcessData* pParam2 = m_pSystemSnapshot->GetProcessID(static_cast<DWORD>(lParam2));
	if ((pParam1 == nullptr) || (pParam2 == nullptr))
	{
		return 0;
	}

	// Without a sort column (-1) the rows are ordered by process name
	int nColumnID = PCOL_PROCESS;
	if ((iColumn >= 0) && (iColumn < static_cast<int>(m_arrColumnIDs.size())))
	{
		nColumnID = m_arrColumnIDs[iColumn];
	}
	return pParam1->Compare(*pParam2, nColumnID);
}
