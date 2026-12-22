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

#include "WndResizer.h"

// CEnumProgramsDlg dialog

// A program found under an Uninstall registry key
struct CProgramInfo
{
	CString m_strName;
	CString m_strVersion;
	CString m_strPublisher;
	DWORD m_dwInstallDate{ 0 };	// yyyymmdd, 0 when unknown
	ULONGLONG m_ullSize{ 0 };	// in KB, 0 when unknown
	CString m_strSource;		// where the program was found, for example 32-bit
	CString m_strDisplayDate;	// the install date as yyyy-mm-dd
	CString m_strDisplaySize;	// the size as KB, MB or GB
	CString m_strSearchText;	// everything shown for the program, for the search box
};

class CEnumProgramsDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CEnumProgramsDlg)

public:
	CEnumProgramsDlg(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CEnumProgramsDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ENUMPROGRAMS_DIALOG };
#endif
	CWndResizer m_pWindowResizer;
	std::vector<CProgramInfo> m_arrPrograms;	// every program found in the registry
	std::vector<size_t> m_arrShown;				// the programs in the list, in order, as indexes into m_arrPrograms
	CListCtrl m_ctrlPrograms;

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	virtual BOOL PreTranslateMessage(MSG* pMsg);

protected:
	virtual BOOL OnInitDialog();
	afx_msg void OnDestroy();
	afx_msg void OnBnClickedVersion();
	afx_msg void OnClickedRefresh();
	afx_msg void OnClickedExport();
	afx_msg void OnChangeSearch();
	afx_msg void OnColumnclickPrograms(NMHDR* pNMHDR, LRESULT* pResult);

	DECLARE_MESSAGE_MAP()

private:
	enum { COLUMN_NAME, COLUMN_VERSION, COLUMN_PUBLISHER, COLUMN_DATE, COLUMN_SIZE, COLUMN_SOURCE, COLUMN_COUNT };

	int m_nSortColumn{ COLUMN_NAME };
	BOOL m_bSortAscending{ TRUE };

	void readPrograms(HKEY hRoot, LPCTSTR pszSubKey, REGSAM samView, LPCTSTR pszSource);
	void fillList();
	void updateSortArrow();
	void setColumnWidths();
	int compareProgramInfo(const CProgramInfo& first, const CProgramInfo& second) const;
};
