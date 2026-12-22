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

#include "stdafx.h"
#include "ProcessList.h"
#include "VersionInfo.h"
#include <sddl.h>
#include <algorithm>
#include <cmath>
#include <unordered_set>

/**
 * @brief Dynamic class implementation macro for CProcessData
 * 
 * Enables runtime type information (RTTI) for the CProcessData class.
 */
IMPLEMENT_DYNAMIC(CProcessData, CObject)

/**
 * @brief Dynamic class implementation macro for CSystemSnapshot
 * 
 * Enables runtime type information (RTTI) for the CSystemSnapshot class.
 */
IMPLEMENT_DYNAMIC(CSystemSnapshot, CObject)

///////////////////////////////////////////////////////////////////////////////
// NtQuerySystemInformation is resolved at run time, so these are declared here
// with the layout that Windows documents in winternl.h and in the symbols.
///////////////////////////////////////////////////////////////////////////////

typedef LONG NT_STATUS;
typedef NT_STATUS(NTAPI* PFN_NT_QUERY_SYSTEM_INFORMATION)(ULONG nClass, PVOID pInformation, ULONG nLength, PULONG pnReturnLength);

struct NT_UNICODE_STRING
{
	USHORT Length;
	USHORT MaximumLength;
	PWSTR Buffer;
};

// The pointer sized members keep the layout right for both the 32-bit and the 64-bit build
struct NT_SYSTEM_PROCESS_INFORMATION
{
	ULONG NextEntryOffset;
	ULONG NumberOfThreads;
	LARGE_INTEGER WorkingSetPrivateSize;
	ULONG HardFaultCount;
	ULONG NumberOfThreadsHighWatermark;
	ULONGLONG CycleTime;
	LARGE_INTEGER CreateTime;
	LARGE_INTEGER UserTime;
	LARGE_INTEGER KernelTime;
	NT_UNICODE_STRING ImageName;
	LONG BasePriority;
	HANDLE UniqueProcessId;
	HANDLE InheritedFromUniqueProcessId;
	ULONG HandleCount;
	ULONG SessionId;
	ULONG_PTR UniqueProcessKey;
	SIZE_T PeakVirtualSize;
	SIZE_T VirtualSize;
	ULONG PageFaultCount;
	SIZE_T PeakWorkingSetSize;
	SIZE_T WorkingSetSize;
	SIZE_T QuotaPeakPagedPoolUsage;
	SIZE_T QuotaPagedPoolUsage;
	SIZE_T QuotaPeakNonPagedPoolUsage;
	SIZE_T QuotaNonPagedPoolUsage;
	SIZE_T PagefileUsage;
	SIZE_T PeakPagefileUsage;
	SIZE_T PrivatePageCount;
	LARGE_INTEGER ReadOperationCount;
	LARGE_INTEGER WriteOperationCount;
	LARGE_INTEGER OtherOperationCount;
	LARGE_INTEGER ReadTransferCount;
	LARGE_INTEGER WriteTransferCount;
	LARGE_INTEGER OtherTransferCount;
};

struct NT_SYSTEM_PROCESS_ID_INFORMATION
{
	HANDLE ProcessId;
	NT_UNICODE_STRING ImageName;
};

namespace
{
	constexpr ULONG NT_SYSTEM_PROCESS_INFORMATION_CLASS = 5;
	constexpr ULONG NT_SYSTEM_PROCESS_ID_INFORMATION_CLASS = 88;
	constexpr NT_STATUS NT_STATUS_INFO_LENGTH_MISMATCH = static_cast<NT_STATUS>(0xC0000004L);
	constexpr SIZE_T INITIAL_BUFFER_SIZE = 1024 * 1024;
	constexpr SIZE_T BUFFER_SLACK = 64 * 1024;
	constexpr int MAX_QUERY_ATTEMPTS = 8;
	constexpr DWORD MAX_IMAGE_PATH = 32768;
	constexpr ULONGLONG DOS_DEVICES_REFRESH_MS = 5000;
	constexpr size_t MAX_VERSION_CACHE_SIZE = 4096;
	constexpr DWORD KERNEL_PROCESS_ID = 4;

	PFN_NT_QUERY_SYSTEM_INFORMATION GetQuerySystemInformation()
	{
		static const PFN_NT_QUERY_SYSTEM_INFORMATION pQuery = reinterpret_cast<PFN_NT_QUERY_SYSTEM_INFORMATION>(
			::GetProcAddress(::GetModuleHandle(_T("ntdll.dll")), "NtQuerySystemInformation"));
		return pQuery;
	}

	ULONGLONG ToQuad(const FILETIME& ftTime)
	{
		return (static_cast<ULONGLONG>(ftTime.dwHighDateTime) << 32) | ftTime.dwLowDateTime;
	}

