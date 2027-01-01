#include "StdAfx.h"
#include "xy_sub_filter.h"
#include "DirectVobSubFilter.h"
#include "VSFilter.h"
#include "DirectVobSubPropPage.h"
#include "SubtitleInputPin2.h"
#include "../../../subtitles/xy_bitmap.h"
#include "../../../subtitles/hdmv_subtitle_provider.h"
#include "../../../subpic/SimpleSubPicProviderImpl.h"
#include "../../../subpic/SimpleSubPicWrapper.h"
#include "../../../subpic/color_conv_table.h"

#include "CAutoTiming.h"
#include "xy_logger.h"

#include "moreuuids.h"
#include <Mfidl.h>
#include <evr.h>
#include <array>

#if ENABLE_XY_LOG_RENDERER_REQUEST
#define TRACE_RENDERER_REQUEST(msg) XY_LOG_TRACE(msg)
#define TRACE_RENDERER_REQUEST_TIMING(msg) XY_AUTO_TIMING(msg)
#else
#define TRACE_RENDERER_REQUEST(msg)
#define TRACE_RENDERER_REQUEST_TIMING(msg)
#endif

#if ENABLE_XY_LOG_TRACE_GRAPH
#define XY_DUMP_GRAPH(graph, level) xy_logger::XyDumpGraph(graph, level)
#else
#define XY_DUMP_GRAPH(graph, level)
#endif

using namespace DirectVobSubXyOptions;

const std::array<SubRenderOptionsImpl::OptionMap, 9U> options{{
    {           "name", SubRenderOptionsImpl::OPTION_TYPE_STRING,                  STRING_NAME },
    {        "version", SubRenderOptionsImpl::OPTION_TYPE_STRING,               STRING_VERSION },
    {      "yuvMatrix", SubRenderOptionsImpl::OPTION_TYPE_STRING,            STRING_YUV_MATRIX },
    { "combineBitmaps",   SubRenderOptionsImpl::OPTION_TYPE_BOOL,         BOOL_COMBINE_BITMAPS },
    {   "useDestAlpha",   SubRenderOptionsImpl::OPTION_TYPE_BOOL, BOOL_SUB_FRAME_USE_DST_ALPHA },
    {   "outputLevels", SubRenderOptionsImpl::OPTION_TYPE_STRING,         STRING_OUTPUT_LEVELS },
    {      "isMovable",   SubRenderOptionsImpl::OPTION_TYPE_BOOL,              BOOL_IS_MOVABLE },
    {       "isBitmap",   SubRenderOptionsImpl::OPTION_TYPE_BOOL,               BOOL_IS_BITMAP },
    {          nullptr,   SubRenderOptionsImpl::OPTION_TYPE_BOOL,                            0 }
}};

////////////////////////////////////////////////////////////////////////////
//
// Constructor
//

