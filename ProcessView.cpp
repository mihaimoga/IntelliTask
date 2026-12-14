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

/**
 * @file ProcessView.cpp
 * @brief Implementation of the CProcessView class - Main process monitoring view
 * 
 * This file implements a list view that displays running processes with real-time updates.
 * Key features:
 * - Automatic refresh every 1 second via timer
 * - Incremental updates (only changed data is updated)
 * - CPU, memory, handle and thread monitoring, in the columns that the user chooses
 * - Process properties via double-click
 * - Persistent choice and widths of the columns across sessions
 * 
 * PERFORMANCE NOTES:
 * - Uses SetRedraw(FALSE) to batch updates and reduce flicker
 * - Employs incremental updates in OnTimer() vs full refresh in Refresh()
 * - Takes one system snapshot per refresh and writes only the cells that changed
 * - Double buffering enabled via LVS_EX_DOUBLEBUFFER for smooth updates
 * 
 * THREAD SAFETY:
 * - NOT thread-safe. All operations must occur on the UI thread.
 * - Timer callbacks execute on the UI thread, ensuring safety.
 */

#include "stdafx.h"
#include "IntelliTask.h"
#include "ProcessView.h"
#include "MainFrame.h"

#include <algorithm>

namespace
{
	struct CColumnDefinition
	{
		LPCTSTR pszTitle;
		LPCTSTR pszKey;
		int nFormat;
		int nDefaultWidth;
		bool bDefaultVisible;
	};

	// In the order of ProcessColumn. The keys of the columns that existed before are the old ones,
	// so the widths chosen with an older version are still used.
	constexpr CColumnDefinition g_arrColumns[] =
	{
		{ _T("PID"), _T("ProcessID"), LVCFMT_LEFT, PID_COLUMN_LENGTH, true },
		{ _T("Process"), _T("ProcessName"), LVCFMT_LEFT, PROCESS_COLUMN_LENGTH, true },
		{ _T("Parent PID"), _T("ParentProcessID"), LVCFMT_LEFT, PARENT_PID_COLUMN_LENGTH, false },
		{ _T("CPU Usage"), _T("CPU_Usage"), LVCFMT_CENTER, CPU_USAGE_COLUMN_LENGTH, true },
		{ _T("Working Set"), _T("MEM_Usage"), LVCFMT_RIGHT, MEM_USAGE_COLUMN_LENGTH, true },
		{ _T("Private Bytes"), _T("PrivateBytes"), LVCFMT_RIGHT, PRIVATE_BYTES_COLUMN_LENGTH, false },
		{ _T("Threads"), _T("Threads"), LVCFMT_RIGHT, THREADS_COLUMN_LENGTH, false },
		{ _T("Handles"), _T("Handles"), LVCFMT_RIGHT, HANDLES_COLUMN_LENGTH, false },
		{ _T("Priority"), _T("Priority"), LVCFMT_LEFT, PRIORITY_COLUMN_LENGTH, false },
		{ _T("User Name"), _T("UserName"), LVCFMT_LEFT, USER_NAME_COLUMN_LENGTH, false },
		{ _T("Platform"), _T("Platform"), LVCFMT_LEFT, PLATFORM_COLUMN_LENGTH, false },
		{ _T("Description"), _T("Description"), LVCFMT_LEFT, DESCRIPTION_COLUMN_SIZE, true },
		{ _T("Company"), _T("Company"), LVCFMT_LEFT, COMPANY_COLUMN_LENGTH, true },
		{ _T("Version"), _T("Version"), LVCFMT_LEFT, VERSION_COLUMN_LENGTH, true },
		{ _T("Full Path"), _T("FullPath"), LVCFMT_LEFT, PATH_COLUMN_LENGTH, false },
	};
	static_assert(std::size(g_arrColumns) == static_cast<size_t>(PCOL_COUNT), "Every ProcessColumn needs a definition");

	constexpr LPCTSTR COLUMNS_KEY = _T("Columns");
	constexpr int MIN_COLUMN_WIDTH = 10;
	constexpr int MAX_COLUMN_WIDTH = 4096;
	constexpr int MIN_FILL_COLUMN_WIDTH = 60;
	constexpr UINT REFRESH_TIMER_ID = 1;
	constexpr UINT REFRESH_INTERVAL = 1000;
	constexpr UINT COLUMN_COMMAND_FIRST = 1;
	constexpr UINT COLUMN_COMMAND_RESET = 100;

	DWORD GetDefaultColumns()
	{
		DWORD dwColumns = 0;
		for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
		{
			if (g_arrColumns[nColumnID].bDefaultVisible)
			{
				dwColumns |= ColumnBit(nColumnID);
			}
		}
		return dwColumns;
	}

