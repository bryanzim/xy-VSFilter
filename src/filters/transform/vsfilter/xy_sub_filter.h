#pragma once

#include <atlsync.h>
#include "DirectVobSub.h"
#include "SubRenderIntf.h"
#include "SubRenderOptionsImpl.h"

class CDirectVobSubFilter;

// Expose this interface if you do NOT want to work with XySubFilter in a graph
interface __declspec(uuid("8871ac83-89c8-44e9-913f-a9a2a322440a")) IXySubFilterGraphMutex : public IUnknown{

};

class __declspec(uuid("2dfcb782-ec20-4a7c-b530-4577adb33f21")) XySubFilter
    : public CBaseFilter,
      public CDVS4XySubFilter,
      public ISpecifyPropertyPages,
      public IAMStreamSelect,
      public CAMThread,
      public SubRenderOptionsImpl,
      public ISubRenderProvider,
      public IXySubFilterGraphMutex
{
public:
    friend class SubtitleInputPin2;

    XySubFilter(const LPUNKNOWN punk, HRESULT* const phr, const GUID& clsid = __uuidof(XySubFilter));
    virtual ~XySubFilter();

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    DECLARE_ISUBRENDEROPTIONS

    // CBaseFilter
    [[nodiscard]] CBasePin* GetPin(int n);
    [[nodiscard]] int GetPinCount();
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP JoinFilterGraph(IFilterGraph* pGraph, LPCWSTR pName);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP QueryFilterInfo(FILTER_INFO* pInfo);

    DECLSPEC_NOTHROW STDMETHODIMP Pause();
    DECLSPEC_NOTHROW STDMETHODIMP Run(REFERENCE_TIME tStart);

    // XyOptionsImpl
    [[nodiscard]] virtual HRESULT OnOptionChanged(unsigned field);
    [[nodiscard]] virtual HRESULT DoGetField(unsigned field, void* value);

    // IXyOptions
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XyGetString(unsigned field, LPWSTR* value, int* chars);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP XySetBool(unsigned field, bool value);

    // DirectVobSubImpl
    [[nodiscard]] HRESULT GetCurStyles(SubStyle sub_style[], const int count);
    [[nodiscard]] HRESULT SetCurStyles(const SubStyle sub_style[], const int count);

    // IDirectVobSub
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_LanguageName(int iLanguage, WCHAR** ppName);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_CachesInfo(CachesInfo* caches_info);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP get_XyFlyWeightInfo(XyFlyWeightInfo* xy_fw_info);

    // IDirectVobSub2
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_TextSettings(STSStyle* pDefStyle);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP put_AspectRatioSettings(CSimpleTextSubtitle::EPARCompensationType* ePARCompensationType);

    // ISpecifyPropertyPages
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetPages(CAUUID* pPages);

    // IAMStreamSelect
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Count(DWORD* pcStreams);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Enable(long lIndex, DWORD dwFlags);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Info(long lIndex, AM_MEDIA_TYPE** ppmt, DWORD* pdwFlags, LCID* plcid, DWORD* pdwGroup, WCHAR** ppszName, IUnknown** ppObject, IUnknown** ppUnk);

    // ISubRenderProvider
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP RequestFrame(REFERENCE_TIME start, REFERENCE_TIME stop, LPVOID context);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Disconnect(void);

private:
    void SetYuvMatrix();
    void SetRgbOutputLevel();
    [[nodiscard]] bool Open();

    void UpdateSubtitle(const bool fApplyDefStyle = true);
    void SetSubtitle(ISubStream* const pSubStream, const bool fApplyDefStyle = true);
    void InvalidateSubtitle(const REFERENCE_TIME rtInvalidate = -1, const DWORD_PTR nSubtitleId = -1);

    [[nodiscard]] HRESULT UpdateParamFromConsumer(const bool getNameAndVersion = false);

    [[nodiscard]] int FindPreferedLanguage(const bool fHideToo = true);
    void UpdatePreferedLanguages(const CString l);

    // the text input pin is using these
    void AddSubStream(ISubStream* pSubStream);
    void RemoveSubStream(ISubStream* pSubStream);
    [[nodiscard]] HRESULT CheckInputType(const CMediaType* pmt);

    [[nodiscard]] HRESULT GetIsEmbeddedSubStream(const int iSelected, bool* fIsEmbedded);

    [[nodiscard]] bool LoadExternalSubtitle(IFilterGraph* const pGraph);

    [[nodiscard]] HRESULT GetRidOfVSFilter();
    HRESULT StartStreaming();
    void UpdateSegment();

    [[nodiscard]] HRESULT FindAndConnectConsumer(IFilterGraph* const pGraph);
    void ConnectPotPlayerSubtitlePins();
    void ConnectPotPlayerSubtitlePin(IPin* const output);

    void UpdateLanguageCount();

    CStringW DumpProviderInfo();
    CStringW DumpConsumerInfo();

private:
    class CFileReloaderData
    {
    public:
        ATL::CEvent ThreadStartedEvent, EndThreadEvent, RefreshEvent;
        CAtlList<CString> files;
        CAtlArray<CTime> mtime;
    } m_frd;

    void SetupFRD(CStringArray& paths, CAtlArray<HANDLE>& handles);
    DWORD ThreadProc();

private:
    ColorConvTable::YuvMatrixType m_video_yuv_matrix_decided_by_sub;
    ColorConvTable::YuvRangeType m_video_yuv_range_decided_by_sub;

    ISubStream* m_curSubStream;
    CInterfaceList<ISubStream> m_pSubStreams;
    CAtlList<bool> m_fIsSubStreamEmbeded;

    // critical section protecting all
    CCritSec m_csFilter;

    CCritSec m_csProviderFields; // critical section protecting fields to be read by consumer
                                 // it is needed because otherwise consumer has to hold m_csSubLock which may be holded
                                 // by renderring thread for a long time

    CCritSec m_csConsumer; // critical section protecting m_consumer

    CComPtr<IXySubRenderProvider> m_sub_provider;

    CAtlArray<SubtitleInputPin2*> m_pSubtitleInputPin;

    // don't set the "hide subtitles" stream until we are finished with loading
    bool m_fLoading;

    bool m_not_first_pause;

    SystrayIconData m_tbid;
    HANDLE m_hSystrayThread;

    CComPtr<ISubRenderConsumer> m_consumer;
    ULONGLONG m_context_id;

    REFERENCE_TIME m_last_requested;

    // Renderers stamp frames with segment start + scaled stream time; external
    // subtitles are timed in media time, so remember the segment to map back.
    REFERENCE_TIME m_segment_start;
    double m_playback_rate;
    bool m_external_subtitle;
    REFERENCE_TIME m_paused_stream_time;

    bool m_workaround_mpc_hc; // enable workaround for MPC-HC to prevent be removed from the graph

    bool m_disconnect_entered;

    CStringW m_filter_info_string;

#ifdef SUBTITLE_FRAME_DUMP_FILE
    int m_dump_subtitle_frame_start_rt;
    int m_dump_subtitle_frame_end_rt;
    bool m_dump_subtitle_frame_to_txt;
    bool m_dump_subtitle_frame_alpha_channel;
    bool m_dump_subtitle_frame_rgb_bmp;
    DWORD m_dump_subtitle_frame_background_color;
#endif
};
