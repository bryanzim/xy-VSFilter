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
#include <atlcoll.h>
#include <vector>
#include <wxutil.h>
#include "TextFile.h"
#include "GFN.h"

using tmode = enum {
    TIME,
    FRAME
}; // the meaning of STSEntry::start/end

// Coordinate System 2: target scale applied

using IntCoor2 = int;
using FloatCoor2 = float;
using DoubleCoor2 = double;
using POINTCoor2 = POINT;
using CPointCoor2 = CPoint;
using SIZECoor2 = SIZE;
using CSizeCoor2 = CSize;
using RECTCoor2 = RECT;
using CRectCoor2 = CRect;
using FwRectCoor2 = FwRect;

struct STSStyleBase
{
    int charSet;
    CString fontName;
    double fontSize; // height
    int fontWeight;
    bool fItalic;
    bool fUnderline;
    bool fStrikeOut;

    [[nodiscard]] bool operator==(const STSStyleBase& s) const;
};

LOGFONTA& operator<<=(LOGFONTA& lfa, const STSStyleBase& s);
LOGFONTW& operator<<=(LOGFONTW& lfw, const STSStyleBase& s);

struct STSStyle : public STSStyleBase
{
public:
    FwRect marginRect; // measured from the sides
    int scrAlignment;  // 1 - 9: as on the numpad, 0: default
    int borderStyle;   // 0: outline, 1: opaque box
    double outlineWidthX, outlineWidthY;
    double shadowDepthX, shadowDepthY;
    std::array<COLORREF, 4U> colors{}; // usually: {primary, secondary, outline/background, shadow}
    std::array<BYTE, 4U> alpha{};

    double fontScaleX, fontScaleY; // percent
    double fontSpacing;            // +/- pixels

    double fBlur;
    double fGaussianBlur;
    double fontAngleZ, fontAngleX, fontAngleY;
    double fontShiftX, fontShiftY;
    int relativeTo; // 0: window, 1: video, 2: undefined (~window)
                    // Edit: NOT supported now

    explicit STSStyle();

    void SetDefault();

    [[nodiscard]] bool operator==(const STSStyle& s) const;
    [[nodiscard]] bool operator!=(const STSStyle& s) const
    {
        return !(*this == s);
    }
    [[nodiscard]] bool IsFontStyleEqual(const STSStyle& s) const;

    void operator=(const LOGFONT& lf);

    friend CString& operator<<=(CString& style, const STSStyle& s);
    friend STSStyle& operator<<=(STSStyle& s, const CString& style);
};

using FwSTSStyle = ::boost::flyweights::flyweight<STSStyle, ::boost::flyweights::no_locking>;

// for FwSTSStyle
[[nodiscard]] static inline std::size_t hash_value(const STSStyleBase& s)
{
    std::size_t hash{ CStringElementTraits<CString>::Hash(s.fontName) };
    hash = (hash << 5) + (hash) + s.charSet;
    hash = (hash << 5) + (hash) + hash_value(s.fontSize);
    hash = (hash << 5) + (hash) + s.fontWeight;
    hash = (hash << 5) + (hash) + s.fItalic; // Todo: fix me
    hash = (hash << 5) + (hash) + s.fUnderline;
    hash = (hash << 5) + (hash) + s.fStrikeOut;
    return hash;
}

[[nodiscard]] static inline std::size_t hash_value(const STSStyle& s)
{
    // Todo: fix me
    std::size_t hash{ hash_value(static_cast<const STSStyleBase&>(s)) };
    hash = (hash << 5) + (hash) + s.colors[0U];
    hash = (hash << 5) + (hash) + s.colors[2U];
    hash = (hash << 5) + (hash) + hash_value(s.fontScaleX);
    hash = (hash << 5) + (hash) + hash_value(s.fontScaleY);
    hash = (hash << 5) + (hash) + hash_value(s.fontAngleX);
    hash = (hash << 5) + (hash) + hash_value(s.fontAngleY);
    hash = (hash << 5) + (hash) + hash_value(s.fontAngleZ);
    hash = (hash << 5) + (hash) + hash_value(s.fontShiftX);
    hash = (hash << 5) + (hash) + hash_value(s.fontShiftY);

    return hash;
}

