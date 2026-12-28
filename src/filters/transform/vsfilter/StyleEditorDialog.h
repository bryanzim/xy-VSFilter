/*
 *	Copyright (C) 2003-2006 Gabest
 *	http://www.gabest.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with GNU Make; see the file COPYING.  If not, write to
 *  the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
 *  http://www.gnu.org/copyleft/gpl.html
 *
 */

#pragma once
#include <array>
#include "resource.h"
#include "afxwin.h"
#include "afxcmn.h"
#include "..\..\..\subtitles\STS.h"

// CColorStatic dialog

class CColorStatic : public CStatic
{
    DECLARE_DYNAMIC(CColorStatic)

    COLORREF* m_pColor;

public:
    explicit CColorStatic(CWnd* pParent = nullptr) : m_pColor(nullptr) {}
    virtual ~CColorStatic() {}

    void SetColorPtr(COLORREF* const pColor) { m_pColor = pColor; }

    DECLARE_MESSAGE_MAP()

protected:
    void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct) override
    {
        CRect r;
        GetClientRect(r);
        CDC::FromHandle(lpDrawItemStruct->hDC)->FillSolidRect(r, m_pColor ? *m_pColor : ::GetSysColor(COLOR_BTNFACE));
    }
};

// CStyleEditorPPage Property Page

class CStyleEditorPPage : public CPropertyPage
{
    DECLARE_DYNAMIC(CStyleEditorPPage)

    CString m_title;

    void UpdateControlData(const bool fSave);
    void AskColor(const int i);

public:
    explicit CStyleEditorPPage();
    CStyleEditorPPage(const CString title, const STSStyle* const pstss);
    virtual ~CStyleEditorPPage();

    void init(const CString title, const STSStyle* const pstss);

    // Dialog Data
    enum
    {
        IDD = IDD_STYLE_PAGE
    };

    STSStyle m_stss;

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnSetActive() override;
    void OnOK() override;

    DECLARE_MESSAGE_MAP()

public:
    CButton m_font;
    int m_iCharset;
    CComboBox m_charset;
    int m_spacing;
    CSpinButtonCtrl m_spacingspin;
    int m_angle;
    CSpinButtonCtrl m_anglespin;
    int m_scalex;
    CSpinButtonCtrl m_scalexspin;
    int m_scaley;
    CSpinButtonCtrl m_scaleyspin;
    int m_borderstyle;
    CString m_borderwidth_str;
    double m_borderwidth;
    CString m_shadowdepth_str;
    double m_shadowdepth;
    int m_screenalignment;
    CRect m_margin;
    CSpinButtonCtrl m_marginleftspin;
    CSpinButtonCtrl m_marginrightspin;
    CSpinButtonCtrl m_margintopspin;
    CSpinButtonCtrl m_marginbottomspin;
    std::array<CColorStatic, 4U> m_color;
    std::array<int, 4U> m_alpha{};
    std::array<CSliderCtrl, 4U> m_alphasliders{};
    BOOL m_linkalphasliders;

    afx_msg void OnBnClickedButton1();
    afx_msg void OnStnClickedColorpri();
    afx_msg void OnStnClickedColorsec();
    afx_msg void OnStnClickedColoroutl();
    afx_msg void OnStnClickedColorshad();
    afx_msg void OnBnClickedCheck1();
    afx_msg void OnHScroll(const UINT nSBCode, const UINT nPos, CScrollBar* pScrollBar);
};

// CStyleEditorDialog : CPropertySheet
