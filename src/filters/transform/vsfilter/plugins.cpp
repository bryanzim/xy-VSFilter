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

#include "StdAfx.h"
#include <afxdlgs.h>
#include <atlpath.h>
#include "resource.h"
#include "../../../subtitles/VobSubFile.h"
#include "../../../subtitles/RTS.h"
#include "../../../subtitles/SSF.h"
#include "../../../subpic/PooledSubPic.h"
#include "../../../subpic/SimpleSubPicProviderImpl.h"
#include "../../../subpic/color_conv_table.h"
#include "../../../subpic/SimpleSubPicWrapper.h"
#include "DirectVobSub.h"
#include "vfr.h"

#ifndef _WIN64
#include "vd2/extras/FilterSDK/VirtualDub.h"
#else
#include "vd2/plugin/vdplugin.h"
#include "vd2/plugin/vdvideofilt.h"
#endif

#include <emmintrin.h>

UINT_PTR CALLBACK OpenHookProc(HWND hDlg, const UINT uiMsg, WPARAM wParam, LPARAM lParam);

using namespace DirectVobSubXyOptions;

//
// Generic interface
//

namespace Plugin
{

    class CFilter : public CUnknown, public CDirectVobSub, public CAMThread, public CCritSec
    {
    private:
        CString m_fn;

    protected:
        float m_fps;
        CCritSec m_csSubLock;
        CComPtr<ISimpleSubPicProvider> m_simple_provider;
        CComPtr<ISubPicProvider> m_pSubPicProvider;
        DWORD_PTR m_SubPicProviderId;

        CSimpleTextSubtitle::YCbCrMatrix m_script_selected_yuv;
        CSimpleTextSubtitle::YCbCrRange m_script_selected_range;
        bool m_frame_matrix_valid{ false };
        bool m_frame_range_valid{ false };
        ColorConvTable::YuvMatrixType m_frame_matrix{ ColorConvTable::BT601 };
        ColorConvTable::YuvRangeType m_frame_range{ ColorConvTable::RANGE_TV };

        bool m_fLazyInit;

    public:
        explicit CFilter()
            : CUnknown(NAME("CFilter"), nullptr), CDirectVobSub(DirectVobFilterOptions, &m_csSubLock), m_fps(-1), m_SubPicProviderId(0), m_fLazyInit(false)
        {
            m_xy_str_opt[STRING_NAME] = L"CFilter";

            // fix me: should not do init here
            static_cast<void>(CacheManager::GetPathDataMruCache()->SetMaxItemNum(m_xy_int_opt[INT_PATH_DATA_CACHE_MAX_ITEM_NUM]));
            static_cast<void>(CacheManager::GetScanLineData2MruCache()->SetMaxItemNum(m_xy_int_opt[INT_SCAN_LINE_DATA_CACHE_MAX_ITEM_NUM]));
            static_cast<void>(CacheManager::GetOverlayNoBlurMruCache()->SetMaxItemNum(m_xy_int_opt[INT_OVERLAY_NO_BLUR_CACHE_MAX_ITEM_NUM]));
            static_cast<void>(CacheManager::GetOverlayMruCache()->SetMaxItemNum(m_xy_int_opt[INT_OVERLAY_CACHE_MAX_ITEM_NUM]));

            static_cast<void>(XyFwGroupedDrawItemsHashKey::GetCacher()->SetMaxItemNum(m_xy_int_opt[INT_BITMAP_MRU_CACHE_ITEM_NUM]));
            static_cast<void>(CacheManager::GetBitmapMruCache()->SetMaxItemNum(m_xy_int_opt[INT_BITMAP_MRU_CACHE_ITEM_NUM]));

            static_cast<void>(CacheManager::GetClipperAlphaMaskMruCache()->SetMaxItemNum(m_xy_int_opt[INT_CLIPPER_MRU_CACHE_ITEM_NUM]));
            static_cast<void>(CacheManager::GetTextInfoCache()->SetMaxItemNum(m_xy_int_opt[INT_TEXT_INFO_CACHE_ITEM_NUM]));
            static_cast<void>(CacheManager::GetAssTagListMruCache()->SetMaxItemNum(m_xy_int_opt[INT_ASS_TAG_LIST_CACHE_ITEM_NUM]));

            static_cast<void>(SubpixelPositionControler::GetGlobalControler().SetSubpixelLevel(static_cast<SubpixelPositionControler::SUBPIXEL_LEVEL>(m_xy_int_opt[INT_SUBPIXEL_POS_LEVEL])));

            m_script_selected_yuv = CSimpleTextSubtitle::YCbCrMatrix_AUTO;
            m_script_selected_range = CSimpleTextSubtitle::YCbCrRange_AUTO;

            CAMThread::Create();
        }
        virtual ~CFilter() { CAMThread::CallWorker(0); }

        DECLARE_IUNKNOWN
        [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv)
        {
            CheckPointer(ppv, E_POINTER);

            return QI(IDirectVobSub)
                QI(IDirectVobSub2)
                    QI(IXyOptions)
                        QI(IFilterVersion) __super::NonDelegatingQueryInterface(riid, ppv);
        }

        [[nodiscard]] CString GetFileName()
        {
            CAutoLock cAutoLock{ this };
            return m_fn;
        }
        void SetFileName(const CString fn)
        {
            CAutoLock cAutoLock{ this };
            m_fn = fn;
        }

        void SetYuvMatrix(SubPicDesc& dst)
        {
            ColorConvTable::YuvMatrixType yuv_matrix{ ColorConvTable::BT601 };
            ColorConvTable::YuvRangeType yuv_range{ ColorConvTable::RANGE_TV };

            if (m_xy_int_opt[INT_COLOR_SPACE] == CDirectVobSub::YuvMatrix_AUTO)
            {
                switch (m_script_selected_yuv)
                {
                case CSimpleTextSubtitle::YCbCrMatrix_BT601:
                    yuv_matrix = ColorConvTable::BT601;
                    break;
                case CSimpleTextSubtitle::YCbCrMatrix_BT709:
                    yuv_matrix = ColorConvTable::BT709;
                    break;
                case CSimpleTextSubtitle::YCbCrMatrix_BT2020:
                    yuv_matrix = ColorConvTable::BT2020;
                    break;
                case CSimpleTextSubtitle::YCbCrMatrix_AUTO:
                default:
                    if (m_frame_matrix_valid)
                    {
                        yuv_matrix = m_frame_matrix;
                    }
                    else
                    {
                        yuv_matrix = ((dst.w > m_bt601Width) || (dst.h > m_bt601Height))
                                         ? ColorConvTable::BT709
                                         : ColorConvTable::BT601;
                    }
                    break;
                }
            }
            else
            {
                switch (m_xy_int_opt[INT_COLOR_SPACE])
                {
                case CDirectVobSub::BT_601:
                    yuv_matrix = ColorConvTable::BT601;
                    break;
                case CDirectVobSub::BT_709:
                    yuv_matrix = ColorConvTable::BT709;
                    break;
                case CDirectVobSub::BT_2020:
                    yuv_matrix = ColorConvTable::BT2020;
                    break;
                case CDirectVobSub::GUESS:
                    if (m_frame_matrix_valid)
                    {
                        yuv_matrix = m_frame_matrix;
                    }
                    else
                    {
                        yuv_matrix = ((dst.w > m_bt601Width) || (dst.h > m_bt601Height))
                                         ? ColorConvTable::BT709
                                         : ColorConvTable::BT601;
                    }
                    break;
                }
            }

            if (m_xy_int_opt[INT_YUV_RANGE] == CDirectVobSub::YuvRange_Auto)
            {
                switch (m_script_selected_range)
                {
                case CSimpleTextSubtitle::YCbCrRange_PC:
                    yuv_range = ColorConvTable::RANGE_PC;
                    break;
                case CSimpleTextSubtitle::YCbCrRange_TV:
                    yuv_range = ColorConvTable::RANGE_TV;
                    break;
                case CSimpleTextSubtitle::YCbCrRange_AUTO:
                default:
                    yuv_range = m_frame_range_valid ? m_frame_range : ColorConvTable::RANGE_TV;
                    break;
                }
            }
            else
            {
                switch (m_xy_int_opt[INT_YUV_RANGE])
                {
                case CDirectVobSub::YuvRange_TV:
                    yuv_range = ColorConvTable::RANGE_TV;
                    break;
                case CDirectVobSub::YuvRange_PC:
                    yuv_range = ColorConvTable::RANGE_PC;
                    break;
                case CDirectVobSub::YuvRange_Auto:
                    yuv_range = ColorConvTable::RANGE_TV;
                    break;
                }
            }

            ColorConvTable::SetDefaultConvType(yuv_matrix, yuv_range);
        }