XySubFilter::XySubFilter(const LPUNKNOWN punk,
                         HRESULT* const phr, const GUID& clsid /*= __uuidof(XySubFilter)*/)
    : CBaseFilter(NAME("XySubFilter"), punk, &m_csFilter, clsid), CDVS4XySubFilter(XyVobFilterOptions, &m_csFilter), SubRenderOptionsImpl(::options.data(), this), m_curSubStream(nullptr), m_not_first_pause(false), m_hSystrayThread(0), m_context_id(0), m_last_requested(-1), m_segment_start(0), m_playback_rate(1.0), m_external_subtitle(false), m_paused_stream_time(0), m_workaround_mpc_hc(false), m_disconnect_entered(false)
{
    AFX_MANAGE_STATE(AfxGetStaticModuleState());

    XY_LOG_INFO(XY_LOG_VAR_2_STR(this));
    m_xy_str_opt[STRING_NAME] = L"XySubFilter";
    m_xy_str_opt[STRING_OUTPUT_LEVELS] = L"PC";
    m_filter_info_string = m_xy_str_opt[STRING_NAME];

#ifdef SUBTITLE_FRAME_DUMP_FILE
    CString dump_subtitle_frame{ theApp.GetProfileString(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_start_time"), _T("00:00:00,000")) };
    m_dump_subtitle_frame_start_rt = StringToReftime(dump_subtitle_frame);
    dump_subtitle_frame = theApp.GetProfileString(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_end_time"), _T("00:00:00,000"));
    m_dump_subtitle_frame_end_rt = StringToReftime(dump_subtitle_frame);

    m_dump_subtitle_frame_to_txt = !!theApp.GetProfileInt(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_to_txt"       ), 1);
    m_dump_subtitle_frame_alpha_channel = !!theApp.GetProfileInt(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_alpha_channel"), 1);
    m_dump_subtitle_frame_rgb_bmp = !!theApp.GetProfileInt(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_rgb_bmp"    ), 1);

    m_dump_subtitle_frame_background_color = 0x00ffff;
    dump_subtitle_frame = theApp.GetProfileString(ResStr(IDS_R_GENERAL), _T("dump_subtitle_frame_background_color"), _T("00ffff"));
    dump_subtitle_frame.MakeLower().Trim(_T("&h")).TrimLeft(_T("0x"));
    dump_subtitle_frame = _T("0x") + dump_subtitle_frame;
    _stscanf(dump_subtitle_frame.GetString(), _T("%x"), &m_dump_subtitle_frame_background_color);
#endif

    theApp.WriteProfileString(ResStr(IDS_R_DEFTEXTPATHES), _T("Hint"), _T("The first three are fixed, but you can add more up to ten entries."));

    CString tmp;
    tmp.Format(ResStr(IDS_RP_PATH), 0);
    theApp.WriteProfileString(ResStr(IDS_R_DEFTEXTPATHES), tmp, _T("."));
    tmp.Format(ResStr(IDS_RP_PATH), 1);
    theApp.WriteProfileString(ResStr(IDS_R_DEFTEXTPATHES), tmp, _T(".\\subtitles"));
    tmp.Format(ResStr(IDS_RP_PATH), 2);
    theApp.WriteProfileString(ResStr(IDS_R_DEFTEXTPATHES), tmp, _T(".\\subs"));

    m_fLoading = true;

    m_video_yuv_matrix_decided_by_sub = ColorConvTable::NONE;
    m_video_yuv_range_decided_by_sub = ColorConvTable::RANGE_NONE;

    m_pSubtitleInputPin.Add(DEBUG_NEW SubtitleInputPin2(this, m_pLock, &m_csFilter, phr));
    ASSERT(SUCCEEDED(*phr));
    if (phr && FAILED(*phr))
    {
        return;
    }

    m_tbid.WndCreatedEvent.Create(0, FALSE, FALSE, 0);
    m_tbid.hSystrayWnd = nullptr;
    m_tbid.graph = nullptr;
    m_tbid.fRunOnce = false;
    m_tbid.fShowIcon = true;

    static_cast<void>(CacheManager::GetPathDataMruCache()->SetMaxItemNum(m_xy_int_opt[INT_PATH_DATA_CACHE_MAX_ITEM_NUM]));
    static_cast<void>(CacheManager::GetScanLineData2MruCache()->SetMaxItemNum(m_xy_int_opt[INT_SCAN_LINE_DATA_CACHE_MAX_ITEM_NUM]));
    static_cast<void>(CacheManager::GetOverlayNoBlurMruCache()->SetMaxItemNum(m_xy_int_opt[INT_OVERLAY_NO_BLUR_CACHE_MAX_ITEM_NUM]));
    static_cast<void>(CacheManager::GetOverlayMruCache()->SetMaxItemNum(m_xy_int_opt[INT_OVERLAY_CACHE_MAX_ITEM_NUM]));

    static_cast<void>(XyFwGroupedDrawItemsHashKey::GetCacher()->SetMaxItemNum(m_xy_int_opt[INT_BITMAP_MRU_CACHE_ITEM_NUM]));
    static_cast<void>(CacheManager::GetBitmapMruCache()->SetMaxItemNum(m_xy_int_opt[INT_BITMAP_MRU_CACHE_ITEM_NUM]));

    static_cast<void>(CacheManager::GetClipperAlphaMaskMruCache()->SetMaxItemNum(m_xy_int_opt[INT_CLIPPER_MRU_CACHE_ITEM_NUM]));
    static_cast<void>(CacheManager::GetTextInfoCache()->SetMaxItemNum(m_xy_int_opt[INT_TEXT_INFO_CACHE_ITEM_NUM]));
    static_cast<void>(CacheManager::GetAssTagListMruCache()->SetMaxItemNum(m_xy_int_opt[INT_ASS_TAG_LIST_CACHE_ITEM_NUM]));

    std::size_t max_size{ static_cast<std::size_t>(m_xy_int_opt[INT_MAX_CACHE_SIZE_MB] >= 0 ? m_xy_int_opt[INT_MAX_CACHE_SIZE_MB] : m_xy_int_opt[INT_AUTO_MAX_CACHE_SIZE_MB]) };
    max_size = max_size < (SIZE_MAX >> 20) ? (max_size << 20) : SIZE_MAX;
    CRenderedTextSubtitle::SetMaxCacheSize(max_size);
    static_cast<void>(SubpixelPositionControler::GetGlobalControler().SetSubpixelLevel(static_cast<SubpixelPositionControler::SUBPIXEL_LEVEL>(m_xy_int_opt[INT_SUBPIXEL_POS_LEVEL])));

    m_frd.ThreadStartedEvent.Create(0, FALSE, FALSE, 0);
    m_frd.EndThreadEvent.Create(0, FALSE, FALSE, 0);
    m_frd.RefreshEvent.Create(0, FALSE, FALSE, 0);
    CAMThread::Create();

    WaitForSingleObject(m_frd.ThreadStartedEvent, INFINITE);
}

XySubFilter::~XySubFilter()
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(this));
    m_frd.EndThreadEvent.Set();
    CAMThread::Close();

    for (unsigned i{ 0U }; i < m_pSubtitleInputPin.GetCount(); ++i)
    {
        delete m_pSubtitleInputPin[i];
    }

    m_sub_provider = nullptr;
    ::DeleteSystray(&m_hSystrayThread, &m_tbid);
    _ASSERTE(_CrtCheckMemory());
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);

    return QI(IDirectVobSub)
                   QI(IDirectVobSub2)
                       QI(IXyOptions)
                           QI(IFilterVersion)
                               QI(ISpecifyPropertyPages)
                                   QI(IAMStreamSelect)
                                       QI(ISubRenderProvider)
                                           (riid == __uuidof(ISubRenderFrame)) ? GetInterface(reinterpret_cast<ISubRenderFrame*>(this), ppv):
                                               QI(IXySubFilterGraphMutex)(riid == __uuidof(ISubRenderOptions))
               ? GetInterface(static_cast<ISubRenderProvider*>(this), ppv)
               : __super::NonDelegatingQueryInterface(riid, ppv);
}

//
// CBaseFilter
//
[[nodiscard]] CBasePin* XySubFilter::GetPin(const int n)
{
    CAutoLock cAutoLock(&m_csFilter);
    if (m_workaround_mpc_hc)
    {
        return nullptr;
    }

    if ((n >= 0) && (n < static_cast<int>(m_pSubtitleInputPin.GetCount())))
    {
        return m_pSubtitleInputPin[n];
    }

    return nullptr;
}

[[nodiscard]] int XySubFilter::GetPinCount()
{
    CAutoLock cAutoLock(&m_csFilter);
    if (m_workaround_mpc_hc)
    {
        return 0;
    }

    return m_pSubtitleInputPin.GetCount();
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::JoinFilterGraph(IFilterGraph* pGraph, const LPCWSTR pName)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(this) << " pGraph:" << reinterpret_cast<void*>(pGraph));
    if (!pGraph)
    {
        CComPtr<ISubRenderConsumer> consumer;
        {
            CAutoLock lock(&m_csFilter);
            consumer = m_consumer;
        }
        if (consumer)
        {
            if (FAILED(consumer->Disconnect()))
            {
                XY_LOG_ERROR("Failed to disconnect consumer");
            }
            CAutoLock lock(&m_csFilter);
            m_filter_info_string = m_xy_str_opt[STRING_NAME];
            CAutoLock cConsumerLock(&m_csConsumer);
            m_consumer = nullptr;
        }
        ::DeleteSystray(&m_hSystrayThread, &m_tbid);
        CAutoLock lock(&m_csFilter);
        m_workaround_mpc_hc = false;
        m_not_first_pause = false;
        return __super::JoinFilterGraph(pGraph, pName);
    }

    bool getRidOfVSFilter{ false };
    bool acceptEmbedded{ false };
    {
        CAutoLock lock(&m_csFilter);
        getRidOfVSFilter = m_xy_bool_opt[BOOL_GET_RID_OF_VSFILTER];
        acceptEmbedded = (m_xy_int_opt[INT_LOAD_SETTINGS_LEVEL] == LOADLEVEL_ALWAYS) ||
                         ((m_xy_int_opt[INT_LOAD_SETTINGS_LEVEL] != LOADLEVEL_DISABLED) && m_xy_bool_opt[BOOL_LOAD_SETTINGS_EMBEDDED]);
    }

    bool found_vsfilter{ false };
    BeginEnumFilters(pGraph, pEF, pBF)
    {
        if (pBF != static_cast<IBaseFilter*>(this))
        {
            if (CComQIPtr<IXySubFilterGraphMutex>(pBF))
            {
                return E_FAIL;
            }
            CLSID clsid;
            pBF->GetClassID(&clsid);
            if ((clsid == __uuidof(CDirectVobSubFilter)) || (clsid == __uuidof(CDirectVobSubFilter2)))
            {
                XY_LOG_INFO("I see VSFilter");
                if (!getRidOfVSFilter)
                {
                    XY_LOG_INFO("We do NOT want to get rid of VSFilter");
                    return E_FAIL;
                }
                found_vsfilter = true;
            }
        }
    }
    EndEnumFilters;

    bool workaroundMpcHc{ false };
    const bool under_mpc_hc{ (theApp.m_AppName.MakeLower().Find(_T("mpc-hc"), 0) == 0) };
    if (under_mpc_hc)
    {
        bool found_sub_pin{ false };
        CComPtr<IBaseFilter> pBF;
        if (acceptEmbedded)
        {
            for (int i{ 0 }, n{ static_cast<int>(m_known_source_filters_guid.GetCount()) }; i < n; ++i)
            {
                if ((pBF = FindFilter(m_known_source_filters_guid[i], pGraph)))
                {
                    break;
                }
            }
            BeginEnumPins(pBF, pEP, pPin)
            {
                BeginEnumMediaTypes(pPin, pEM, pmt)
                {
                    if ((pmt->majortype == MEDIATYPE_Text) || (pmt->majortype == MEDIATYPE_Subtitle))
                    {
                        found_sub_pin = true;
                        break;
                    }
                }
                EndEnumMediaTypes(pmt);
                if (found_sub_pin)
                {
                    break;
                }
            }
            EndEnumPins
        }
        workaroundMpcHc = !found_sub_pin;
    }

    HRESULT hr{ NOERROR };
    {
        CAutoLock lock(&m_csFilter);
        m_workaround_mpc_hc = workaroundMpcHc;
        hr = __super::JoinFilterGraph(pGraph, pName);
    }
    if (FAILED(hr))
    {
        XY_LOG_ERROR("Failed to join filter graph");
        return hr;
    }
    if (found_vsfilter)
    {
        hr = GetRidOfVSFilter();
        if (FAILED(hr))
        {
            XY_LOG_FATAL("Failed to get rid of VSFilter");
            return E_FAIL;
        }
    }
    static_cast<void>(LoadExternalSubtitle(pGraph));
    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::QueryFilterInfo(FILTER_INFO* pInfo)
{
    CheckPointer(pInfo, E_POINTER);
    ValidateReadWritePtr(pInfo, sizeof(FILTER_INFO));

    CAutoLock cAutoLock(&m_csFilter);
    const HRESULT hr{ __super::QueryFilterInfo(pInfo) };
    if (SUCCEEDED(hr))
    {
        wcscpy_s(pInfo->achName, countof(pInfo->achName) - 1, m_filter_info_string.GetString());
    }
    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Run(const REFERENCE_TIME tStart)
{
    // CBaseFilter::Run calls Pause under m_csFilter when starting from stopped.
    // Prepare the graph before entering the base class's locked transition.
    bool stopped{ false };
    {
        CAutoLock lock(&m_csFilter);
        stopped = m_State == State_Stopped;
    }
    if (stopped)
    {
        const HRESULT pauseHr{ Pause() };
        if (FAILED(pauseHr))
        {
            return pauseHr;
        }
    }
    const HRESULT hr{ CBaseFilter::Run(tStart) };
    // On a plain resume stream time continues from where it paused; after a seek
    // or rate change, even one done while paused, it restarts from zero.
    CRefTime now;
    if (SUCCEEDED(hr) && SUCCEEDED(StreamTime(now)) && ((now <= 0) || (now < (m_paused_stream_time - 1000000))))
    {
        UpdateSegment();
    }
    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Pause()
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(this));
    // Players stop the graph to seek or change the rate; frames are requested
    // before Run, so pick up the new segment here.
    bool stopped{ false };
    {
        CAutoLock lock(&m_csFilter);
        stopped = m_State == State_Stopped;
    }
    if (stopped)
    {
        UpdateSegment();
    }

    CComPtr<IFilterGraph> graph;
    bool loadEmbedded{ false };
    bool hasStreams{ false };
    bool firstPause{ false };
    {
        CAutoLock lock(&m_csFilter);
        CRefTime now;
        if ((m_State == State_Running) && SUCCEEDED(StreamTime(now)))
        {
            m_paused_stream_time = now;
        }
        firstPause = !m_not_first_pause;
        if (firstPause)
        {
            m_not_first_pause = true;
            graph = m_pGraph;
            loadEmbedded = DirectVobSubImpl::IsPotPlayerProcess() && IsEmbeddedLoadEnabled();
            hasStreams = (m_pSubStreams.GetCount() > 0) || (m_xy_int_opt[INT_LOAD_SETTINGS_LEVEL] == LOADLEVEL_ALWAYS);
        }
    }

    HRESULT hr{ NOERROR };
    if (firstPause)
    {
        // An embedded-only file may have no streams here yet. Leave PotPlayer's subtitles
        // alone unless we have a consumer that can display them.
        if (graph && (hasStreams || (loadEmbedded && DirectVobSubImpl::HasSubtitleOutputPin(graph))))
        {
            hr = FindAndConnectConsumer(graph);
            bool connected{ false };
            {
                CAutoLock lock(&m_csFilter);
                connected = m_consumer != nullptr;
            }
            if (FAILED(hr) || !connected)
            {
                CAutoLock lock(&m_csFilter);
                m_filter_info_string.Format(L"%s (=> !!!)", m_xy_str_opt[STRING_NAME].GetString());
                XY_LOG_ERROR("Failed when find and connect consumer");
            }
            else if (loadEmbedded)
            {
                ConnectPotPlayerSubtitlePins();
            }
        }
        if (SUCCEEDED(hr))
        {
            hr = StartStreaming();
            if (FAILED(hr))
            {
                XY_LOG_ERROR("Failed to StartStreaming." << XY_LOG_VAR_2_STR(hr));
                return hr;
            }
        }
    }
    return CBaseFilter::Pause();
}

// Only valid while stream time is zero, i.e. at the start of a segment.
void XySubFilter::UpdateSegment()
{
    CComPtr<IFilterGraph> graph;
    {
        CAutoLock lock(&m_csFilter);
        graph = m_pGraph;
    }
    // Query the graph without holding m_csFilter: it may call into the renderer,
    // whose threads take m_csFilter in RequestFrame.
    const CComQIPtr<IMediaSeeking> seeking{ graph };
    LONGLONG pos;
    double rate;
    if (!seeking || FAILED(seeking->GetRate(&rate)) || (rate <= 0) || FAILED(seeking->GetCurrentPosition(&pos)))
    {
        return;
    }
    CAutoLock lock(&m_csFilter);
    m_segment_start = pos;
    m_playback_rate = rate;
    m_paused_stream_time = 0;
}

//
// XyOptionsImpl
//

[[nodiscard]] HRESULT XySubFilter::OnOptionChanged(const unsigned field)
{
    HRESULT hr{ DirectVobSubImpl::OnOptionChanged(field) };
    if (FAILED(hr))
    {
        return hr;
    }
    switch (field)
    {
    case SIZE_ASS_PLAY_RESOLUTION:
    case SIZE_USER_SPECIFIED_LAYOUT_SIZE:
    case DOUBLE_FPS:
    case BOOL_SUB_FRAME_USE_DST_ALPHA:
        ++m_context_id;
        InvalidateSubtitle();
        break;
    case STRING_FILE_NAME:
        if (!Open())
        {
            m_xy_str_opt[STRING_FILE_NAME].Empty();
            hr = E_FAIL;
            break;
        }
        if (!m_consumer && !m_fLoading)
        {
            if (FAILED(FindAndConnectConsumer(m_pGraph)))
            {
                XY_LOG_INFO("Failed when find and connect consumer");
            }
        }
        ++m_context_id;
        break;
    case BOOL_OVERRIDE_PLACEMENT:
    case SIZE_PLACEMENT_PERC:
    case BOOL_FORCE_DEFAULT_STYLE:
        ++m_context_id;
        UpdateSubtitle(false);
        break;
    case BOOL_HIDE_SUBTITLES:
        UpdateSubtitle(false);
        break;
    case BOOL_VOBSUBSETTINGS_ONLY_SHOW_FORCED_SUBS: {
        ++m_context_id;
        for (POSITION pos{ m_pSubStreams.GetHeadPosition() }; pos != nullptr;)
        {
            const CComPtr<ISubStream> pSubStream{ m_pSubStreams.GetNext(pos) };
            if (CVobSubSettings* const pVSS{ dynamic_cast<CVobSubSettings*>(pSubStream.p) })
            {
                pVSS->m_fOnlyShowForcedSubs = m_xy_bool_opt[BOOL_VOBSUBSETTINGS_ONLY_SHOW_FORCED_SUBS];
            }
        }
        if (m_last_requested != -1)
        {
            XY_LOG_WARN("Some subtitle frames are cached already!");
            m_last_requested = -1;
        }
        InvalidateSubtitle();
    }
    break;
    case BOOL_VOBSUBSETTINGS_BUFFER:
    case BOOL_VOBSUBSETTINGS_POLYGONIZE:
    case BIN2_TEXT_SETTINGS:
    case BIN2_SUBTITLE_TIMING:
        ++m_context_id;
        if (m_last_requested != -1)
        {
            XY_LOG_WARN("Some subtitle frames are cached already!");
            m_last_requested = -1;
        }
        InvalidateSubtitle();
        break;
    case INT_RGB_OUTPUT_TV_LEVEL:
    case INT_COLOR_SPACE:
    case INT_YUV_RANGE:
        UpdateSubtitle(false);
        ++m_context_id;
        break;
    case INT_TEXT_RENDERER_MODE: {
        const TextRendererMode mode{ NormalizeTextRendererMode(m_xy_int_opt[INT_TEXT_RENDERER_MODE]) };
        m_xy_int_opt[INT_TEXT_RENDERER_MODE] = static_cast<int>(mode);
        for (POSITION pos{ m_pSubStreams.GetHeadPosition() }; pos != nullptr;)
        {
            const CComPtr<ISubStream> pSubStream{ m_pSubStreams.GetNext(pos) };
            if (CRenderedTextSubtitle * rts{ dynamic_cast<CRenderedTextSubtitle*>(pSubStream.p) })
            {
                rts->SetTextRendererMode(mode);
            }
        }
        InvalidateSubtitle();
        ++m_context_id;
        break;
    }
    case INT_OVERLAY_CACHE_MAX_ITEM_NUM:
        static_cast<void>(CacheManager::GetOverlayMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_SCAN_LINE_DATA_CACHE_MAX_ITEM_NUM:
        static_cast<void>(CacheManager::GetScanLineData2MruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_PATH_DATA_CACHE_MAX_ITEM_NUM:
        static_cast<void>(CacheManager::GetPathDataMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_OVERLAY_NO_BLUR_CACHE_MAX_ITEM_NUM:
        static_cast<void>(CacheManager::GetOverlayNoBlurMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_BITMAP_MRU_CACHE_ITEM_NUM:
        static_cast<void>(CacheManager::GetBitmapMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_CLIPPER_MRU_CACHE_ITEM_NUM:
        static_cast<void>(CacheManager::GetClipperAlphaMaskMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_TEXT_INFO_CACHE_ITEM_NUM:
        static_cast<void>(CacheManager::GetTextInfoCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_ASS_TAG_LIST_CACHE_ITEM_NUM:
        static_cast<void>(CacheManager::GetAssTagListMruCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_SUBPIXEL_VARIANCE_CACHE_ITEM_NUM:
        static_cast<void>(CacheManager::GetSubpixelVarianceCache()->SetMaxItemNum(m_xy_int_opt[field]));
        break;
    case INT_MAX_CACHE_SIZE_MB: {
        std::size_t max_size{ static_cast<std::size_t>(m_xy_int_opt[INT_MAX_CACHE_SIZE_MB] >= 0 ? m_xy_int_opt[INT_MAX_CACHE_SIZE_MB] : m_xy_int_opt[INT_AUTO_MAX_CACHE_SIZE_MB]) };
        max_size = max_size < (SIZE_MAX >> 20) ? (max_size << 20) : SIZE_MAX;
        CRenderedTextSubtitle::SetMaxCacheSize(max_size);
    }
    break;
    case INT_SUBPIXEL_POS_LEVEL:
        static_cast<void>(SubpixelPositionControler::GetGlobalControler().SetSubpixelLevel(static_cast<SubpixelPositionControler::SUBPIXEL_LEVEL>(m_xy_int_opt[field])));
        ++m_context_id;
        break;
    case INT_LAYOUT_SIZE_OPT:
        ++m_context_id;
        InvalidateSubtitle();
        break;
    case INT_MAX_BITMAP_COUNT2:
        hr = E_INVALIDARG;
        break;
    case INT_SELECTED_LANGUAGE:
    case BIN2_CUR_STYLES:
        UpdateSubtitle(false);
        ++m_context_id;
        break;
    }

    return hr;
}

[[nodiscard]] HRESULT XySubFilter::DoGetField(unsigned field, void* value)
{
    HRESULT hr{ NOERROR };
    switch (field)
    {
    case STRING_NAME:
    case STRING_VERSION:
        // they're read only, no need to lock
        hr = XyOptionsImpl::DoGetField(field, value);
        break;
    case STRING_YUV_MATRIX:
    case STRING_OUTPUT_LEVELS:
    case BOOL_COMBINE_BITMAPS:
    case BOOL_IS_MOVABLE:
    case BOOL_IS_BITMAP:
    case BOOL_SUB_FRAME_USE_DST_ALPHA: {
        CAutoLock cAutolock(&m_csProviderFields); // do NOT hold m_csSubLock so that it is faster
        hr = XyOptionsImpl::DoGetField(field, value);
    }
    break;
    case INT_LANGUAGE_COUNT: {
        CAutoLock cAutoLock(&m_csFilter);
        UpdateLanguageCount();
        hr = DirectVobSubImpl::DoGetField(field, value);
    }
    break;
    case INT_MAX_BITMAP_COUNT2: {
        CAutoLock cAutoLock(&m_csFilter);
        if (m_xy_bool_opt[BOOL_COMBINE_BITMAPS])
        {
            *reinterpret_cast<int*>(value) = 1;
        }
        else
        {
            *reinterpret_cast<int*>(value) = m_xy_int_opt[INT_MAX_BITMAP_COUNT];
        }
    }
    break;
    case INT_CUR_STYLES_COUNT: {
        CAutoLock cAutoLock(&m_csFilter);
        if (dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) != nullptr)
        {
            hr = S_OK;
            CRenderedTextSubtitle* const rts{ dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) };
            *reinterpret_cast<int*>(value) = rts->m_styles.GetCount();
        }
        else
        {
            hr = S_FALSE;
            *reinterpret_cast<int*>(value) = 0;
        }
    }
    break;
    default:
        hr = DirectVobSubImpl::DoGetField(field, value);
        break;
    }
    return hr;
}

//
// IXyOptions
//

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::XyGetString(const unsigned field, LPWSTR* value, int* chars)
{
    switch (field)
    {
    case STRING_CONNECTED_CONSUMER: {
        CAutoLock cAutoLock(&m_csConsumer);
        if (m_consumer)
        {
            return m_consumer->GetString("name", value, chars);
        }
    }

    break;
    case STRING_CONSUMER_VERSION: {
        CAutoLock cAutoLock(&m_csConsumer);
        if (m_consumer)
        {
            return m_consumer->GetString("version", value, chars);
        }
    }
    break;
    }
    return DirectVobSubImpl::XyGetString(field, value, chars);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::XySetBool(const unsigned field, const bool value)
{
    switch (field)
    {
    case BOOL_COMBINE_BITMAPS:
    case BOOL_SUB_FRAME_USE_DST_ALPHA: {
        CAutoLock cAutolock1(&m_csFilter);
        CAutoLock cAutolock2(&m_csProviderFields);
        return XyOptionsImpl::XySetBool(field, value);
    }
    break;
    case BOOL_ALLOW_MOVING: {
        CAutoLock cAutolock1(&m_csFilter);
        CRenderedTextSubtitle* const rts{ dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) };
        if (rts)
        {
            m_xy_bool_opt[BOOL_IS_MOVABLE] = ((rts->IsMovable()) && ((rts->IsSimple()) || (value)));
        }
    }
    break;
    }
    return DirectVobSubImpl::XySetBool(field, value);
}

//
// DirectVobSubImpl
//
[[nodiscard]] HRESULT XySubFilter::GetCurStyles(SubStyle sub_style[], const int count)
{
    CAutoLock cAutoLock(&m_csFilter);
    if (dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) != nullptr)
    {
        CRenderedTextSubtitle* const rts{ dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) };
        if (static_cast<std::size_t>(count) != rts->m_styles.GetCount())
        {
            return E_INVALIDARG;
        }
        POSITION pos{ rts->m_styles.GetStartPosition() };
        int i{ 0 };
        while (pos)
        {
            CSTSStyleMap::CPair* const pair{ rts->m_styles.GetNext(pos) };
            if (!pair)
            {
                return E_FAIL;
            }
            if (static_cast<std::size_t>(pair->m_key.GetLength()) >= countof(sub_style[0U].name))
            {
                return ERROR_BUFFER_OVERFLOW;
            }
            wcscpy_s(sub_style[i].name, pair->m_key.GetString());
            if (sub_style[i].style)
            {
                *reinterpret_cast<STSStyle*>((sub_style[i].style)) = *pair->m_value;
            }
            ++i;
        }
    }
    else
    {
        return S_FALSE;
    }
    return S_OK;
}

[[nodiscard]] HRESULT XySubFilter::SetCurStyles(const SubStyle sub_style[], const int count)
{
    HRESULT hr{ NOERROR };
    CAutoLock cAutoLock(&m_csFilter);
    if (dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) != nullptr)
    {
        CRenderedTextSubtitle* const rts{ dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) };
        if (static_cast<std::size_t>(count) != rts->m_styles.GetCount())
        {
            return E_INVALIDARG;
        }
        for (int i{ 0 }; i < count; ++i)
        {
            if (!rts->m_styles.Lookup(sub_style[i].name))
            {
                return E_FAIL;
            }
        }
        bool changed{ false };
        for (int i{ 0 }; i < count; ++i)
        {
            STSStyle* style{ nullptr };
            rts->m_styles.Lookup(sub_style[i].name, style);
            ASSERT(style);
            if (sub_style[i].style)
            {
                *style = *static_cast<STSStyle*>(sub_style[i].style);
                changed = true;
            }
        }
        if (changed)
        {
            hr = OnOptionChanged(BIN2_CUR_STYLES);
        }
    }
    else
    {
        return E_FAIL;
    }
    return hr;
}

//
// IDirectVobSub
//
[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::get_LanguageName(const int iLanguage, WCHAR** ppName)
{
    HRESULT hr{ DirectVobSubImpl::get_LanguageName(iLanguage, ppName) };

    if (!ppName)
    {
        return E_POINTER;
    }

    if (hr == NOERROR)
    {
        CAutoLock cAutolock(&m_csFilter);

        hr = E_INVALIDARG;

        int i{ iLanguage };

        POSITION pos{ m_pSubStreams.GetHeadPosition() };
        while ((i >= 0) && pos)
        {
            const CComPtr<ISubStream> pSubStream{ m_pSubStreams.GetNext(pos) };

            if (i < pSubStream->GetStreamCount())
            {
                pSubStream->GetStreamInfo(i, ppName, nullptr);
                hr = NOERROR;
                break;
            }

            i -= pSubStream->GetStreamCount();
        }
    }

    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::get_CachesInfo(CachesInfo* caches_info)
{
    XY_LOG_INFO(caches_info);
    CheckPointer(caches_info, S_FALSE);
    CAutoLock cAutolock(&m_csFilter);

    caches_info->path_cache_cur_item_num = CacheManager::GetPathDataMruCache()->GetCurItemNum();
    caches_info->path_cache_hit_count = CacheManager::GetPathDataMruCache()->GetCacheHitCount();
    caches_info->path_cache_query_count = CacheManager::GetPathDataMruCache()->GetQueryCount();
    caches_info->scanline_cache2_cur_item_num = CacheManager::GetScanLineData2MruCache()->GetCurItemNum();
    caches_info->scanline_cache2_hit_count = CacheManager::GetScanLineData2MruCache()->GetCacheHitCount();
    caches_info->scanline_cache2_query_count = CacheManager::GetScanLineData2MruCache()->GetQueryCount();
    caches_info->non_blur_cache_cur_item_num = CacheManager::GetOverlayNoBlurMruCache()->GetCurItemNum();
    caches_info->non_blur_cache_hit_count = CacheManager::GetOverlayNoBlurMruCache()->GetCacheHitCount();
    caches_info->non_blur_cache_query_count = CacheManager::GetOverlayNoBlurMruCache()->GetQueryCount();
    caches_info->overlay_cache_cur_item_num = CacheManager::GetOverlayMruCache()->GetCurItemNum();
    caches_info->overlay_cache_hit_count = CacheManager::GetOverlayMruCache()->GetCacheHitCount();
    caches_info->overlay_cache_query_count = CacheManager::GetOverlayMruCache()->GetQueryCount();

    caches_info->bitmap_cache_cur_item_num = CacheManager::GetBitmapMruCache()->GetCurItemNum();
    caches_info->bitmap_cache_hit_count = CacheManager::GetBitmapMruCache()->GetCacheHitCount();
    caches_info->bitmap_cache_query_count = CacheManager::GetBitmapMruCache()->GetQueryCount();

    caches_info->interpolate_cache_cur_item_num = CacheManager::GetSubpixelVarianceCache()->GetCurItemNum();
    caches_info->interpolate_cache_hit_count = CacheManager::GetSubpixelVarianceCache()->GetCacheHitCount();
    caches_info->interpolate_cache_query_count = CacheManager::GetSubpixelVarianceCache()->GetQueryCount();
    caches_info->text_info_cache_cur_item_num = CacheManager::GetTextInfoCache()->GetCurItemNum();
    caches_info->text_info_cache_hit_count = CacheManager::GetTextInfoCache()->GetCacheHitCount();
    caches_info->text_info_cache_query_count = CacheManager::GetTextInfoCache()->GetQueryCount();

    caches_info->word_info_cache_cur_item_num = CacheManager::GetAssTagListMruCache()->GetCurItemNum();
    caches_info->word_info_cache_hit_count = CacheManager::GetAssTagListMruCache()->GetCacheHitCount();
    caches_info->word_info_cache_query_count = CacheManager::GetAssTagListMruCache()->GetQueryCount();

    caches_info->scanline_cache_cur_item_num = CacheManager::GetScanLineDataMruCache()->GetCurItemNum();
    caches_info->scanline_cache_hit_count = CacheManager::GetScanLineDataMruCache()->GetCacheHitCount();
    caches_info->scanline_cache_query_count = CacheManager::GetScanLineDataMruCache()->GetQueryCount();

    caches_info->overlay_key_cache_cur_item_num = CacheManager::GetOverlayNoOffsetMruCache()->GetCurItemNum();
    caches_info->overlay_key_cache_hit_count = CacheManager::GetOverlayNoOffsetMruCache()->GetCacheHitCount();
    caches_info->overlay_key_cache_query_count = CacheManager::GetOverlayNoOffsetMruCache()->GetQueryCount();

    caches_info->clipper_cache_cur_item_num = CacheManager::GetClipperAlphaMaskMruCache()->GetCurItemNum();
    caches_info->clipper_cache_hit_count = CacheManager::GetClipperAlphaMaskMruCache()->GetCacheHitCount();
    caches_info->clipper_cache_query_count = CacheManager::GetClipperAlphaMaskMruCache()->GetQueryCount();

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::get_XyFlyWeightInfo(XyFlyWeightInfo* xy_fw_info)
{
    XY_LOG_INFO(xy_fw_info);
    CheckPointer(xy_fw_info, S_FALSE);
    CAutoLock cAutolock(&m_csFilter);

    xy_fw_info->xy_fw_string_w.cur_item_num = XyFwStringW::GetCacher()->GetCurItemNum();
    xy_fw_info->xy_fw_string_w.hit_count = XyFwStringW::GetCacher()->GetCacheHitCount();
    xy_fw_info->xy_fw_string_w.query_count = XyFwStringW::GetCacher()->GetQueryCount();

    xy_fw_info->xy_fw_grouped_draw_items_hash_key.cur_item_num = XyFwGroupedDrawItemsHashKey::GetCacher()->GetCurItemNum();
    xy_fw_info->xy_fw_grouped_draw_items_hash_key.hit_count = XyFwGroupedDrawItemsHashKey::GetCacher()->GetCacheHitCount();
    xy_fw_info->xy_fw_grouped_draw_items_hash_key.query_count = XyFwGroupedDrawItemsHashKey::GetCacher()->GetQueryCount();

    return S_OK;
}

//
// IDirectVobSub2
//
[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::put_TextSettings(STSStyle* pDefStyle)
{
    XY_LOG_INFO(pDefStyle);
    const HRESULT hr{ DirectVobSubImpl::put_TextSettings(pDefStyle) };

    if (hr == NOERROR)
    {
        UpdateSubtitle(false);
    }

    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::put_AspectRatioSettings(CSimpleTextSubtitle::EPARCompensationType* ePARCompensationType)
{
    return E_NOTIMPL;
}

//
// ISpecifyPropertyPages
//
[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::GetPages(CAUUID* pPages)
{
    XY_LOG_INFO(pPages);
    CheckPointer(pPages, E_POINTER);

    pPages->cElems = 5;
    pPages->pElems = reinterpret_cast<GUID*>(CoTaskMemAlloc(sizeof(GUID) * pPages->cElems));

    if (pPages->pElems == nullptr)
    {
        return E_OUTOFMEMORY;
    }

    int i{ 0 };
    pPages->pElems[i++] = __uuidof(CXySubFilterMainPPage);
    pPages->pElems[i++] = __uuidof(CXySubFilterMorePPage);
    pPages->pElems[i++] = __uuidof(CXySubFilterTimingPPage);
    pPages->pElems[i++] = __uuidof(CXySubFilterPathsPPage);
    pPages->pElems[i++] = __uuidof(CXySubFilterAboutPPage);

    return NOERROR;
}

//
// IAMStreamSelect
//
[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Count(DWORD* pcStreams)
{
    XY_LOG_INFO(pcStreams);
    if (!pcStreams)
    {
        return E_POINTER;
    }

    *pcStreams = 0;

    int nLangs{ 0 };
    if (SUCCEEDED(get_LanguageCount(&nLangs)))
    {
        (*pcStreams) += nLangs;
    }

    (*pcStreams) += 2; // enable disable force_default_style

    // fix me: support subtitle flipping
    //(*pcStreams) += 2; // normal flipped

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Enable(const long lIndex, const DWORD dwFlags)
{
    CAutoLock cAutolock(&m_csFilter);
    XY_LOG_INFO(XY_LOG_VAR_2_STR(lIndex) << XY_LOG_VAR_2_STR(dwFlags));
    HRESULT hr{ NOERROR };
    if (!(dwFlags & AMSTREAMSELECTENABLE_ENABLE))
    {
        return E_NOTIMPL;
    }

    int nLangs{ 0 };
    hr = get_LanguageCount(&nLangs);
    CHECK_N_LOG(hr, "Failed to get option");

    if (!((lIndex >= 0) && (lIndex < nLangs + 2 /* +2 fix me: support subtitle flipping */)))
    {
        return E_INVALIDARG;
    }

    const int i{ lIndex - 1 };

    if (i == -1) // we need this because when loading something stupid media player pushes the first stream it founds, which is "enable" in our case
    {
        if (!m_fLoading)
        {
            hr = put_HideSubtitles(false);
        }
        else
        {
            // fix me: support even when loading
            XY_LOG_ERROR("Do NOT do this when we are loading");
            return E_FAIL;
        }
    }
    else if ((i >= 0) && (i < nLangs))
    {
        hr = put_HideSubtitles(false);
        CHECK_N_LOG(hr, "Failed to set option");
        hr = put_SelectedLanguage(i);
        CHECK_N_LOG(hr, "Failed to set option");

        WCHAR* pName{ nullptr };
        hr = get_LanguageName(i, &pName);
        if (SUCCEEDED(hr))
        {
            UpdatePreferedLanguages(CString(pName));
            if (pName)
            {
                CoTaskMemFree(pName);
            }
        }
    }
    else if (i == nLangs)
    {
        if (!m_fLoading)
        {
            hr = put_HideSubtitles(true);
        }
        else
        {
            XY_LOG_ERROR("Do NOT do this when we are loading");
            return E_FAIL;
        }
    }
    else if ((i == nLangs + 1) || (i == nLangs + 2))
    {
        if (!m_fLoading)
        {
            hr = put_Flip(i == nLangs + 2, m_xy_bool_opt[BOOL_FLIP_SUBTITLE]);
        }
        else
        {
            XY_LOG_ERROR("Do NOT do this when we are loading");
            return E_FAIL;
        }
    }
    CHECK_N_LOG(hr, "Failed " << XY_LOG_VAR_2_STR(lIndex) << XY_LOG_VAR_2_STR(dwFlags));
    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Info(const long lIndex, AM_MEDIA_TYPE** ppmt, DWORD* pdwFlags, LCID* plcid, DWORD* pdwGroup, WCHAR** ppszName, IUnknown** ppObject, IUnknown** ppUnk)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(lIndex) << XY_LOG_VAR_2_STR(ppmt)
                                         << XY_LOG_VAR_2_STR(pdwFlags) << XY_LOG_VAR_2_STR(plcid) << XY_LOG_VAR_2_STR(pdwGroup) << XY_LOG_VAR_2_STR(ppszName)
                                         << XY_LOG_VAR_2_STR(ppObject) << XY_LOG_VAR_2_STR(ppUnk));
    HRESULT hr{ NOERROR };
    AFX_MANAGE_STATE(AfxGetStaticModuleState());
    const int FLAG_CMD{ 1 };
    const int FLAG_EXTERNAL_SUB{ 2 };
    const int FLAG_PICTURE_CMD{ 4 };
    const int FLAG_VISIBILITY_CMD{ 8 };

    const int GROUP_NUM_BASE{ 0x648E40 }; // random number

    int nLangs{ 0 };
    hr = get_LanguageCount(&nLangs);
    CHECK_N_LOG(hr, "Failed to get option");

    if (!((lIndex >= 0) && (lIndex < nLangs + 2 /* +2 fix me: support subtitle flipping */)))
    {
        return E_INVALIDARG;
    }

    const int i{ lIndex - 1 };

    if (ppmt != nullptr)
    {
        // fix me: not supported yet
        *ppmt = nullptr;
        return E_INVALIDARG;
    }

    if (pdwFlags)
    {
        *pdwFlags = 0;

        if (((i == -1) && !m_xy_bool_opt[BOOL_HIDE_SUBTITLES]) || ((i >= 0) && (i < nLangs) && (i == m_xy_int_opt[INT_SELECTED_LANGUAGE])) || ((i == nLangs) && m_xy_bool_opt[BOOL_HIDE_SUBTITLES]) || ((i == nLangs + 1) && !m_xy_bool_opt[BOOL_FLIP_PICTURE]) || ((i == nLangs + 2) && m_xy_bool_opt[BOOL_FLIP_PICTURE]))
        {
            *pdwFlags |= AMSTREAMSELECTINFO_ENABLED;
        }
    }

    if (plcid)
    {
        *plcid = 0;
    }

    if (pdwGroup)
    {
        *pdwGroup = GROUP_NUM_BASE;
        if (i == -1)
        {
            *pdwGroup = GROUP_NUM_BASE | FLAG_CMD | FLAG_VISIBILITY_CMD;
        }
        else if ((i >= 0) && (i < nLangs))
        {
            bool isEmbedded{ false };
            hr = GetIsEmbeddedSubStream(i, &isEmbedded);
            ASSERT(SUCCEEDED(hr));
            if (isEmbedded)
            {
                *pdwGroup = GROUP_NUM_BASE & ~(FLAG_CMD | FLAG_EXTERNAL_SUB);
            }
            else
            {
                *pdwGroup = (GROUP_NUM_BASE & ~FLAG_CMD) | FLAG_EXTERNAL_SUB;
            }
        }
        else if (i == nLangs)
        {
            *pdwGroup = GROUP_NUM_BASE | FLAG_CMD | FLAG_VISIBILITY_CMD;
        }
        else if (i == nLangs + 1)
        {
            *pdwGroup = GROUP_NUM_BASE | FLAG_CMD | FLAG_PICTURE_CMD;
        }
        else if (i == nLangs + 2)
        {
            *pdwGroup = GROUP_NUM_BASE | FLAG_CMD | FLAG_PICTURE_CMD;
        }
    }

    if (ppszName)
    {
        *ppszName = nullptr;

        CStringW str;
        if (i == -1)
        {
            str = ResStr(IDS_M_SHOWSUBTITLES);
        }
        else if ((i >= 0) && (i < nLangs))
        {
            hr = get_LanguageName(i, ppszName);
            CHECK_N_LOG(hr, "Failed to get option");
        }
        else if (i == nLangs)
        {
            str = ResStr(IDS_M_HIDESUBTITLES);
        }
        else if (i == nLangs + 1)
        {
            str = ResStr(IDS_M_ORIGINALPICTURE);
        }
        else if (i == nLangs + 2)
        {
            str = ResStr(IDS_M_FLIPPEDPICTURE);
        }

        if (!str.IsEmpty())
        {
            *ppszName = reinterpret_cast<WCHAR*>(CoTaskMemAlloc((str.GetLength() + 1) * sizeof(WCHAR)));
            if (*ppszName == nullptr)
            {
                return S_FALSE;
            }
            wcscpy_s(*ppszName, str.GetLength() + 1, str);
        }
    }

    if (ppObject != nullptr)
    {
        *ppObject = nullptr;
        return E_INVALIDARG;
    }

    if (ppUnk != nullptr)
    {
        *ppUnk = nullptr;
        return E_INVALIDARG;
    }

    return hr;
}

//
// FRD
//
void XySubFilter::SetupFRD(CStringArray& paths, CAtlArray<HANDLE>& handles)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(paths.GetCount()) << XY_LOG_VAR_2_STR(handles.GetCount()));
    CAutoLock cAutolock(&m_csFilter);

    for (unsigned i{ 2U }; i < handles.GetCount(); ++i)
    {
        FindCloseChangeNotification(handles[i]);
    }

    paths.RemoveAll();
    handles.RemoveAll();

    handles.Add(m_frd.EndThreadEvent);
    handles.Add(m_frd.RefreshEvent);

    m_frd.mtime.SetCount(m_frd.files.GetCount());

    POSITION pos{ m_frd.files.GetHeadPosition() };
    for (unsigned i{ 0U }; pos; ++i)
    {
        CString fn{ m_frd.files.GetNext(pos) };

        CFileStatus status;
        if (CFileGetStatus(fn, status))
        {
            m_frd.mtime[i] = status.m_mtime;
        }

        fn.Replace('\\', '/');
        fn = fn.Left(fn.ReverseFind('/') + 1);

        bool fFound{ false };

        for (int j{ 0 }; !fFound && (j < paths.GetCount()); ++j)
        {
            if (paths[j] == fn)
            {
                fFound = true;
            }
        }

        if (!fFound)
        {
            paths.Add(fn);

            const HANDLE h{ FindFirstChangeNotification(fn, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME) };
            if (h != INVALID_HANDLE_VALUE)
            {
                handles.Add(h);
            }
        }
    }

    CString media{ m_xy_str_opt[STRING_FILE_NAME] };
    media.Replace('/', '\\');
    const int slash{ media.ReverseFind('\\') };
    if (slash >= 0)
    {
        CString dir{ media.Left(slash + 1) };
        dir.Replace('\\', '/');
        bool fFound{ false };
        for (int j{ 0 }; (!fFound) && (j < paths.GetCount()); ++j)
        {
            if (paths[j] == dir)
            {
                fFound = true;
            }
        }
        if (!fFound)
        {
            paths.Add(dir);
            const HANDLE h{ FindFirstChangeNotification(dir, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME) };
            if (h != INVALID_HANDLE_VALUE)
            {
                handles.Add(h);
            }
        }
    }
}

[[nodiscard]] DWORD XySubFilter::ThreadProc()
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(this));
    SetThreadPriority(m_hThread, THREAD_PRIORITY_LOWEST /*THREAD_PRIORITY_BELOW_NORMAL*/);

    CStringArray paths;
    CAtlArray<HANDLE> handles;

    SetupFRD(paths, handles);
    m_frd.ThreadStartedEvent.Set();
    while (1)
    {
        const DWORD idx{ WaitForMultipleObjects(handles.GetCount(), handles.GetData(), FALSE, INFINITE) };

        if (idx == (WAIT_OBJECT_0 + 0)) // m_frd.hEndThreadEvent
        {
            break;
        }
        if (idx == (WAIT_OBJECT_0 + 1)) // m_frd.hRefreshEvent
        {
            SetupFRD(paths, handles);
        }
        else if ((idx >= (WAIT_OBJECT_0 + 2)) && (idx < (WAIT_OBJECT_0 + handles.GetCount())))
        {
            bool fLocked{ true };
            static_cast<void>(IsSubtitleReloaderLocked(&fLocked));
            if (fLocked)
            {
                continue;
            }

            if (FindNextChangeNotification(handles[idx - WAIT_OBJECT_0]) == FALSE)
            {
                break;
            }

            int j{ 0 };

            POSITION pos{ m_frd.files.GetHeadPosition() };
            for (int i{ 0 }; pos && (j == 0); ++i)
            {
                const CString fn{ m_frd.files.GetNext(pos) };

                CFileStatus status;
                const bool present{ CFileGetStatus(fn, status) == TRUE };
                if (!present)
                {
                    j = 0;
                    break;
                }
                if (m_frd.mtime[i] != status.m_mtime)
                {
                    for (j = 0; j < 10; ++j)
                    {
                        FILE* f{ nullptr };
                        if (!_tfopen_s(&f, fn, _T("rb+")))
                        {
                            std::fclose(f);
                            j = 0;
                            break;
                        }
                        else
                        {
                            Sleep(100);
                            ++j;
                        }
                    }
                }
            }

            if (j > 0)
            {
                SetupFRD(paths, handles);
            }
            else
            {
                Sleep(500);

                POSITION reloadPos{ m_frd.files.GetHeadPosition() };
                for (int i{ 0 }; reloadPos; ++i)
                {
                    CFileStatus status;
                    const CString reloadFile{ m_frd.files.GetNext(reloadPos) };
                    const bool present{ CFileGetStatus(reloadFile, status) == TRUE };
                    if (!present || (m_frd.mtime[i] != status.m_mtime))
                    {
                        static_cast<void>(Open());
                        SetupFRD(paths, handles);
                        break;
                    }
                }
                if (reloadPos == nullptr)
                {
                    CAtlArray<CString> searchPaths;
                    for (int pathIndex{ 0 }; pathIndex < 10; ++pathIndex)
                    {
                        CString tmp;
                        tmp.Format(IDS_RP_PATH, pathIndex);
                        const CString path{ theApp.GetProfileString(ResStr(IDS_R_DEFTEXTPATHES), tmp) };
                        if (!path.IsEmpty())
                        {
                            searchPaths.Add(path);
                        }
                    }
                    CAtlArray<SubFile> found;
                    GetSubFileNames(m_xy_str_opt[STRING_FILE_NAME], searchPaths, m_xy_str_opt[DirectVobSubXyOptions::STRING_LOAD_EXT_LIST], found);
                    bool foundNew{ false };
                    {
                        CAutoLock lock(&m_csFilter);
                        for (std::size_t foundIndex{ 0U }; foundIndex < found.GetCount(); ++foundIndex)
                        {
                            if (!m_frd.files.Find(found[foundIndex].full_file_name))
                            {
                                foundNew = true;
                                break;
                            }
                        }
                    }
                    if (foundNew)
                    {
                        static_cast<void>(Open());
                        SetupFRD(paths, handles);
                    }
                }
            }
        }
        else
        {
            break;
        }
    }

    for (unsigned i{ 2U }; i < handles.GetCount(); ++i)
    {
        FindCloseChangeNotification(handles[i]);
    }

    return 0;
}

//
// ISubRenderProvider
//

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::RequestFrame(REFERENCE_TIME start, REFERENCE_TIME stop, const LPVOID context)
{
    TRACE_RENDERER_REQUEST_TIMING("Look up subpic for start:" << start
                                                              << "(" << ReftimeToCString(start) << ")"
                                                              << " stop:" << stop << "(" << ReftimeToCString(stop) << XY_LOG_VAR_2_STR(static_cast<int>(context)));

    HRESULT hr{ UpdateParamFromConsumer() };
    if (FAILED(hr))
    {
        XY_LOG_ERROR("Failed to get parameters from consumer.");
        return hr;
    }

    CComPtr<ISubRenderConsumer> consumer;
    CComPtr<IXySubRenderFrame> sub_render_frame;
    {
        CAutoLock cAutoLock(&m_csFilter);
        consumer = m_consumer;

        // no, it won't overflow even without normalizing if we use normal parameters
        // (__int64 is enough for about 2000 hours if we multiply it by the max: 65536 as m_SubtitleSpeedMul)
        // anyway, m_SubtitleSpeed and m_SubtitleSpeedDiv parameters are normalized upon read
        REFERENCE_TIME media_start{ start };
        REFERENCE_TIME media_stop{ stop };
        if (m_external_subtitle && (m_playback_rate != 1.0))
        {
            media_start = m_segment_start + static_cast<REFERENCE_TIME>((start - m_segment_start) * m_playback_rate);
            media_stop = m_segment_start + static_cast<REFERENCE_TIME>((stop - m_segment_start) * m_playback_rate);
        }
        start = (media_start - 10000i64 * m_SubtitleDelay) * m_SubtitleSpeedNormalizedMul / m_SubtitleSpeedNormalizedDiv;
        stop = (media_stop - 10000i64 * m_SubtitleDelay) * m_SubtitleSpeedNormalizedMul / m_SubtitleSpeedNormalizedDiv;

        const REFERENCE_TIME now{ start }; // NOTE: It seems that the physically right way is (start + stop) / 2, but...
        m_last_requested = now;

        if (m_sub_provider)
        {
            hr = m_sub_provider->RequestFrame(&sub_render_frame, now);
            if (FAILED(hr))
            {
                XY_LOG_ERROR("Failed to RequestFrame." << XY_LOG_VAR_2_STR(hr));
                return hr;
            }
            if (sub_render_frame)
            {
                sub_render_frame = DEBUG_NEW XySubRenderFrameWrapper2{ sub_render_frame, m_context_id };
#ifdef SUBTITLE_FRAME_DUMP_FILE
                if ((now >= m_dump_subtitle_frame_start_rt) && (now < m_dump_subtitle_frame_end_rt))
                {
                    CStringA dump_file;
                    dump_file.Format("%s%lld", SUBTITLE_FRAME_DUMP_FILE, now);
                    if (m_dump_subtitle_frame_to_txt &&
                        FAILED(DumpSubRenderFrame(sub_render_frame, dump_file.GetString())))
                    {
                        XY_LOG_ERROR("Failed to dump subtitle frame to txt file: " << dump_file.GetString());
                    }
                    CString dump_bitmap{ dump_file };
                    if ((m_dump_subtitle_frame_alpha_channel || m_dump_subtitle_frame_rgb_bmp) &&
                        FAILED(
                            DumpToBitmap(sub_render_frame,
                                         dump_bitmap.GetString(),
                                         m_dump_subtitle_frame_alpha_channel,
                                         m_dump_subtitle_frame_rgb_bmp,
                                         m_dump_subtitle_frame_background_color)))
                    {
                        XY_LOG_ERROR("Failed to dump subtitle frame to file: " << dump_bitmap.GetString());
                    }
                }
#endif
            }
            if (m_xy_bool_opt[BOOL_FLIP_SUBTITLE])
            {
                // fix me:
                ASSERT(0);
            }

            CRenderedTextSubtitle* const rts{ dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) };
            m_xy_bool_opt[BOOL_IS_MOVABLE] = (!rts) || ((rts->IsMovable()) && ((rts->IsSimple()) || (m_xy_bool_opt[BOOL_ALLOW_MOVING])));
        }
    }
    {
        CAutoLock cAutoLock(&m_csFilter);
        if (consumer != m_consumer)
        {
            return VFW_E_WRONG_STATE;
        }
    }
    CAutoLock cAutoLock(&m_csConsumer);
    // fix me: print osd message
    TRACE_RENDERER_REQUEST("Returnning " << XY_LOG_VAR_2_STR(hr) << XY_LOG_VAR_2_STR(sub_render_frame));
    if (!consumer)
    {
        return VFW_E_WRONG_STATE;
    }
    hr = consumer->DeliverFrame(start, stop, context, sub_render_frame);
    return hr;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySubFilter::Disconnect()
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(this));
    // If the consumer also calls provider->Disconnect inside its Disconnect implementation,
    // we won't fall into a dead loop.
    if (!m_disconnect_entered)
    {
        CAutoLock cAutoLock(&m_csFilter);
        m_disconnect_entered = true;
        ASSERT(m_consumer);
        if (m_consumer)
        {
            const HRESULT hr{ m_consumer->Disconnect() };
            if (FAILED(hr))
            {
                XY_LOG_WARN("Failed to disconnect with consumer!");
            }
            CAutoLock cConsumerLock(&m_csConsumer);
            m_consumer = nullptr;
        }
        else
        {
            XY_LOG_ERROR("No consumer connected. It is expected to be called by a consumer!");
        }
        m_filter_info_string = m_xy_str_opt[STRING_NAME];
        m_disconnect_entered = false;
        return S_OK;
    }
    return S_FALSE;
}

//
// XySubFilter
//
void XySubFilter::SetYuvMatrix()
{
    CAutoLock cAutolock(&m_csFilter);
    CAutoLock cAutoLock(&m_csProviderFields);
    m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
    if (dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) != nullptr)
    {
        ColorConvTable::YuvMatrixType yuv_matrix{ ColorConvTable::BT601 };
        ColorConvTable::YuvRangeType yuv_range{ ColorConvTable::RANGE_TV };
        if (m_xy_int_opt[INT_COLOR_SPACE] == DirectVobSubImpl::YuvMatrix_AUTO)
        {
            if (m_video_yuv_matrix_decided_by_sub != ColorConvTable::NONE)
            {
                yuv_matrix = m_video_yuv_matrix_decided_by_sub;
            }
            else
            {
                if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"601") == 0)
                {
                    yuv_matrix = ColorConvTable::BT601;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"709") == 0)
                {
                    yuv_matrix = ColorConvTable::BT709;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(4).CompareNoCase(L"2020") == 0)
                {
                    yuv_matrix = ColorConvTable::BT2020;
                }
                else
                {
                    XY_LOG_WARN(L"Can NOT get useful YUV range from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString());
                    yuv_matrix = ((m_xy_size_opt[SIZE_ORIGINAL_VIDEO].cx > m_bt601Width) ||
                                  (m_xy_size_opt[SIZE_ORIGINAL_VIDEO].cy > m_bt601Height))
                                     ? ColorConvTable::BT709
                                     : ColorConvTable::BT601;
                }
            }
        }
        else
        {
            switch (m_xy_int_opt[INT_COLOR_SPACE])
            {
            case DirectVobSubImpl::BT_601:
                yuv_matrix = ColorConvTable::BT601;
                break;
            case DirectVobSubImpl::BT_709:
                yuv_matrix = ColorConvTable::BT709;
                break;
            case DirectVobSubImpl::BT_2020:
                yuv_matrix = ColorConvTable::BT2020;
                break;
            case DirectVobSubImpl::GUESS:
            default:
                if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"601") == 0)
                {
                    yuv_matrix = ColorConvTable::BT601;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"709") == 0)
                {
                    yuv_matrix = ColorConvTable::BT709;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(4).CompareNoCase(L"2020") == 0)
                {
                    yuv_matrix = ColorConvTable::BT2020;
                }
                else
                {
                    XY_LOG_WARN(L"Can NOT get useful YUV range from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString());
                    yuv_matrix = ((m_xy_size_opt[SIZE_ORIGINAL_VIDEO].cx > m_bt601Width) ||
                                  (m_xy_size_opt[SIZE_ORIGINAL_VIDEO].cy > m_bt601Height))
                                     ? ColorConvTable::BT709
                                     : ColorConvTable::BT601;
                }
                break;
            }
        }

        if (m_xy_int_opt[INT_YUV_RANGE] == DirectVobSubImpl::YuvRange_Auto)
        {
            if (m_video_yuv_range_decided_by_sub != ColorConvTable::RANGE_NONE)
            {
                yuv_range = m_video_yuv_range_decided_by_sub;
            }
            else
            {
                yuv_range = ColorConvTable::RANGE_TV;
            }
        }
        else
        {
            switch (m_xy_int_opt[INT_YUV_RANGE])
            {
            case DirectVobSubImpl::YuvRange_TV:
                yuv_range = ColorConvTable::RANGE_TV;
                break;
            case DirectVobSubImpl::YuvRange_PC:
                yuv_range = ColorConvTable::RANGE_PC;
                break;
            case DirectVobSubImpl::YuvRange_Auto:
                yuv_range = ColorConvTable::RANGE_TV;
                break;
            }
        }

        ColorConvTable::SetDefaultConvType(yuv_matrix, yuv_range);
        XySubRenderFrameCreater* const sub_frame_creater{ XySubRenderFrameCreater::GetDefaultCreater() };

        if ((m_xy_int_opt[INT_VSFILTER_COMPACT_RGB_CORRECTION] == RGB_CORRECTION_ALWAYS) ||
            ((m_xy_int_opt[INT_VSFILTER_COMPACT_RGB_CORRECTION] == RGB_CORRECTION_AUTO) &&
             (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].CompareNoCase(L"TV.709") == 0) &&
             (yuv_matrix == ColorConvTable::BT601) && (yuv_range == ColorConvTable::RANGE_TV)))
        {
            static_cast<void>(sub_frame_creater->SetVsfilterCompactRgbCorrection(true));
            m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
            return;
        }
        else if (m_video_yuv_matrix_decided_by_sub == ColorConvTable::NONE)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
            return;
        }

        if (yuv_range == ColorConvTable::RANGE_TV)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] = L"TV";
        }
        else if (yuv_range == ColorConvTable::RANGE_PC)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] = L"PC";
        }
        else
        {
            XY_LOG_WARN("This is unexpected." << XY_LOG_VAR_2_STR(yuv_range));
            m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
            return;
        }
        if (yuv_matrix == ColorConvTable::BT601)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L".601";
        }
        else if (yuv_matrix == ColorConvTable::BT709)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L".709";
        }
        else if (yuv_matrix == ColorConvTable::BT2020)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L".2020";
        }
        else
        {
            XY_LOG_WARN("This is unexpected." << XY_LOG_VAR_2_STR(yuv_matrix));
            m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
            return;
        }
        static_cast<void>(sub_frame_creater->SetVsfilterCompactRgbCorrection(false));
    }
    else if ((dynamic_cast<HdmvSubtitleProvider*>(m_curSubStream) != nullptr) || (dynamic_cast<SupFileSubtitleProvider*>(m_curSubStream) != nullptr))
    {
        if (m_xy_str_opt[STRING_PGS_YUV_RANGE].CompareNoCase(_T("PC")) == 0)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] = L"PC";
        }
        else if (m_xy_str_opt[STRING_PGS_YUV_RANGE].CompareNoCase(_T("TV")) == 0)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] = L"TV";
        }
        else
        {
            if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Left(2).CompareNoCase(L"TV") == 0)
            {
                m_xy_str_opt[STRING_YUV_MATRIX] = L"TV";
            }
            else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Left(2).CompareNoCase(L"PC") == 0)
            {
                m_xy_str_opt[STRING_YUV_MATRIX] = L"PC";
            }
            else
            {
                XY_LOG_WARN(L"Can NOT get useful YUV range from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString());
                m_xy_str_opt[STRING_YUV_MATRIX] = L"TV";
            }
        }
        if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT601")) == 0)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L"601";
        }
        else if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT709")) == 0)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L"709";
        }
        else if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT2020")) == 0)
        {
            m_xy_str_opt[STRING_YUV_MATRIX] += L"2020";
        }
        else
        {
            if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"601") == 0)
            {
                m_xy_str_opt[STRING_YUV_MATRIX] += L"601";
            }
            else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"709") == 0)
            {
                m_xy_str_opt[STRING_YUV_MATRIX] += L"709";
            }
            else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(4).CompareNoCase(L"2020") == 0)
            {
                m_xy_str_opt[STRING_YUV_MATRIX] += L"2020";
            }
            else
            {
                XY_LOG_WARN(L"Can NOT get useful YUV range from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString()
                                                                           << "A guess based on subtitle width would be done. We do NOT know the result before reveiving a sample.");
                m_xy_str_opt[STRING_YUV_MATRIX] = L"None";
            }
        }
    }
    else if (m_curSubStream)
    {
        m_xy_str_opt[STRING_YUV_MATRIX] = L"TV.601";
    }
}

