#pragma once

#include "ISimpleSubPic.h"
#include "SubPicQueueImpl.h"

interface IXyOptions;

//////////////////////////////////////////////////////////////////////////
//
// SimpleSubPicProvider
//

class SimpleSubPicProvider : public CUnknown, public ISimpleSubPicProvider
{
public:
    SimpleSubPicProvider(const int alpha_blt_dst_type, const SIZE spd_size, const RECT video_rect, IXyOptions* const consumer, HRESULT* phr = nullptr);
    virtual ~SimpleSubPicProvider();

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

    [[nodiscard]] bool LookupSubPicEx(const REFERENCE_TIME rtNow, IXySubRenderFrame** sub_render_frame);
    [[nodiscard]] HRESULT GetSubPicProviderEx(ISubPicProviderEx2** pSubPicProviderEx);
    [[nodiscard]] HRESULT RenderTo(IXySubRenderFrame** const pSubPic, const REFERENCE_TIME rtStart, const REFERENCE_TIME rtStop, const double fps, const BOOL bIsAnimated);
    [[nodiscard]] bool IsSpdColorTypeSupported(const int type);

public:
    // ISimpleSubPicProvider

    DECLSPEC_NOTHROW STDMETHODIMP SetSubPicProvider(IUnknown* subpic_provider);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetSubPicProvider(IUnknown** subpic_provider);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetFPS(double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetTime(REFERENCE_TIME rtNow);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Invalidate(REFERENCE_TIME rtInvalidate = -1);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) LookupSubPic(REFERENCE_TIME now /*[in]*/, ISimpleSubPic** output_subpic /*[out]*/);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStats(int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);

private:
    CCritSec m_csSubPicProvider;
    CComPtr<ISubPicProviderEx2> m_pSubPicProviderEx;

    CAtlList<int> m_prefered_colortype;

protected:
    int m_alpha_blt_dst_type;
    SIZE m_spd_size;
    RECT m_video_rect;
    int m_spd_type;
    double m_fps;
    REFERENCE_TIME m_rtNow;

    CComPtr<ISubPicExAllocator> m_pAllocator;

    CCritSec m_csLock;
    REFERENCE_TIME m_subpic_start, m_subpic_stop;
    CComPtr<IXySubRenderFrame> m_pSubPic;

    IXyOptions* m_consumer;
};

//////////////////////////////////////////////////////////////////////////
//
// SimpleSubPicProvider2
//

class SimpleSubPicProvider2 : public CUnknown, public ISimpleSubPicProvider
{
public:
    SimpleSubPicProvider2(const int alpha_blt_dst_type, const SIZE max_size, const SIZE cur_size, const RECT video_rect,
                          IXyOptions* const consumer, HRESULT* phr = nullptr);
    virtual ~SimpleSubPicProvider2();

    DECLARE_IUNKNOWN
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP NonDelegatingQueryInterface(REFIID riid, void** ppv);

public:
    SimpleSubPicProvider2(const SimpleSubPicProvider2&);
    void operator=(const SimpleSubPicProvider2&) const;

    // ISimpleSubPicProvider

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetSubPicProvider(IUnknown* subpic_provider);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetSubPicProvider(IUnknown** subpic_provider);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetFPS(double fps);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP SetTime(REFERENCE_TIME rtNow);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP Invalidate(REFERENCE_TIME rtInvalidate = -1);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) LookupSubPic(REFERENCE_TIME now /*[in]*/, ISimpleSubPic** output_subpic /*[out]*/);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);
    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP GetStats(int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop);

protected:
    int m_alpha_blt_dst_type;
    SIZE m_max_size;
    SIZE m_cur_size;
    RECT m_video_rect;

    double m_fps;
    REFERENCE_TIME m_now;

    ISimpleSubPicProvider* m_cur_provider;
    SimpleSubPicProvider* m_ex_provider;
    CSubPicQueueNoThread* m_old_provider;

    IXyOptions* m_consumer;
};