	// The image name is not guaranteed to end with a NUL and has to stay inside the buffer
	CString ReadImageName(const NT_SYSTEM_PROCESS_INFORMATION& pEntry, const BYTE* pBegin, SIZE_T nValid)
	{
		const BYTE* pName = reinterpret_cast<const BYTE*>(pEntry.ImageName.Buffer);
		if ((pName == nullptr) || (pEntry.ImageName.Length == 0) || (pName < pBegin) || (pName + pEntry.ImageName.Length > pBegin + nValid))
		{
			return CString();
		}
		return CString(pEntry.ImageName.Buffer, static_cast<int>(pEntry.ImageName.Length / sizeof(WCHAR)));
	}

	bool StartsWithNoCase(const CString& strText, LPCTSTR pszPrefix)
	{
		const size_t nLength = ::_tcslen(pszPrefix);
		return (static_cast<size_t>(strText.GetLength()) >= nLength) && (::_tcsnicmp(strText, pszPrefix, nLength) == 0);
	}

	std::wstring ToCacheKey(const CString& strFilePath)
	{
		CString strKey(strFilePath);
		strKey.MakeLower();
		return std::wstring(strKey.GetString(), static_cast<size_t>(strKey.GetLength()));
	}

	template<typename T>
	void UpdateValue(T& tValue, const T& tNewValue, DWORD& dwChanged, int nColumn)
	{
		if (tValue != tNewValue)
		{
			tValue = tNewValue;
			dwChanged |= ColumnBit(nColumn);
		}
	}

	template<typename T>
	int CompareValues(const T& tLeft, const T& tRight)
	{
		return (tLeft < tRight) ? -1 : ((tRight < tLeft) ? 1 : 0);
	}

	int CompareText(const CString& strLeft, const CString& strRight)
	{
		const int nResult = strLeft.CompareNoCase(strRight);
		return (nResult < 0) ? -1 : ((nResult > 0) ? 1 : 0);
	}

	// A 32-bit build running on 64-bit Windows would otherwise be sent to SysWOW64 when it reads a file from System32
	class CFsRedirectionGuard
	{
	public:
		CFsRedirectionGuard()
			: m_pOldValue(nullptr)
			, m_bDisabled(::Wow64DisableWow64FsRedirection(&m_pOldValue) != FALSE)
		{
		}

		~CFsRedirectionGuard()
		{
			if (m_bDisabled)
			{
				::Wow64RevertWow64FsRedirection(m_pOldValue);
			}
		}

		CFsRedirectionGuard(const CFsRedirectionGuard&) = delete;
		CFsRedirectionGuard& operator=(const CFsRedirectionGuard&) = delete;

	private:
		PVOID m_pOldValue;
		bool m_bDisabled;
	};
}

///////////////////////////////////////////////////////////////////////////////
// CProcessInfoLoader
//
// Reads the details of a process that do not change while it runs. Only
// PROCESS_QUERY_LIMITED_INFORMATION is requested, which Windows grants for more
// processes than PROCESS_QUERY_INFORMATION | PROCESS_VM_READ. When even that is
// refused, what can be found out without a process handle is used instead.
///////////////////////////////////////////////////////////////////////////////

class CProcessInfoLoader
{
public:
	CProcessInfoLoader();

	void Load(DWORD dwProcessID, CProcessStaticInfo& pInfo);

private:
	struct CVersionEntry
	{
		ULONGLONG nWriteTime = 0;
		ULONGLONG nSize = 0;
		CString strDescription;
		CString strCompany;
		CString strVersion;
	};

	CString QueryImagePath(HANDLE hProcess) const;
	CString QueryNtImagePath(DWORD dwProcessID) const;
	CString NtPathToDosPath(const CString& strNtPath);
	bool MatchDosDevice(const CString& strNtPath, CString& strDosPath) const;
	void LoadDosDevices();
	CString QueryUser(HANDLE hProcess);
	CString ResolveAccount(PSID pSid);
	CString GetSystemUser();
	CString GetKernelPath() const;
	void LoadVersionInfo(const CString& strFilePath, CProcessStaticInfo& pInfo);

private:
	CString m_strWindowsDirectory;
	CString m_strNativePlatform;
	std::vector<std::pair<CString, TCHAR>> m_arrDosDevices;
	ULONGLONG m_nDosDevicesTick;
	std::unordered_map<std::string, CString> m_mapAccounts;
	std::unordered_map<std::wstring, CVersionEntry> m_mapVersions;
};