	// Kilobytes and megabytes are rounded up, so that a small allocation never shows as zero
	ULONGLONG RoundUp(ULONGLONG nValue, ULONGLONG nDivisor)
	{
		return (nValue / nDivisor) + (((nValue % nDivisor) != 0) ? 1 : 0);
	}
}

/**
 * @brief Dynamic creation implementation for CProcessView
 * 
 * Enables runtime creation and type information for the CProcessView class.
 * This allows the framework to create instances dynamically.
 */
IMPLEMENT_DYNCREATE(CProcessView, CMFCListView)

/**
 * @brief Constructor for CProcessView
 * 
 * Initializes all member variables and associates the system snapshot
 * with the list control for process monitoring.
 */
CProcessView::CProcessView()
{
	m_bInitialized = false;
	m_pMainFrame = nullptr;
	m_nRefreshTimerID = 0;
	m_dwVisibleColumns = GetDefaultColumns();
	for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
	{
		m_arrColumnWidths[nColumnID] = g_arrColumns[nColumnID].nDefaultWidth;
	}

	// The list control orders its rows by looking the processes up in the snapshot
	GetListCtrl().m_pSystemSnapshot = &m_pSystemSnapshot;
}

/**
 * @brief Destructor for CProcessView
 * 
 * Cleans up resources. Timer cleanup is handled in OnDestroy().
 */
CProcessView::~CProcessView()
{
}

/**
 * @brief Message map for CProcessView
 * 
 * Maps Windows messages and notifications to their handler functions.
 * Handles sizing, timer events, destruction, the context menu of the header, and double-click notifications.
 */
BEGIN_MESSAGE_MAP(CProcessView, CMFCListView)
	ON_WM_SIZE()
	ON_WM_TIMER()
	ON_WM_DESTROY()
	ON_WM_CONTEXTMENU()
	ON_NOTIFY(NM_DBLCLK, ID_MFCLISTCTRL, OnDblClickEntry)
	ON_COMMAND(ID_PROPERTIES, &CProcessView::OnProperties)
	ON_COMMAND(ID_KILL_PROCESS, &CProcessView::OnKillProcess)
END_MESSAGE_MAP()

/**
 * @brief Validate the object's state (Debug builds only)
 * 
 * Verifies that the object is in a valid state by calling the base class implementation.
 */
#ifdef _DEBUG
void CProcessView::AssertValid() const
{
	CMFCListView::AssertValid();
}

#ifndef _WIN32_WCE
/**
 * @brief Dump the object's contents to a CDumpContext (Debug builds only)
 * 
 * Outputs diagnostic information about the object for debugging purposes.
 * 
 * @param dc Reference to a CDumpContext object
 */
void CProcessView::Dump(CDumpContext& dc) const
{
	CMFCListView::Dump(dc);
}
#endif
#endif //_DEBUG

/**
 * @brief Initialize the view after creation
 * 
 * Sets up the list control with the chosen columns, styles, and initial data.
 * Also starts the refresh timer for periodic updates.
 * 
 * @note This method is called only once, guarded by m_bInitialized flag.
 */
void CProcessView::OnInitialUpdate()
{
	CMFCListView::OnInitialUpdate();

	// Only initialize once to avoid duplicate columns and timers
	if (!m_bInitialized)
	{
		m_bInitialized = true;

		GetListCtrl().SetExtendedStyle(GetListCtrl().GetExtendedStyle()
			| LVS_EX_DOUBLEBUFFER | LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

		LoadColumnSettings();
		CreateColumns();
		VERIFY(Refresh());

		m_nRefreshTimerID = static_cast<UINT>(SetTimer(REFRESH_TIMER_ID, REFRESH_INTERVAL, nullptr));
	}
}

/**
 * @brief Clean up resources when the view is destroyed
 * 
 * Stops the refresh timer, saves the column widths and performs cleanup before destruction.
 */
void CProcessView::OnDestroy()
{
	if (m_nRefreshTimerID != 0)
	{
		VERIFY(KillTimer(m_nRefreshTimerID));
		m_nRefreshTimerID = 0;
	}

	// The widths are read from the list control, which the base class destroys
	SaveColumnWidths();

	CMFCListView::OnDestroy();
}

/**
 * @brief Handle window resizing
 * 
 * Adjusts column widths to fit the new window size.
 * 
 * @param nType Type of resizing requested
 * @param cx New width of the client area
 * @param cy New height of the client area
 */
void CProcessView::OnSize(UINT nType, int cx, int cy)
{
	CMFCListView::OnSize(nType, cx, cy);

	// The last column takes what the other columns leave free
	ResizeListCtrl();
}

/**
 * @brief Timer event handler for periodic process list refresh
 * 
 * Called every second to update the process list with current data.
 * Updates existing processes, adds new ones, and removes terminated processes.
 * 
 * Algorithm:
 * 1. Refresh the system snapshot with a single query
 * 2. Remove the rows of the terminated processes
 * 3. Add the rows of the newly started processes
 * 4. Write the cells that changed (CPU, memory, handles, ...)
 * 5. Re-sort the list, the selected process stays selected
 * 
 * @param nIDEvent Timer identifier
 * 
 * @note The timer is temporarily stopped during refresh to prevent overlapping updates.
 * This is crucial for stability - if refresh takes longer than 1 second (rare but possible
 * on slow systems with many processes), we avoid re-entrancy issues.
 * 
 * @performance This method is optimized for incremental updates. It only updates changed
 * values for existing processes rather than recreating the entire list.
 * SetRedraw(FALSE) prevents screen flicker by batching all visual updates.
 */
void CProcessView::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == m_nRefreshTimerID)
	{
		// Stopped while the list is updated, so a slow refresh can never overlap the next one
		KillTimer(m_nRefreshTimerID);

		UpdateList();

		m_nRefreshTimerID = static_cast<UINT>(SetTimer(REFRESH_TIMER_ID, REFRESH_INTERVAL, nullptr));
	}

	CMFCListView::OnTimer(nIDEvent);
}