void XySubFilter::SetRgbOutputLevel()
{
    const int NO_PREFERENCE{ 1 };
    const int PREFERED_TV{ 3 };

    CAutoLock cAutolock(&m_csFilter);
    CAutoLock cAutoLock(&m_csProviderFields);

    XySubRenderFrameCreater* const sub_frame_creater{ XySubRenderFrameCreater::GetDefaultCreater() };
    if (dynamic_cast<CRenderedTextSubtitle*>(m_curSubStream) != nullptr)
    {
        if (m_xy_int_opt[INT_RGB_OUTPUT_TV_LEVEL] == RGB_OUTPUT_LEVEL_AUTO)
        {
            if (m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS] == PREFERED_TV)
            {
                static_cast<void>(sub_frame_creater->SetRgbOutputTvLevel(true));
            }
            else
            {
                static_cast<void>(sub_frame_creater->SetRgbOutputTvLevel(false));
            }
        }
        else if (m_xy_int_opt[INT_RGB_OUTPUT_TV_LEVEL] == RGB_OUTPUT_LEVEL_FORCE_TV)
        {
            static_cast<void>(sub_frame_creater->SetRgbOutputTvLevel(true));
        }
        else
        {
            static_cast<void>(sub_frame_creater->SetRgbOutputTvLevel(false));
        }

        m_xy_str_opt[STRING_OUTPUT_LEVELS] = sub_frame_creater->GetRgbOutputTvLevel() ? L"TV" : L"PC";
    }
    else if ((dynamic_cast<HdmvSubtitleProvider*>(m_curSubStream) != nullptr) || (dynamic_cast<SupFileSubtitleProvider*>(m_curSubStream) != nullptr))
    {
        if (m_xy_int_opt[INT_RGB_OUTPUT_TV_LEVEL] == RGB_OUTPUT_LEVEL_AUTO)
        {
            if ((m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS] == PREFERED_TV) ||
                (m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS] == NO_PREFERENCE))
            {
                CompositionObject::m_output_tv_range_rgb = true;
            }
            else
            {
                CompositionObject::m_output_tv_range_rgb = false;
            }
        }
        else if (m_xy_int_opt[INT_RGB_OUTPUT_TV_LEVEL] == RGB_OUTPUT_LEVEL_FORCE_TV)
        {
            CompositionObject::m_output_tv_range_rgb = true;
        }
        else
        {
            CompositionObject::m_output_tv_range_rgb = false;
        }
    }
    else
    {
        m_xy_str_opt[STRING_OUTPUT_LEVELS] = L"PC";
    }
}