class CSTSStyleMap : public CAtlMap<CString, STSStyle*, CStringElementTraits<CString>>
{
public:
    explicit CSTSStyleMap() {}
    virtual ~CSTSStyleMap() { Free(); }
    void Free();
};

struct STSEntry
{
    CStringW str;
    bool fUnicode;
    CString style, actor, effect;
    CRect marginRect;
    int layer;
    REFERENCE_TIME start, end;
    int readorder;
    int samiClass{ -1 }; // Unclassified paragraphs are shared across languages.

    [[nodiscard]] bool AppliesToStream(const int stream) const
    {
        return (samiClass < 0) || (samiClass == stream);
    }
};

class STSSegment
{
public:
    REFERENCE_TIME start, end;
    bool animated; // if this segment has animate effect
    CAtlArray<int> subs;

    explicit STSSegment() { animated = false; }
    STSSegment(const REFERENCE_TIME s, const REFERENCE_TIME e)
    {
        start = s;
        end = e;
        animated = false;
    }
    STSSegment(const STSSegment& stss) { *this = stss; }
    void operator=(const STSSegment& stss)
    {
        start = stss.start;
        end = stss.end;
        animated = stss.animated;
        subs.Copy(stss.subs);
    }
};

class CSimpleTextSubtitle
{
    friend class CSubtitleEditorDlg;

protected:
    CAtlArray<STSEntry> m_entries;
    CAtlArray<STSSegment> m_segments;
    std::vector<CStringW> m_samiClasses;
    int m_samiStream{ 0 };
    virtual void OnChanged() {}

public:
    bool m_simple;
    CString m_name;
    LCID m_lcid;
    exttype m_subtitleType;
    tmode m_mode;
    CTextFile::enc m_encoding;
    CString m_path;

    CSize m_dstScreenSize;
    int m_defaultWrapStyle;
    int m_collisions;
    bool m_fScaledBAS;
    CSize m_layout_size;

    CSTSStyleMap m_styles;

    bool m_fForcedDefaultStyle;
    STSStyle m_defaultStyle;

    enum EPARCompensationType
    {
        EPCTDisabled = 0,
        EPCTDownscale = 1,
        EPCTUpscale = 2,
        EPCTAccurateSize = 3
    };

    EPARCompensationType m_ePARCompensationType;
    double m_dPARCompensation;

    enum YCbCrMatrix
    {
        YCbCrMatrix_BT601,
        YCbCrMatrix_BT709,
        YCbCrMatrix_BT2020,
        YCbCrMatrix_AUTO
    };
    enum YCbCrRange
    {
        YCbCrRange_PC,
        YCbCrRange_TV,
        YCbCrRange_AUTO
    };
    YCbCrMatrix m_eYCbCrMatrix;
    YCbCrRange m_eYCbCrRange;

public:
    explicit CSimpleTextSubtitle();
    virtual ~CSimpleTextSubtitle();

    virtual void Copy(CSimpleTextSubtitle& sts);
    virtual void Empty();

    [[nodiscard]] bool IsEmpty();

    void Sort(const bool fRestoreReadorder = false);
    void RemoveAllEntries();
    void CreateSegments();

    [[nodiscard]] bool Open(CString fn, const int CharSet, CString name = _T(""));
    [[nodiscard]] bool Open(CTextFile* const f, const int CharSet, const CString name);
    [[nodiscard]] bool Open(BYTE* data, const int len, const int CharSet, const CString name);
    [[nodiscard]] bool SaveAs(CString fn, exttype et, const double fps = -1, CTextFile::enc = CTextFile::DEFAULT_ENCODING);

    void Add(CStringW str, const bool fUnicode, const REFERENCE_TIME start, const REFERENCE_TIME end, CString style = CString(_T("Default")),
             const CString& actor = CString(_T("")),
             const CString& effect = CString(_T("")),
             const CRect& marginRect = CRect(0, 0, 0, 0), const int layer = 0, const int readorder = -1);
    // void Add(CStringW str, bool fUnicode, REFERENCE_TIME start, REFERENCE_TIME end, const CString& style, const CString& actor, const CString& effect, const CRect& marginRect, int layer, int readorder);
    // void Add(CStringW str, bool fUnicode, REFERENCE_TIME start, REFERENCE_TIME end);

