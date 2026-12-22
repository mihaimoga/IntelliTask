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
#include "TextTools.h"

#include <shlwapi.h>
#pragma comment(lib,"shlwapi.lib")

BOOL matchesSearch(const CString& text, const CString& search)
{
	int nPos = 0;
	CString word = search.Tokenize(_T(" \t"), nPos);
	while (!word.IsEmpty())
	{
		if (::StrStrI(text, word) == nullptr)
		{
			return FALSE;
		}
		word = search.Tokenize(_T(" \t"), nPos);
	}
	return TRUE;
}

CString quoteCsvField(const CString& value)
{
	CString field{ value };
	field.Replace(_T("\""), _T("\"\""));
	if (!value.IsEmpty())
	{
		switch (value[0])
		{
			case _T('='):
			case _T('+'):
			case _T('-'):
			case _T('@'):
			case _T('\t'):
			case _T('\r'):
			{
				field.Insert(0, _T('\''));
				break;
			}
			default:
				break;
		}
	}
	return _T("\"") + field + _T("\"");
}

BOOL copyTextToClipboard(HWND hOwner, const CString& text)
{
	// another application may hold the clipboard for a moment
	BOOL bOpened = FALSE;
	for (int nAttempt = 0; !bOpened && nAttempt < 10; ++nAttempt)
	{
		bOpened = ::OpenClipboard(hOwner);
		if (!bOpened)
		{
			Sleep(20);
		}
	}
	if (!bOpened)
	{
		AfxMessageBox(_T("The clipboard is in use by another application."), MB_OK | MB_ICONERROR);
		return FALSE;
	}

	BOOL bCopied = FALSE;
	if (::EmptyClipboard())
	{
		const SIZE_T nBytes = (static_cast<SIZE_T>(text.GetLength()) + 1) * sizeof(wchar_t);
		HGLOBAL hMemory = ::GlobalAlloc(GMEM_MOVEABLE, nBytes);
		if (hMemory != nullptr)
		{
			void* pMemory = ::GlobalLock(hMemory);
			if (pMemory != nullptr)
			{
				memcpy(pMemory, static_cast<LPCWSTR>(text), nBytes);
				::GlobalUnlock(hMemory);
				if (::SetClipboardData(CF_UNICODETEXT, hMemory) != nullptr)
				{
					// the clipboard owns the memory now
					hMemory = nullptr;
					bCopied = TRUE;
				}
			}
			if (hMemory != nullptr)
			{
				::GlobalFree(hMemory);
			}
		}
	}
	::CloseClipboard();

	if (!bCopied)
	{
		AfxMessageBox(_T("Cannot copy the text to the clipboard."), MB_OK | MB_ICONERROR);
	}
	return bCopied;
}

static std::string toUtf8(const CString& text)
{
	std::string utf8;
	const int nLength = text.GetLength();
	if (nLength > 0)
	{
		const int nBytes = ::WideCharToMultiByte(CP_UTF8, 0, text, nLength, nullptr, 0, nullptr, nullptr);
		if (nBytes > 0)
		{
			utf8.resize(static_cast<size_t>(nBytes));
			::WideCharToMultiByte(CP_UTF8, 0, text, nLength, &utf8[0], nBytes, nullptr, nullptr);
		}
	}
	return utf8;
}

static void showSaveError(const CString& fileName, CFileException& error)
{
	TCHAR szCause[256] = { 0 };
	error.GetErrorMessage(szCause, _countof(szCause));
	CString message;
	message.Format(_T("Cannot save \"%s\".\n\n%s"), static_cast<LPCTSTR>(fileName), szCause);
	AfxMessageBox(message, MB_OK | MB_ICONERROR);
}

BOOL saveTextFile(const CString& fileName, const CString& text)
{
	CFile file;
	CFileException error;
	if (!file.Open(fileName, CFile::modeCreate | CFile::modeWrite | CFile::shareDenyWrite, &error))
	{
		showSaveError(fileName, error);
		return FALSE;
	}

	try
	{
		const BYTE byteOrderMark[] = { 0xEF, 0xBB, 0xBF };
		file.Write(byteOrderMark, sizeof(byteOrderMark));
		const std::string utf8 = toUtf8(text);
		if (!utf8.empty())
		{
			file.Write(utf8.data(), static_cast<UINT>(utf8.size()));
		}
		file.Close();
	}
	catch (CFileException* pError)
	{
		showSaveError(fileName, *pError);
		pError->Delete();
		return FALSE;
	}
	return TRUE;
}

CString readRegistryString(HKEY hKey, LPCTSTR name)
{
	CString value;
	// the last character is never given to the registry, so the text always ends with a null
	std::vector<TCHAR> buffer(MAX_PATH + 1);
	for (int nAttempt = 0; nAttempt < 4; ++nAttempt)
	{
		DWORD dwSize = static_cast<DWORD>((buffer.size() - 1) * sizeof(TCHAR));
		const LONG lResult = ::RegGetValue(hKey, nullptr, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buffer.data(), &dwSize);
		if (lResult == ERROR_MORE_DATA)
		{
			buffer.assign(dwSize / sizeof(TCHAR) + 2, TCHAR{});
			continue;
		}
		if (lResult == ERROR_SUCCESS)
		{
			value = buffer.data();
			value.Trim();
		}
		break;
	}
	return value;
}
