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
#include "PerformancePanel.h"

#include <algorithm>
#include <cmath>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// A ribbon label with the width of its widest text, so a new value only repaints the label
// and the ribbon never has to be laid out again
class CPerformanceLabel : public CMFCRibbonLabel
{
	DECLARE_DYNCREATE(CPerformanceLabel)

public:
	CPerformanceLabel(const CString& strText, const CString& strWidestText)
		: CMFCRibbonLabel(strText)
		, m_strWidestText(strWidestText)
	{
	}

	void UpdateText(const CString& strText)
	{
		if (strText != m_strText)
		{
			SetText(strText);
			Redraw();
		}
	}

protected:
	CPerformanceLabel() {}

	virtual CSize GetIntermediateSize(CDC* pDC)
	{
		CSize size = CMFCRibbonLabel::GetIntermediateSize(pDC);
		size.cx = std::max<LONG>(size.cx, pDC->GetTextExtent(m_strWidestText).cx + 2 * m_szMargin.cx);
		return size;
	}

	// The ribbon copies the elements of a panel that is collapsed because the window is narrow
	virtual void CopyFrom(const CMFCRibbonBaseElement& src)
	{
		CMFCRibbonLabel::CopyFrom(src);
		m_strWidestText = static_cast<const CPerformanceLabel&>(src).m_strWidestText;
	}

	CString m_strWidestText;
};

IMPLEMENT_DYNCREATE(CPerformanceLabel, CMFCRibbonLabel)

namespace
{
	constexpr DOUBLE BYTES_PER_GB = 1024.0 * 1024.0 * 1024.0;

	// Gives "16" for 16 GB and "15.84" when a part of the memory is reserved by the hardware
	CString FormatTotalGB(DOUBLE nGigaBytes)
	{
		CString strValue;
		strValue.Format(_T("%.2f"), nGigaBytes);
		strValue.TrimRight(_T('0'));
		strValue.TrimRight(_T('.'));
		return strValue;
	}

	bool GetMemoryText(CString& strText, CString& strWidestText)
	{
		MEMORYSTATUSEX pStatus = {};
		pStatus.dwLength = sizeof(pStatus);
		if (!::GlobalMemoryStatusEx(&pStatus))
		{
			return false;
		}

		const DOUBLE nTotal = static_cast<DOUBLE>(pStatus.ullTotalPhys) / BYTES_PER_GB;
		const DOUBLE nUsed = static_cast<DOUBLE>(pStatus.ullTotalPhys - pStatus.ullAvailPhys) / BYTES_PER_GB;
		const CString strTotal = FormatTotalGB(nTotal);
		strText.Format(_T("RAM: %.2f / %s GB"), nUsed, strTotal.GetString());
		strWidestText.Format(_T("RAM: %.2f / %s GB"), nTotal, strTotal.GetString());
		return true;
	}
}

CPerformancePanel::CPerformancePanel()
	: m_pCpuLabel(nullptr)
	, m_pMemoryLabel(nullptr)
{
}

void CPerformancePanel::Create(CMFCRibbonCategory& pCategory)
{
	CMFCRibbonPanel* pPanel = pCategory.AddPanel(_T("Performance"));
	ASSERT_VALID(pPanel);
	pPanel->SetCenterColumnVert(TRUE);

	CString strMemory = _T("RAM: --");
	CString strWidestMemory = strMemory;
	GetMemoryText(strMemory, strWidestMemory);

	// The usage is measured between two samples, so "--" is shown until the first refresh
	m_pCpuLabel = new CPerformanceLabel(_T("CPU: --"), _T("CPU: 100%"));
	m_pMemoryLabel = new CPerformanceLabel(strMemory, strWidestMemory);
	pPanel->Add(m_pCpuLabel);
	pPanel->Add(m_pMemoryLabel);

	Update();
}

void CPerformancePanel::Update()
{
	if ((m_pCpuLabel == nullptr) || (m_pMemoryLabel == nullptr))
	{
		return;
	}

	FILETIME ftIdle = {};
	FILETIME ftKernel = {};
	FILETIME ftUser = {};
	if (::GetSystemTimes(&ftIdle, &ftKernel, &ftUser))
	{
		const auto ToQuad = [](const FILETIME& ft)
		{
			return (static_cast<ULONGLONG>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
		};

		// The kernel time already includes the idle time
		const ULONGLONG nTotalTime = ToQuad(ftKernel) + ToQuad(ftUser);
		const ULONGLONG nBusyTime = nTotalTime - ToQuad(ftIdle);

		// The first sample only sets the baseline, so there is nothing to show yet
		const bool bFirstSample = !m_pCpuUsage.IsPrimed();
		const DOUBLE nUsage = m_pCpuUsage.Sample(nBusyTime, nTotalTime);
		if (!bFirstSample)
		{
			CString strCpu;
			strCpu.Format(_T("CPU: %ld%%"), std::lround(nUsage));
			m_pCpuLabel->UpdateText(strCpu);
		}
	}

	CString strMemory;
	CString strWidestMemory;
	if (GetMemoryText(strMemory, strWidestMemory))
	{
		m_pMemoryLabel->UpdateText(strMemory);
	}
}