// Right click on the header, or the context menu key, lets the user choose the columns
void CProcessView::OnContextMenu(CWnd* pWnd, CPoint point)
{
	CMFCHeaderCtrl& pHeader = GetListCtrl().GetHeaderCtrl();
	const bool bFromKeyboard = ((point.x == -1) && (point.y == -1));
	if (!bFromKeyboard && ((pWnd == nullptr) || (pWnd->GetSafeHwnd() != pHeader.GetSafeHwnd())))
	{
		CMFCListView::OnContextMenu(pWnd, point);
		return;
	}

	CMenu menu;
	if (!menu.CreatePopupMenu())
	{
		return;
	}
	for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
	{
		UINT nFlags = MF_STRING;
		if (IsColumnVisible(nColumnID))
		{
			nFlags |= MF_CHECKED;
		}
		if (nColumnID == PCOL_PROCESS)
		{
			nFlags |= MF_GRAYED;
		}
		menu.AppendMenu(nFlags, COLUMN_COMMAND_FIRST + nColumnID, g_arrColumns[nColumnID].pszTitle);
	}
	menu.AppendMenu(MF_SEPARATOR);
	menu.AppendMenu(MF_STRING, COLUMN_COMMAND_RESET, _T("Reset Columns"));

	if (bFromKeyboard)
	{
		CRect rectHeader;
		pHeader.GetWindowRect(&rectHeader);
		point.SetPoint(rectHeader.left, rectHeader.bottom);
	}

	const UINT nCommand = static_cast<UINT>(menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, point.x, point.y, this));
	if (nCommand == COLUMN_COMMAND_RESET)
	{
		ResetColumns();
	}
	else if ((nCommand >= COLUMN_COMMAND_FIRST) && (nCommand < COLUMN_COMMAND_FIRST + PCOL_COUNT))
	{
		const int nColumnID = static_cast<int>(nCommand - COLUMN_COMMAND_FIRST);
		SetColumnVisible(nColumnID, !IsColumnVisible(nColumnID));
	}
}


/**
 * @brief Display the properties dialog for the selected process
 *
 * Shows the Windows properties dialog for the executable file of the currently selected process.
 */
void CProcessView::OnProperties()
{
	// === GET SELECTED PROCESS ===
	// Get the selected list item
	const int nListItem = GetListCtrl().GetNextItem(-1, LVIS_SELECTED | LVIS_FOCUSED);
	if (nListItem == -1)
	{
		return;
	}

	// Get the process data for the selected item
	CProcessData* pProcessData = m_pSystemSnapshot.GetProcessID((int)GetListCtrl().GetItemData(nListItem));
	if (pProcessData == nullptr)
	{
		return;
	}

	// === DISPLAY PROPERTIES ===
	// Get the file path of the process executable
	CString sPathName{ pProcessData->GetFilePath() };
	if (!sPathName.IsEmpty())
	{
		TRACE(_T("%s\n"), static_cast<LPCTSTR>(sPathName));

		// Set up shell execute info structure
		SHELLEXECUTEINFO sei;
		memset(&sei, 0, sizeof(sei));
		sei.cbSize = sizeof(sei);
		sei.hwnd = AfxGetMainWnd()->GetSafeHwnd();
		sei.nShow = SW_SHOW;
		sei.lpFile = sPathName.GetBuffer(sPathName.GetLength());
		sei.lpVerb = _T("properties");  // Show properties dialog
		sei.fMask = SEE_MASK_INVOKEIDLIST;

		// Execute the properties verb to show the properties dialog
#pragma warning(suppress: 26486)
		ShellExecuteEx(&sei);
		sPathName.ReleaseBuffer();
	}
}