CProcessInfoLoader::CProcessInfoLoader()
	: m_nDosDevicesTick(0)
{
	TCHAR szWindowsDirectory[MAX_PATH] = {};
	if (::GetWindowsDirectory(szWindowsDirectory, _countof(szWindowsDirectory)) != 0)
	{
		m_strWindowsDirectory = szWindowsDirectory;
	}

	SYSTEM_INFO pSystemInfo = {};
	::GetNativeSystemInfo(&pSystemInfo);
	const bool bNative64 = (pSystemInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) ||
		(pSystemInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) ||
		(pSystemInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_IA64);
	m_strNativePlatform = bNative64 ? _T("64-bit") : _T("32-bit");
}

void CProcessInfoLoader::Load(DWORD dwProcessID, CProcessStaticInfo& pInfo)
{
	pInfo = CProcessStaticInfo();

	CHandle hProcess;
	if (dwProcessID != 0)
	{
		hProcess.Attach(::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, dwProcessID));
	}
	pInfo.bHandleAccess = (static_cast<HANDLE>(hProcess) != nullptr);

	if (pInfo.bHandleAccess)
	{
		pInfo.strFilePath = QueryImagePath(hProcess);
		pInfo.strUser = QueryUser(hProcess);

		BOOL bWow64 = FALSE;
		if (::IsWow64Process(hProcess, &bWow64))
		{
			if (bWow64)
			{
				pInfo.strPlatform = _T("32-bit");
			}
			else
			{
				pInfo.strPlatform = m_strNativePlatform;
			}
		}
	}

	if (pInfo.strFilePath.IsEmpty() && (dwProcessID != 0))
	{
		pInfo.strFilePath = NtPathToDosPath(QueryNtImagePath(dwProcessID));
	}

	// The idle process and the kernel process have neither a token nor an image that can be queried
	if (dwProcessID == KERNEL_PROCESS_ID)
	{
		if (pInfo.strFilePath.IsEmpty())
		{
			pInfo.strFilePath = GetKernelPath();
		}
	}
	if ((dwProcessID == 0) || (dwProcessID == KERNEL_PROCESS_ID))
	{
		if (pInfo.strUser.IsEmpty())
		{
			pInfo.strUser = GetSystemUser();
		}
		if (pInfo.strPlatform.IsEmpty())
		{
			pInfo.strPlatform = m_strNativePlatform;
		}
	}

	if (!pInfo.strFilePath.IsEmpty())
	{
		LoadVersionInfo(pInfo.strFilePath, pInfo);
	}
}

// QueryFullProcessImageName is not limited to MAX_PATH, so the buffer grows until the path fits
CString CProcessInfoLoader::QueryImagePath(HANDLE hProcess) const
{
	std::vector<TCHAR> arrPath(MAX_PATH);
	for (;;)
	{
		DWORD dwLength = static_cast<DWORD>(arrPath.size());
		if (::QueryFullProcessImageName(hProcess, 0, arrPath.data(), &dwLength))
		{
			return CString(arrPath.data(), static_cast<int>(dwLength));
		}
		if ((::GetLastError() != ERROR_INSUFFICIENT_BUFFER) || (arrPath.size() >= MAX_IMAGE_PATH))
		{
			return CString();
		}
		arrPath.resize(arrPath.size() * 2);
	}
}

// Works without a process handle, but returns an NT path such as \Device\HarddiskVolume3\Windows\System32\services.exe
CString CProcessInfoLoader::QueryNtImagePath(DWORD dwProcessID) const
{
	const PFN_NT_QUERY_SYSTEM_INFORMATION pQuery = GetQuerySystemInformation();
	if (pQuery == nullptr)
	{
		return CString();
	}

	std::vector<WCHAR> arrName(512);
	for (int nAttempt = 0; nAttempt < 2; ++nAttempt)
	{
		NT_SYSTEM_PROCESS_ID_INFORMATION pInformation = {};
		pInformation.ProcessId = reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(dwProcessID));
		pInformation.ImageName.MaximumLength = static_cast<USHORT>(arrName.size() * sizeof(WCHAR));
		pInformation.ImageName.Buffer = arrName.data();

		const NT_STATUS nStatus = pQuery(NT_SYSTEM_PROCESS_ID_INFORMATION_CLASS, &pInformation, sizeof(pInformation), nullptr);
		if (nStatus >= 0)
		{
			return CString(pInformation.ImageName.Buffer, static_cast<int>(pInformation.ImageName.Length / sizeof(WCHAR)));
		}

		// A buffer that is too small is reported with the size that is needed
		const size_t nRequired = pInformation.ImageName.MaximumLength / sizeof(WCHAR);
		if ((nStatus != NT_STATUS_INFO_LENGTH_MISMATCH) || (nRequired <= arrName.size()))
		{
			break;
		}
		arrName.resize(nRequired);
	}
	return CString();
}