[[nodiscard]] bool XySubFilter::Open()
{
    XY_AUTO_TIMING(TEXT("XySubFilter::Open"));

    HRESULT hr{ NOERROR };
    AFX_MANAGE_STATE(AfxGetStaticModuleState());

    CAutoLock cAutolock(&m_csFilter);

    m_pSubStreams.RemoveAll();
    m_fIsSubStreamEmbeded.RemoveAll();

    m_frd.files.RemoveAll();

    CAtlArray<CString> paths;

    for (int i{ 0 }; i < 10; ++i)
    {
        CString tmp;
        tmp.Format(IDS_RP_PATH, i);
        const CString path{ theApp.GetProfileString(ResStr(IDS_R_DEFTEXTPATHES), tmp) };
        if (!path.IsEmpty())
        {
            paths.Add(path);
        }
    }

    CAtlArray<SubFile> ret;
    GetSubFileNames(m_xy_str_opt[STRING_FILE_NAME], paths, m_xy_str_opt[DirectVobSubXyOptions::STRING_LOAD_EXT_LIST], ret);

    for (unsigned i{ 0U }; i < ret.GetCount(); ++i)
    {
        if (m_frd.files.Find(ret[i].full_file_name))
        {
            continue;
        }

        CComPtr<ISubStream> pSubStream;

        if (!pSubStream)
        {
            //            CAutoTiming t(TEXT("CRenderedTextSubtitle::Open"), 0);
            XY_AUTO_TIMING(TEXT("CRenderedTextSubtitle::Open"));
            CAutoPtr<CRenderedTextSubtitle> pRTS(DEBUG_NEW CRenderedTextSubtitle(&m_csFilter));
            if (pRTS)
            {
                pRTS->SetTextRendererMode(NormalizeTextRendererMode(m_xy_int_opt[INT_TEXT_RENDERER_MODE]));
            }
            if (pRTS && pRTS->Open(ret[i].full_file_name, DEFAULT_CHARSET) && (pRTS->GetStreamCount() > 0))
            {
                pSubStream = pRTS.Detach();
                m_frd.files.AddTail(ret[i].full_file_name + _T(".style"));
            }
        }

        if (!pSubStream)
        {
            CAutoTiming t(TEXT("CVobSubFile::Open"), 0);
            CAutoPtr<CVobSubFile> pVSF(DEBUG_NEW CVobSubFile(&m_csFilter));
            if (pVSF && pVSF->Open(ret[i].full_file_name) && (pVSF->GetStreamCount() > 0))
            {
                pSubStream = pVSF.Detach();
                m_frd.files.AddTail(ret[i].full_file_name.Left(ret[i].full_file_name.GetLength() - 4) + _T(".sub"));
            }
        }

        if (!pSubStream)
        {
            CAutoTiming t(TEXT("ssf::CRenderer::Open"), 0);
            CAutoPtr<ssf::CRenderer> pSSF(DEBUG_NEW ssf::CRenderer(&m_csFilter));
            if (pSSF && pSSF->Open(ret[i].full_file_name) && (pSSF->GetStreamCount() > 0))
            {
                pSubStream = pSSF.Detach();
            }
        }

        if (!pSubStream)
        {
            CAutoPtr<SupFileSubtitleProvider> sup(DEBUG_NEW SupFileSubtitleProvider());
            if (sup && sup->Open(ret[i].full_file_name) && (sup->GetStreamCount() > 0))
            {
                pSubStream = sup.Detach();
            }
        }
        if (pSubStream)
        {
            m_pSubStreams.AddTail(pSubStream);
            m_fIsSubStreamEmbeded.AddTail(false);
            m_frd.files.AddTail(ret[i].full_file_name);
        }
    }

    for (unsigned i{ 0U }; i < m_pSubtitleInputPin.GetCount(); ++i)
    {
        if (m_pSubtitleInputPin[i]->IsConnected())
        {
            m_pSubStreams.AddTail(m_pSubtitleInputPin[i]->GetSubStream());
            m_fIsSubStreamEmbeded.AddTail(true);
        }
    }

    hr = put_SelectedLanguage(FindPreferedLanguage());
    CHECK_N_LOG(hr, "Failed to set option");
    if (S_FALSE == hr)
    {
        UpdateSubtitle(false);
    } // make sure pSubPicProvider of our queue gets updated even if the stream number hasn't changed

    m_frd.RefreshEvent.Set();

    return (m_pSubStreams.GetCount() > 0);
}