/**
 * @brief Terminate the selected process
 *
 * Opens the selected process with PROCESS_TERMINATE access and terminates it.
 * Displays a confirmation message upon successful termination.
 */
void CProcessView::OnKillProcess()
{
	// === GET SELECTED PROCESS ===
	// Get the selected list item
	const int nListItem = GetListCtrl().GetNextItem(-1, LVIS_SELECTED | LVIS_FOCUSED);
	if (nListItem == -1)
	{
		return;
	}

	// Get the process data for the selected item
	CProcessData* pProcessData = m_pSystemSnapshot.GetProcessID((int)GetListCtrl().GetItemData(nListItem));
	if (pProcessData == nullptr)
	{
		return;
	}

	// === TERMINATE PROCESS ===
	// Open the process with terminate access, and the right to ask whether it is critical
	DWORD dwDesiredAccess = PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION;
	BOOL  bInheritHandle = FALSE;
	HANDLE hProcess = OpenProcess(dwDesiredAccess, bInheritHandle, pProcessData->GetProcessID());

	if (hProcess != NULL)
	{
		// The elevated mode can open the processes Windows needs, and ending one of them stops the system
		BOOL bCritical = FALSE;
		if (IsProcessCritical(hProcess, &bCritical) && bCritical)
		{
			MessageBox(_T("This process is critical for Windows, so it can not be terminated."), _T("IntelliTask"), MB_OK | MB_ICONWARNING);
		}
		// Attempt to terminate the process
		else if (TerminateProcess(hProcess, (UINT)-1))
		{
			// Display success message
			const CString& strName = pProcessData->GetFilePath().IsEmpty() ? pProcessData->GetFileName() : pProcessData->GetFilePath();
			CString strMessage;
			strMessage.Format(_T("%s has been terminated!"), static_cast<LPCTSTR>(strName));
			MessageBox(strMessage, _T("IntelliTask"), MB_OK);
		}
		// Close the process handle
		CloseHandle(hProcess);
	}
}


/**
 * @brief Handle double-click notification on a list item
 * 
 * Opens the properties dialog for the double-clicked process.
 * 
 * @param pNMHDR Pointer to notification message header
 * @param pResult Pointer to result value (set to 0)
 */
void CProcessView::OnDblClickEntry(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	if (pResult != nullptr) *pResult = 0;

	// Open process properties if a valid item was clicked
	if (pItemActivate->iItem != -1)
	{
		DoubleClickEntry(pItemActivate->iItem);
	}
}

bool CProcessView::IsColumnVisible(int nColumnID) const
{
	return (nColumnID >= 0) && (nColumnID < PCOL_COUNT) && ((m_dwVisibleColumns & ColumnBit(nColumnID)) != 0);
}

void CProcessView::SetColumnVisible(int nColumnID, bool bVisible)
{
	// Process is always shown: the rows would not tell which process they are, and the list always has a column to sort by
	if ((nColumnID < 0) || (nColumnID >= PCOL_COUNT) || (nColumnID == PCOL_PROCESS) || (IsColumnVisible(nColumnID) == bVisible))
	{
		return;
	}

	// The columns are created again, so the widths the user set must be remembered first
	SaveColumnWidths();

	if (bVisible)
	{
		m_dwVisibleColumns |= ColumnBit(nColumnID);
	}
	else
	{
		m_dwVisibleColumns &= ~ColumnBit(nColumnID);
	}
	theApp.WriteInt(COLUMNS_KEY, static_cast<int>(m_dwVisibleColumns));

	RebuildColumns();
}

void CProcessView::ResetColumns()
{
	for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
	{
		m_arrColumnWidths[nColumnID] = g_arrColumns[nColumnID].nDefaultWidth;
		theApp.WriteInt(g_arrColumns[nColumnID].pszKey, m_arrColumnWidths[nColumnID]);
	}
	m_dwVisibleColumns = GetDefaultColumns();
	theApp.WriteInt(COLUMNS_KEY, static_cast<int>(m_dwVisibleColumns));

	RebuildColumns();
}

void CProcessView::ReloadProcessDetails()
{
	m_pSystemSnapshot.ReloadStaticInfo();

	GetListCtrl().SetRedraw(FALSE);
	UpdateCells();
	GetListCtrl().Resort();
	GetListCtrl().SetRedraw(TRUE);
	GetListCtrl().Invalidate();
	GetListCtrl().UpdateWindow();
}

