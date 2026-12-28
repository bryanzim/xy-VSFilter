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

#include "IDirectVobSub.h"
#include "IDirectVobSubXy.h"
#include "..\..\..\..\include\IFilterVersion.h"
#include "version.h"
#include "XyOptionsImpl.h"
#include <array>

class DirectVobSubImpl : public IDirectVobSub2, public XyOptionsImpl, public IFilterVersion
{
public:
    using Option = XyOptionsImpl::Option;
    using SubStyle = DirectVobSubXyOptions::SubStyle;

    enum ColorSpaceOption
    {
        YuvMatrix_AUTO = 0,
        BT_601,
        BT_709,
        BT_2020,
        GUESS
    };
    enum YuvRange
    {
        YuvRange_Auto = 0,
        YuvRange_TV,
        YuvRange_PC
    };
    enum LoadLevel
    {
        LOADLEVEL_WHEN_NEEDED = 0,
        LOADLEVEL_ALWAYS = 1,
        LOADLEVEL_DISABLED = 2,
        LOADLEVEL_COUNT
    };

    static const int REQUIRED_CONFIG_VERSION{ 706 };
    static const int CUR_SUPPORTED_FILTER_VERSION{ 39 };

    using CachesInfo = DirectVobSubXyOptions::CachesInfo;
    using XyFlyWeightInfo = DirectVobSubXyOptions::XyFlyWeightInfo;
    using ColorSpaceOpt = DirectVobSubXyOptions::ColorSpaceOpt;

    struct FilterInfo
    {
        CStringW guid, friendly_name;
    };

protected:
    DirectVobSubImpl(const Option* const options, CCritSec* const pLock);
    virtual ~DirectVobSubImpl();

    [[nodiscard]] bool is_compatible();
    [[nodiscard]] UINT GetCompatibleProfileInt(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const int nDefault);
    [[nodiscard]] CString GetCompatibleProfileString(const LPCTSTR lpszSection, const LPCTSTR lpszEntry, const LPCTSTR lpszDefault);

    [[nodiscard]] virtual HRESULT GetCurStyles(SubStyle sub_style[], const int count) { return E_NOTIMPL; }
    [[nodiscard]] virtual HRESULT SetCurStyles(const SubStyle sub_style[], const int count) { return E_NOTIMPL; }

protected:
    CCritSec* m_propsLock;

    int m_bt601Width, m_bt601Height; // for AUTO_GUESS

    static const int MAX_COLOR_SPACE{ 256 };
    std::array<ColorSpaceOpt, MAX_COLOR_SPACE> m_outputColorSpace{};
    std::array<ColorSpaceOpt, MAX_COLOR_SPACE> m_inputColorSpace{};

    STSStyle m_defStyle;

    bool m_fAdvancedRenderer;
    int m_nReloaderDisableCount;
    int m_SubtitleDelay, m_SubtitleSpeedMul, m_SubtitleSpeedDiv;
    // User could specify any values for m_SubtitleSpeedMul and m_SubtitleSpeedDiv.
    // We want to normalize the user input with their greatest common divisor to minimize
    // the chance of overflow later when we do calculations.
    int m_SubtitleSpeedNormalizedMul, m_SubtitleSpeedNormalizedDiv;

    NORMALIZEDRECT m_ZoomRect;

    CAtlArray<CStringW> m_known_source_filters_guid;
    CAtlArray<CStringW> m_known_source_filters_name;

    int m_supported_filter_verion;
    int m_config_info_version;

    CComPtr<ISubClock> m_pSubClock;

public:
    static void LoadKnownSourceFilters(CAtlArray<CStringW>* const filter_guid,
                                       CAtlArray<CStringW>* const filter_name);
    static void SaveKnownSourceFilters(const CAtlArray<CStringW>& filter_guid,
                                       const CAtlArray<CStringW>& filter_name);

    [[nodiscard]] static bool IsPotPlayerProcess();
    [[nodiscard]] static bool IsSubtitleOutputPin(IPin* const pPin);
    [[nodiscard]] static bool HasSubtitleOutputPin(IFilterGraph* const pGraph);
    [[nodiscard]] bool IsEmbeddedLoadEnabled();

public:
    // XyOptionsImpl
    HRESULT DoGetField(unsigned field, void* value);
    [[nodiscard]] HRESULT DoSetField(unsigned field, const void* value);

    // IXyOptions
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XyGetBin(unsigned field, LPVOID* value, int* size);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XyGetBin2(unsigned field, void* value, int size);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySetBin(unsigned field, LPVOID value, int size);

