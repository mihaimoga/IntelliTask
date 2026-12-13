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

// IntelliTask.cpp : Defines the class behaviors for the application.
//

#include "stdafx.h"
#include "IntelliTask.h"
#include "MainFrame.h"

#include "VersionInfo.h"
#include "HLinkCtrl.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
    constexpr LPCTSTR ELEVATED_MODE_KEY = _T("ElevatedMode");
    constexpr LPCTSTR ELEVATED_SWITCH = _T("elevated");
    constexpr int ELEVATED_RESTART_RETRIES = 100;
    constexpr DWORD ELEVATED_RESTART_DELAY = 100;

    // The restart that turns the elevated mode on passes /elevated to the new instance
    class CIntelliTaskCommandLineInfo : public CCommandLineInfo
    {
    public:
        virtual void ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast)
        {
            if (bFlag && (_tcsicmp(pszParam, ELEVATED_SWITCH) == 0))
            {
                m_bElevated = true;
            }
            CCommandLineInfo::ParseParam(pszParam, bFlag, bLast);
        }

        bool m_bElevated{ false };
    };
}

/**
 * @brief Message map for the CIntelliTaskApp class
 */
BEGIN_MESSAGE_MAP(CIntelliTaskApp, CWinAppEx)
	ON_COMMAND(ID_APP_ABOUT, &CIntelliTaskApp::OnAppAbout)
END_MESSAGE_MAP()

/**
 * @brief Constructor for the CIntelliTaskApp class
 * 
 * Initializes the application with HTML help support, Restart Manager support,
 * and sets up the application ID for proper Windows integration.
 */
CIntelliTaskApp::CIntelliTaskApp() : m_pInstanceChecker(_T("IntelliTask"))
{
	// Enable HTML Help support for context-sensitive help
	EnableHtmlHelp();

	// === RESTART MANAGER SUPPORT ===
	// Support Restart Manager to allow Windows to close and restart the app
	// during system updates without losing user data
	m_dwRestartManagerSupportFlags = AFX_RESTART_MANAGER_SUPPORT_RESTART;

#ifdef _MANAGED
	// === COMMON LANGUAGE RUNTIME (CLR) SUPPORT ===
	// If the application is built using Common Language Runtime support (/clr):
	//     1) This additional setting is needed for Restart Manager support to work properly.
	//     2) In your project, you must add a reference to System.Windows.Forms in order to build.
	System::Windows::Forms::Application::SetUnhandledExceptionMode(System::Windows::Forms::UnhandledExceptionMode::ThrowException);
#endif

	// === APPLICATION ID SETUP ===
	// TODO: replace application ID string below with unique ID string; recommended
	// format for string is CompanyName.ProductName.SubProduct.VersionInformation
	// This ID is used by Windows for application identification and settings storage
	SetAppID(_T("IntelliTask.AppID.NoVersion"));

	// TODO: add construction code here,
	// Place all significant initialization in InitInstance
}

/**
 * @brief The one and only CIntelliTaskApp object
 * 
 * This is the global application object that manages the entire application lifecycle.
 * There should be exactly one instance of this object per application.
 */
CIntelliTaskApp theApp;

/**
 * @brief Initialize the application instance
 * 
 * This method performs all initialization tasks including:
 * - Common controls initialization
 * - Socket and OLE initialization
 * - Single instance checking
 * - Registry settings
 * - Main frame window creation
 * 
 * @return TRUE if initialization succeeds, FALSE otherwise
 */