        [[nodiscard]] bool Render(SubPicDesc& dst, const REFERENCE_TIME rt, const float fps)
        {
            HRESULT hr{ NOERROR };
            if (!m_pSubPicProvider)
            {
                return (false);
            }

            if (!m_fLazyInit)
            {
                m_fLazyInit = true;

                SetYuvMatrix(dst);
            }
            const CSize size{ dst.w, dst.h };

            if (!m_simple_provider)
            {
                if (!(m_simple_provider = new SimpleSubPicProvider2(dst.type, size, size, CRect(CPoint(0, 0), size), this, &hr)) || FAILED(hr))
                {
                    m_simple_provider = nullptr;
                    return (false);
                }
#if 0
            hr = XySetSize(SIZE_ORIGINAL_VIDEO, size); // E_INVALID_ARG
            CHECK_N_LOG(hr, "Failed to set option");
#endif
                m_xy_size_opt[SIZE_ORIGINAL_VIDEO] = size; // PF20180411 readonly property, set here
            }

            if (m_SubPicProviderId != reinterpret_cast<DWORD_PTR>(static_cast<ISubPicProvider*>(m_pSubPicProvider)))
            {
                CSize playres{ 0, 0 };
                CLSID clsid;
                const CComQIPtr<IPersist> tmp{ m_pSubPicProvider };
                tmp->GetClassID(&clsid);
                if (clsid == __uuidof(CRenderedTextSubtitle))
                {
                    CRenderedTextSubtitle* const pRTS{ dynamic_cast<CRenderedTextSubtitle*>(static_cast<ISubPicProvider*>(m_pSubPicProvider)) };
                    playres = pRTS->m_dstScreenSize;
                }
                m_xy_size_opt[SIZE_ASS_PLAY_RESOLUTION] = playres;

                m_simple_provider->SetSubPicProvider(m_pSubPicProvider);
                m_SubPicProviderId = reinterpret_cast<DWORD_PTR>(static_cast<ISubPicProvider*>(m_pSubPicProvider));
            }

            CComPtr<ISimpleSubPic> pSubPic;
            if (!m_simple_provider->LookupSubPic(rt, &pSubPic))
            {
                return (false);
            }

            if ((dst.type == MSP_RGB32) || (dst.type == MSP_RGB24) || (dst.type == MSP_RGB16) || (dst.type == MSP_RGB15))
            {
                dst.h = -dst.h;
            }
            pSubPic->AlphaBlt(&dst);

            return (true);
        }

        [[nodiscard]] DWORD ThreadProc()
        {
            SetThreadPriority(m_hThread, THREAD_PRIORITY_LOWEST);

            CAtlArray<HANDLE> handles;
            handles.Add(GetRequestHandle());

            CString fn{ GetFileName() };
            CFileStatus fs;
            fs.m_mtime = 0;
            static_cast<void>(CFileGetStatus(fn, fs));

            while (1)
            {
                const DWORD i{ WaitForMultipleObjects(handles.GetCount(), handles.GetData(), FALSE, 1000) };

                if (WAIT_OBJECT_0 == i)
                {
                    Reply(S_OK);
                    break;
                }
                else if ((WAIT_OBJECT_0 + 1 >= i) && (i <= WAIT_OBJECT_0 + handles.GetCount()))
                {
                    if (FindNextChangeNotification(handles[i - WAIT_OBJECT_0]))
                    {
                        CFileStatus fs2;
                        fs2.m_mtime = 0;
                        static_cast<void>(CFileGetStatus(fn, fs2));

                        if (fs.m_mtime < fs2.m_mtime)
                        {
                            fs.m_mtime = fs2.m_mtime;

                            if (const CComQIPtr<ISubStream> pSubStream{ m_pSubPicProvider })
                            {
                                CAutoLock cAutoLock(&m_csSubLock);
                                pSubStream->Reload();
                            }
                        }
                    }
                }
                else if (WAIT_TIMEOUT == i)
                {
                    const CString fn2{ GetFileName() };

                    if (fn != fn2)
                    {
                        CPath p{ fn2 };
                        p.RemoveFileSpec();
                        const HANDLE h{ FindFirstChangeNotification(p, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE) };
                        if (h != INVALID_HANDLE_VALUE)
                        {
                            fn = fn2;
                            handles.SetCount(1);
                            handles.Add(h);
                            static_cast<void>(CFileGetStatus(fn, fs));
                        }
                    }
                }
                else // if(WAIT_ABANDONED_0 == i || WAIT_FAILED == i)
                {
                    break;
                }
            }

            m_hThread = 0;

            for (std::size_t i{ 1U }; i < handles.GetCount(); ++i)
            {
                FindCloseChangeNotification(handles[i]);
            }

            return 0;
        }
    };

    class CVobSubFilter : virtual public CFilter
    {
    public:
        explicit CVobSubFilter(CString fn = _T(""))
        {
            if (!fn.IsEmpty())
            {
                static_cast<void>(Open(fn));
            }
        }

        [[nodiscard]] bool Open(CString fn)
        {
            SetFileName(_T(""));
            m_pSubPicProvider = nullptr;

            if (CVobSubFile* vsf{ new CVobSubFile(&m_csSubLock) })
            {
                m_pSubPicProvider = static_cast<ISubPicProvider*>(vsf);
                if (vsf->Open(CString(fn)))
                {
                    SetFileName(fn);
                }
                else
                {
                    m_pSubPicProvider = nullptr;
                }
            }

            return !!m_pSubPicProvider;
        }
    };

    class CTextSubFilter : virtual public CFilter
    {
        int m_CharSet;

    public:
        explicit CTextSubFilter(CString fn = _T(""), const int CharSet = DEFAULT_CHARSET, const float fps = -1)
            : m_CharSet(CharSet)
        {
            m_fps = fps;
            if (!fn.IsEmpty())
            {
                static_cast<void>(Open(fn, CharSet));
            }
        }

        [[nodiscard]] int GetCharSet() { return (m_CharSet); }

        [[nodiscard]] bool Open(CString fn, const int CharSet = DEFAULT_CHARSET)
        {
            SetFileName(_T(""));
            m_pSubPicProvider = nullptr;

            if (!m_pSubPicProvider)
            {
                if (ssf::CRenderer* ssf{ new ssf::CRenderer(&m_csSubLock) })
                {
                    m_pSubPicProvider = static_cast<ISubPicProvider*>(ssf);
                    if (ssf->Open(CString(fn)))
                    {
                        SetFileName(fn);
                    }
                    else
                    {
                        m_pSubPicProvider = nullptr;
                    }
                }
            }

            if (!m_pSubPicProvider)
            {
                if (CRenderedTextSubtitle* rts{ new CRenderedTextSubtitle(&m_csSubLock) })
                {
                    rts->SetTextRendererMode(NormalizeTextRendererMode(m_xy_int_opt[INT_TEXT_RENDERER_MODE]));
                    m_pSubPicProvider = static_cast<ISubPicProvider*>(rts);
                    if (rts->Open(CString(fn), CharSet))
                    {
                        SetFileName(fn);
                    }
                    else
                    {
                        m_pSubPicProvider = nullptr;
                    }

                    m_script_selected_yuv = rts->m_eYCbCrMatrix;
                    m_script_selected_range = rts->m_eYCbCrRange;
                }
            }

            return !!m_pSubPicProvider;
        }
    };

    static void FormatFilterLabel(char* const str, const int maxlen, const CStringA& name, const bool withCharset, const int charset)
    {
        if ((str == nullptr) || (maxlen <= 0))
        {
            return;
        }
        const std::size_t capacity{ static_cast<std::size_t>(maxlen) };
        if (name.IsEmpty())
        {
            _snprintf_s(str, capacity, _TRUNCATE, " (empty)");
            return;
        }
        if (withCharset)
        {
            _snprintf_s(str, capacity, _TRUNCATE, " (%s, %d)", name.GetString(), charset);
            return;
        }
        _snprintf_s(str, capacity, _TRUNCATE, " (%s)", name.GetString());
    }

#ifndef _WIN64
    //
    // old VirtualDub interface
    //

    namespace VirtualDub
    {
        class CVirtualDubFilter : virtual public CFilter
        {
        public:
            explicit CVirtualDubFilter() {}
            virtual ~CVirtualDubFilter() {}

            [[nodiscard]] virtual int RunProc(const FilterActivation* fa, const FilterFunctions* ff)
            {
                SubPicDesc dst;
                dst.type = MSP_RGB32;
                dst.w = fa->src.w;
                dst.h = fa->src.h;
                dst.bpp = 32;
                dst.pitch = fa->src.pitch;
                dst.bits = reinterpret_cast<BYTE*>(fa->src.data);

                static_cast<void>(Render(dst, 10000i64 * fa->pfsi->lSourceFrameMS, static_cast<float>(1000) / fa->pfsi->lMicrosecsPerFrame));

                return 0;
            }

            [[nodiscard]] virtual long ParamProc(FilterActivation* fa, const FilterFunctions* ff)
            {
                fa->dst.offset = fa->src.offset;
                fa->dst.modulo = fa->src.modulo;
                fa->dst.pitch = fa->src.pitch;

                return 0;
            }

            [[nodiscard]] virtual int ConfigProc(FilterActivation* fa, const FilterFunctions* ff, HWND hwnd) = 0;
            virtual void FormatLabel(char* str, const int maxlen) = 0;
            // Hosts older than VirtualDub 1.6 pass no length. Their buffer is 128 bytes.
            void StringProc(const FilterActivation* const fa, const FilterFunctions* const ff, char* const str)
            {
                FormatLabel(str, 128);
            }
            [[nodiscard]] virtual bool FssProc(FilterActivation* fa, const FilterFunctions* ff, char* buf, const int buflen) = 0;
        };

        class CVobSubVirtualDubFilter : public CVobSubFilter, public CVirtualDubFilter
        {
        public:
            explicit CVobSubVirtualDubFilter(CString fn = _T(""))
                : CVobSubFilter(fn) {}

            [[nodiscard]] int ConfigProc(FilterActivation* fa, const FilterFunctions* ff, HWND hwnd) override
            {
                AFX_MANAGE_STATE(AfxGetStaticModuleState());

                CFileDialog fd(TRUE, nullptr, GetFileName(), OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY,
                               _T("VobSub files (*.idx;*.sub)|*.idx;*.sub||"), CWnd::FromHandle(hwnd), 0);

                if (fd.DoModal() != IDOK)
                {
                    return 1;
                }

                return Open(fd.GetPathName()) ? 0 : 1;
            }

            void FormatLabel(char* str, const int maxlen) override
            {
                FormatFilterLabel(str, maxlen, CStringA(GetFileName()), false, 0);
            }

            [[nodiscard]] bool FssProc(FilterActivation* fa, const FilterFunctions* ff, char* buf, const int buflen) override
            {
                CStringA fn(GetFileName());
                fn.Replace("\\", "\\\\");
                _snprintf_s(buf, buflen, buflen, "Config(\"%s\")", fn.GetString());
                return true;
            }
        };