// Names that do not start a path on a drive, such as "Registry", are rejected
CString CProcessInfoLoader::NtPathToDosPath(const CString& strNtPath)
{
	if (StartsWithNoCase(strNtPath, _T("\\??\\")))
	{
		const CString strDosPath = strNtPath.Mid(4);
		return ((strDosPath.GetLength() > 2) && (strDosPath[1] == _T(':'))) ? strDosPath : CString();
	}

	if (StartsWithNoCase(strNtPath, _T("\\SystemRoot\\")))
	{
		return m_strWindowsDirectory.IsEmpty() ? CString() : (m_strWindowsDirectory + strNtPath.Mid(11));
	}

	if (!StartsWithNoCase(strNtPath, _T("\\Device\\")))
	{
		return CString();
	}

	if (m_arrDosDevices.empty())
	{
		LoadDosDevices();
	}

	CString strDosPath;
	if (MatchDosDevice(strNtPath, strDosPath))
	{
		return strDosPath;
	}

	// A drive may have been mounted after the table was read
	if ((::GetTickCount64() - m_nDosDevicesTick) > DOS_DEVICES_REFRESH_MS)
	{
		LoadDosDevices();
		if (MatchDosDevice(strNtPath, strDosPath))
		{
			return strDosPath;
		}
	}
	return CString();
}

bool CProcessInfoLoader::MatchDosDevice(const CString& strNtPath, CString& strDosPath) const
{
	for (const auto& pDevice : m_arrDosDevices)
	{
		const int nLength = pDevice.first.GetLength();
		if ((strNtPath.GetLength() > nLength) && (strNtPath[nLength] == _T('\\')) &&
			(::_tcsnicmp(strNtPath, pDevice.first, nLength) == 0))
		{
			strDosPath = CString(pDevice.second) + _T(":") + strNtPath.Mid(nLength);
			return true;
		}
	}
	return false;
}

void CProcessInfoLoader::LoadDosDevices()
{
	m_arrDosDevices.clear();
	m_nDosDevicesTick = ::GetTickCount64();

	TCHAR szTarget[MAX_PATH] = {};
	for (TCHAR cDrive = _T('A'); cDrive <= _T('Z'); ++cDrive)
	{
		const TCHAR szDrive[] = { cDrive, _T(':'), _T('\0') };
		if (::QueryDosDevice(szDrive, szTarget, _countof(szTarget)) != 0)
		{
			m_arrDosDevices.emplace_back(CString(szTarget), cDrive);
		}
	}
}

CString CProcessInfoLoader::QueryUser(HANDLE hProcess)
{
	HANDLE hToken = nullptr;
	if (!::OpenProcessToken(hProcess, TOKEN_QUERY, &hToken))
	{
		return CString();
	}
	CHandle pToken;
	pToken.Attach(hToken);

	DWORD dwLength = 0;
	::GetTokenInformation(hToken, TokenUser, nullptr, 0, &dwLength);
	if (dwLength == 0)
	{
		return CString();
	}

	std::vector<BYTE> arrBuffer(dwLength);
	if (!::GetTokenInformation(hToken, TokenUser, arrBuffer.data(), dwLength, &dwLength))
	{
		return CString();
	}
	return ResolveAccount(reinterpret_cast<const TOKEN_USER*>(arrBuffer.data())->User.Sid);
}

// Looking an account up can be slow, so every SID is resolved only once
CString CProcessInfoLoader::ResolveAccount(PSID pSid)
{
	const std::string strKey(reinterpret_cast<const char*>(pSid), ::GetLengthSid(pSid));
	const auto it = m_mapAccounts.find(strKey);
	if (it != m_mapAccounts.end())
	{
		return it->second;
	}

	CString strAccount;
	TCHAR szName[256] = {};
	TCHAR szDomain[256] = {};
	DWORD dwName = _countof(szName);
	DWORD dwDomain = _countof(szDomain);
	SID_NAME_USE eUse = SidTypeUnknown;
	if (::LookupAccountSid(nullptr, pSid, szName, &dwName, szDomain, &dwDomain, &eUse))
	{
		strAccount = szName;
		if (szDomain[0] != _T('\0'))
		{
			strAccount = CString(szDomain) + _T("\\") + strAccount;
		}
	}
	else
	{
		LPTSTR pszSid = nullptr;
		if (::ConvertSidToStringSid(pSid, &pszSid))
		{
			strAccount = pszSid;
			::LocalFree(pszSid);
		}
	}

	m_mapAccounts.emplace(strKey, strAccount);
	return strAccount;
}

CString CProcessInfoLoader::GetSystemUser()
{
	BYTE arrSid[SECURITY_MAX_SID_SIZE] = {};
	DWORD dwSize = sizeof(arrSid);
	if (!::CreateWellKnownSid(WinLocalSystemSid, nullptr, arrSid, &dwSize))
	{
		return CString();
	}
	return ResolveAccount(arrSid);
}