void CProcessView::LoadColumnSettings()
{
	for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
	{
		const int nWidth = theApp.GetInt(g_arrColumns[nColumnID].pszKey, g_arrColumns[nColumnID].nDefaultWidth);
		m_arrColumnWidths[nColumnID] = ((nWidth >= MIN_COLUMN_WIDTH) && (nWidth <= MAX_COLUMN_WIDTH)) ? nWidth : g_arrColumns[nColumnID].nDefaultWidth;
	}

	const int nColumns = theApp.GetInt(COLUMNS_KEY, static_cast<int>(GetDefaultColumns()));
	m_dwVisibleColumns = (static_cast<DWORD>(nColumns) & PCOL_ALL) | ColumnBit(PCOL_PROCESS);
}

// A width is written to the registry only when the user changed it. The last column is not saved, because it only fills the space.
void CProcessView::SaveColumnWidths()
{
	if (GetListCtrl().GetSafeHwnd() == nullptr)
	{
		return;
	}

	const std::vector<int>& arrColumnIDs = GetListCtrl().m_arrColumnIDs;
	const int nFillColumn = GetFillColumn();
	for (int nColumn = 0; nColumn < static_cast<int>(arrColumnIDs.size()); ++nColumn)
	{
		const int nWidth = GetListCtrl().GetColumnWidth(nColumn);
		if ((nColumn != nFillColumn) && (nWidth >= MIN_COLUMN_WIDTH) && (nWidth <= MAX_COLUMN_WIDTH) && (nWidth != m_arrColumnWidths[arrColumnIDs[nColumn]]))
		{
			m_arrColumnWidths[arrColumnIDs[nColumn]] = nWidth;
			theApp.WriteInt(g_arrColumns[arrColumnIDs[nColumn]].pszKey, nWidth);
		}
	}
}

// Removes the rows and the columns, and creates the columns that are chosen
void CProcessView::CreateColumns()
{
	CSortListCtrl& pList = GetListCtrl();

	pList.DeleteAllItems();
	for (int nColumn = pList.GetHeaderCtrl().GetItemCount() - 1; nColumn >= 0; --nColumn)
	{
		pList.DeleteColumn(nColumn);
	}

	pList.m_arrColumnIDs.clear();
	for (int nColumnID = 0; nColumnID < PCOL_COUNT; ++nColumnID)
	{
		if (IsColumnVisible(nColumnID))
		{
			const CColumnDefinition& pColumn = g_arrColumns[nColumnID];
			pList.InsertColumn(static_cast<int>(pList.m_arrColumnIDs.size()), pColumn.pszTitle, pColumn.nFormat, m_arrColumnWidths[nColumnID]);
			pList.m_arrColumnIDs.push_back(nColumnID);
		}
	}
}

// Shows the columns that are chosen, with the same order and selection as before
void CProcessView::RebuildColumns()
{
	CSortListCtrl& pList = GetListCtrl();
	CMFCHeaderCtrl& pHeader = pList.GetHeaderCtrl();

	// The header knows the sort by the index of the column, which is about to change
	int nSortColumnID = PCOL_PROCESS;
	bool bAscending = true;
	const int nSortColumn = pHeader.GetSortColumn();
	if ((nSortColumn >= 0) && (nSortColumn < static_cast<int>(pList.m_arrColumnIDs.size())))
	{
		nSortColumnID = pList.m_arrColumnIDs[nSortColumn];
		bAscending = (pHeader.IsAscending() != FALSE);
	}

	DWORD dwSelectedProcessID = 0;
	const bool bSelected = GetSelectedProcessID(dwSelectedProcessID);

	pList.SetRedraw(FALSE);

	CreateColumns();
	FillList();

	int nNewSortColumn = GetColumnIndex(nSortColumnID);
	if (nNewSortColumn < 0)
	{
		// The column that ordered the rows is hidden now
		nNewSortColumn = GetColumnIndex(PCOL_PROCESS);
		bAscending = true;
	}
	pList.Sort(nNewSortColumn, bAscending, FALSE);

	if (bSelected)
	{
		SelectProcess(dwSelectedProcessID);
	}

	ResizeListCtrl();
	pList.SetRedraw(TRUE);
	pList.Invalidate();
	pList.UpdateWindow();
}