        class CTextSubVirtualDubFilter : public CTextSubFilter, public CVirtualDubFilter
        {
        public:
            explicit CTextSubVirtualDubFilter(CString fn = _T(""), const int CharSet = DEFAULT_CHARSET)
                : CTextSubFilter(fn, CharSet) {}

            [[nodiscard]] int ConfigProc(FilterActivation* fa, const FilterFunctions* ff, HWND hwnd) override
            {
                AFX_MANAGE_STATE(AfxGetStaticModuleState());

                const TCHAR* const formats{ _T("TextSub files (*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt)|*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt||") };
                CFileDialog fd(TRUE, nullptr, GetFileName(), OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_ENABLETEMPLATE | OFN_ENABLEHOOK,
                               formats, CWnd::FromHandle(hwnd), sizeof(OPENFILENAME));

                fd.m_pOFN->hInstance = AfxGetResourceHandle();
                fd.m_pOFN->lpTemplateName = MAKEINTRESOURCE(IDD_TEXTSUBOPENTEMPLATE);
                fd.m_pOFN->lpfnHook = static_cast<LPOFNHOOKPROC>(OpenHookProc);
                fd.m_pOFN->lCustData = static_cast<LPARAM>(DEFAULT_CHARSET);

                if (fd.DoModal() != IDOK)
                {
                    return 1;
                }

                return Open(fd.GetPathName(), fd.m_pOFN->lCustData) ? 0 : 1;
            }

            void FormatLabel(char* str, const int maxlen) override
            {
                FormatFilterLabel(str, maxlen, CStringA(GetFileName()), true, GetCharSet());
            }

            [[nodiscard]] bool FssProc(FilterActivation* fa, const FilterFunctions* ff, char* buf, const int buflen) override
            {
                CStringA fn(GetFileName());
                fn.Replace("\\", "\\\\");
                _snprintf_s(buf, buflen, buflen, "Config(\"%s\", %d)", fn.GetString(), GetCharSet());
                return true;
            }
        };

        [[nodiscard]] int vobsubInitProc(FilterActivation* const fa, const FilterFunctions* const ff)
        {
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = DEBUG_NEW CVobSubVirtualDubFilter{};
            return !(*reinterpret_cast<CVirtualDubFilter**>(fa->filter_data));
        }

        [[nodiscard]] int textsubInitProc(FilterActivation* const fa, const FilterFunctions* const ff)
        {
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = DEBUG_NEW CTextSubVirtualDubFilter{};
            return !(*reinterpret_cast<CVirtualDubFilter**>(fa->filter_data));
        }

        void baseDeinitProc(FilterActivation* const fa, const FilterFunctions* const ff)

        {
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            SAFE_DELETE(f);
        }

        [[nodiscard]] int baseRunProc(const FilterActivation* const fa, const FilterFunctions* const ff)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->RunProc(fa, ff) : 1;
        }

        [[nodiscard]] long baseParamProc(FilterActivation* const fa, const FilterFunctions* const ff)

        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->ParamProc(fa, ff) : 1;
        }

        [[nodiscard]] int baseConfigProc(FilterActivation* const fa, const FilterFunctions* const ff, const HWND hwnd)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->ConfigProc(fa, ff, hwnd) : 1;
        }

        void baseStringProc(const FilterActivation* const fa, const FilterFunctions* const ff, char* const str)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                f->StringProc(fa, ff, str);
            }
        }

        void baseStringProc2(const FilterActivation* const fa, const FilterFunctions* const ff, char* const str, const int maxlen)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                f->FormatLabel(str, maxlen);
            }
        }

        [[nodiscard]] bool baseFssProc(FilterActivation* const fa, const FilterFunctions* const ff, char* const buf, const int buflen)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->FssProc(fa, ff, buf, buflen) : false;
        }

        CScriptValue vobsubScriptConfig(IScriptInterpreter* const isi, void* const lpVoid, CScriptValue* const argv, const int argc)
        {
            FilterActivation* const fa{ reinterpret_cast<FilterActivation*>(lpVoid) };
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                delete f;
            }
            f = DEBUG_NEW CVobSubVirtualDubFilter(CString(*argv[0U].asString()));
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = f;
            return {};
        }

        CScriptValue textsubScriptConfig(IScriptInterpreter* const isi, void* const lpVoid, CScriptValue* const argv, const int argc)
        {
            FilterActivation* const fa{ reinterpret_cast<FilterActivation*>(lpVoid) };
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                delete f;
            }
            f = DEBUG_NEW CTextSubVirtualDubFilter(CString(*argv[0U].asString()), argv[1U].asInt());
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = f;
            return {};
        }

        ScriptFunctionDef vobsub_func_defs[] = {
            { static_cast<ScriptFunctionPtr>(vobsubScriptConfig), const_cast<char*>("Config"), const_cast<char*>("0s") },
            {                                            nullptr,                     nullptr,                 nullptr },
        };

        CScriptObject vobsub_obj{
            nullptr, vobsub_func_defs, nullptr
        };

        struct FilterDefinition filterDef_vobsub = {
            nullptr, nullptr, nullptr,             // next, prev, module
            "VobSub",                              // name
            "Adds subtitles from a vob sequence.", // desc
            "Gabest",                              // maker
            nullptr,                               // private_data
            sizeof(CVirtualDubFilter**),           // inst_data_size
            vobsubInitProc,                        // initProc
            baseDeinitProc,                        // deinitProc
            baseRunProc,                           // runProc
            baseParamProc,                         // paramProc
            baseConfigProc,                        // configProc
            baseStringProc,                        // stringProc
            nullptr,                               // startProc
            nullptr,                               // endProc
            &vobsub_obj,                           // script_obj
            baseFssProc,                           // fssProc
            baseStringProc2,                       // stringProc2
            nullptr,                               // serializeProc
            nullptr,                               // deserializeProc
            nullptr,                               // copyProc
        };

        ScriptFunctionDef textsub_func_defs[] = {
            { static_cast<ScriptFunctionPtr>(textsubScriptConfig), const_cast<char*>("Config"), const_cast<char*>("0si") },
            {                                             nullptr,                     nullptr,                  nullptr },
        };

        CScriptObject textsub_obj{
            nullptr, textsub_func_defs, nullptr
        };

        struct FilterDefinition filterDef_textsub = {
            nullptr, nullptr, nullptr,                                        // next, prev, module
            "TextSub",                                                        // name
            "Adds subtitles from srt, sub, psb, smi, ssa, ass file formats.", // desc
            "Gabest",                                                         // maker
            nullptr,                                                          // private_data
            sizeof(CVirtualDubFilter**),                                      // inst_data_size
            textsubInitProc,                                                  // initProc
            baseDeinitProc,                                                   // deinitProc
            baseRunProc,                                                      // runProc
            baseParamProc,                                                    // paramProc
            baseConfigProc,                                                   // configProc
            baseStringProc,                                                   // stringProc
            nullptr,                                                          // startProc
            nullptr,                                                          // endProc
            &textsub_obj,                                                     // script_obj
            baseFssProc,                                                      // fssProc
            baseStringProc2,                                                  // stringProc2
            nullptr,                                                          // serializeProc
            nullptr,                                                          // deserializeProc
            nullptr,                                                          // copyProc
        };

        static FilterDefinition* fd_vobsub;
        static FilterDefinition* fd_textsub;

        extern "C" __declspec(dllexport) int __cdecl VirtualdubFilterModuleInit2(FilterModule* const fm, const FilterFunctions* const ff, int& vdfd_ver, int& vdfd_compat)
        {
            fd_vobsub = ff->addFilter(fm, &filterDef_vobsub, sizeof(FilterDefinition));
            if (!fd_vobsub)
            {
                return 1;
            }
            fd_textsub = ff->addFilter(fm, &filterDef_textsub, sizeof(FilterDefinition));
            if (!fd_textsub)
            {
                return 1;
            }

            vdfd_ver = VIRTUALDUB_FILTERDEF_VERSION;
            vdfd_compat = VIRTUALDUB_FILTERDEF_COMPATIBLE;

            return 0;
        }

        extern "C" __declspec(dllexport) void __cdecl VirtualdubFilterModuleDeinit(FilterModule* const fm, const FilterFunctions* const ff)
        {
            ff->removeFilter(fd_textsub);
            ff->removeFilter(fd_vobsub);
        }
    } /**/