BOOL CIntelliTaskApp::InitInstance()
{
	// === COMMON CONTROLS INITIALIZATION ===
	// InitCommonControlsEx() is required on Windows XP if an application
	// manifest specifies use of ComCtl32.dll version 6 or later to enable
	// visual styles. Otherwise, any window creation will fail.
	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	// Set this to include all the common control classes you want to use
	// in your application.
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	CWinAppEx::InitInstance();

	// === SOCKET INITIALIZATION ===
	// Initialize Windows Sockets for network communication
	if (!AfxSocketInit())
	{
		AfxMessageBox(IDP_SOCKETS_INIT_FAILED);
		return FALSE;
	}

	// === OLE INITIALIZATION ===
	// Initialize OLE libraries for COM support
	if (!AfxOleInit())
	{
		AfxMessageBox(IDP_OLE_INIT_FAILED);
		return FALSE;
	}

	AfxEnableControlContainer();

	// Disable taskbar interaction for this application
	EnableTaskbarInteraction(FALSE);

	// === RICH EDIT CONTROL INITIALIZATION ===
	// AfxInitRichEdit2() is required to use RichEdit control	
	AfxInitRichEdit2();

	// === SINGLE INSTANCE CHECK ===
	// Check for the previous instance as soon as possible
	CIntelliTaskCommandLineInfo cmdInfo;
	ParseCommandLine(cmdInfo);

	// The restart for the elevated mode starts this instance while the previous one is still closing
	if (cmdInfo.m_bElevated)
	{
		for (int nRetry = 0; (nRetry < ELEVATED_RESTART_RETRIES) && m_pInstanceChecker.PreviousInstanceRunning(); ++nRetry)
		{
			Sleep(ELEVATED_RESTART_DELAY);
		}
	}

	if (m_pInstanceChecker.PreviousInstanceRunning())
	{
		// Notify user and activate the existing instance
		AfxMessageBox(_T("Previous version detected, will now restore it..."), MB_OK | MB_ICONINFORMATION);
		m_pInstanceChecker.ActivatePreviousInstance(cmdInfo.m_strFileName);
		return FALSE;
	}

	// === REGISTRY SETTINGS ===
	// Standard initialization
	// If you are not using these features and wish to reduce the size
	// of your final executable, you should remove from the following
	// the specific initialization routines you do not need
	// Change the registry key under which our settings are stored
	// TODO: You should modify this string to be something appropriate
	// such as the name of your company or organization
	SetRegistryKey(_T("Mihai Moga"));

	// === UI MANAGERS INITIALIZATION ===
	InitContextMenuManager();
	InitKeyboardManager();

	// Initialize tooltip manager with visual theme
	InitTooltipManager();
	CMFCToolTipInfo ttParams;
	ttParams.m_bVislManagerTheme = TRUE;
	theApp.GetTooltipManager()->SetTooltipParams(AFX_TOOLTIP_TYPE_ALL,
		RUNTIME_CLASS(CMFCToolTipCtrl), &ttParams);

	// === ELEVATED MODE ===
	// Optional, and only possible for an elevated token. The restart switch asks for it too
	if (cmdInfo.m_bElevated || (GetInt(ELEVATED_MODE_KEY, 0) != 0))
	{
		EnableDebugPrivilege(true);
	}

	// === MAIN WINDOW CREATION ===
	// To create the main window, this code creates a new frame window
	// object and then sets it as the application's main window object
	CMainFrame* pFrame = new CMainFrame;
	if (!pFrame)
		return FALSE;
	m_pMainWnd = pFrame;

	// Create and load the frame with its resources
	pFrame->LoadFrame(IDR_MAINFRAME, WS_OVERLAPPEDWINDOW | FWS_ADDTOTITLE, nullptr, nullptr);

	// === DISPLAY MAIN WINDOW ===
	// The one and only window has been initialized, so show and update it
	pFrame->ShowWindow(SW_SHOW);
	pFrame->UpdateWindow();
	// pFrame->MoveWindow(CRect(0, 0, 1214, 907));
	// pFrame->CenterWindow();

	// === TRACK FIRST INSTANCE ===
	// If this is the first instance of our App then track it so any other instances can find us
	m_pInstanceChecker.TrackFirstInstanceRunning(m_pMainWnd->GetSafeHwnd());

	return TRUE;
}