CString CProcessInfoLoader::GetKernelPath() const
{
	if (m_strWindowsDirectory.IsEmpty())
	{
		return CString();
	}

	const CString strPath = m_strWindowsDirectory + _T("\\System32\\ntoskrnl.exe");
	const CFsRedirectionGuard pGuard;
	return (::GetFileAttributes(strPath) != INVALID_FILE_ATTRIBUTES) ? strPath : CString();
}

// Many processes run the same file, so its version resource is read once and kept until the file changes
void CProcessInfoLoader::LoadVersionInfo(const CString& strFilePath, CProcessStaticInfo& pInfo)
{
	const CFsRedirectionGuard pGuard;

	WIN32_FILE_ATTRIBUTE_DATA pAttributes = {};
	const bool bStamped = (::GetFileAttributesEx(strFilePath, GetFileExInfoStandard, &pAttributes) != FALSE);
	CVersionEntry pEntry;
	pEntry.nWriteTime = ToQuad(pAttributes.ftLastWriteTime);
	pEntry.nSize = (static_cast<ULONGLONG>(pAttributes.nFileSizeHigh) << 32) | pAttributes.nFileSizeLow;

	const std::wstring strKey = ToCacheKey(strFilePath);
	const auto it = m_mapVersions.find(strKey);
	if (bStamped && (it != m_mapVersions.end()) && (it->second.nWriteTime == pEntry.nWriteTime) && (it->second.nSize == pEntry.nSize))
	{
		pInfo.strDescription = it->second.strDescription;
		pInfo.strCompany = it->second.strCompany;
		pInfo.strVersion = it->second.strVersion;
		return;
	}

	CVersionInfo pVersionInfo;
	if (pVersionInfo.Load(strFilePath))
	{
		pEntry.strDescription = pVersionInfo.GetFileDescription().c_str();
		pEntry.strCompany = pVersionInfo.GetCompanyName().c_str();
		pEntry.strVersion = pVersionInfo.GetFileVersionAsString().c_str();
	}
	pInfo.strDescription = pEntry.strDescription;
	pInfo.strCompany = pEntry.strCompany;
	pInfo.strVersion = pEntry.strVersion;

	if (bStamped)
	{
		if (m_mapVersions.size() >= MAX_VERSION_CACHE_SIZE)
		{
			m_mapVersions.clear();
		}
		m_mapVersions[strKey] = std::move(pEntry);
	}
}

///////////////////////////////////////////////////////////////////////////////
// CProcessData member functions
//
// This class encapsulates information about a single running process,
// including identification, performance metrics, and version information.
///////////////////////////////////////////////////////////////////////////////

/**
 * @brief Default constructor for CProcessData
 * Initializes all process data members to zero/default values
 */
CProcessData::CProcessData()
	: m_dwProcessID(0)
	, m_dwParentProcessID(0)
	, m_nBasePriority(0)
	, m_dwThreadCount(0)
	, m_dwHandleCount(0)
	, m_nWorkingSet(0)
	, m_nPrivateBytes(0)
	, m_nCreateTime(0)
	, m_bHandleAccess(false)
	, m_dwChanged(0)
	, m_nGeneration(0)
{
}

/**
 * @brief Destructor for CProcessData
 */
CProcessData::~CProcessData()
{
}

// The base priority is what Windows derives from the priority class of the process
CString CProcessData::GetPriorityText() const
{
	switch (m_nBasePriority)
	{
		case 0:
			return CString();
		case 4:
			return _T("Low");
		case 6:
			return _T("Below Normal");
		case 8:
			return _T("Normal");
		case 10:
			return _T("Above Normal");
		case 13:
			return _T("High");
		case 24:
			return _T("Realtime");
		default:
		{
			CString strPriority;
			strPriority.Format(_T("%ld"), m_nBasePriority);
			return strPriority;
		}
	}
}

DWORD CProcessData::ApplyStaticInfo(const CProcessStaticInfo& pInfo)
{
	DWORD dwChanged = 0;
	UpdateValue(m_strFilePath, pInfo.strFilePath, dwChanged, PCOL_FULL_PATH);
	UpdateValue(m_strUser, pInfo.strUser, dwChanged, PCOL_USER_NAME);
	UpdateValue(m_strPlatform, pInfo.strPlatform, dwChanged, PCOL_PLATFORM);
	UpdateValue(m_strDescription, pInfo.strDescription, dwChanged, PCOL_DESCRIPTION);
	UpdateValue(m_strCompany, pInfo.strCompany, dwChanged, PCOL_COMPANY);
	UpdateValue(m_strVersion, pInfo.strVersion, dwChanged, PCOL_VERSION);
	m_bHandleAccess = pInfo.bHandleAccess;

	// Windows sometimes leaves the image name empty, but the path still tells it
	if (m_strFileName.IsEmpty() && !m_strFilePath.IsEmpty())
	{
		m_strFileName = m_strFilePath.Mid(m_strFilePath.ReverseFind(_T('\\')) + 1);
		dwChanged |= ColumnBit(PCOL_PROCESS);
	}
	return dwChanged;
}