#else
    //
    // VirtualDub new plugin interface sdk 1.1
    //
    namespace VirtualDubNew
    {
        class CVirtualDubFilter : virtual public CFilter
        {
        public:
            explicit CVirtualDubFilter() {}
            virtual ~CVirtualDubFilter() {}

            [[nodiscard]] virtual int RunProc(const VDXFilterActivation* fa, const VDXFilterFunctions* ff)
            {
                SubPicDesc dst;
                dst.type = MSP_RGB32;
                dst.w = fa->src.w;
                dst.h = fa->src.h;
                dst.bpp = 32;
                dst.pitch = fa->src.pitch;
                dst.bits = reinterpret_cast<BYTE*>(fa->src.data);

                static_cast<void>(Render(dst, 10000i64 * fa->pfsi->lSourceFrameMS, static_cast<float>(1000) / fa->pfsi->lMicrosecsPerFrame));

                return 0;
            }

            [[nodiscard]] virtual long ParamProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff)
            {
                fa->dst.offset = fa->src.offset;
                fa->dst.modulo = fa->src.modulo;
                fa->dst.pitch = fa->src.pitch;

                return 0;
            }

            [[nodiscard]] virtual int ConfigProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, VDXHWND hwnd) = 0;
            virtual void FormatLabel(char* str, const int maxlen) = 0;
            // Hosts older than VirtualDub 1.6 pass no length. Their buffer is 128 bytes.
            void StringProc(const VDXFilterActivation* const fa, const VDXFilterFunctions* const ff, char* const str)
            {
                FormatLabel(str, 128);
            }
            [[nodiscard]] virtual bool FssProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, char* buf, const int buflen) = 0;
        };

        class CVobSubVirtualDubFilter : public CVobSubFilter, public CVirtualDubFilter
        {
        public:
            explicit CVobSubVirtualDubFilter(CString fn = _T(""))
                : CVobSubFilter(fn) {}

            [[nodiscard]] int ConfigProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, VDXHWND hwnd) override
            {
                AFX_MANAGE_STATE(AfxGetStaticModuleState());

                CFileDialog fd(TRUE, nullptr, GetFileName(), OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY,
                               _T("VobSub files (*.idx;*.sub)|*.idx;*.sub||"), CWnd::FromHandle(reinterpret_cast<HWND>(hwnd)), 0);

                if (fd.DoModal() != IDOK)
                {
                    return 1;
                }

                return Open(fd.GetPathName()) ? 0 : 1;
            }

            void FormatLabel(char* str, const int maxlen) override
            {
                FormatFilterLabel(str, maxlen, CStringA(GetFileName()), false, 0);
            }

            [[nodiscard]] bool FssProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, char* buf, const int buflen) override
            {
                CStringA fn(GetFileName());
                fn.Replace("\\", "\\\\");
                _snprintf_s(buf, buflen, buflen, "Config(\"%s\")", fn.GetString());
                return true;
            }
        };

        class CTextSubVirtualDubFilter : public CTextSubFilter, public CVirtualDubFilter
        {
        public:
            explicit CTextSubVirtualDubFilter(CString fn = _T(""), const int CharSet = DEFAULT_CHARSET)
                : CTextSubFilter(fn, CharSet) {}

            [[nodiscard]] int ConfigProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, VDXHWND hwnd) override
            {
                AFX_MANAGE_STATE(AfxGetStaticModuleState());

                /* off encoding changing */
#ifndef _DEBUG
                const TCHAR* const formats{ _T("TextSub files (*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt)|*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt||") };
                CFileDialog fd(TRUE, nullptr, GetFileName(), OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_ENABLETEMPLATE | OFN_ENABLEHOOK,
                               formats, CWnd::FromHandle(reinterpret_cast<HWND>(hwnd)), sizeof(OPENFILENAME));

                fd.m_pOFN->hInstance = AfxGetResourceHandle();
                fd.m_pOFN->lpTemplateName = MAKEINTRESOURCE(IDD_TEXTSUBOPENTEMPLATE);
                fd.m_pOFN->lpfnHook = static_cast<LPOFNHOOKPROC>(OpenHookProc);
                fd.m_pOFN->lCustData = static_cast<LPARAM>(DEFAULT_CHARSET);
#else
                const TCHAR* const formats{ _T("TextSub files (*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt)|*.sub;*.srt;*.smi;*.ssa;*.ass;*.xss;*.psb;*.txt||") };
                CFileDialog fd(TRUE, nullptr, GetFileName(), OFN_ENABLESIZING | OFN_HIDEREADONLY,
                               formats, CWnd::FromHandle(reinterpret_cast<HWND>(hwnd)), sizeof(OPENFILENAME));
#endif
                if (fd.DoModal() != IDOK)
                {
                    return 1;
                }

                return Open(fd.GetPathName(), fd.m_pOFN->lCustData) ? 0 : 1;
            }

            void FormatLabel(char* str, const int maxlen) override
            {
                FormatFilterLabel(str, maxlen, CStringA(GetFileName()), true, GetCharSet());
            }

            [[nodiscard]] bool FssProc(VDXFilterActivation* fa, const VDXFilterFunctions* ff, char* buf, const int buflen) override
            {
                CStringA fn(GetFileName());
                fn.Replace("\\", "\\\\");
                _snprintf_s(buf, buflen, buflen, "Config(\"%s\", %d)", fn.GetString(), GetCharSet());
                return true;
            }
        };

        [[nodiscard]] int vobsubInitProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff)
        {
            return ((*reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = DEBUG_NEW CVobSubVirtualDubFilter()) == nullptr);
        }

        [[nodiscard]] int textsubInitProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff)
        {
            return ((*reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = DEBUG_NEW CTextSubVirtualDubFilter()) == nullptr);
        }

        void baseDeinitProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff)

        {
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            SAFE_DELETE(f);
        }

        [[nodiscard]] int baseRunProc(const VDXFilterActivation* const fa, const VDXFilterFunctions* const ff)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->RunProc(fa, ff) : 1;
        }

        [[nodiscard]] long baseParamProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff)

        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->ParamProc(fa, ff) : 1;
        }

        [[nodiscard]] int baseConfigProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff, const VDXHWND hwnd)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->ConfigProc(fa, ff, hwnd) : 1;
        }

        void baseStringProc(const VDXFilterActivation* const fa, const VDXFilterFunctions* const ff, char* const str)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                f->StringProc(fa, ff, str);
            }
        }

        void baseStringProc2(const VDXFilterActivation* const fa, const VDXFilterFunctions* const ff, char* const str, const int maxlen)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                f->FormatLabel(str, maxlen);
            }
        }

        [[nodiscard]] bool baseFssProc(VDXFilterActivation* const fa, const VDXFilterFunctions* const ff, char* const buf, const int buflen)
        {
            CVirtualDubFilter* const f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            return f ? f->FssProc(fa, ff, buf, buflen) : false;
        }

        VDXScriptValue vobsubScriptConfig(IVDXScriptInterpreter* const isi, void* const lpVoid, VDXScriptValue* const argv, const int argc)
        {
            VDXFilterActivation* const fa{ reinterpret_cast<VDXFilterActivation*>(lpVoid) };
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                delete f;
            }
            f = DEBUG_NEW CVobSubVirtualDubFilter(CString(*argv[0U].asString()));
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = f;
            return {};
        }

        VDXScriptValue textsubScriptConfig(IVDXScriptInterpreter* const isi, void* const lpVoid, VDXScriptValue* const argv, const int argc)
        {
            VDXFilterActivation* const fa{ reinterpret_cast<VDXFilterActivation*>(lpVoid) };
            CVirtualDubFilter* f{ *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) };
            if (f)
            {
                delete f;
            }
            f = DEBUG_NEW CTextSubVirtualDubFilter(CString(*argv[0U].asString()), argv[1U].asInt());
            *reinterpret_cast<CVirtualDubFilter**>(fa->filter_data) = f;
            return {};
        }

        VDXScriptFunctionDef vobsub_func_defs[] = {
            { reinterpret_cast<VDXScriptFunctionPtr>(vobsubScriptConfig), const_cast<char*>("Config"), const_cast<char*>("0s") },
            {                                                    nullptr,                     nullptr,                 nullptr },
        };

        VDXScriptObject vobsub_obj{
            nullptr, vobsub_func_defs, nullptr
        };

        struct VDXFilterDefinition filterDef_vobsub = {
            nullptr, nullptr, nullptr,             // next, prev, module
            "VobSub",                              // name
            "Adds subtitles from a vob sequence.", // desc
            "Gabest",                              // maker
            nullptr,                               // private_data
            sizeof(CVirtualDubFilter**),           // inst_data_size
            vobsubInitProc,                        // initProc
            baseDeinitProc,                        // deinitProc
            baseRunProc,                           // runProc
            baseParamProc,                         // paramProc
            baseConfigProc,                        // configProc
            baseStringProc,                        // stringProc
            nullptr,                               // startProc
            nullptr,                               // endProc
            &vobsub_obj,                           // script_obj
            baseFssProc,                           // fssProc
            baseStringProc2,                       // stringProc2
            nullptr,                               // serializeProc
            nullptr,                               // deserializeProc
            nullptr,                               // copyProc
            nullptr,                               // prefetchProc
            nullptr,                               // copyProc2
            nullptr,                               // prefetchProc2
            nullptr,                               // eventProc
            nullptr,                               // accelRunProc
            0,                                     // mSourceCountLowMinus1
            0,                                     // mSourceCountHighMinus1
            nullptr,                               // mpStaticAboutProc
            nullptr,                               // mpStaticConfigureProc
            nullptr,                               // fm
        };

        VDXScriptFunctionDef textsub_func_defs[] = {
            { reinterpret_cast<VDXScriptFunctionPtr>(textsubScriptConfig), const_cast<char*>("Config"), const_cast<char*>("0si") },
            {                                                     nullptr,                     nullptr,                  nullptr },
        };

        VDXScriptObject textsub_obj{
            nullptr, textsub_func_defs, nullptr
        };

        struct VDXFilterDefinition filterDef_textsub = {
            nullptr, nullptr, nullptr,                                        // next, prev, module
            "TextSub",                                                        // name
            "Adds subtitles from srt, sub, psb, smi, ssa, ass file formats.", // desc
            "Gabest",                                                         // maker
            nullptr,                                                          // private_data
            sizeof(CVirtualDubFilter**),                                      // inst_data_size
            textsubInitProc,                                                  // initProc
            baseDeinitProc,                                                   // deinitProc
            baseRunProc,                                                      // runProc
            baseParamProc,                                                    // paramProc
            baseConfigProc,                                                   // configProc
            baseStringProc,                                                   // stringProc
            nullptr,                                                          // startProc
            nullptr,                                                          // endProc
            &textsub_obj,                                                     // script_obj
            baseFssProc,                                                      // fssProc
            baseStringProc2,                                                  // stringProc2
            nullptr,                                                          // serializeProc
            nullptr,                                                          // deserializeProc
            nullptr,                                                          // copyProc
            nullptr,                                                          // prefetchProc
            nullptr,                                                          // copyProc2
            nullptr,                                                          // prefetchProc2
            nullptr,                                                          // eventProc
            nullptr,                                                          // accelRunProc
            0,                                                                // mSourceCountLowMinus1
            0,                                                                // mSourceCountHighMinus1
            nullptr,                                                          // mpStaticAboutProc
            nullptr,                                                          // mpStaticConfigureProc
            nullptr,                                                          // fm
        };

        static VDXFilterDefinition* fd_vobsub;
        static VDXFilterDefinition* fd_textsub;

        extern "C" __declspec(dllexport) int __cdecl VirtualdubFilterModuleInit2(VDXFilterModule* const fm, const VDXFilterFunctions* const ff, int& vdfd_ver, int& vdfd_compat)
        {
            if (((fd_vobsub = ff->addFilter(fm, &filterDef_vobsub, sizeof(VDXFilterDefinition))) == nullptr) || ((fd_textsub = ff->addFilter(fm, &filterDef_textsub, sizeof(VDXFilterDefinition))) == nullptr))
            {
                return 1;
            }

            vdfd_ver = VIRTUALDUB_FILTERDEF_VERSION;
            vdfd_compat = VIRTUALDUB_FILTERDEF_COMPATIBLE;

            return 0;
        }

        extern "C" __declspec(dllexport) void __cdecl VirtualdubFilterModuleDeinit(VDXFilterModule* const fm, const VDXFilterFunctions* const ff)
        {
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
            // VirtualDub2 still requires removeFilter during module teardown.
            ff->removeFilter(fd_textsub);
            ff->removeFilter(fd_vobsub);
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif
        }
    }