/**
 * @brief Clean up and exit the application instance
 * 
 * Performs cleanup tasks including terminating OLE libraries.
 * 
 * @return The exit code returned by CWinAppEx::ExitInstance()
 */
int CIntelliTaskApp::ExitInstance()
{
	// TODO: handle additional resources you may have added
	// Terminate OLE libraries before exit
	AfxOleTerm(FALSE);

	// Call base class cleanup and return exit code
	return CWinAppEx::ExitInstance();
}

/**
 * @brief Check whether the process runs with an elevated token
 * 
 * @return true for a full administrator token, false for a standard or filtered token
 */
bool CIntelliTaskApp::IsElevated()
{
	CHandle hToken;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken.m_h))
	{
		return false;
	}

	TOKEN_ELEVATION tokenElevation{};
	DWORD dwSize = 0;
	return GetTokenInformation(hToken, TokenElevation, &tokenElevation, sizeof(tokenElevation), &dwSize) && (tokenElevation.TokenIsElevated != 0);
}

/**
 * @brief Enable or disable the elevated mode
 * 
 * The elevated mode is the debug privilege, the only privilege needed to open the processes of
 * other accounts. The choice is stored and applied again at the next start.
 * 
 * @param bEnable true to enable the elevated mode, false to disable it
 * @return false if the privilege could not be enabled, which is the case for a token that is not elevated
 */
bool CIntelliTaskApp::SetElevatedMode(bool bEnable)
{
	if (!EnableDebugPrivilege(bEnable))
	{
		return false;
	}

	WriteInt(ELEVATED_MODE_KEY, bEnable ? 1 : 0);
	return true;
}

/**
 * @brief Start an elevated instance of the application
 * 
 * Windows asks the user to approve it. The new instance waits for this one to close,
 * so the caller closes the main window when the function succeeds.
 * 
 * @return ERROR_SUCCESS if the instance was started, ERROR_CANCELLED if the user refused the
 *         elevation, otherwise the Windows error code
 */
DWORD CIntelliTaskApp::RestartElevated()
{
	CString strPath;
	DWORD dwLength = 0;
	DWORD dwError = ERROR_SUCCESS;
	for (DWORD dwSize = MAX_PATH; ; dwSize *= 2)
	{
		dwLength = GetModuleFileName(nullptr, strPath.GetBuffer(static_cast<int>(dwSize)), dwSize);
		dwError = GetLastError();
		strPath.ReleaseBuffer(static_cast<int>(dwLength));
		if (dwLength < dwSize)
		{
			break;
		}
	}
	if (dwLength == 0)
	{
		return dwError;
	}

	SHELLEXECUTEINFO sei{};
	sei.cbSize = sizeof(sei);
	sei.hwnd = (m_pMainWnd != nullptr) ? m_pMainWnd->GetSafeHwnd() : nullptr;
	sei.lpVerb = _T("runas");
	sei.lpFile = strPath;
	sei.lpParameters = _T("/elevated");
	sei.nShow = SW_SHOWNORMAL;
	if (!ShellExecuteEx(&sei))
	{
		return GetLastError();
	}

	WriteInt(ELEVATED_MODE_KEY, 1);
	return ERROR_SUCCESS;
}

/**
 * @brief Enable or disable the debug privilege of the process
 * 
 * Windows removes the privilege from a standard or filtered token, so it can not be enabled there.
 * 
 * @param bEnable true to enable the privilege, false to disable it
 * @return true if the privilege is in the requested state
 */