int CProcessData::Compare(const CProcessData& pOther, int nColumn) const
{
	int nResult = 0;
	switch (nColumn)
	{
		case PCOL_PID:
			break;
		case PCOL_PROCESS:
			nResult = CompareText(m_strFileName, pOther.m_strFileName);
			break;
		case PCOL_PARENT_PID:
			nResult = CompareValues(m_dwParentProcessID, pOther.m_dwParentProcessID);
			break;
		case PCOL_CPU_USAGE:
			// The list shows two decimals, so equal looking values must not be ordered by what is hidden
			nResult = CompareValues(std::lround(m_pCpuUsage.GetUsage() * 100.0), std::lround(pOther.m_pCpuUsage.GetUsage() * 100.0));
			break;
		case PCOL_WORKING_SET:
			nResult = CompareValues(m_nWorkingSet, pOther.m_nWorkingSet);
			break;
		case PCOL_PRIVATE_BYTES:
			nResult = CompareValues(m_nPrivateBytes, pOther.m_nPrivateBytes);
			break;
		case PCOL_THREADS:
			nResult = CompareValues(m_dwThreadCount, pOther.m_dwThreadCount);
			break;
		case PCOL_HANDLES:
			nResult = CompareValues(m_dwHandleCount, pOther.m_dwHandleCount);
			break;
		case PCOL_PRIORITY:
			nResult = CompareValues(m_nBasePriority, pOther.m_nBasePriority);
			break;
		case PCOL_USER_NAME:
			nResult = CompareText(m_strUser, pOther.m_strUser);
			break;
		case PCOL_PLATFORM:
			nResult = CompareText(m_strPlatform, pOther.m_strPlatform);
			break;
		case PCOL_DESCRIPTION:
			nResult = CompareText(m_strDescription, pOther.m_strDescription);
			break;
		case PCOL_COMPANY:
			nResult = CompareText(m_strCompany, pOther.m_strCompany);
			break;
		case PCOL_VERSION:
			nResult = CompareText(m_strVersion, pOther.m_strVersion);
			break;
		case PCOL_FULL_PATH:
			nResult = CompareText(m_strFilePath, pOther.m_strFilePath);
			break;
		default:
			break;
	}
	return (nResult != 0) ? nResult : CompareValues(m_dwProcessID, pOther.m_dwProcessID);
}

///////////////////////////////////////////////////////////////////////////////
// CSystemSnapshot member functions
//
// A single call to NtQuerySystemInformation returns every process together
// with its times, memory counters, handle and thread counts, so no process has
// to be opened for the values that change on every refresh.
///////////////////////////////////////////////////////////////////////////////

/**
 * @brief Default constructor for CSystemSnapshot
 * Prepares the buffer of the system query and the loader of the details of a process
 */
CSystemSnapshot::CSystemSnapshot()
	: m_arrBuffer(INITIAL_BUFFER_SIZE)
	, m_pLoader(std::make_unique<CProcessInfoLoader>())
	, m_nGeneration(0)
{
}

/**
 * @brief Destructor for CSystemSnapshot
 * The process data objects are owned by the map, so they are deleted with it
 */
CSystemSnapshot::~CSystemSnapshot()
{
}

/**
 * @brief Removes all process data from the snapshot
 * Deletes all CProcessData objects and clears the lists of the added and the removed processes
 * 
 * @warning Ensure no other code is holding pointers to process data before calling this.
 */
void CSystemSnapshot::RemoveAll()
{
	m_mapProcesses.clear();
	m_arrAdded.clear();
	m_arrRemoved.clear();
}

/**
 * @brief Retrieves process data by process ID
 * 
 * @param dwProcessID The process identifier to search for
 * 
 * @note The processes are kept in a hash map, so the lookup does not depend on how many
 * processes there are.
 * 
 * @return Pointer to the CProcessData object if found, nullptr otherwise
 */
CProcessData* CSystemSnapshot::GetProcessID(DWORD dwProcessID) const
{
	const auto it = m_mapProcesses.find(dwProcessID);
	return (it != m_mapProcesses.end()) ? it->second.get() : nullptr;
}

/**
 * @brief Collects a process and all the processes it started, directly or through other processes
 * 
 * @param dwProcessID The identifier of the process at the root of the tree
 * 
 * @note Windows keeps the parent identifier of a process after the parent ended, and can give that
 * identifier to a new process. A process counts as a child only when its parent is in the snapshot and
 * was created before it, so the processes of an ended parent are not taken for the children of a new one.
 * 
 * @return The process first, then its descendants, so every process comes after its parent;
 * empty if the process is not in the snapshot
 */