// Writes a row, with all the chosen columns, for every process of the snapshot
void CProcessView::FillList()
{
	CSortListCtrl& pList = GetListCtrl();
	const std::vector<int>& arrColumnIDs = pList.m_arrColumnIDs;
	const int nColumns = static_cast<int>(arrColumnIDs.size());

	pList.DeleteAllItems();
	if (nColumns == 0)
	{
		return;
	}

	for (const auto& pItem : m_pSystemSnapshot.GetProcesses())
	{
		CProcessData& pData = *pItem.second;

		// The item data of a row is the identifier of its process
		const int nItem = pList.InsertItem(LVIF_TEXT | LVIF_PARAM, pList.GetItemCount(), GetCellText(pData, arrColumnIDs[0]), 0, 0, 0, static_cast<LPARAM>(pData.GetProcessID()));
		for (int nColumn = 1; nColumn < nColumns; ++nColumn)
		{
			pList.SetItemText(nItem, nColumn, GetCellText(pData, arrColumnIDs[nColumn]));
		}
		pData.ClearChanged();
	}
}

// One refresh: new processes get a row, ended ones lose it, and the other rows change only where the values changed
void CProcessView::UpdateList()
{
	CSortListCtrl& pList = GetListCtrl();
	if (!m_pSystemSnapshot.Refresh())
	{
		return;
	}

	pList.SetRedraw(FALSE);

	for (const DWORD dwProcessID : m_pSystemSnapshot.GetRemoved())
	{
		const int nItem = FindProcessItem(dwProcessID);
		if (nItem != -1)
		{
			pList.DeleteItem(nItem);
		}
	}

	// All the columns of a new process are marked as changed, so the cells are written below
	for (const DWORD dwProcessID : m_pSystemSnapshot.GetAdded())
	{
		pList.InsertItem(LVIF_TEXT | LVIF_PARAM, pList.GetItemCount(), _T(""), 0, 0, 0, static_cast<LPARAM>(dwProcessID));
	}

	UpdateCells();

	// The selected row stays selected, because the items keep their state when they are ordered
	pList.Resort();

	SaveColumnWidths();
	ResizeListCtrl();

	pList.SetRedraw(TRUE);
	pList.Invalidate();
	pList.UpdateWindow();
}

// Writes the cells that the snapshot marked as changed, for the columns that are shown
void CProcessView::UpdateCells()
{
	CSortListCtrl& pList = GetListCtrl();
	const std::vector<int>& arrColumnIDs = pList.m_arrColumnIDs;
	const int nColumns = static_cast<int>(arrColumnIDs.size());

	// Which row shows which process, found once for all the changes
	const int nItems = pList.GetItemCount();
	std::unordered_map<DWORD, int> mapRows;
	mapRows.reserve(static_cast<size_t>(nItems));
	for (int nItem = 0; nItem < nItems; ++nItem)
	{
		mapRows.emplace(static_cast<DWORD>(pList.GetItemData(nItem)), nItem);
	}

	for (const auto& pItem : m_pSystemSnapshot.GetProcesses())
	{
		CProcessData& pData = *pItem.second;
		const DWORD dwChanged = pData.GetChanged();
		if (dwChanged == 0)
		{
			continue;
		}
		pData.ClearChanged();

		const auto it = mapRows.find(pItem.first);
		if (it == mapRows.end())
		{
			continue;
		}
		for (int nColumn = 0; nColumn < nColumns; ++nColumn)
		{
			if ((dwChanged & ColumnBit(arrColumnIDs[nColumn])) != 0)
			{
				pList.SetItemText(it->second, nColumn, GetCellText(pData, arrColumnIDs[nColumn]));
			}
		}
	}
}

int CProcessView::GetColumnIndex(int nColumnID)
{
	const std::vector<int>& arrColumnIDs = GetListCtrl().m_arrColumnIDs;
	const auto it = std::find(arrColumnIDs.begin(), arrColumnIDs.end(), nColumnID);
	return (it != arrColumnIDs.end()) ? static_cast<int>(it - arrColumnIDs.begin()) : -1;
}

// The description takes the free space, or the path when the description is hidden, or else the last column
int CProcessView::GetFillColumn()
{
	int nFillColumn = GetColumnIndex(PCOL_DESCRIPTION);
	if (nFillColumn < 0)
	{
		nFillColumn = GetColumnIndex(PCOL_FULL_PATH);
	}
	if (nFillColumn < 0)
	{
		nFillColumn = static_cast<int>(GetListCtrl().m_arrColumnIDs.size()) - 1;
	}
	return nFillColumn;
}

int CProcessView::FindProcessItem(DWORD dwProcessID)
{
	LVFINDINFO pFindInfo = {};
	pFindInfo.flags = LVFI_PARAM;
	pFindInfo.lParam = static_cast<LPARAM>(dwProcessID);
	return GetListCtrl().FindItem(&pFindInfo);
}

bool CProcessView::GetSelectedProcessID(DWORD& dwProcessID)
{
	const int nItem = GetListCtrl().GetNextItem(-1, LVNI_SELECTED);
	if (nItem == -1)
	{
		return false;
	}
	dwProcessID = static_cast<DWORD>(GetListCtrl().GetItemData(nItem));
	return true;
}