void XySubFilter::UpdateSubtitle(const bool fApplyDefStyle /*= true*/)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(fApplyDefStyle));
    CAutoLock cAutolock(&m_csFilter);

    if (m_last_requested != -1)
    {
        XY_LOG_WARN("Some subtitle frames are cached already!");
        m_last_requested = -1;
    }
    InvalidateSubtitle();

    CComPtr<ISubStream> pSubStream;

    if (!m_xy_bool_opt[BOOL_HIDE_SUBTITLES])
    {
        int i{ m_xy_int_opt[INT_SELECTED_LANGUAGE] };

        for (POSITION pos{ m_pSubStreams.GetHeadPosition() }; (i >= 0) && pos; pSubStream = nullptr)
        {
            pSubStream = m_pSubStreams.GetNext(pos);

            if (i < pSubStream->GetStreamCount())
            {
                CAutoLock cAutoLock(&m_csFilter);
                pSubStream->SetStream(i);
                break;
            }

            i -= pSubStream->GetStreamCount();
        }
    }

    SetSubtitle(pSubStream, fApplyDefStyle);
    XY_LOG_INFO("SelectedSubtitle:" << m_xy_int_opt[INT_SELECTED_LANGUAGE]
                                    << " YuvMatrix:" << m_xy_str_opt[STRING_YUV_MATRIX].GetString()
                                    << " outputLevels:" << m_xy_str_opt[STRING_OUTPUT_LEVELS].GetString()
                                    << " TextSubRendererVSFilterCompactRGBCorrection:" << XySubRenderFrameCreater::GetDefaultCreater()->GetVsfilterCompactRgbCorrection());
}

