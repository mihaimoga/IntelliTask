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

#include "CpuUsage.h"

// Columns of the process list, in the order in which the view shows them
enum ProcessColumn
{
	PCOL_PID,
	PCOL_PROCESS,
	PCOL_PARENT_PID,
	PCOL_CPU_USAGE,
	PCOL_WORKING_SET,
	PCOL_PRIVATE_BYTES,
	PCOL_THREADS,
	PCOL_HANDLES,
	PCOL_PRIORITY,
	PCOL_USER_NAME,
	PCOL_PLATFORM,
	PCOL_DESCRIPTION,
	PCOL_COMPANY,
	PCOL_VERSION,
	PCOL_FULL_PATH,
	PCOL_COUNT
};

// One bit per column, used to tell which cells of a process changed
constexpr DWORD ColumnBit(int nColumn)
{
	return 1UL << nColumn;
}

constexpr DWORD PCOL_ALL = (1UL << PCOL_COUNT) - 1;

// Values read once per process; a string stays empty when Windows refuses to tell it
struct CProcessStaticInfo
{
	CString strFilePath;
	CString strUser;
	CString strPlatform;
	CString strDescription;
	CString strCompany;
	CString strVersion;
	bool bHandleAccess = false;
};

///////////////////////////////////////////////////////////////////////////////
// CProcessData command target
///////////////////////////////////////////////////////////////////////////////

class CProcessData : public CObject
{
protected:
	DECLARE_DYNAMIC(CProcessData)
	friend class CSystemSnapshot;

public:
	CProcessData();
	virtual ~CProcessData();

public:
	DWORD GetProcessID() const { return m_dwProcessID; }
	DWORD GetParentProcessID() const { return m_dwParentProcessID; }
	ULONGLONG GetCreateTime() const { return m_nCreateTime; }
	DOUBLE GetProcessorUsage() const { return m_pCpuUsage.GetUsage(); }
	ULONGLONG GetWorkingSet() const { return m_nWorkingSet; }
	ULONGLONG GetPrivateBytes() const { return m_nPrivateBytes; }
	DWORD GetThreadCount() const { return m_dwThreadCount; }
	DWORD GetHandleCount() const { return m_dwHandleCount; }
	LONG GetBasePriority() const { return m_nBasePriority; }
	CString GetPriorityText() const;
	const CString& GetFileName() const { return m_strFileName; }
	const CString& GetFilePath() const { return m_strFilePath; }
	const CString& GetUser() const { return m_strUser; }
	const CString& GetPlatform() const { return m_strPlatform; }
	const CString& GetDescription() const { return m_strDescription; }
	const CString& GetCompany() const { return m_strCompany; }
	const CString& GetVersion() const { return m_strVersion; }

	// True when the process could be opened, so its details come from the process itself
	bool HasHandleAccess() const { return m_bHandleAccess; }

	// The snapshot adds the columns that changed since the last refresh; whoever shows them clears the bits
	DWORD GetChanged() const { return m_dwChanged; }
	void ClearChanged() { m_dwChanged = 0; }

	// Returns a negative number, zero or a positive number, like strcmp; ties are broken by process identifier
	int Compare(const CProcessData& pOther, int nColumn) const;

protected:
	DWORD ApplyStaticInfo(const CProcessStaticInfo& pInfo);

protected:
	DWORD m_dwProcessID;
	DWORD m_dwParentProcessID;
	LONG m_nBasePriority;
	DWORD m_dwThreadCount;
	DWORD m_dwHandleCount;
	ULONGLONG m_nWorkingSet;
	ULONGLONG m_nPrivateBytes;
	ULONGLONG m_nCreateTime;
	CpuUsage m_pCpuUsage;
	CString m_strFileName;
	CString m_strFilePath;
	CString m_strUser;
	CString m_strPlatform;
	CString m_strDescription;
	CString m_strCompany;
	CString m_strVersion;
	bool m_bHandleAccess;
	DWORD m_dwChanged;
	ULONG m_nGeneration;
};

typedef std::unordered_map<DWORD, std::unique_ptr<CProcessData>> CProcessMap;

struct NT_SYSTEM_PROCESS_INFORMATION;
class CProcessInfoLoader;

///////////////////////////////////////////////////////////////////////////////
// CSystemSnapshot command target
///////////////////////////////////////////////////////////////////////////////

class CSystemSnapshot : public CObject
{
protected:
	DECLARE_DYNAMIC(CSystemSnapshot)

public:
	CSystemSnapshot();
	virtual ~CSystemSnapshot();

public:
	void RemoveAll();
	int GetSize() const { return static_cast<int>(m_mapProcesses.size()); }
	const CProcessMap& GetProcesses() const { return m_mapProcesses; }
	CProcessData* GetProcessID(DWORD dwProcessID) const;

	// The process and all the processes it started, directly or not; the process comes first and every process comes after its parent
	std::vector<DWORD> GetProcessTree(DWORD dwProcessID) const;

	// Reads all the processes with a single query; keeps the previous data and returns false if Windows fails
	bool Refresh();

	// The processes that appeared or disappeared during the last Refresh
	const std::vector<DWORD>& GetAdded() const { return m_arrAdded; }
	const std::vector<DWORD>& GetRemoved() const { return m_arrRemoved; }

	// Reads again the details of the processes that could not be opened before, for example after the debug privilege was enabled
	void ReloadStaticInfo();

protected:
	void ApplyEntry(const NT_SYSTEM_PROCESS_INFORMATION& pEntry, const BYTE* pBegin, SIZE_T nValid, ULONGLONG nSystemTime);

protected:
	CProcessMap m_mapProcesses;
	std::vector<DWORD> m_arrAdded;
	std::vector<DWORD> m_arrRemoved;
	std::vector<BYTE> m_arrBuffer;
	std::unique_ptr<CProcessInfoLoader> m_pLoader;
	ULONG m_nGeneration;
};