bool CIntelliTaskApp::EnableDebugPrivilege(bool bEnable)
{
	CHandle hToken;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken.m_h))
	{
		return false;
	}

	TOKEN_PRIVILEGES tokenPrivileges{};
	tokenPrivileges.PrivilegeCount = 1;
	tokenPrivileges.Privileges[0].Attributes = bEnable ? SE_PRIVILEGE_ENABLED : 0UL;
	if (!LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &tokenPrivileges.Privileges[0].Luid))
	{
		return false;
	}

	if (!AdjustTokenPrivileges(hToken, FALSE, &tokenPrivileges, 0, nullptr, nullptr))
	{
		return false;
	}

	// The call also succeeds when the token does not hold the privilege, and then it reports ERROR_NOT_ALL_ASSIGNED
	m_bElevatedMode = bEnable && (GetLastError() == ERROR_SUCCESS);
	return !bEnable || m_bElevatedMode;
}

/**
 * @brief About dialog class for displaying application information
 * 
 * Displays version information, copyright notice, GPL license text,
 * and hyperlinks to the website, email, and contributors page.
 */
class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

	// Dialog Data
	enum { IDD = IDD_ABOUTBOX };

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

// Implementation
public:
	virtual BOOL OnInitDialog();
	afx_msg void OnDestroy();

protected:
	CStatic m_ctrlVersion;
	CEdit m_ctrlWarning;
	CVersionInfo m_pVersionInfo;
	CHLinkCtrl m_ctrlWebsite;
	CHLinkCtrl m_ctrlEmail;
	CHLinkCtrl m_ctrlContributors;

	DECLARE_MESSAGE_MAP()
};

/**
 * @brief Constructor for the About dialog
 */
CAboutDlg::CAboutDlg() : CDialogEx(CAboutDlg::IDD)
{
}

/**
 * @brief Exchange data between dialog controls and member variables
 * @param pDX Pointer to the CDataExchange object
 */
void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_VERSION, m_ctrlVersion);
	DDX_Control(pDX, IDC_WARNING, m_ctrlWarning);
	DDX_Control(pDX, IDC_WEBSITE, m_ctrlWebsite);
	DDX_Control(pDX, IDC_EMAIL, m_ctrlEmail);
	DDX_Control(pDX, IDC_CONTRIBUTORS, m_ctrlContributors);
}

/**
 * @brief Message map for the CAboutDlg class
 */
BEGIN_MESSAGE_MAP(CAboutDlg, CDialog)
	ON_WM_DESTROY()
END_MESSAGE_MAP()

/**
 * @brief Get the full path of the current module (executable)
 * 
 * Retrieves the fully qualified path to the executable file.
 * Dynamically increases buffer size if needed.
 * 
 * @param pdwLastError Optional pointer to receive the last error code
 * @return The full path to the module, or empty string on failure
 */
CString GetModuleFileName(_Inout_opt_ DWORD* pdwLastError = nullptr)
{
	CString strModuleFileName;
	DWORD dwSize{ _MAX_PATH };

	// Loop until we have a buffer large enough to hold the full path
	while (true)
	{
		// Allocate buffer and attempt to get the module file name
		TCHAR* pszModuleFileName{ strModuleFileName.GetBuffer(dwSize) };
		const DWORD dwResult{ ::GetModuleFileName(nullptr, pszModuleFileName, dwSize) };

		if (dwResult == 0)
		{
			// Failed to get module file name
			if (pdwLastError != nullptr)
				*pdwLastError = GetLastError();
			strModuleFileName.ReleaseBuffer(0);
			return CString{};
		}
		else if (dwResult < dwSize)
		{
			// Success - buffer was large enough
			if (pdwLastError != nullptr)
				*pdwLastError = ERROR_SUCCESS;
			strModuleFileName.ReleaseBuffer(dwResult);
			return strModuleFileName;
		}
		else if (dwResult == dwSize)
		{
			// Buffer too small - double the size and try again
			strModuleFileName.ReleaseBuffer(0);
			dwSize *= 2;
		}
	}
}

/**
 * @brief Initialize the About dialog
 * 
 * Loads version information from the module, formats the version string,
 * sets up the license text, and configures hyperlinks.
 * 
 * @return TRUE unless focus is set to a control
 */