#endif

    //
    // Avisynth interface
    //
    // PF20180224 Avs2.6 interface using AVS+ headers
    namespace AviSynth26
    {
#include "avisynth/avisynth.h"

        static bool s_fSwapUV{ false }; // set by TextSubSwapUV, not quite MT friendly

        class CAvisynthFilter : public GenericVideoFilter, virtual public CFilter
        {
            int msp_type;
            bool has_at_least_v8;  // avs interface version check
            bool useRGBAwhenRGB32; // instead of old method: bool "RGBA" Avisynth variable. default false for TextSub, true for MaskSub
            bool YV16asYUY2;

        public:
            VFRTranslator* vfr;

            CAvisynthFilter(const PClip c, IScriptEnvironment* const env, const bool _useRGBAwhenRGB32, VFRTranslator* _vfr = 0)
                : GenericVideoFilter(c), useRGBAwhenRGB32(_useRGBAwhenRGB32), vfr(_vfr)
            {
                const bool doYV16asYUY2{ false };         // hey, we have native YV16 now
                YV16asYUY2 = doYV16asYUY2 && vi.IsYV16(); // must use single YUY2 buffer internally

                msp_type =
                    vi.IsRGB32() ? (useRGBAwhenRGB32 ? MSP_RGBA : MSP_RGB32) : vi.IsRGB24()              ? MSP_RGB24
                                                                           : vi.IsYUY2()                 ? MSP_YUY2
                                                                           : doYV16asYUY2 && vi.IsYV16() ? MSP_YUY2
                                                                           :
                                                                           /*vi.IsYV12()*/ vi.pixel_type == VideoInfo::CS_YV12 ? (s_fSwapUV ? MSP_IYUV : MSP_YV12)
                                                                           :
                                                                           /*vi.IsIYUV()*/ vi.pixel_type == VideoInfo::CS_IYUV ? (s_fSwapUV ? MSP_YV12 : MSP_IYUV)
                                                                           : vi.pixel_type == VideoInfo::CS_YUV420P10          ? MSP_P010
                                                                                                                               : // P.F. 180224 10 bit support
                                                                               vi.pixel_type == VideoInfo::CS_YUV420P16 ? MSP_P016
                                                                                                                                 : // P.F. 180224 16 bit support
                                                                               // 20210305
                                                                               vi.pixel_type == VideoInfo::CS_YUV422P10 ? MSP_P210
                                                                                    : vi.pixel_type == VideoInfo::CS_YUV422P16   ? MSP_P216
                                                                                    : vi.IsYV16()                                ? MSP_YV16
                                                                                                                                 : // not natively yet. converted to YUY2 on the fly
                                                                               vi.IsYV24() ? MSP_YV24
                                                                                                                                   : -1;

                if (msp_type == -1)
                {
                    env->ThrowError("Format not supported. Use RGB24,RGB32,YUY2,YV12,YV16,YV24,YUV420P10/P16,YUV422P10/P16.");
                }

                has_at_least_v8 = true;
                try
                {
                    env->CheckVersion(8);
                }
                catch (const AvisynthError&)
                {
                    has_at_least_v8 = false;
                }
            }

            // Helpers for YUV420P10<->P010 and YUV420P16<->P016 conversion

            template <bool before>
            static void prepare_luma_shift6_c(::std::uint8_t* pdst, const int dstpitch, const ::std::uint8_t* src, const int srcpitch, const int width, const int height)

            {
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; ++x)
                    {
                        if (before)
                        {
                            reinterpret_cast<::std::uint16_t*>(pdst)[x] = reinterpret_cast<const ::std::uint16_t*>(src)[x] << 6;
                        }
                        else
                        {
                            reinterpret_cast<::std::uint16_t*>(pdst)[x] = reinterpret_cast<const ::std::uint16_t*>(src)[x] >> 6;
                        }
                    }
                    src += srcpitch;
                    pdst += dstpitch;
                }
            }

            template <bool before>
            static void prepare_luma_shift6_sse2(::std::uint8_t* pdst, const int dstpitch, const ::std::uint8_t* src, const int srcpitch, const int width, const int height)
            {
                const int modw{ (width / 8) * 8 }; // 8 uv pairs at a time
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < modw; x += 8)
                    {
                        __m128i luma{ _mm_load_si128(reinterpret_cast<const __m128i*>(reinterpret_cast<const ::std::uint16_t*>(src) + x)) };
                        if (before)
                        {
                            luma = _mm_slli_epi16(luma, 6);
                        } // make 10->16 bits
                        else
                        {
                            luma = _mm_srli_epi16(luma, 6);
                        } // make 16->10 bits
                        _mm_store_si128(reinterpret_cast<__m128i*>(reinterpret_cast<::std::uint16_t*>(pdst) + x), luma);
                    }

                    for (int x{ modw }; x < width; ++x)
                    {
                        if (before)
                        {
                            reinterpret_cast<::std::uint16_t*>(pdst)[x] = reinterpret_cast<const ::std::uint16_t*>(src)[x] << 6;
                        }
                        else
                        {
                            reinterpret_cast<::std::uint16_t*>(pdst)[x] = reinterpret_cast<const ::std::uint16_t*>(src)[x] >> 6;
                        }
                    }
                    src += srcpitch;
                    pdst += dstpitch;
                }
            }

            template <bool shift6>
            static void prepare_to_interleaved_uv_c(::std::uint8_t* pdst, const int dstpitch, const ::std::uint8_t* srcu, const ::std::uint8_t* srcv, const int pitchUV, const int width, const int height)

            {
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; ++x)
                    {
                        ::std::uint16_t u, v;
                        if (shift6)
                        {
                            u = reinterpret_cast<const ::std::uint16_t*>(srcu)[x] << 6; // make 10->16 bits
                            v = reinterpret_cast<const ::std::uint16_t*>(srcv)[x] << 6; // make 10->16 bits
                        }
                        else
                        {
                            u = reinterpret_cast<const ::std::uint16_t*>(srcu)[x];
                            v = reinterpret_cast<const ::std::uint16_t*>(srcv)[x];
                        }
                        ::std::uint32_t uv{ static_cast<::std::uint32_t>((v << 16) | u) };
                        reinterpret_cast<::std::uint32_t*>(pdst)[x] = uv;
                    }
                    srcu += pitchUV;
                    srcv += pitchUV;
                    pdst += dstpitch;
                }
            }

            template <bool shift6>
            static void prepare_to_interleaved_uv_sse2(::std::uint8_t* pdst, const int dstpitch, const ::std::uint8_t* srcu, const ::std::uint8_t* srcv, const int pitchUV, const int width, const int height)
            {
                const int modw{ (width / 8) * 8 }; // 8 uv pairs at a time
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < modw; x += 8)
                    {
                        __m128i u{ _mm_load_si128(reinterpret_cast<const __m128i*>(reinterpret_cast<const ::std::uint16_t*>(srcu) + x)) };
                        __m128i v{ _mm_load_si128(reinterpret_cast<const __m128i*>(reinterpret_cast<const ::std::uint16_t*>(srcv) + x)) };
                        if (shift6)
                        {
                            u = _mm_slli_epi16(u, 6); // make 10->16 bits
                            v = _mm_slli_epi16(v, 6);
                        }
                        __m128i uv;
                        uv = _mm_unpacklo_epi16(u, v); // (v << 16) | u;
                        _mm_store_si128(reinterpret_cast<__m128i*>(reinterpret_cast<::std::uint32_t*>(pdst) + x), uv);
                        uv = _mm_unpackhi_epi16(u, v); // (v << 16) | u;
                        _mm_store_si128(reinterpret_cast<__m128i*>(reinterpret_cast<::std::uint32_t*>(pdst) + x + 4), uv);
                    }

                    for (int x{ modw }; x < width; ++x)
                    {
                        ::std::uint16_t u, v;
                        if (shift6)
                        {
                            u = reinterpret_cast<const ::std::uint16_t*>(srcu)[x] << 6; // make 10->16 bits
                            v = reinterpret_cast<const ::std::uint16_t*>(srcv)[x] << 6; // make 10->16 bits
                        }
                        else
                        {
                            u = reinterpret_cast<const ::std::uint16_t*>(srcu)[x];
                            v = reinterpret_cast<const ::std::uint16_t*>(srcv)[x];
                        }
                        ::std::uint32_t uv{ static_cast<::std::uint32_t>((v << 16) | u) };
                        reinterpret_cast<::std::uint32_t*>(pdst)[x] = uv;
                    }
                    srcu += pitchUV;
                    srcv += pitchUV;
                    pdst += dstpitch;
                }
            }


            template <bool shift6>
            static void prepare_from_interleaved_uv_c(::std::uint8_t* pdstu, ::std::uint8_t* pdstv, const int pitchUV, const ::std::uint8_t* src, const int srcpitch, const int width, const int height)

            {
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; ++x)
                    {
                        ::std::uint32_t uv{ reinterpret_cast<const ::std::uint32_t*>(src)[x] };
                        ::std::uint16_t u{ uv & 0xFFFF };
                        ::std::uint16_t v{ uv >> 16 };
                        if (shift6)
                        {
                            u >>= 6;
                            v >>= 6;
                        }
                        reinterpret_cast<::std::uint16_t*>(pdstu)[x] = u;
                        reinterpret_cast<::std::uint16_t*>(pdstv)[x] = v;
                    }
                    pdstu += pitchUV;
                    pdstv += pitchUV;
                    src += srcpitch;
                }
            }

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4309)
#endif
            // fake _mm_packus_epi32 (orig is SSE4.1 only)
            static __forceinline __m128i _MM_PACKUS_EPI32(__m128i a, __m128i b)
            {
                const __m128i val_32{ _mm_set1_epi32(0x8000) };
                const __m128i val_16{ _mm_set1_epi16(0x8000) };

                a = _mm_sub_epi32(a, val_32);
                b = _mm_sub_epi32(b, val_32);
                a = _mm_packs_epi32(a, b);
                a = _mm_add_epi16(a, val_16);
                return a;
            }
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#if defined(__clang__)
            __attribute__((target("sse4.1"), noinline))