void XySubFilter::SetSubtitle(ISubStream* const pSubStream, const bool fApplyDefStyle /*= true*/)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(pSubStream) << XY_LOG_VAR_2_STR(fApplyDefStyle));
    CAutoLock cAutolock(&m_csFilter);

    CSize playres{ 0, 0 };
    m_video_yuv_matrix_decided_by_sub = ColorConvTable::NONE;
    m_video_yuv_range_decided_by_sub = ColorConvTable::RANGE_NONE;
    if (pSubStream)
    {
        CLSID clsid;
        pSubStream->GetClassID(&clsid);

        if (clsid == __uuidof(CVobSubFile))
        {
            CVobSubSettings* const pVSS{ dynamic_cast<CVobSubFile*>(pSubStream) };

            pVSS->SetAlignment(m_xy_bool_opt[BOOL_OVERRIDE_PLACEMENT], m_xy_size_opt[SIZE_PLACEMENT_PERC].cx, m_xy_size_opt[SIZE_PLACEMENT_PERC].cy, 1, 1);
            // An IDX or embedded header can request forced captions itself.
            if (m_xy_bool_opt[BOOL_VOBSUBSETTINGS_ONLY_SHOW_FORCED_SUBS])
            {
                pVSS->m_fOnlyShowForcedSubs = true;
            }
            m_xy_bool_opt[BOOL_IS_BITMAP] = true;
            m_xy_bool_opt[BOOL_IS_MOVABLE] = true;
        }
        else if (clsid == __uuidof(CVobSubStream))
        {
            CVobSubSettings* const pVSS{ dynamic_cast<CVobSubStream*>(pSubStream) };

            pVSS->SetAlignment(m_xy_bool_opt[BOOL_OVERRIDE_PLACEMENT], m_xy_size_opt[SIZE_PLACEMENT_PERC].cx, m_xy_size_opt[SIZE_PLACEMENT_PERC].cy, 1, 1);
            if (m_xy_bool_opt[BOOL_VOBSUBSETTINGS_ONLY_SHOW_FORCED_SUBS])
            {
                pVSS->m_fOnlyShowForcedSubs = true;
            }
            m_xy_bool_opt[BOOL_IS_BITMAP] = true;
            m_xy_bool_opt[BOOL_IS_MOVABLE] = true;
        }
        else if (clsid == __uuidof(CRenderedTextSubtitle))
        {
            CRenderedTextSubtitle* const pRTS{ dynamic_cast<CRenderedTextSubtitle*>(pSubStream) };
            pRTS->SetTextRendererMode(NormalizeTextRendererMode(m_xy_int_opt[INT_TEXT_RENDERER_MODE]));
            pRTS->Deinit(); // clear caches

            STSStyle s{ m_defStyle };
            const bool succeeded{ pRTS->SetDefaultStyle(s) };
            if (!succeeded)
            {
                XY_LOG_ERROR("Failed to set default style");
            }
            pRTS->SetForceDefaultStyle(m_xy_bool_opt[BOOL_FORCE_DEFAULT_STYLE]);

            pRTS->m_ePARCompensationType = CSimpleTextSubtitle::EPCTDisabled;
            pRTS->m_dPARCompensation = 1.00;

            switch (pRTS->m_eYCbCrMatrix)
            {
            case CSimpleTextSubtitle::YCbCrMatrix_BT601:
                m_video_yuv_matrix_decided_by_sub = ColorConvTable::BT601;
                break;
            case CSimpleTextSubtitle::YCbCrMatrix_BT709:
                m_video_yuv_matrix_decided_by_sub = ColorConvTable::BT709;
                break;
            case CSimpleTextSubtitle::YCbCrMatrix_BT2020:
                m_video_yuv_matrix_decided_by_sub = ColorConvTable::BT2020;
                break;
            default:
                m_video_yuv_matrix_decided_by_sub = ColorConvTable::NONE;
                break;
            }
            switch (pRTS->m_eYCbCrRange)
            {
            case CSimpleTextSubtitle::YCbCrRange_PC:
                m_video_yuv_range_decided_by_sub = ColorConvTable::RANGE_PC;
                break;
            case CSimpleTextSubtitle::YCbCrRange_TV:
                m_video_yuv_range_decided_by_sub = ColorConvTable::RANGE_TV;
                break;
            default:
                m_video_yuv_range_decided_by_sub = ColorConvTable::RANGE_NONE;
                break;
            }
            pRTS->Deinit();
            playres = pRTS->m_dstScreenSize;
            m_xy_bool_opt[BOOL_IS_BITMAP] = false;
            m_xy_bool_opt[BOOL_IS_MOVABLE] = ((pRTS->IsMovable()) && ((pRTS->IsSimple()) || (m_xy_bool_opt[BOOL_ALLOW_MOVING])));
        }
        else if ((clsid == __uuidof(HdmvSubtitleProvider)) || (clsid == __uuidof(SupFileSubtitleProvider)))
        {
            CompositionObject::ColorType color_type{ CompositionObject::NONE };
            CompositionObject::YuvRangeType range_type{ CompositionObject::RANGE_NONE };
            if (m_xy_str_opt[STRING_PGS_YUV_RANGE].CompareNoCase(_T("PC")) == 0)
            {
                range_type = CompositionObject::RANGE_PC;
            }
            else if (m_xy_str_opt[STRING_PGS_YUV_RANGE].CompareNoCase(_T("TV")) == 0)
            {
                range_type = CompositionObject::RANGE_TV;
            }
            else
            {
                if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Left(2).CompareNoCase(L"TV") == 0)
                {
                    range_type = CompositionObject::RANGE_TV;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Left(2).CompareNoCase(L"PC") == 0)
                {
                    range_type = CompositionObject::RANGE_PC;
                }
                else
                {
                    XY_LOG_WARN(L"Can NOT get useful YUV range from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString());
                    range_type = CompositionObject::RANGE_TV;
                }
            }
            if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT601")) == 0)
            {
                color_type = CompositionObject::YUV_Rec601;
            }
            else if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT709")) == 0)
            {
                color_type = CompositionObject::YUV_Rec709;
            }
            else if (m_xy_str_opt[STRING_PGS_YUV_MATRIX].CompareNoCase(_T("BT2020")) == 0)
            {
                color_type = CompositionObject::YUV_Rec2020;
            }
            else
            {
                if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"601") == 0)
                {
                    color_type = CompositionObject::YUV_Rec601;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(3).CompareNoCase(L"709") == 0)
                {
                    color_type = CompositionObject::YUV_Rec709;
                }
                else if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].Right(4).CompareNoCase(L"2020") == 0)
                {
                    color_type = CompositionObject::YUV_Rec2020;
                }
                else
                {
                    XY_LOG_WARN(L"Can NOT get useful YUV matrix from consumer:" << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString());
                }
            }

            if (clsid == __uuidof(HdmvSubtitleProvider))
            {
                HdmvSubtitleProvider* const sub{ dynamic_cast<HdmvSubtitleProvider*>(pSubStream) };
                static_cast<void>(sub->SetYuvType(color_type, range_type));
            }
            else
            {
                SupFileSubtitleProvider* const sub{ dynamic_cast<SupFileSubtitleProvider*>(pSubStream) };
                static_cast<void>(sub->SetYuvType(color_type, range_type));
            }
            m_xy_bool_opt[BOOL_IS_BITMAP] = true;
            m_xy_bool_opt[BOOL_IS_MOVABLE] = true;
        }
    }

    if (!fApplyDefStyle)
    {
        int i{ 0 };

        POSITION pos{ m_pSubStreams.GetHeadPosition() };
        while (pos)
        {
            const CComPtr<ISubStream> pSubStream2{ m_pSubStreams.GetNext(pos) };

            if (pSubStream == pSubStream2)
            {
                m_xy_int_opt[INT_SELECTED_LANGUAGE] = i + pSubStream2->GetStream();
                break;
            }

            i += pSubStream2->GetStreamCount();
        }
    }

    m_curSubStream = pSubStream;
    m_external_subtitle = false;
    POSITION embeddedPos{ m_pSubStreams.GetHeadPosition() };
    POSITION embeddedFlag{ m_fIsSubStreamEmbeded.GetHeadPosition() };
    while (embeddedPos != nullptr)
    {
        const bool embedded{ m_fIsSubStreamEmbeded.GetNext(embeddedFlag) };
        if (m_pSubStreams.GetNext(embeddedPos) == pSubStream)
        {
            m_external_subtitle = !embedded;
            break;
        }
    }

    SetYuvMatrix();
    SetRgbOutputLevel();

    m_xy_size_opt[SIZE_ASS_PLAY_RESOLUTION] = playres;

    if (CComQIPtr<IXySubRenderProvider>(pSubStream))
    {
        m_sub_provider = CComQIPtr<IXySubRenderProvider>(pSubStream);
    }
    else if (CComQIPtr<ISubPicProviderEx2>(pSubStream))
    {
        m_sub_provider = DEBUG_NEW XySubRenderProviderWrapper2(CComQIPtr<ISubPicProviderEx2>(pSubStream), nullptr);
    }
    else if (CComQIPtr<ISubPicProviderEx>(pSubStream))
    {
        m_sub_provider = DEBUG_NEW XySubRenderProviderWrapper(CComQIPtr<ISubPicProviderEx>(pSubStream), nullptr);
    }
    else
    {
        m_sub_provider = nullptr;
        if (pSubStream != nullptr)
        {
            XY_LOG_WARN("This subtitle stream is NOT supported");
        }
    }
    if (m_sub_provider)
    {
        m_sub_provider->Connect(this);
    }
}

void XySubFilter::InvalidateSubtitle(const REFERENCE_TIME rtInvalidate /*= -1*/, const DWORD_PTR nSubtitleId /*= -1*/)
{
    CAutoLock cAutolock(&m_csFilter);

    if (m_sub_provider)
    {
        if ((nSubtitleId == static_cast<DWORD_PTR>(-1)) || (nSubtitleId == reinterpret_cast<DWORD_PTR>(m_curSubStream)))
        {
            if (m_last_requested > rtInvalidate)
            {
                ASSERT(0);
                XY_LOG_ERROR("New subtitle samples received after a request.");
            }
            m_sub_provider->Invalidate(rtInvalidate);
            XY_LOG_INFO("Subtitles cleared in provider and consumer");
        }
    }
}