    // add an STSEntry obj to the array
    // NO addition segments added
    // remember to call sort when all STSEntrys are ready
    void AddSTSEntryOnly(CStringW str, const bool fUnicode, const REFERENCE_TIME start, const REFERENCE_TIME end, CString style = _T("Default"), const CString& actor = _T(""), const CString& effect = _T(""), const CRect& marginRect = CRect(0, 0, 0, 0), const int layer = 0, const int readorder = -1);

    [[nodiscard]] STSStyle* CreateDefaultStyle(const int CharSet);
    void ChangeUnknownStylesToDefault();
    void AddStyle(CString name, STSStyle* const style); // style will be stored and freed in Empty() later

    [[nodiscard]] bool SetDefaultStyle(STSStyle& s);
    [[nodiscard]] bool GetDefaultStyle(STSStyle& s);

    void SetForceDefaultStyle(const bool value);

    void ConvertToTimeBased(const double fps);
    void ConvertToFrameBased(const double fps);

    [[nodiscard]] REFERENCE_TIME TranslateStart(const int i, const double fps);
    [[nodiscard]] REFERENCE_TIME TranslateEnd(const int i, const double fps);
    [[nodiscard]] int SearchSub(const REFERENCE_TIME t, const double fps);

    [[nodiscard]] REFERENCE_TIME TranslateSegmentStart(const int i, const double fps);
    [[nodiscard]] REFERENCE_TIME TranslateSegmentEnd(const int i, const double fps);
    void TranslateSegmentStartEnd(const int i, const double fps, /*out*/ REFERENCE_TIME& start, /*out*/ REFERENCE_TIME& end);

    // find the first STSSegment with stop time > @t
    //@iSegment: return the index, 0 based, of the STSSegment found, return STSSegments count if all STSSegments' stop time are NOT bigger than @t
    //@nSegment: return the STSSegments count
    //@return: the ptr to the STSSegment found, return NULL if such STSSegment not exist
    [[nodiscard]] const STSSegment* SearchSubs(const REFERENCE_TIME t, const double fps, /*[out]*/ int* iSegment = nullptr, int* nSegments = nullptr);

    // find STSSegment with a duration containing @t, i.e. with a start time <= @t and a stop time > @t
    //@iSegment: return the index, 0 based, of the STSSegment found. Return -1 if such STSSegment not exist
    //@nSegment: return the STSSegments count
    //@return: the ptr to the STSSegment found, return NULL if such STSSegment not exist
    [[nodiscard]] STSSegment* SearchSubs2(const REFERENCE_TIME t, const double fps, /*[out]*/ int* iSegment = nullptr, int* nSegments = nullptr);

    [[nodiscard]] const STSSegment* GetSegment(const int iSegment) { return (iSegment >= 0) && (iSegment < static_cast<int>(m_segments.GetCount())) ? &m_segments[iSegment] : nullptr; }

    [[nodiscard]] STSStyle* GetStyle(const int i);
    [[nodiscard]] bool GetStyle(const int i, STSStyle* const stss);
    [[nodiscard]] int GetCharSet(const int i);
    [[nodiscard]] bool IsEntryUnicode(const int i);
    void ConvertUnicode(const int i, const bool fUnicode);

    [[nodiscard]] CStringW GetStrW(const int i, const bool fSSA = false);
    [[nodiscard]] CStringW GetStrWA(const int i, const bool fSSA = false);

#define GetStr GetStrW

    void SetStr(const int i, CStringW str, const bool fUnicode);

    friend bool OpenSami(CTextFile* const file, CSimpleTextSubtitle& ret, const int CharSet);
    friend bool OpenMicroDVD(CTextFile* const file, CSimpleTextSubtitle& ret, int CharSet);

private:
    bool CopyStyles(const CSTSStyleMap& styles, const bool fAppend = false);
};

extern std::array<BYTE, 20U> CharSetList;
extern std::array<const TCHAR*, 20U> CharSetNames;
extern int CharSetLen;

class CHtmlColorMap : public CAtlMap<CString, DWORD, CStringElementTraits<CString>>
{
public:
    explicit CHtmlColorMap();
};
extern CHtmlColorMap g_colors;
[[nodiscard]] COLORREF ParseHtmlColor(CStringW value);