#endif
            static __m128i
            packus_epi32_sse41(const __m128i a, const __m128i b)
            {
                return _mm_packus_epi32(a, b);
            }

            template <bool shift6, bool hasSSE41>
            static void prepare_from_interleaved_uv_sse2(::std::uint8_t* pdstu, ::std::uint8_t* pdstv, const int pitchUV, const ::std::uint8_t* src, const int srcpitch, const int width, const int height)
            {
                const int modw{ (width / 8) * 8 };
                auto mask0000FFFF{ _mm_set1_epi32(0x0000FFFF) };
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < modw; x += 8)
                    {
                        auto uv_lo{ _mm_load_si128(reinterpret_cast<const __m128i*>(reinterpret_cast<const ::std::uint32_t*>(src) + x)) };
                        auto uv_hi{ _mm_load_si128(reinterpret_cast<const __m128i*>(reinterpret_cast<const ::std::uint32_t*>(src) + x + 4)) };
                        if (shift6)
                        {
                            uv_lo = _mm_srli_epi16(uv_lo, 6);
                            uv_hi = _mm_srli_epi16(uv_hi, 6);
                        }
                        auto u_lo{ _mm_and_si128(uv_lo, mask0000FFFF) };
                        auto u_hi{ _mm_and_si128(uv_hi, mask0000FFFF) };
                        auto u{ shift6 ? _mm_packs_epi32(u_lo, u_hi) : (hasSSE41 ? packus_epi32_sse41(u_lo, u_hi) : _MM_PACKUS_EPI32(u_lo, u_hi)) };
                        _mm_store_si128(reinterpret_cast<__m128i*>(reinterpret_cast<::std::uint16_t*>(pdstu) + x), u);

                        auto v_lo{ _mm_srli_epi32(uv_lo, 16) };
                        auto v_hi{ _mm_srli_epi32(uv_hi, 16) };
                        auto v{ shift6 ? _mm_packs_epi32(v_lo, v_hi) : (hasSSE41 ? packus_epi32_sse41(v_lo, v_hi) : _MM_PACKUS_EPI32(v_lo, v_hi)) };
                        _mm_store_si128(reinterpret_cast<__m128i*>(reinterpret_cast<::std::uint16_t*>(pdstv) + x), v);
                    }

                    for (int x{ modw }; x < width; ++x)
                    {
                        ::std::uint32_t uv{ reinterpret_cast<const ::std::uint32_t*>(src)[x] };
                        ::std::uint16_t u{ uv & 0xFFFF };
                        ::std::uint16_t v{ uv >> 16 };
                        if (shift6)
                        {
                            u >>= 6;
                            v >>= 6;
                        }
                        reinterpret_cast<::std::uint16_t*>(pdstu)[x] = u;
                        reinterpret_cast<::std::uint16_t*>(pdstv)[x] = v;
                    }

                    pdstu += pitchUV;
                    pdstv += pitchUV;
                    src += srcpitch;
                }
            }

            void convYUY2to422_c(const ::std::uint8_t* src, ::std::uint8_t* py, ::std::uint8_t* pu, ::std::uint8_t* pv, const int pitch1, const int pitch2Y, const int pitch2UV, int width, const int height)

            {
                width >>= 1;
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; ++x)
                    {
                        py[x << 1] = src[x << 2];
                        pu[x] = src[(x << 2) + 1];
                        py[(x << 1) + 1] = src[(x << 2) + 2];
                        pv[x] = src[(x << 2) + 3];
                    }
                    py += pitch2Y;
                    pu += pitch2UV;
                    pv += pitch2UV;
                    src += pitch1;
                }
            }

            void convYUY2to422_SSE2(const ::std::uint8_t* src, ::std::uint8_t* py, ::std::uint8_t* pu,
                                    ::std::uint8_t* pv, const int pitch1, const int pitch2Y, const int pitch2UV, int width, const int height)
            {
                width >>= 1;
                __m128i Ymask{ _mm_set1_epi16(0x00FF) };
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; x += 4)
                    {
                        __m128i fullsrc{ _mm_load_si128(reinterpret_cast<const __m128i*>(src + x * 4)) }; // VYUYVYUYVYUYVYUY
                        __m128i yy{ _mm_and_si128(fullsrc, Ymask) };                                      // 0Y0Y0Y0Y0Y0Y0Y0Y
                        __m128i uvuv{ _mm_srli_epi16(fullsrc, 8) };                                       // 0V0U0V0U0V0U0V0U
                        yy = _mm_packus_epi16(yy, yy);                                                    // xxxxxxxxYYYYYYYY
                        uvuv = _mm_packus_epi16(uvuv, uvuv);                                              // xxxxxxxxVUVUVUVU
                        __m128i uu{ _mm_and_si128(uvuv, Ymask) };                                         // xxxxxxxx0U0U0U0U
                        __m128i vv{ _mm_srli_epi16(uvuv, 8) };                                            // xxxxxxxx0V0V0V0V
                        uu = _mm_packus_epi16(uu, uu);                                                    // xxxxxxxxxxxxUUUU
                        vv = _mm_packus_epi16(vv, vv);                                                    // xxxxxxxxxxxxVVVV
                        _mm_storel_epi64(reinterpret_cast<__m128i*>(py + x * 2), yy);
                        *reinterpret_cast<::std::uint32_t*>((pu + x)) = _mm_cvtsi128_si32(uu);
                        *reinterpret_cast<::std::uint32_t*>((pv + x)) = _mm_cvtsi128_si32(vv);
                    }
                    src += pitch1;
                    py += pitch2Y;
                    pu += pitch2UV;
                    pv += pitch2UV;
                }
            }

            void conv422toYUY2_c(const ::std::uint8_t* py, const ::std::uint8_t* pu, const ::std::uint8_t* pv,
                                 ::std::uint8_t* dst, const int pitch1Y, const int pitch1UV, const int pitch2, int width, const int height)

            {
                width >>= 1;
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; ++x)
                    {
                        dst[x << 2] = py[x << 1];
                        dst[(x << 2) + 1] = pu[x];
                        dst[(x << 2) + 2] = py[(x << 1) + 1];
                        dst[(x << 2) + 3] = pv[x];
                    }
                    py += pitch1Y;
                    pu += pitch1UV;
                    pv += pitch1UV;
                    dst += pitch2;
                }
            }

            void conv422toYUY2_SSE2(const ::std::uint8_t* py, const ::std::uint8_t* pu, const ::std::uint8_t* pv,
                                    ::std::uint8_t* dst, const int pitch1Y, const int pitch1UV, const int pitch2, int width, const int height)
            {
                width >>= 1;
                for (int y{ 0 }; y < height; ++y)
                {
                    for (int x{ 0 }; x < width; x += 4)
                    {
                        __m128i yy{ _mm_loadl_epi64(reinterpret_cast<const __m128i*>(py + x * 2)) };         // YYYYYYYY
                        __m128i uu{ _mm_castps_si128(_mm_load_ss(reinterpret_cast<const float*>(pu + x))) }; // 000000000000UUU
                        __m128i vv{ _mm_castps_si128(_mm_load_ss(reinterpret_cast<const float*>(pv + x))) }; // 000000000000VVVV
                        __m128i uvuv{ _mm_unpacklo_epi8(uu, vv) };                                           // 00000000VUVUVUVU
                        __m128i yuyv{ _mm_unpacklo_epi8(yy, uvuv) };                                         // VYUYVYUYVYUYVYUY
                        _mm_store_si128(reinterpret_cast<__m128i*>(dst + x * 4), yuyv);
                    }
                    dst += pitch2;
                    py += pitch1Y;
                    pu += pitch1UV;
                    pv += pitch1UV;
                }
            }

            void convYUY2to422(const ::std::uint8_t* const src, ::std::uint8_t* const py, ::std::uint8_t* const pu,
                               ::std::uint8_t* const pv, const int pitch1, const int pitch2Y, const int pitch2UV, const int width, const int height, const bool useSSE2)
            {
                if (useSSE2)
                {
                    convYUY2to422_SSE2(src, py, pu, pv, pitch1, pitch2Y, pitch2UV, width, height);
                }
                else
                {
                    convYUY2to422_c(src, py, pu, pv, pitch1, pitch2Y, pitch2UV, width, height);
                }
            }

            void conv422toYUY2(const ::std::uint8_t* const py, const ::std::uint8_t* const pu, const ::std::uint8_t* const pv,
                               ::std::uint8_t* const dst, const int pitch1Y, const int pitch1UV, const int pitch2, const int width, const int height, const bool useSSE2)
            {
                if (useSSE2)
                {
                    conv422toYUY2_SSE2(py, pu, pv, dst, pitch1Y, pitch1UV, pitch2, width, height);
                }
                else
                {
                    conv422toYUY2_c(py, pu, pv, dst, pitch1Y, pitch1UV, pitch2, width, height);
                }
            }

            void ReadAvisynthFrameColor(IScriptEnvironment* const env, const PVideoFrame& frame)
            {
                m_frame_matrix_valid = false;
                m_frame_range_valid = false;
                if ((env == nullptr) || !frame)
                {
                    return;
                }

                const AVSMap* const props{ env->getFramePropsRO(frame) };
                if (props == nullptr)
                {
                    return;
                }

                int error{ 0 };
                const ::std::int64_t matrix{ env->propGetInt(props, "_Matrix", 0, &error) };
                if (error == 0)
                {
                    switch (matrix)
                    {
                    case 1:
                    case 7:
                        m_frame_matrix = ColorConvTable::BT709;
                        m_frame_matrix_valid = true;
                        break;
                    case 4:
                    case 5:
                    case 6:
                        m_frame_matrix = ColorConvTable::BT601;
                        m_frame_matrix_valid = true;
                        break;
                    case 9:
                    case 10:
                        m_frame_matrix = ColorConvTable::BT2020;
                        m_frame_matrix_valid = true;
                        break;
                    default:
                        break;
                    }
                }

                error = 0;
                const ::std::int64_t range{ env->propGetInt(props, "_ColorRange", 0, &error) };
                if (error == 0)
                {
                    if (range == 0)
                    {
                        m_frame_range = ColorConvTable::RANGE_PC;
                        m_frame_range_valid = true;
                    }
                    else if (range == 1)
                    {
                        m_frame_range = ColorConvTable::RANGE_TV;
                        m_frame_range_valid = true;
                    }
                }
            }

            // Crash and/or corruption if MT. To be tested, why
            [[nodiscard]] int __stdcall SetCacheHints(const int cachehints, const int frame_range) override
            {
                return cachehints == CACHE_GET_MTMODE ? MT_SERIALIZED : 0;
            }

            [[nodiscard]] PVideoFrame __stdcall GetFrame(const int n, IScriptEnvironment* env) override
            {
                PVideoFrame frame{ child->GetFrame(n, env) };

                const bool sse2{ (env->GetCPUFlags() & CPUF_SSE2) != 0 };
                const bool sse41{ (env->GetCPUFlags() & CPUF_SSE4_1) != 0 };

                SubPicDesc dst;
                // dst pointers: later
                dst.w = vi.width;
                dst.h = vi.height;

                dst.type = msp_type;

                const bool semi_packed_p10{ (vi.pixel_type == VideoInfo::CS_YUV420P10) || (vi.pixel_type == VideoInfo::CS_YUV422P10) };
                const bool semi_packed_p16{ (vi.pixel_type == VideoInfo::CS_YUV420P16) || (vi.pixel_type == VideoInfo::CS_YUV422P16) };

                // PF todo: check what to put here for 10 bits? 10 or 16? Now pitch/dst.w would
                // dst.bpp = dst.pitch / dst.w * 8; //vi.BitsPerPixel();
                if (vi.BitsPerComponent() == 10)
                {
                    dst.bpp = 16;
                }
                else if (vi.BitsPerComponent() == 16)
                {
                    dst.bpp = 16;
                }
                else if (YV16asYUY2)
                {
                    dst.bpp = 2 * frame->GetRowSize() / dst.w * 8;
                }
                else
                {
                    dst.bpp = frame->GetRowSize() / dst.w * 8;
                }

                BYTE* pdst_save{ nullptr };
                PVideoFrame buffer;

                // P010/P016/P210/P216 format:
                // Single buffer
                // n lines   YYYYYYYYYYYYYY
                // n/2 lines UVUVUVUVUVUVUV (4:2:0)
                // or n lines UVUVUVUVUVUVUV (4:2:2)
                // Pitch is common. P010/P210 is upshifted to 16 bits

                if (semi_packed_p10 || semi_packed_p16)
                {
                    VideoInfo vi2{ vi };
                    const int cheight{ vi.height >> vi.GetPlaneHeightSubsampling(PLANAR_U) };
                    const int cwidth{ vi.width >> vi.GetPlaneWidthSubsampling(PLANAR_U) };
                    vi2.height = vi.height + cheight;
                    vi2.pixel_type = semi_packed_p16 ? VideoInfo::CS_Y16 : VideoInfo::CS_Y10;
                    buffer = env->NewVideoFrame(vi2);
                    BYTE* pdst{ buffer->GetWritePtr() };
                    pdst_save = pdst;

                    // luma
                    const int pitch{ buffer->GetPitch() };
                    const int srcpitch{ frame->GetPitch() };
                    const BYTE* const src{ frame->GetReadPtr() };
                    if (semi_packed_p16)
                    {
                        // no shift, native copy
                        env->BitBlt(pdst, pitch, src, srcpitch, frame->GetRowSize(), vi.height);
                    }
                    else
                    {
                        // shift by 6 make 10->16 bits
                        if (sse2)
                        {
                            prepare_luma_shift6_sse2<true>(pdst, pitch, src, srcpitch, vi.width, vi.height);
                        } // true: before
                        else
                        {
                            prepare_luma_shift6_c<true>(pdst, pitch, src, srcpitch, vi.width, vi.height);
                        } // true: before
                    }

                    pdst += pitch * vi.height;

                    // Chroma
                    const int pitchUV{ frame->GetPitch(PLANAR_U) };
                    const BYTE* const srcu{ frame->GetReadPtr(PLANAR_U) };
                    const BYTE* const srcv{ frame->GetReadPtr(PLANAR_V) };

                    if (sse2)
                    {
                        if (semi_packed_p16)
                        {
                            prepare_to_interleaved_uv_sse2<false>(pdst, pitch, srcu, srcv, pitchUV, cwidth, cheight);
                        }
                        else
                        {
                            prepare_to_interleaved_uv_sse2<true>(pdst, pitch, srcu, srcv, pitchUV, cwidth, cheight);
                        } // shift6 inside
                    }
                    else
                    {
                        if (semi_packed_p16)
                        {
                            prepare_to_interleaved_uv_c<false>(pdst, pitch, srcu, srcv, pitchUV, cwidth, cheight);
                        }
                        else
                        {
                            prepare_to_interleaved_uv_c<true>(pdst, pitch, srcu, srcv, pitchUV, cwidth, cheight);
                        } // shift6 inside
                    }
                    // buffer is ready.
                    // Fill dst pointers
                    dst.pitch = pitch;
                    dst.pitchUV = pitch; // n/a? // ? in P010 no separate UV pointers
                    dst.bits = pdst_save;
                    dst.bitsU = pdst_save + pitch * vi.height; // ? in P010 no separate pointers
                    dst.bitsV = pdst_save + pitch * vi.height;
                }
                else if (YV16asYUY2)
                {
                    // for 8 bit YUV 4:2:2 only YUY2 is supported in xy
                    // converting to internal format
                    VideoInfo vi2{ vi };
                    vi2.width = vi.width * 2;          // YUYV
                    vi2.pixel_type = VideoInfo::CS_Y8; // single YUY2 buffer
                    buffer = env->NewVideoFrame(vi2);
                    BYTE* const pdst{ buffer->GetWritePtr() };
                    pdst_save = pdst;

                    // luma
                    const int dstpitch{ buffer->GetPitch() };
                    conv422toYUY2(frame->GetReadPtr(PLANAR_Y), frame->GetReadPtr(PLANAR_U), frame->GetReadPtr(PLANAR_V),
                                  buffer->GetWritePtr(),
                                  frame->GetPitch(PLANAR_Y), frame->GetPitch(PLANAR_U), dstpitch,
                                  vi.width, vi.height,
                                  sse2);

                    // buffer is ready.
                    // Fill dst pointers
                    dst.pitch = dstpitch;
                    dst.pitchUV = 0; // n/a in YUY2 no separate UV pointers
                    dst.bits = pdst;
                    dst.bitsU = nullptr;
                    dst.bitsV = nullptr;
                }
                else
                {
                    // 8 bit classic
                    env->MakeWritable(&frame);

                    dst.pitch = frame->GetPitch();
                    dst.pitchUV = frame->GetPitch(PLANAR_U); // n/a for RGB
                    dst.bits = frame->GetWritePtr();
                    dst.bitsU = frame->GetWritePtr(PLANAR_U); // n/a for RGB
                    dst.bitsV = frame->GetWritePtr(PLANAR_V); // n/a for RGB
                    if (vi.IsRGB32() && useRGBAwhenRGB32)
                    {
                        // MSP_RGB32 is flipped, MSP_RGBA is not flipped
                        // but since both is RGB32 in Avisynth, it must be adjusted here
                        dst.bits += (vi.height - 1) * dst.pitch;
                        dst.pitch = -dst.pitch;
                    }
                }

                // Common part
                const float fps{ m_fps > 0 ? m_fps : static_cast<float>(vi.fps_numerator) / vi.fps_denominator };

                REFERENCE_TIME timestamp;

                if (!vfr)
                {
                    timestamp = static_cast<REFERENCE_TIME>((10000000i64 * n / fps));
                }
                else
                {
                    timestamp = static_cast<REFERENCE_TIME>((10000000 * vfr->TimeStampFromFrameNumber(n)));
                }

                if (has_at_least_v8)
                {
                    ReadAvisynthFrameColor(env, frame);
                }
                static_cast<void>(Render(dst, timestamp, fps));

                if (semi_packed_p10 || semi_packed_p16)
                {
                    // convert semi packed formats back to Avisynth YUV420P10 and P16 formats
                    BYTE* src{ pdst_save }; // dst.bits;
                    const PVideoFrame dst_frame{ has_at_least_v8 ? env->NewVideoFrameP(vi, &frame) : env->NewVideoFrame(vi) };
                    BYTE* const pdst{ dst_frame->GetWritePtr() };

                    const int pitch{ dst_frame->GetPitch() };

                    // Luma
                    if (semi_packed_p16)
                    {
                        env->BitBlt(pdst, pitch, src, dst.pitch, vi.width * sizeof(::std::uint16_t), vi.height);
                    }
                    else
                    {
                        // shift by 6 make 10->16 bits
                        if (sse2)
                        {
                            prepare_luma_shift6_sse2<false>(pdst, pitch, src, dst.pitch, vi.width, vi.height);
                        } // false: after
                        else
                        {
                            prepare_luma_shift6_c<false>(pdst, pitch, src, dst.pitch, vi.width, vi.height);
                        } // false: after
                    }
                    src += dst.pitch * vi.height;

                    // Chroma
                    const int cheight{ vi.height >> vi.GetPlaneHeightSubsampling(PLANAR_U) };
                    const int cwidth{ vi.width >> vi.GetPlaneWidthSubsampling(PLANAR_U) };
                    const int pitchUV{ dst_frame->GetPitch(PLANAR_U) };
                    BYTE* const pdstu{ dst_frame->GetWritePtr(PLANAR_U) };
                    BYTE* const pdstv{ dst_frame->GetWritePtr(PLANAR_V) };
                    if (sse41)
                    {
                        if (semi_packed_p16)
                        {
                            prepare_from_interleaved_uv_sse2<false, true>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        }
                        else
                        {
                            prepare_from_interleaved_uv_sse2<true, true>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        } // true: shift 6
                    }
                    else if (sse2)
                    {
                        if (semi_packed_p16)
                        {
                            prepare_from_interleaved_uv_sse2<false, false>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        }
                        else
                        {
                            prepare_from_interleaved_uv_sse2<true, false>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        } // true: shift 6
                    }
                    else
                    {
                        if (semi_packed_p16)
                        {
                            prepare_from_interleaved_uv_c<false>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        }
                        else
                        {
                            prepare_from_interleaved_uv_c<true>(pdstu, pdstv, pitchUV, src, dst.pitch, cwidth, cheight);
                        } // true: shift 6
                    }
                    return dst_frame;
                }
                else if (YV16asYUY2)
                {
                    // YV16 was handled as YUY2 buffer internally, convert back
                    const PVideoFrame dst_frame{ has_at_least_v8 ? env->NewVideoFrameP(vi, &frame) : env->NewVideoFrame(vi) };
                    convYUY2to422(buffer->GetReadPtr(), dst_frame->GetWritePtr(PLANAR_Y), dst_frame->GetWritePtr(PLANAR_U), dst_frame->GetWritePtr(PLANAR_V),
                                  buffer->GetPitch(), dst_frame->GetPitch(PLANAR_Y), dst_frame->GetPitch(PLANAR_U),
                                  vi.width, vi.height, sse2);
                    return dst_frame;
                }
                else
                {
                    return frame;
                }
            }
        };


        class CVobSubAvisynthFilter : public CVobSubFilter, public CAvisynthFilter
        {
        public:
            CVobSubAvisynthFilter(const PClip c, const char* const fn, const bool useRGBAwhenRGB32, IScriptEnvironment* const env)
                : CVobSubFilter(CString(fn)), CAvisynthFilter(c, env, useRGBAwhenRGB32)
            {
                if (!m_pSubPicProvider)
                {
                    env->ThrowError("VobSub: Can't open \"%s\"", fn);
                }
            }
        };

        [[nodiscard]] AVSValue __cdecl VobSubCreateS(const AVSValue args, void* const user_data, IScriptEnvironment* const env)
        {
            const bool useRGBAwhenRGB32{ false }; // ex-"RGBA" variable
            return (DEBUG_NEW CVobSubAvisynthFilter(args[0U].AsClip(), args[1U].AsString(), useRGBAwhenRGB32, env));
        }

        class CTextSubAvisynthFilter : public CTextSubFilter, public CAvisynthFilter
        {
        public:
            CTextSubAvisynthFilter(PClip c, IScriptEnvironment* env, const char* fn, const bool useRGBAwhenRGB32, const int CharSet = DEFAULT_CHARSET, const float fps = -1, VFRTranslator* vfr = 0) // vfr patch
                : CTextSubFilter(CString(fn), CharSet, fps), CAvisynthFilter(c, env, useRGBAwhenRGB32, vfr)
            {
                if (!m_pSubPicProvider)
                {
                    env->ThrowError("TextSub: Can't open \"%s\"", fn);
                }
            }
        };

        [[nodiscard]] AVSValue __cdecl TextSubCreateGeneral(const AVSValue args, void* const user_data, IScriptEnvironment* const env)
        {
            if (!args[1U].Defined())
            {
                env->ThrowError("TextSub: You must specify a subtitle file to use");
            }
            VFRTranslator* vfr{ 0 };
            if (args[4U].Defined())
            {
                vfr = GetVFRTranslator(args[4U].AsString());
            }

            const bool useRGBAwhenRGB32{ false }; // ex-"RGBA" variable

            return (DEBUG_NEW CTextSubAvisynthFilter(
                args[0U].AsClip(),
                env,
                args[1U].AsString(),
                useRGBAwhenRGB32,
                args[2U].AsInt(DEFAULT_CHARSET),
                static_cast<float>(args[3U].AsFloat(-1)),
                vfr));
        }

        [[nodiscard]] AVSValue __cdecl TextSubSwapUV(const AVSValue args, void* const user_data, IScriptEnvironment* const env)
        {
            s_fSwapUV = args[0U].AsBool(false);
            return AVSValue();
        }

        [[nodiscard]] AVSValue __cdecl MaskSubCreate(const AVSValue args, void* user_data, IScriptEnvironment* env) /*SIIFI*/
        {
            if (!args[0U].Defined())
            {
                env->ThrowError("MaskSub: You must specify a subtitle file to use");
            }
            if (!args[3U].Defined() && !args[6U].Defined())
            {
                env->ThrowError("MaskSub: You must specify either FPS or a VFR timecodes file");
            }
            VFRTranslator* vfr{ 0 };
            if (args[6U].Defined())
            {
                vfr = GetVFRTranslator(args[6U].AsString());
            }

            // well, its a source filter
            const AVSValue fps(args[3U].AsFloat(25));
            AVSValue tab[5U] = {
                args[1U],
                args[2U],
                args[3U],
                args[4U],
                args[7U].AsString("RGB32") // PF 180224 new! pixel_type parameter defaulting to RGB32
            };
            const AVSValue value{ tab, 5 };
            const char* nom[5U] = {
                "width",
                "height",
                "fps",
                "length",
                "pixel_type"
            };
            const AVSValue clip(env->Invoke("Blackness", value, nom));
            const bool useRGBAwhenRGB32{ true };
            // return (DNew CTextSubAvisynthFilter(clip.AsClip(), env, args[0].AsString()));
            return (DEBUG_NEW CTextSubAvisynthFilter(
                clip.AsClip(),
                env,
                args[0U].AsString(),
                useRGBAwhenRGB32,
                args[5U].AsInt(DEFAULT_CHARSET),
                static_cast<float>(args[3U].AsFloat(-1)),
                vfr));
        }

        /* New 2.6 requirement!!! */
        // Declare and initialise server pointers static storage.
        const AVS_Linkage* AVS_linkage{ 0 };

        /* New 2.6 requirement!!! */
        // DLL entry point called from LoadPlugin() to setup a user plugin.
        extern "C" __declspec(dllexport) const char* __stdcall AvisynthPluginInit3(IScriptEnvironment* const env, const AVS_Linkage* const vectors)
        {

            /* New 2.6 requirement!!! */
            // Save the server pointers.
            AVS_linkage = vectors;
            env->AddFunction("VobSub", "cs", VobSubCreateS, 0);
            env->AddFunction("TextSub", "c[file]s[charset]i[fps]f[vfr]s", TextSubCreateGeneral, 0);
            env->AddFunction("TextSubSwapUV", "b", TextSubSwapUV, 0);
            env->AddFunction("MaskSub", "[file]s[width]i[height]i[fps]f[length]i[charset]i[vfr]s[pixel_type]s", MaskSubCreate, 0); // new pixel_type parameter
            return nullptr;
        }
    }
}