[[nodiscard]] HRESULT XySubFilter::UpdateParamFromConsumer(const bool getNameAndVersion /*=false*/)
{

#define GET_PARAM_FROM_CONSUMER(func, param, ret_addr)          \
    hr = func(param, ret_addr);                                 \
    if (FAILED(hr))                                             \
    {                                                           \
        XY_LOG_ERROR("Failed to get " param " from consumer."); \
        return E_UNEXPECTED;                                    \
    }

    HRESULT hr{ NOERROR };
    CComPtr<ISubRenderConsumer> consumer;
    CStringW consumer_yuv_matrix;
    bool external_subtitle{ false };
    double playback_rate{ 1.0 };
    {
        CAutoLock cAutolock(&m_csFilter);
        consumer = m_consumer;
        consumer_yuv_matrix = m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX];
        external_subtitle = m_external_subtitle;
        playback_rate = m_playback_rate;
    }
    if (!consumer)
    {
        return E_UNEXPECTED;
    }

    CStringW connected_consumer;
    CStringW consumer_version;
    bool have_connected_consumer{ false };
    bool have_consumer_version{ false };
    if (getNameAndVersion)
    {
        LPWSTR str{ nullptr };
        int len{ 0 };
        hr = consumer->GetString("name", &str, &len);
        if (FAILED(hr))
        {
            XY_LOG_ERROR("Failed to get name from consumer");
        }
        else
        {
            connected_consumer = CStringW(str, len);
            have_connected_consumer = true;
            LocalFree(str);
        }
        hr = consumer->GetString("version", &str, &len);
        if (FAILED(hr))
        {
            XY_LOG_ERROR("Failed to get version from consumer");
        }
        else
        {
            consumer_version = CStringW(str, len);
            have_consumer_version = true;
            LocalFree(str);
        }
    }
    SIZE originalVideoSize{};
    GET_PARAM_FROM_CONSUMER(consumer->GetSize, "originalVideoSize", &originalVideoSize);
    if ((originalVideoSize.cx == 0) || (originalVideoSize.cy == 0))
    {
        return E_UNEXPECTED;
    }

    SIZE arAdjustedVideoSize{};
    GET_PARAM_FROM_CONSUMER(consumer->GetSize, "arAdjustedVideoSize", &arAdjustedVideoSize);

    RECT videoOutputRect{};
    GET_PARAM_FROM_CONSUMER(consumer->GetRect, "videoOutputRect", &videoOutputRect);
    if ((videoOutputRect.right <= videoOutputRect.left) || (videoOutputRect.bottom <= videoOutputRect.top))
    {
        return E_UNEXPECTED;
    }

    RECT subtitleTargetRect{};
    GET_PARAM_FROM_CONSUMER(consumer->GetRect, "subtitleTargetRect", &subtitleTargetRect);
    if ((subtitleTargetRect.right <= subtitleTargetRect.left) || (subtitleTargetRect.bottom <= subtitleTargetRect.top))
    {
        return E_UNEXPECTED;
    }

    LPWSTR str{ nullptr };
    int len{ 0 };
    hr = consumer->GetString("yuvMatrix", &str, &len);
    if (FAILED(hr))
    {
        XY_LOG_WARN("Failed to get yuvMatrix from consumer.");
    }
    else
    {
        consumer_yuv_matrix = CStringW(str, len);
        LocalFree(str);
    }

    int consumer_supported_levels{ 0 };
    hr = consumer->GetInt("supportedLevels", &consumer_supported_levels);
    if (FAILED(hr))
    {
        XY_LOG_INFO("Failed to get supportedLevels from consumer");
        consumer_supported_levels = 0;
    }

    ULONGLONG rt_fps{ 0ULL };
    hr = consumer->GetUlonglong("frameRate", &rt_fps);
    if (FAILED(hr))
    {
        XY_LOG_ERROR("Failed to get fps from consumer.");
        rt_fps = 10000000.0 / 24.0;
    }
    // fix me: is it right?
    // fix me: use REFERENCE_TIME instead?
    double fps{ 10000000.0 / rt_fps };
    if (external_subtitle)
    {
        fps /= playback_rate; // external subtitles advance rate * frame duration per frame
    }

    CAutoLock cAutolock(&m_csFilter);
    if (consumer != m_consumer)
    {
        return VFW_E_WRONG_STATE;
    }
    if (have_connected_consumer)
    {
        m_xy_str_opt[STRING_CONNECTED_CONSUMER] = connected_consumer;
    }
    if (have_consumer_version)
    {
        m_xy_str_opt[STRING_CONSUMER_VERSION] = consumer_version;
    }
    bool update_subtitle{ false };
    // bool clear_consumer = false;

    if (m_xy_size_opt[SIZE_ORIGINAL_VIDEO] != originalVideoSize)
    {
        XY_LOG_INFO("Size original video changed from " << m_xy_size_opt[SIZE_ORIGINAL_VIDEO]
                                                        << " to " << originalVideoSize);
        m_xy_size_opt[SIZE_ORIGINAL_VIDEO] = originalVideoSize;
        update_subtitle = true;
    }
    if (m_xy_size_opt[SIZE_AR_ADJUSTED_VIDEO] != arAdjustedVideoSize)
    {
        XY_LOG_INFO("Size AR adjusted video changed from " << m_xy_size_opt[SIZE_AR_ADJUSTED_VIDEO]
                                                           << " to " << arAdjustedVideoSize);
        m_xy_size_opt[SIZE_AR_ADJUSTED_VIDEO] = arAdjustedVideoSize;
        update_subtitle = true;
    }
    if (m_xy_rect_opt[RECT_VIDEO_OUTPUT] != videoOutputRect)
    {
        XY_LOG_INFO("Video output rect changed from " << m_xy_rect_opt[RECT_VIDEO_OUTPUT]
                                                      << " to " << videoOutputRect);
        m_xy_rect_opt[RECT_VIDEO_OUTPUT] = videoOutputRect;
        update_subtitle = true;
    }
    if (m_xy_rect_opt[RECT_SUBTITLE_TARGET] != subtitleTargetRect)
    {
        XY_LOG_INFO("Subtitle target rect changed from " << m_xy_rect_opt[RECT_SUBTITLE_TARGET]
                                                         << " to " << subtitleTargetRect);
        m_xy_rect_opt[RECT_SUBTITLE_TARGET] = subtitleTargetRect;
        update_subtitle = true;
    }
    if (m_xy_double_opt[DOUBLE_FPS] != fps)
    {
        XY_LOG_INFO("FPS changed from " << m_xy_double_opt[DOUBLE_FPS]
                                        << " to " << fps);
        hr = XySetDouble(DOUBLE_FPS, fps);
        CHECK_N_LOG(hr, "Failed to set option");
        ASSERT(SUCCEEDED(hr));
    }
    if (m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX] != consumer_yuv_matrix)
    {
        XY_LOG_INFO(L"Consumer yuv matrix changed from " << m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString()
                                                         << L" to " << consumer_yuv_matrix.GetString());
        m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX] = consumer_yuv_matrix;
        update_subtitle = true;
        // clear_consumer = true;
    }
    if (m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS] != consumer_supported_levels)
    {
        XY_LOG_INFO("Consumer supportedLevels changed from " << m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS]
                                                             << " to " << consumer_supported_levels);
        m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS] = consumer_supported_levels;
        update_subtitle = true;
        // clear_consumer = true;
    }

    if (update_subtitle)
    {
        UpdateSubtitle(false);
        // if (clear_consumer)
        //{
        //     m_consumer->Clear();
        // }
    }
    return hr;
}

#define MAXPREFLANGS 5

int XySubFilter::FindPreferedLanguage(const bool fHideToo /*= true*/)
{
    XY_LOG_INFO(XY_LOG_VAR_2_STR(fHideToo));
    HRESULT hr{ NOERROR };
    AFX_MANAGE_STATE(AfxGetStaticModuleState());

    int nLangs{ 0 };
    hr = get_LanguageCount(&nLangs);
    CHECK_N_LOG(hr, "Failed to get option");

    if (nLangs <= 0)
    {
        XY_LOG_WARN("There is NO languages yet");
        return (0);
    }

    for (int i{ 0 }; i < MAXPREFLANGS; ++i)
    {
        CString tmp;
        tmp.Format(IDS_RL_LANG, i);

        const CString lang{ theApp.GetProfileString(ResStr(IDS_R_PREFLANGS), tmp) };

        if (!lang.IsEmpty())
        {
            for (int ret{ 0 }; ret < nLangs; ++ret)
            {
                CString l;
                WCHAR* pName{ nullptr };
                hr = get_LanguageName(ret, &pName);
                CHECK_N_LOG(hr, "Failed to get option");

                l = pName;
                CoTaskMemFree(pName);

                if (!l.CompareNoCase(lang))
                {
                    return (ret);
                }
            }
        }
    }

    return (0);
}

void XySubFilter::UpdatePreferedLanguages(const CString l)
{
    XY_LOG_INFO(l);
    AFX_MANAGE_STATE(AfxGetStaticModuleState());

    std::array<CString, MAXPREFLANGS + 1U> langs{};

    int i{ 0 }, j{ 0 }, k{ -1 };
    for (; i < MAXPREFLANGS; ++i)
    {
        CString tmp;
        tmp.Format(IDS_RL_LANG, i);

        langs[j] = theApp.GetProfileString(ResStr(IDS_R_PREFLANGS), tmp);

        if (!langs[j].IsEmpty())
        {
            if (!langs[j].CompareNoCase(l))
            {
                k = j;
            }
            ++j;
        }
    }

    if (k == -1)
    {
        langs[k = j] = l;
        ++j;
    }

    // move the selected to the top of the list

    while (k > 0)
    {
        const CString tmp{ langs[k] };
        langs[k] = langs[k - 1];
        langs[k - 1] = tmp;
        --k;
    }

    // move "Hide subtitles" to the last position if it wasn't our selection

    CString hidesubs;
    hidesubs.LoadString(IDS_M_HIDESUBTITLES);

    for (k = 1; k < j; ++k)
    {
        if (!langs[k].CompareNoCase(hidesubs))
        {
            break;
        }
    }

    while (k < j - 1)
    {
        const CString tmp{ langs[k] };
        langs[k] = langs[k + 1];
        langs[k + 1] = tmp;
        ++k;
    }

    for (i = 0; i < j; ++i)
    {
        CString tmp;
        tmp.Format(IDS_RL_LANG, i);

        theApp.WriteProfileString(ResStr(IDS_R_PREFLANGS), tmp, langs[i]);
    }
}

void XySubFilter::AddSubStream(ISubStream* pSubStream)
{
    XY_LOG_INFO(pSubStream);
    CAutoLock cAutolock(&m_csFilter);

    const POSITION pos{ m_pSubStreams.Find(pSubStream) };
    if (!pos)
    {
        m_pSubStreams.AddTail(pSubStream);
        m_fIsSubStreamEmbeded.AddTail(true); // todo: fix me
    }

    int len{ static_cast<int>(m_pSubtitleInputPin.GetCount()) };
    for (unsigned i{ 0U }; i < m_pSubtitleInputPin.GetCount(); ++i)
    {
        if (m_pSubtitleInputPin[i]->IsConnected())
        {
            --len;
        }
    }

    if (len == 0)
    {
        HRESULT hr{ S_OK };
        m_pSubtitleInputPin.Add(DEBUG_NEW SubtitleInputPin2(this, m_pLock, &m_csFilter, &hr));
    }
    UpdateSubtitle(false);
}

void XySubFilter::RemoveSubStream(ISubStream* pSubStream)
{
    XY_LOG_INFO(pSubStream);
    CAutoLock cAutolock(&m_csFilter);

    POSITION pos{ m_pSubStreams.GetHeadPosition() };
    POSITION pos2{ m_fIsSubStreamEmbeded.GetHeadPosition() };
    while (pos != nullptr)
    {
        if (m_pSubStreams.GetAt(pos) == pSubStream)
        {
            m_pSubStreams.RemoveAt(pos);
            m_fIsSubStreamEmbeded.RemoveAt(pos2);
            break;
        }
        else
        {
            m_pSubStreams.GetNext(pos);
            m_fIsSubStreamEmbeded.GetNext(pos2);
        }
    }
    UpdateSubtitle(false);
}

[[nodiscard]] HRESULT XySubFilter::CheckInputType(const CMediaType* pmt)
{
    CAutoLock cAutolock(&m_csFilter);
    const bool accept_embedded{ (m_xy_int_opt[INT_LOAD_SETTINGS_LEVEL] == LOADLEVEL_ALWAYS) ||
                          ((m_xy_int_opt[INT_LOAD_SETTINGS_LEVEL] != LOADLEVEL_DISABLED) && m_xy_bool_opt[BOOL_LOAD_SETTINGS_EMBEDDED]) };
    return accept_embedded ? S_OK : E_NOT_SET;
}

[[nodiscard]] HRESULT XySubFilter::GetIsEmbeddedSubStream(const int iSelected, bool* fIsEmbedded)
{
    CAutoLock cAutolock(&m_csFilter);

    HRESULT hr{ E_INVALIDARG };
    if (!fIsEmbedded)
    {
        return S_FALSE;
    }

    int i{ iSelected };
    *fIsEmbedded = false;

    POSITION pos{ m_pSubStreams.GetHeadPosition() };
    POSITION pos2{ m_fIsSubStreamEmbeded.GetHeadPosition() };
    while ((i >= 0) && pos)
    {
        const CComPtr<ISubStream> pSubStream{ m_pSubStreams.GetNext(pos) };
        const bool isEmbedded{ m_fIsSubStreamEmbeded.GetNext(pos2) };
        if (i < pSubStream->GetStreamCount())
        {
            hr = NOERROR;
            *fIsEmbedded = isEmbedded;
            break;
        }

        i -= pSubStream->GetStreamCount();
    }
    return hr;
}

[[nodiscard]] bool XySubFilter::LoadExternalSubtitle(IFilterGraph* const pGraph)
{
    XY_LOG_INFO(pGraph);

    bool fRet{ false };
    HRESULT hr{ NOERROR };
    int level;
    bool load_external, load_web, load_embedded;
    hr = get_LoadSettings(&level, &load_external, &load_web, &load_embedded);
    if (FAILED(hr))
    {
        XY_LOG_ERROR("Failed to get option");
        return false;
    }

    if ((level < 0) || (level >= LOADLEVEL_COUNT) || (level == LOADLEVEL_DISABLED))
    {
        XY_LOG_DEBUG("Disabled by load setting: " << XY_LOG_VAR_2_STR(level));
        return false;
    }

    if (level == LOADLEVEL_ALWAYS)
    {
        load_external = load_web = load_embedded = true;
    }

    // find file name

    CStringW fn;

    BeginEnumFilters(pGraph, pEF, pBF)
    {
        if (const CComQIPtr<IFileSourceFilter> pFSF{ pBF })
        {
            LPOLESTR fnw{ nullptr };
            if (!pFSF || FAILED(pFSF->GetCurFile(&fnw, nullptr)) || !fnw)
            {
                continue;
            }
            fn = CString(fnw);
            CoTaskMemFree(fnw);
            break;
        }
    }
    EndEnumFilters;
    XY_LOG_INFO(L"fn:" << fn.GetString());
    if ((load_external || load_web) && (load_web || !(std::wcsstr(fn, L"http://") || std::wcsstr(fn, L"mms://"))))
    {
        bool fTemp{ false };
        {
            CAutoLock lock(&m_csFilter);
            fTemp = m_xy_bool_opt[BOOL_HIDE_SUBTITLES];
        }
        fRet = (!fn.IsEmpty() && SUCCEEDED(put_FileName(const_cast<LPWSTR>(static_cast<LPCWSTR>(fn))))) || SUCCEEDED(put_FileName(const_cast<WCHAR*>(L"c:\\tmp.srt")));
        if (fTemp)
        {
            CAutoLock lock(&m_csFilter);
            m_xy_bool_opt[BOOL_HIDE_SUBTITLES] = true;
        }
    }

    return fRet;
}