BOOL CAboutDlg::OnInitDialog()
{
	CDialog::OnInitDialog();

	// === GET MODULE PATH ===
	// Retrieve the full path to the executable
	CString strFullPath{ GetModuleFileName() };
	if (strFullPath.IsEmpty())
#pragma warning(suppress: 26487)
		return FALSE;

	// === LOAD VERSION INFORMATION ===
	// Extract version info from the executable
	if (m_pVersionInfo.Load(strFullPath.GetString()))
	{
		// Get product name and version
		CString strName = m_pVersionInfo.GetProductName().c_str();
		CString strVersion = m_pVersionInfo.GetProductVersionAsString().c_str();

		// Format version string (remove spaces, replace commas with dots)
		strVersion.Replace(_T(" "), _T(""));
		strVersion.Replace(_T(","), _T("."));

		// Truncate to major.minor version only
		const int nFirst = strVersion.Find(_T('.'));
		const int nSecond = strVersion.Find(_T('.'), nFirst + 1);
		strVersion.Truncate(nSecond);
		if (nSecond == (nFirst + 2))
			strVersion.Insert(nFirst + 1, _T("0"));

		// Add 32-bit or 64-bit indicator
#if _WIN32 || _WIN64
#if _WIN64
		m_ctrlVersion.SetWindowText(strName + _T(" version ") + strVersion + _T(" (64-bit)"));
#else
		m_ctrlVersion.SetWindowText(strName + _T(" version ") + strVersion + _T(" (32-bit)"));
#endif
#endif
	}

	// === SET LICENSE TEXT ===
	// Display GPL v3 license notice
	m_ctrlWarning.SetWindowText(_T("This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with this program. If not, see <https://www.gnu.org/licenses/>."));

	// === CONFIGURE HYPERLINKS ===
	// Set up website, email, and contributors links
	m_ctrlWebsite.SetHyperLink(_T("https://www.moga.doctor/"));
	m_ctrlEmail.SetHyperLink(_T("mailto:stefan-mihai@moga.doctor"));
	m_ctrlContributors.SetHyperLink(_T("https://github.com/mihaimoga/IntelliTask/graphs/contributors"));

	return TRUE;  // return TRUE unless you set the focus to a control
	// EXCEPTION: OCX Property Pages should return FALSE
}

/**
 * @brief Handle dialog destruction
 */
void CAboutDlg::OnDestroy()
{
	CDialog::OnDestroy();
}

/**
 * @brief Display the About dialog
 * 
 * Command handler that creates and shows the application's About dialog.
 */
void CIntelliTaskApp::OnAppAbout()
{
	// Create and display the About dialog modally
	CAboutDlg aboutDlg;
	aboutDlg.DoModal();
}

/**
 * @brief Perform tasks before loading state from registry
 * 
 * Loads the edit menu name from resources and adds it to the context menu manager.
 */
void CIntelliTaskApp::PreLoadState()
{
	bool bNameValid;
	CString strName;

	// Load the edit menu string resource
	bNameValid = strName.LoadString(IDS_EDIT_MENU);
	ASSERT(bNameValid);

	// Register the edit menu with the context menu manager
	// This allows the menu to be used in popup contexts throughout the application
	GetContextMenuManager()->AddMenu(strName, IDR_POPUP_EDIT);
}

/**
 * @brief Load custom application state from registry
 * 
 * Override this method to load custom settings when the application starts.
 */
void CIntelliTaskApp::LoadCustomState()
{
	// TODO: Override this method to load custom application state
	// This is called after the standard state is loaded from the registry
	// Use this to restore application-specific settings, window positions, etc.
}

/**
 * @brief Save custom application state to registry
 * 
 * Override this method to save custom settings when the application exits.
 */
void CIntelliTaskApp::SaveCustomState()
{
	// TODO: Override this method to save custom application state
	// This is called before the standard state is saved to the registry
	// Use this to persist application-specific settings, window positions, etc.
}

// CIntelliTaskApp message handlers