std::vector<DWORD> CSystemSnapshot::GetProcessTree(DWORD dwProcessID) const
{
	std::vector<DWORD> arrTree;
	if (GetProcessID(dwProcessID) == nullptr)
	{
		return arrTree;
	}

	std::unordered_map<DWORD, std::vector<DWORD>> mapChildren;
	for (const auto& pItem : m_mapProcesses)
	{
		const CProcessData& pChild = *pItem.second;
		if (pChild.m_dwProcessID == pChild.m_dwParentProcessID)
		{
			continue;
		}

		const CProcessData* pParent = GetProcessID(pChild.m_dwParentProcessID);
		if ((pParent != nullptr) && (pChild.m_nCreateTime >= pParent->m_nCreateTime))
		{
			mapChildren[pChild.m_dwParentProcessID].push_back(pChild.m_dwProcessID);
		}
	}

	std::unordered_set<DWORD> setSeen{ dwProcessID };
	arrTree.push_back(dwProcessID);
	for (size_t nIndex = 0; nIndex < arrTree.size(); ++nIndex)
	{
		const auto it = mapChildren.find(arrTree[nIndex]);
		if (it == mapChildren.end())
		{
			continue;
		}

		for (const DWORD dwChildID : it->second)
		{
			if (setSeen.insert(dwChildID).second)
			{
				arrTree.push_back(dwChildID);
			}
		}
	}
	return arrTree;
}

/**
 * @brief Refreshes the system snapshot with a single NtQuerySystemInformation call
 * 
 * The call returns every process with its times, memory counters, handle count and
 * thread count, so no process has to be opened for the values that change at each refresh.
 * The new and the ended processes are listed by GetAdded() and GetRemoved() until the next
 * refresh, and the values that changed are marked in each CProcessData.
 * 
 * @note The path, user, platform and version information of a process are read once, when the
 * process is first seen (ReloadStaticInfo() reads them again for the processes that could not
 * be opened). When Windows refuses to open a process, what can be found without a process
 * handle, like the path of its image, is used instead.
 * 
 * @return true if the snapshot was refreshed, false otherwise
 */
bool CSystemSnapshot::Refresh()
{
	// Whoever shows the processes must not see the changes of the previous refresh again if this one fails
	m_arrAdded.clear();
	m_arrRemoved.clear();

	const PFN_NT_QUERY_SYSTEM_INFORMATION pQuery = GetQuerySystemInformation();
	if (pQuery == nullptr)
	{
		return false;
	}

	// New processes can appear between two calls, so the buffer grows with some slack
	ULONG nLength = 0;
	NT_STATUS nStatus = NT_STATUS_INFO_LENGTH_MISMATCH;
	for (int nAttempt = 0; (nAttempt < MAX_QUERY_ATTEMPTS) && (nStatus == NT_STATUS_INFO_LENGTH_MISMATCH); ++nAttempt)
	{
		nStatus = pQuery(NT_SYSTEM_PROCESS_INFORMATION_CLASS, m_arrBuffer.data(), static_cast<ULONG>(m_arrBuffer.size()), &nLength);
		if (nStatus == NT_STATUS_INFO_LENGTH_MISMATCH)
		{
			m_arrBuffer.resize(std::max<SIZE_T>(m_arrBuffer.size(), nLength) + BUFFER_SLACK);
		}
	}

	const SIZE_T nValid = std::min<SIZE_T>(nLength, m_arrBuffer.size());
	if ((nStatus < 0) || (nValid < sizeof(NT_SYSTEM_PROCESS_INFORMATION)))
	{
		return false;
	}

	++m_nGeneration;

	ULONGLONG nSystemTime = 0;
	FILETIME ftIdle = {};
	FILETIME ftKernel = {};
	FILETIME ftUser = {};
	if (::GetSystemTimes(&ftIdle, &ftKernel, &ftUser))
	{
		// The kernel time already includes the idle time, so this is the capacity of all processors
		nSystemTime = ToQuad(ftKernel) + ToQuad(ftUser);
	}

	// Each process is followed by its threads, so only the fixed part of an entry is guaranteed to be there
	const BYTE* pBegin = m_arrBuffer.data();
	SIZE_T nOffset = 0;
	while (nOffset + sizeof(NT_SYSTEM_PROCESS_INFORMATION) <= nValid)
	{
		const NT_SYSTEM_PROCESS_INFORMATION& pEntry = *reinterpret_cast<const NT_SYSTEM_PROCESS_INFORMATION*>(pBegin + nOffset);
		ApplyEntry(pEntry, pBegin, nValid, nSystemTime);
		if (pEntry.NextEntryOffset < sizeof(NT_SYSTEM_PROCESS_INFORMATION))
		{
			break;
		}
		nOffset += pEntry.NextEntryOffset;
	}

	// What was not seen this time has ended
	for (auto it = m_mapProcesses.begin(); it != m_mapProcesses.end();)
	{
		if (it->second->m_nGeneration != m_nGeneration)
		{
			m_arrRemoved.push_back(it->first);
			it = m_mapProcesses.erase(it);
		}
		else
		{
			++it;
		}
	}
	return true;
}