[[nodiscard]] HRESULT IsPinConnected(IPin* const pPin, bool* pResult)
{
    CComPtr<IPin> pTmp{ nullptr };
    HRESULT hr{ pPin->ConnectedTo(&pTmp) };
    if (SUCCEEDED(hr))
    {
        *pResult = true;
    }
    else if (hr == VFW_E_NOT_CONNECTED)
    {
        // The pin is not connected. This is not an error for our purposes.
        *pResult = false;
        hr = S_OK;
    }

    return hr;
}

// With a third-party video decoder PotPlayer routes all embedded subtitles to XySubFilter.
// With its built-in decoder it routes them to the decoder's Caption Input pins instead.
// Once we have a consumer, take subtitle streams XySubFilter can render. A stream it cannot
// render stays where it is.
void XySubFilter::ConnectPotPlayerSubtitlePins()
{
    BeginEnumFilters(m_pGraph, pEF, pBF)
    {
        BeginEnumPins(pBF, pEP, pPin)
        {
            if (DirectVobSubImpl::IsSubtitleOutputPin(pPin))
            {
                ConnectPotPlayerSubtitlePin(pPin);
            }
        }
        EndEnumPins
    }
    EndEnumFilters
}

[[nodiscard]] static bool IsFilterStopped(IPin* const pin)
{
    IBaseFilter* const filter{ GetFilterFromPin(pin) };
    FILTER_STATE state;
    return filter && (filter->GetState(0, &state) == S_OK) && (state == State_Stopped);
}

void XySubFilter::ConnectPotPlayerSubtitlePin(IPin* const output)
{
    CComPtr<IPin> peer;
    HRESULT hr{ output->ConnectedTo(&peer) };
    if ((hr != S_OK) && (hr != VFW_E_NOT_CONNECTED))
    {
        XY_LOG_WARN("Cannot query subtitle connection " << GetPinName(output).GetString() << XY_LOG_VAR_2_STR(hr));
        return;
    }
    if (peer && (GetFilterFromPin(peer) == this))
    {
        return;
    }

    IPin* const input{ GetFirstDisconnectedPin(this, PINDIR_INPUT) };
    if (!input)
    {
        XY_LOG_ERROR("No free subtitle input");
        return;
    }

    CMediaType originalType;
    if (peer)
    {
        hr = output->ConnectionMediaType(&originalType);
        if (FAILED(hr))
        {
            XY_LOG_WARN("Cannot save subtitle media type " << GetPinName(output).GetString() << XY_LOG_VAR_2_STR(hr));
            return;
        }
        // The pin may offer subtitle types but carry something else.
        if ((originalType.majortype != MEDIATYPE_Text) && (originalType.majortype != MEDIATYPE_Subtitle))
        {
            return;
        }
        if (input->QueryAccept(&originalType) != S_OK)
        {
            XY_LOG_INFO("Leave unsupported subtitle stream " << GetPinName(output).GetString());
            return;
        }
        // Pins can only be disconnected while their filters are stopped.
        if (!IsFilterStopped(output) || !IsFilterStopped(peer))
        {
            XY_LOG_WARN("Subtitle stream is not stopped " << GetPinName(output).GetString());
            return;
        }
        hr = m_pGraph->Disconnect(peer);
        if (FAILED(hr))
        {
            XY_LOG_WARN("Cannot disconnect subtitle input " << GetPinName(peer).GetString() << XY_LOG_VAR_2_STR(hr));
            return;
        }
        hr = m_pGraph->Disconnect(output);
        if (FAILED(hr))
        {
            // The output still holds its connection. Restore only the input side.
            [[maybe_unused]] const HRESULT restoreHr{ peer->ReceiveConnection(output, &originalType) };
            XY_LOG_WARN("Cannot disconnect subtitle output " << GetPinName(output).GetString()
                                                             << XY_LOG_VAR_2_STR(hr) << XY_LOG_VAR_2_STR(restoreHr));
            return;
        }
    }

    hr = m_pGraph->ConnectDirect(output, input, peer ? &originalType : nullptr);
    if (FAILED(hr) && peer)
    {
        [[maybe_unused]] const HRESULT restoreHr{ m_pGraph->ConnectDirect(output, peer, &originalType) };
        XY_LOG_WARN("Cannot take subtitle pin " << GetPinName(output).GetString()
                                                << XY_LOG_VAR_2_STR(hr) << XY_LOG_VAR_2_STR(restoreHr));
    }
    else
    {
        XY_LOG_INFO("Connect subtitle pin " << GetPinName(output).GetString() << XY_LOG_VAR_2_STR(hr));
    }
}

[[nodiscard]] HRESULT XySubFilter::GetRidOfVSFilter()
{
    XY_LOG_INFO("Remove VSFilter from the graph.");
    HRESULT hr{ NOERROR };
    CComPtr<IBaseFilter> pBF;
    CComPtr<IPin> video_input_pin, video_output_pin;
    while ((pBF = FindFilter(__uuidof(CDirectVobSubFilter2), m_pGraph)) ||
           (pBF = FindFilter(__uuidof(CDirectVobSubFilter), m_pGraph)))
    {
        BeginEnumPins(pBF, pEP, pPin)
        {
            PIN_DIRECTION dir;
            CComPtr<IPin> pPinTo;

            hr = pPin->QueryDirection(&dir);
            if (FAILED(hr))
            {
                XY_LOG_FATAL("Failed to QueryDirection.");
                return hr;
            }
            if (dir == PINDIR_OUTPUT)
            {
                if (SUCCEEDED(pPin->ConnectedTo(&video_input_pin)))
                {
                    m_pGraph->Disconnect(video_input_pin);
                    m_pGraph->Disconnect(pPin);
                }
            }
            else /*PINDIR_INPUT*/
            {
                if (SUCCEEDED(pPin->ConnectedTo(&pPinTo)))
                {
                    m_pGraph->Disconnect(pPinTo);
                    m_pGraph->Disconnect(pPin);
                    bool is_video_pin{ false };
                    BeginEnumMediaTypes(pPinTo, pEM, pmt)
                    {
                        if (pmt->majortype == MEDIATYPE_Video)
                        {
                            is_video_pin = true;
                            break;
                        }
                    }
                    EndEnumMediaTypes(pmt) if (is_video_pin)
                    {
                        video_output_pin = pPinTo;
                    }
                    else if (GetPinCount() > 0)
                    {
                        m_pGraph->ConnectDirect(pPinTo, GetPin(m_pSubtitleInputPin.GetCount() - 1), nullptr);
                    }
                }
            }
        }
        EndEnumPins if (video_input_pin && video_output_pin)
        {
            m_pGraph->ConnectDirect(video_input_pin, video_output_pin, nullptr);
        }
        hr = m_pGraph->RemoveFilter(pBF);
        if (FAILED(hr))
        {
            XY_LOG_FATAL("Failed to remove filter");
            return hr;
        }
    }
    return hr;
}

[[nodiscard]] HRESULT XySubFilter::StartStreaming()
{
    XY_LOG_INFO("");
    CAutoLock cAutolock(&m_csFilter);

    /* WARNING: calls to m_pGraph member functions from within this function will generate deadlock with Haali
     * Video Renderer in MPC. Reason is that CAutoLock's variables in IFilterGraph functions are overriden by
     * CFGManager class.
     */

    m_fLoading = false;

    m_tbid.fRunOnce = true;

    return S_OK;
}

[[nodiscard]] HRESULT XySubFilter::FindAndConnectConsumer(IFilterGraph* const pGraph)
{
    XY_LOG_INFO(pGraph);
    HRESULT hr{ NOERROR };
    CComPtr<ISubRenderConsumer> consumer;
    ULONG meric{ 0U };


    if (pGraph)
    {
        BeginEnumFilters(pGraph, pEF, pBF)
        {
            if (pBF != static_cast<IBaseFilter*>(this))
            {
                CComQIPtr<ISubRenderConsumer> new_consumer(pBF);
                CLSID filterID;
                hr = pBF->GetClassID(&filterID);

                if (!new_consumer && (filterID == CLSID_EnhancedVideoRenderer))
                {
                    // EVR wouldn't implement ISubRenderConsumer itself, but a custom presenter might.
                    const CComQIPtr<IMFGetService> evrservices(pBF);
                    if (evrservices)
                    {
                        ISubRenderConsumer* tmpCI{ nullptr };
                        evrservices->GetService(MR_VIDEO_RENDER_SERVICE, __uuidof(ISubRenderConsumer), reinterpret_cast<LPVOID*>(&tmpCI));
                        if (tmpCI)
                        {
                            const CComQIPtr<ISubRenderConsumer> tmpconsumer(tmpCI);
                            new_consumer = tmpconsumer;
                            SAFE_RELEASE(tmpCI);
                        }
                    }
                }

                if (new_consumer)
                {
                    ULONG new_meric{ 0U };
                    const HRESULT hr2{ new_consumer->GetMerit(&new_meric) };
                    if (SUCCEEDED(hr2))
                    {
                        if (!consumer || (meric < new_meric))
                        {
                            consumer = new_consumer;
                            meric = new_meric;
                        }
                    }
                    else
                    {
                        XY_LOG_ERROR("Failed to get meric from consumer. " << XY_LOG_VAR_2_STR(pBF));
                        if (!consumer)
                        {
                            XY_LOG_WARN("No consumer found yet.");
                            consumer = new_consumer;
                        }
                    }
                    {
                        CAutoLock lock(&m_csFilter);
                        m_consumer = consumer;
                    }
                    hr = UpdateParamFromConsumer(true);
                }
            }
        }
        EndEnumFilters; // Add a ; so that my editor can do a correct auto-indent
        if (consumer)
        {
            {
                CAutoLock lock(&m_csFilter);
                m_consumer = consumer;
            }
            hr = UpdateParamFromConsumer(true);
            if (FAILED(hr))
            {
                XY_LOG_WARN("Failed to read consumer field.");
            }
            hr = consumer->Connect(this);
            if (FAILED(hr))
            {
                XY_LOG_ERROR("Failed to connect " << XY_LOG_VAR_2_STR(consumer) << XY_LOG_VAR_2_STR(hr));
                CAutoLock lock(&m_csFilter);
                m_consumer = nullptr;
                return hr;
            }
            XY_LOG_INFO("Connected with " << XY_LOG_VAR_2_STR(consumer) << " "
                                          << DumpConsumerInfo().GetString() << " as " << DumpProviderInfo().GetString());

            // update filter info string
            do
            {
                LPWSTR consumer_name{ nullptr };
                int name_len{ 0 };
                hr = consumer->GetString("name", &consumer_name, &name_len);
                if (FAILED(hr))
                {
                    LocalFree(consumer_name);
                    XY_LOG_WARN("Failed to get consumer name.");
                    break;
                }
                CAutoLock lock(&m_csFilter);
                m_filter_info_string.Format(L"%s (=> %s)", m_xy_str_opt[STRING_NAME].GetString(), consumer_name);
                LocalFree(consumer_name);
            } while (0);

            bool hideTray{ false };
            {
                CAutoLock lock(&m_csFilter);
                hideTray = m_xy_bool_opt[BOOL_HIDE_TRAY_ICON];
            }
            if (!m_hSystrayThread && !hideTray)
            {
                m_tbid.graph = m_pGraph;
                m_tbid.dvs = this;

                m_hSystrayThread = ::CreateSystray(&m_tbid);
                XY_LOG_INFO("Systray thread created " << m_hSystrayThread);
            }
        }
        else
        {
            XY_LOG_INFO("No consumer found.");
            hr = S_FALSE;
        }
    }
    else
    {
        XY_LOG_ERROR("Unexpected parameter. " << "pGraph:" << reinterpret_cast<void*>(pGraph));
        hr = E_INVALIDARG;
    }
    return hr;
}

void XySubFilter::UpdateLanguageCount()
{
    CAutoLock cAutolock(&m_csFilter);

    int tmp{ 0 };
    POSITION pos{ m_pSubStreams.GetHeadPosition() };
    while (pos)
    {
        tmp += m_pSubStreams.GetNext(pos)->GetStreamCount();
    }
    m_xy_int_opt[INT_LANGUAGE_COUNT] = tmp;
}

[[nodiscard]] CStringW XySubFilter::DumpProviderInfo()
{
    CAutoLock cAutoLock(&m_csProviderFields);
    CStringW strTemp;
    strTemp.Format(L"name:'%ls' version:'%ls' yuvMatrix:'%ls' outputLevels:'%ls' combineBitmaps:%ls",
                   m_xy_str_opt[STRING_NAME].GetString(), m_xy_str_opt[STRING_VERSION].GetString(),
                   m_xy_str_opt[STRING_YUV_MATRIX].GetString(), m_xy_str_opt[STRING_OUTPUT_LEVELS].GetString(),
                   m_xy_bool_opt[BOOL_COMBINE_BITMAPS] ? L"True" : L"False");
    return strTemp;
}

[[nodiscard]] CStringW XySubFilter::DumpConsumerInfo()
{
    CAutoLock cAutolock(&m_csFilter);
    CStringW strTemp;
    strTemp.Format(L"name:'%ls' version:'%ls' yuvMatrix:'%ls' supportedLevels:'%d'",
                   m_xy_str_opt[STRING_CONNECTED_CONSUMER].GetString(), m_xy_str_opt[STRING_CONSUMER_VERSION].GetString(),
                   m_xy_str_opt[STRING_CONSUMER_YUV_MATRIX].GetString(), m_xy_int_opt[INT_CONSUMER_SUPPORTED_LEVELS]);
    return strTemp;
}
