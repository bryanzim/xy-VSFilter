/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2015 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

#include <array>
#include <atlcoll.h>
#include "VobSubImage.h"
#include "../subpic/ISubPic.h"
#include "../subpic/SubPicProviderImpl.h"

#define VOBSUBIDXVER 7

// MSVC packs a two-character literal with the last character in the low byte.
#define TwoCc(a, b) (static_cast<unsigned short>(((static_cast<unsigned char>((a)) << 8) | static_cast<unsigned char>((b)))))

#define ReadBEb(var) \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[0U], 1);

#define ReadBEw(var)                                 \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[1U], 1); \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[0U], 1);

#define ReadBEdw(var)                                \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[3U], 1); \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[2U], 1); \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[1U], 1); \
    f.Read(&(reinterpret_cast<BYTE*>(&var))[0U], 1);

[[nodiscard]] extern CString FindLangFromId(const WORD id);

struct VobSubOptions
{
    CSize m_size;
    int m_x, m_y;
    CPoint m_org;
    int m_scale_x, m_scale_y; // % (don't set it to unsigned because as a side effect it will mess up negative coordinates in GetDestrect())
    int m_alpha;              // %
    int m_fSmooth;            // 0: OFF, 1: ON, 2: OLD (means no filtering at all)
    int m_fadein, m_fadeout;  // ms
    bool m_fAlign;
    int m_alignhor, m_alignver; // 0: left/top, 1: center, 2: right/bottom
    unsigned int m_toff;        // ms
    bool m_fOnlyShowForcedSubs;
    bool m_fCustomPal;
    int m_tridx;
    std::array<RGBQUAD, 16U> m_orgpal{};
    std::array<RGBQUAD, 4U> m_cuspal{};
};

class CVobSubSettings : public VobSubOptions
{
protected:
    HRESULT Render(SubPicDesc& spd, RECT& bbox);

public:
    CVobSubImage m_img;

    explicit CVobSubSettings() { InitSettings(); }
    void InitSettings();

    [[nodiscard]] bool GetCustomPal(RGBQUAD* const cuspal, int& tridx);
    void SetCustomPal(const RGBQUAD* const cuspal, const int tridx);

    void GetDestrect(CRect& r);               // destrect of m_img, considering the current alignment mode
    void GetDestrect(CRect& r, const int w, const int h); // this will scale it to the frame size of (w, h)

    void SetAlignment(const bool fAlign, const int x, const int y, const int hor = 1, const int ver = 1);
};

class __declspec(uuid("998D4C9A-460F-4de6-BDCD-35AB24F94ADF"))
CVobSubFile : public CVobSubSettings,
              public ISubStream,
              public CSubPicProviderImpl
{
public:
    struct SubPos
    {
        __int64 filepos;
        __int64 start; // Packet time, also used when writing an IDX file.
        __int64 stop;
        int displayOffset{ 0 };
        __int64 DisplayStart() const { return start + displayOffset; }
        bool fForced;
        bool fAnimated;
        char vobid;
        char cellid;
        __int64 celltimestamp;
        bool fValid;
    };

    struct SubLang
    {
        WORD id;
        CString name, alt;
        CAtlArray<SubPos> subpos;
    };

protected:
    CString m_title;

    void TrimExtension(CString& fn);
    bool ReadIdx(CString fn, int& ver), ReadSub(CString fn), ReadRar(CString fn), ReadIfo(const CString fn);
    bool WriteIdx(CString fn, const int delay), WriteSub(const CString fn);

    CMemFile m_sub;

    [[nodiscard]] BYTE* GetPacket(const std::size_t idx, std::size_t& packetSize, std::size_t& dataSize, const std::size_t nLang, CMemFile* const sectorCopy = nullptr);
    [[nodiscard]] const SubPos* GetFrameInfo(const std::size_t idx) const;
    [[nodiscard]] bool GetFrame(const std::size_t idx, const REFERENCE_TIME rt = -1);
    [[nodiscard]] bool GetFrameByTimeStamp(const __int64 time);
    [[nodiscard]] std::size_t GetFrameIdxByTimeStamp(const __int64 time);

    bool SaveVobSub(const CString fn, const int delay);
    bool SaveWinSubMux(CString fn, const int delay);
    bool SaveScenarist(CString fn, const int delay);
    bool SaveMaestro(CString fn, const int delay);

public:
    std::size_t m_iLang;
    std::array<SubLang, 32> m_langs;

    explicit CVobSubFile(CCritSec* const pLock);
    virtual ~CVobSubFile();

    bool Copy(CVobSubFile& vsf);

    enum SubFormat
    {
        None,
        VobSub,
        WinSubMux,
        Scenarist,
        Maestro
    };

    bool Open(CString fn);
    bool Save(CString fn, const int delay = 0, SubFormat sf = VobSub);
    void Close();

    [[nodiscard]] CString GetTitle() { return m_title; }

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    // ISubPicProvider
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetStartPosition(REFERENCE_TIME rt, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetNext(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStart(POSITION pos, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStop(POSITION pos, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsAnimated(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Render(SubPicDesc& spd, REFERENCE_TIME rt, double fps, RECT& bbox);

    // IPersist
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClassID(CLSID* pClassID);

    // ISubStream
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStreamCount();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStreamInfo(int i, WCHAR** ppName, LCID* pLCID);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStream();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetStream(int iStream);
    DECLSPEC_NOTHROW STDMETHODIMP Reload();
};

class __declspec(uuid("D7FBFB45-2D13-494F-9B3D-FFC9557D5C45"))
CVobSubStream : public CVobSubSettings,
                public ISubStream,
                public CSubPicProviderImpl
{
    CString m_name;

    CCritSec m_csSubPics;
    struct SubPic
    {
        REFERENCE_TIME packetTime, tStart, tStop;
        bool fAnimated;
        bool fForced;
        CAtlArray<BYTE> pData;
    };
    CAutoPtrList<SubPic> m_subpics;

public:
    explicit CVobSubStream(CCritSec* const pLock);
    virtual ~CVobSubStream();

    void Open(CString name, BYTE* pData, const int len);

    void Add(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, BYTE* const pData, const int len);
    void RemoveAll();

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    // ISubPicProvider
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetStartPosition(REFERENCE_TIME rt, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(POSITION) GetNext(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStart(POSITION pos, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME) GetStop(POSITION pos, double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) IsAnimated(POSITION pos);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Render(SubPicDesc& spd, REFERENCE_TIME rt, double fps, RECT& bbox);

    // IPersist
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetClassID(CLSID* pClassID);

    // ISubStream
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStreamCount();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStreamInfo(int i, WCHAR** ppName, LCID* pLCID);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(int) GetStream();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetStream(int iStream);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Reload() { return E_NOTIMPL; }
};