// Creates the process of an entry of the system query, or updates it, and marks the columns that changed
void CSystemSnapshot::ApplyEntry(const NT_SYSTEM_PROCESS_INFORMATION& pEntry, const BYTE* pBegin, SIZE_T nValid, ULONGLONG nSystemTime)
{
	const DWORD dwProcessID = static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(pEntry.UniqueProcessId));
	const ULONGLONG nCreateTime = static_cast<ULONGLONG>(pEntry.CreateTime.QuadPart);

	auto it = m_mapProcesses.find(dwProcessID);
	if ((it != m_mapProcesses.end()) && (it->second->m_nCreateTime != nCreateTime))
	{
		// The process ended and Windows gave its identifier to a new one
		m_arrRemoved.push_back(dwProcessID);
		m_mapProcesses.erase(it);
		it = m_mapProcesses.end();
	}

	const bool bNew = (it == m_mapProcesses.end());
	if (bNew)
	{
		auto pProcessData = std::make_unique<CProcessData>();
		pProcessData->m_dwProcessID = dwProcessID;
		pProcessData->m_nCreateTime = nCreateTime;
		pProcessData->m_strFileName = ReadImageName(pEntry, pBegin, nValid);
		if ((dwProcessID == 0) && pProcessData->m_strFileName.IsEmpty())
		{
			pProcessData->m_strFileName = _T("System Idle Process");
		}
		it = m_mapProcesses.emplace(dwProcessID, std::move(pProcessData)).first;
		m_arrAdded.push_back(dwProcessID);
	}

	CProcessData& pData = *it->second;
	pData.m_nGeneration = m_nGeneration;

	DWORD dwChanged = 0;
	UpdateValue(pData.m_dwParentProcessID, static_cast<DWORD>(reinterpret_cast<ULONG_PTR>(pEntry.InheritedFromUniqueProcessId)), dwChanged, PCOL_PARENT_PID);
	UpdateValue(pData.m_nBasePriority, pEntry.BasePriority, dwChanged, PCOL_PRIORITY);
	UpdateValue(pData.m_dwThreadCount, pEntry.NumberOfThreads, dwChanged, PCOL_THREADS);
	UpdateValue(pData.m_dwHandleCount, pEntry.HandleCount, dwChanged, PCOL_HANDLES);
	UpdateValue(pData.m_nWorkingSet, static_cast<ULONGLONG>(pEntry.WorkingSetSize), dwChanged, PCOL_WORKING_SET);
	UpdateValue(pData.m_nPrivateBytes, static_cast<ULONGLONG>(pEntry.PrivatePageCount), dwChanged, PCOL_PRIVATE_BYTES);

	if (nSystemTime != 0)
	{
		const long nBefore = std::lround(pData.m_pCpuUsage.GetUsage() * 100.0);
		const ULONGLONG nProcessTime = static_cast<ULONGLONG>(pEntry.KernelTime.QuadPart + pEntry.UserTime.QuadPart);
		const long nAfter = std::lround(pData.m_pCpuUsage.Sample(nProcessTime, nSystemTime) * 100.0);
		if (nBefore != nAfter)
		{
			dwChanged |= ColumnBit(PCOL_CPU_USAGE);
		}
	}

	if (bNew)
	{
		CProcessStaticInfo pInfo;
		m_pLoader->Load(dwProcessID, pInfo);
		pData.ApplyStaticInfo(pInfo);
		dwChanged = PCOL_ALL;
	}
	pData.m_dwChanged |= dwChanged;
}

// Reads again the details of the processes that could not be opened, for example after the elevated mode was turned on
void CSystemSnapshot::ReloadStaticInfo()
{
	for (auto& pItem : m_mapProcesses)
	{
		CProcessData& pData = *pItem.second;
		if (pData.m_bHandleAccess || (pData.m_dwProcessID == 0))
		{
			continue;
		}

		CProcessStaticInfo pInfo;
		m_pLoader->Load(pData.m_dwProcessID, pInfo);
		if (pInfo.bHandleAccess)
		{
			pData.m_dwChanged |= pData.ApplyStaticInfo(pInfo);
		}
	}
}
