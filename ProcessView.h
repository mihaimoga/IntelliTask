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

#include "MFCListView.h"
#include "ProcessList.h"

class CMainFrame;

// CProcessView view

class CProcessView : public CMFCListView
{
	DECLARE_DYNCREATE(CProcessView)

public:
	CProcessView();           // protected constructor used by dynamic creation
	virtual ~CProcessView();

public:
#ifdef _DEBUG
	virtual void AssertValid() const;
#ifndef _WIN32_WCE
	virtual void Dump(CDumpContext& dc) const;
#endif
#endif

public:
	virtual void OnInitialUpdate();
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	afx_msg void OnDestroy();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnContextMenu(CWnd* pWnd, CPoint point);
	afx_msg void OnDblClickEntry(NMHDR *pNMHDR, LRESULT *pResult);
	afx_msg void OnKeyDownEntry(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnChangeSearch();
	afx_msg void OnProperties();
	afx_msg void OnKillProcess();

public:
	void ResizeListCtrl();
	void DoubleClickEntry(int nIndex);
	CString FormatSize(ULONGLONG nFormatSize);
	bool Refresh();

	// The columns are chosen from the context menu of the header; Process is always shown
	bool IsColumnVisible(int nColumnID) const;
	void SetColumnVisible(int nColumnID, bool bVisible);
	void ResetColumns();

	// Shows the details that could not be read before, for example after the debug privilege was enabled
	void ReloadProcessDetails();

public:
	bool m_bInitialized;
	CMainFrame* m_pMainFrame;
	CSystemSnapshot m_pSystemSnapshot;
	UINT m_nRefreshTimerID;

protected:
	virtual void LayoutControls(int cx, int cy);
	void LoadColumnSettings();
	void SaveColumnWidths();
	void CreateColumns();
	void RebuildColumns();
	void FillList();
	void UpdateList();
	void UpdateCells();
	int GetColumnIndex(int nColumnID);
	int GetFillColumn();
	int FindProcessItem(DWORD dwProcessID);
	bool GetSelectedProcessID(DWORD& dwProcessID);
	CString GetSelectedFilePath();
	void SelectProcess(DWORD dwProcessID);
	CString GetCellText(const CProcessData& pData, int nColumnID);

	// The search box shows only the processes whose PID, name, company or description contain every word typed
	bool MatchesFilter(const CProcessData& pData) const;
	void InsertProcessRow(CProcessData& pData);
	void SyncRows();
	void ApplyFilter();

	// Ends the selected process after the user confirmed it, and the processes it started when bTree is true
	void EndSelectedProcess(bool bTree);
	void OpenFileLocation();
	void CopyPath();

	void ShowColumnMenu(CPoint point);
	void ShowProcessMenu(CPoint point, DWORD dwProcessID);
	void AppendColumnItems(CMenu& menu);
	void RunColumnCommand(UINT nCommand);

protected:
	DWORD m_dwVisibleColumns;
	int m_arrColumnWidths[PCOL_COUNT];
	CEdit m_wndSearch;
	CString m_strSearch;

	DECLARE_MESSAGE_MAP()
};