    // IDirectVobSub

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_FileName(WCHAR* fn);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_FileName(WCHAR* fn);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_LanguageCount(int* nLangs);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_LanguageName(int iLanguage, WCHAR** ppName);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_SelectedLanguage(int* iSelected);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_SelectedLanguage(int iSelected);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_HideSubtitles(bool* fHideSubtitles);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_HideSubtitles(bool fHideSubtitles);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_PreBuffering(bool* fDoPreBuffering);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_PreBuffering(bool fDoPreBuffering);


    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_SubPictToBuffer(unsigned int* uSubPictToBuffer)

    {
        return E_NOTIMPL;
    }
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_SubPictToBuffer(unsigned int uSubPictToBuffer)

    {
        return E_NOTIMPL;
    }
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_AnimWhenBuffering(bool* fAnimWhenBuffering)

    {
        return E_NOTIMPL;
    }
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_AnimWhenBuffering(bool fAnimWhenBuffering)

    {
        return E_NOTIMPL;
    }
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_Placement(bool* fOverridePlacement, int* xperc, int* yperc);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_Placement(bool fOverridePlacement, int xperc, int yperc);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_VobSubSettings(bool* fBuffer, bool* fOnlyShowForcedSubs, bool* fPolygonize);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_VobSubSettings(bool fBuffer, bool fOnlyShowForcedSubs, bool fPolygonize);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_TextSettings(void* lf, int lflen, COLORREF* color, bool* fShadow, bool* fOutline, bool* fAdvancedRenderer);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_TextSettings(void* lf, int lflen, COLORREF color, bool fShadow, bool fOutline, bool fAdvancedRenderer);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_Flip(bool* fPicture, bool* fSubtitles);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_Flip(bool fPicture, bool fSubtitles);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_OSD(bool* fShowOSD);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_OSD(bool fShowOSD);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_SaveFullPath(bool* fSaveFullPath);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_SaveFullPath(bool fSaveFullPath);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_SubtitleTiming(int* delay, int* speedmul, int* speeddiv);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_SubtitleTiming(int delay, int speedmul, int speeddiv);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_MediaFPS(bool* fEnabled, double* fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_MediaFPS(bool fEnabled, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_ZoomRect(NORMALIZEDRECT* rect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_ZoomRect(NORMALIZEDRECT* rect);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_ColorFormat(int* iPosition) { return E_NOTIMPL; }
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_ColorFormat(int iPosition) { return E_NOTIMPL; }

    STDMETHOD(get_CachesInfo)(CachesInfo* caches_info);
    STDMETHOD(get_XyFlyWeightInfo)(XyFlyWeightInfo* xy_fw_info);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP HasConfigDialog(int iSelected);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP ShowConfigDialog(int iSelected, HWND hWndParent);

    // settings for the rest are stored in the registry

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IsSubtitleReloaderLocked(bool* fLocked);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP LockSubtitleReloader(bool fLock);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_SubtitleReloader(bool* fDisabled);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_SubtitleReloader(bool fDisable);

    // the followings need a partial or full reloading of the filter

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_ExtendPicture(int* horizontal, int* vertical, int* resx2, int* resx2minw, int* resx2minh);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_ExtendPicture(int horizontal, int vertical, int resx2, int resx2minw, int resx2minh);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_LoadSettings(int* level, bool* fExternalLoad, bool* fWebLoad, bool* fEmbeddedLoad);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_LoadSettings(int level, bool fExternalLoad, bool fWebLoad, bool fEmbeddedLoad);

    // IDirectVobSub2

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP AdviseSubClock(ISubClock* pSubClock);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) get_Forced();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_Forced(bool fForced);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_TextSettings(STSStyle* pDefStyle);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_TextSettings(STSStyle* pDefStyle);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_AspectRatioSettings(CSimpleTextSubtitle::EPARCompensationType* ePARCompensationType);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_AspectRatioSettings(CSimpleTextSubtitle::EPARCompensationType* ePARCompensationType);

    // IFilterVersion

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(DWORD) GetFilterVersion();
};

// For DirectVobSubFilter
class CDirectVobSub : public DirectVobSubImpl
{
public:
    CDirectVobSub(const Option* const options, CCritSec* const pLock);

protected:
    DECLSPEC_NOTHROW STDMETHODIMP UpdateRegistry();
};

// For XySubFilter
class CDVS4XySubFilter : public DirectVobSubImpl
{
public:
    CDVS4XySubFilter(const Option* const options, CCritSec* const pLock);

protected:
    DECLSPEC_NOTHROW STDMETHODIMP UpdateRegistry();
};
