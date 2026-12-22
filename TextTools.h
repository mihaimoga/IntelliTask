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

// Helpers shared by the Installed Programs and Device Manager dialogs.

// Returns TRUE when every word of the search text occurs in the text, ignoring case. An empty search matches everything.
BOOL matchesSearch(const CString& text, const CString& search);

// Quotes a value for a CSV file. A value that a spreadsheet could run as a formula gets a leading apostrophe.
CString quoteCsvField(const CString& value);

// Puts Unicode text on the clipboard. Shows an error message and returns FALSE on failure.
BOOL copyTextToClipboard(HWND hOwner, const CString& text);

// Saves text as a UTF-8 file with a byte order mark. Shows an error message and returns FALSE on failure.
BOOL saveTextFile(const CString& fileName, const CString& text);

// Reads a text value of a registry key, without the blanks around it. Environment variables in the value are expanded.
// Returns an empty string when the value is missing or is not a text.
CString readRegistryString(HKEY hKey, LPCTSTR name);
