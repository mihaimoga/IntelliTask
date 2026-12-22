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

// This MFC Samples source code demonstrates using MFC Microsoft Office Fluent User Interface 
// (the "Fluent UI") and is provided only as referential material to supplement the 
// Microsoft Foundation Classes Reference and related electronic documentation 
// included with the MFC C++ library software.  
// License terms to copy, use or distribute the Fluent UI are available separately.  
// To learn more about our Fluent UI licensing program, please visit 
// http://msdn.microsoft.com/officeui.
//
// Copyright (C) Microsoft Corporation
// All rights reserved.

// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently,
// but are changed infrequently

#pragma once

#ifndef _SECURE_ATL
#define _SECURE_ATL 1
#endif

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN            // Exclude rarely-used stuff from Windows headers
#endif

#include "targetver.h"

#define _CRT_SECURE_NO_WARNINGS
#define _ATL_CSTRING_EXPLICIT_CONSTRUCTORS      // some CString constructors will be explicit

// turns off MFC's hiding of some common and often safely ignored warning messages
#define _AFX_ALL_WARNINGS

#include <afxwin.h>         // MFC core and standard components
#include <afxext.h>         // MFC extensions
#include <afxdisp.h>        // MFC Automation classes

// Here, minimal DB support is requested.  No view is chosen.

#ifndef _AFX_NO_OLE_SUPPORT
#include <afxdtctl.h>           // MFC support for Internet Explorer 4 Common Controls
#endif
#ifndef _AFX_NO_AFXCMN_SUPPORT
#include <afxcmn.h>             // MFC support for Windows Common Controls
#endif // _AFX_NO_AFXCMN_SUPPORT

#include <afxcontrolbars.h>     // MFC support for ribbons and control bars
#include <afxsock.h>            // MFC socket extensions

#include <afxdb.h>        // ODBC
#include <afxcview.h>

#ifdef _UNICODE
#if defined _M_IX86
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")
#elif defined _M_X64
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='amd64' publicKeyToken='6595b64144ccf1df' language='*'\"")
#else
#pragma comment(linker,"/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#endif

#include <tlhelp32.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")

#define ID_MFCLISTCTRL (WM_USER+0x1234)

#define PID_COLUMN_LENGTH 70
#define PROCESS_COLUMN_LENGTH 120
#define CPU_USAGE_COLUMN_LENGTH 70
#define MEM_USAGE_COLUMN_LENGTH 70
#define DESCRIPTION_COLUMN_SIZE 120
#define COMPANY_COLUMN_LENGTH 120
#define VERSION_COLUMN_LENGTH 120
#define PARENT_PID_COLUMN_LENGTH 80
#define PRIVATE_BYTES_COLUMN_LENGTH 90
#define THREADS_COLUMN_LENGTH 70
#define HANDLES_COLUMN_LENGTH 70
#define PRIORITY_COLUMN_LENGTH 100
#define USER_NAME_COLUMN_LENGTH 160
#define PLATFORM_COLUMN_LENGTH 70
#define PATH_COLUMN_LENGTH 300

#include <string>
#include <sstream>
#include <iomanip>
#include <atlsync.h>
#include <vector>
#include <memory>
#include <unordered_map>

#define INSTALLER_URL _T("https://www.moga.doctor/freeware/IntelliTaskSetup.msi")
#define APPLICATION_URL _T("https://www.moga.doctor/freeware/IntelliTask.xml")
#define USER_MANUAL_URL _T("https://www.moga.doctor/freeware/IntelliTask.html")