UINT_PTR CALLBACK OpenHookProc(HWND hDlg, const UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uiMsg)
    {
    case WM_NOTIFY: {
        OPENFILENAME* const ofn{ (reinterpret_cast<OFNOTIFY*>(lParam))->lpOFN };

        if ((reinterpret_cast<NMHDR*>(lParam))->code == CDN_FILEOK)
        {
            ofn->lCustData = static_cast<LPARAM>(CharSetList[SendMessage(GetDlgItem(hDlg, IDC_COMBO1), CB_GETCURSEL, 0, 0)]);
        }

        break;
    }

    case WM_INITDIALOG: {
        SetWindowLongPtr(hDlg, GWLP_USERDATA, lParam);

        for (std::ptrdiff_t i{ 0 }; i < CharSetLen; ++i)
        {
            CString s;
            s.Format(_T("%s (%d)"), CharSetNames[i], CharSetList[i]);
            SendMessage(GetDlgItem(hDlg, IDC_COMBO1), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(static_cast<LPCTSTR>(s)));
            if (CharSetList[i] == static_cast<int>((reinterpret_cast<OPENFILENAME*>(lParam))->lCustData))
            {
                SendMessage(GetDlgItem(hDlg, IDC_COMBO1), CB_SETCURSEL, i, 0);
            }
        }

        break;
    }

    default:
        break;
    }

    return FALSE;
}