void CProcessView::SelectProcess(DWORD dwProcessID)
{
	const int nItem = FindProcessItem(dwProcessID);
	if (nItem != -1)
	{
		GetListCtrl().SetItemState(nItem, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		GetListCtrl().EnsureVisible(nItem, FALSE);
	}
}

CString CProcessView::GetCellText(const CProcessData& pData, int nColumnID)
{
	CString strText;
	switch (nColumnID)
	{
		case PCOL_PID:
			strText.Format(_T("%lu"), pData.GetProcessID());
			break;
		case PCOL_PROCESS:
			strText = pData.GetFileName();
			break;
		case PCOL_PARENT_PID:
			strText.Format(_T("%lu"), pData.GetParentProcessID());
			break;
		case PCOL_CPU_USAGE:
			strText.Format(_T("%.2f%%"), pData.GetProcessorUsage());
			break;
		case PCOL_WORKING_SET:
			strText = FormatSize(pData.GetWorkingSet());
			break;
		case PCOL_PRIVATE_BYTES:
			strText = FormatSize(pData.GetPrivateBytes());
			break;
		case PCOL_THREADS:
			strText.Format(_T("%lu"), pData.GetThreadCount());
			break;
		case PCOL_HANDLES:
			strText.Format(_T("%lu"), pData.GetHandleCount());
			break;
		case PCOL_PRIORITY:
			strText = pData.GetPriorityText();
			break;
		case PCOL_USER_NAME:
			strText = pData.GetUser();
			break;
		case PCOL_PLATFORM:
			strText = pData.GetPlatform();
			break;
		case PCOL_DESCRIPTION:
			strText = pData.GetDescription();
			break;
		case PCOL_COMPANY:
			strText = pData.GetCompany();
			break;
		case PCOL_VERSION:
			strText = pData.GetVersion();
			break;
		case PCOL_FULL_PATH:
			strText = pData.GetFilePath();
			break;
		default:
			break;
	}
	return strText;
}

/**
 * @brief Resize list control columns to fit window
 * 
 * Gives the width that the other columns leave free to the fill column: the Description
 * column, or the Full Path column when Description is hidden, or else the last column.
 * 
 * @note The widths are not written to the registry here. SaveColumnWidths() does that, only
 * for the widths that the user changed.
 * 
 * @performance Called during OnSize() and after updates. Not performance-critical
 * as it only involves reading a few column widths.
 */
void CProcessView::ResizeListCtrl()
{
	// The list control does not exist yet while the view is being created
	if ((GetListCtrl().GetSafeHwnd() == nullptr) || GetListCtrl().m_arrColumnIDs.empty())
	{
		return;
	}

	CRect rectClient;
	GetListCtrl().GetClientRect(&rectClient);

	const int nFillColumn = GetFillColumn();
	int nOtherWidth = 0;
	for (int nColumn = 0; nColumn < static_cast<int>(GetListCtrl().m_arrColumnIDs.size()); ++nColumn)
	{
		if (nColumn != nFillColumn)
		{
			nOtherWidth += GetListCtrl().GetColumnWidth(nColumn);
		}
	}

	const int nFillWidth = std::max<int>(MIN_FILL_COLUMN_WIDTH, rectClient.Width() - nOtherWidth);
	if (GetListCtrl().GetColumnWidth(nFillColumn) != nFillWidth)
	{
		GetListCtrl().SetColumnWidth(nFillColumn, nFillWidth);
	}
}

/**
 * @brief Display Windows properties dialog for a process
 * 
 * Opens the file properties dialog for the executable of the selected process.
 * Uses ShellExecuteEx with the "properties" verb.
 * 
 * @param nIndex Index of the list item (process) to show properties for
 * 
 * @note If the process has ended or its executable path is empty, nothing happens.
 * 
 * @security The properties dialog is shown in the security context of the current user.
 * Some system processes may not have accessible file paths due to security restrictions.
 * This is normal behavior and not an error.
 */
void CProcessView::DoubleClickEntry(int nIndex)
{
	ASSERT(GetListCtrl().m_hWnd != nullptr);

	// The process may have ended since the row was shown
	CProcessData* pProcessData = m_pSystemSnapshot.GetProcessID(static_cast<DWORD>(GetListCtrl().GetItemData(nIndex)));
	if (pProcessData == nullptr)
	{
		return;
	}

	// Some processes (like System Idle Process) have no file path
	CString sPathName{ pProcessData->GetFilePath() };
	if (!sPathName.IsEmpty())
	{
		TRACE(_T("%s\n"), static_cast<LPCTSTR>(sPathName));

		// Open Windows properties dialog for the executable file
		SHELLEXECUTEINFO sei;
		memset(&sei, 0, sizeof(sei));
		sei.cbSize = sizeof(sei);
		sei.hwnd = AfxGetMainWnd()->GetSafeHwnd();
		sei.nShow = SW_SHOW;
		sei.lpFile = sPathName.GetBuffer(sPathName.GetLength());
		sei.lpVerb = _T("properties"); // Show file properties
		sei.fMask = SEE_MASK_INVOKEIDLIST;
#pragma warning(suppress: 26486)
		ShellExecuteEx(&sei);
		sPathName.ReleaseBuffer();
	}
}

/**
 * @brief Format a memory size value in human-readable format
 * 
 * Converts byte values to appropriate units (bytes, KB, MB, GB, TB)
 * with automatic scaling and rounding.
 * 
 * @param nFormatSize Memory size in bytes
 * @return Formatted string with appropriate unit suffix
 * 
 * Examples:
 * - 512 bytes -> "512"
 * - 2048 bytes -> "2 KB"
 * - 5242880 bytes -> "5 MB"
 * - 5368709120 bytes -> "5.00 GB"
 * 
 * @algorithm Uses binary units (1 KB = 1024 bytes) rather than decimal (1 KB = 1000 bytes).
 * This matches how Windows Task Manager displays memory, providing consistency.
 * Always rounds up remainders of KB and MB to avoid showing 0 KB for small allocations.
 * GB and TB are shown with two decimals.
 * 
 * @note A 32-bit build that runs on 64-bit Windows is given 0xFFFFFFFF when the real value
 * does not fit in 32 bits, so it shows ">= 4 GB" for that value.
 */
CString CProcessView::FormatSize(ULONGLONG nFormatSize)
{
	CString strFormatSize;

#ifndef _WIN64
	// A 32-bit process is given 0xFFFFFFFF by 64-bit Windows when the real value does not fit in 32 bits
	if (nFormatSize == MAXDWORD)
	{
		return _T(">= 4 GB");
	}
#endif

	constexpr ULONGLONG nKilobyte = 1ULL << 10;
	constexpr ULONGLONG nMegabyte = 1ULL << 20;
	constexpr ULONGLONG nGigabyte = 1ULL << 30;
	constexpr ULONGLONG nTerabyte = 1ULL << 40;

	if (nFormatSize < nKilobyte)
	{
		strFormatSize.Format(_T("%llu"), nFormatSize);
	}
	else if (RoundUp(nFormatSize, nKilobyte) < 1024)
	{
		strFormatSize.Format(_T("%llu KB"), RoundUp(nFormatSize, nKilobyte));
	}
	else if (RoundUp(nFormatSize, nMegabyte) < 1024)
	{
		strFormatSize.Format(_T("%llu MB"), RoundUp(nFormatSize, nMegabyte));
	}
	else
	{
		const ULONGLONG nUnit = (nFormatSize >= nTerabyte) ? nTerabyte : nGigabyte;
		ULONGLONG nWhole = nFormatSize / nUnit;
		ULONGLONG nHundredths = (((nFormatSize % nUnit) * 100) + (nUnit / 2)) / nUnit;
		if (nHundredths >= 100)
		{
			++nWhole;
			nHundredths -= 100;
		}
		strFormatSize.Format(_T("%llu.%02llu %s"), nWhole, nHundredths, (nUnit == nTerabyte) ? _T("TB") : _T("GB"));
	}
	return strFormatSize;
}

/**
 * @brief Refresh the entire process list from scratch
 * 
 * Clears the current list, takes a fresh system snapshot, and repopulates
 * the list with all running processes. This is more expensive than the
 * incremental update performed by OnTimer().
 * 
 * @return true if snapshot was successfully created, false otherwise
 * 
 * @note This method is called during initial setup and can be called
 * manually to force a complete refresh.
 * 
 * @performance Refresh() writes every cell of every row, while OnTimer() writes only the
 * cells that changed. Use OnTimer()'s incremental approach for regular updates.
 */
bool CProcessView::Refresh()
{
	CSortListCtrl& pList = GetListCtrl();

	pList.SetRedraw(FALSE);

	const bool bRetVal = m_pSystemSnapshot.Refresh();
	FillList();

	const int nProcessColumn = GetColumnIndex(PCOL_PROCESS);
	if (nProcessColumn >= 0)
	{
		pList.Sort(nProcessColumn, TRUE, FALSE);
	}

	ResizeListCtrl();
	pList.SetRedraw(TRUE);
	pList.Invalidate();
	pList.UpdateWindow();

	return bRetVal;
}
