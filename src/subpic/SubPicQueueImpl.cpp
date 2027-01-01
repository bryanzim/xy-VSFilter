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

#include "stdafx.h"
#include "SubPicQueueImpl.h"
#include "../dsutil/DSUtil.h"
#include "CRect2.h"

#include "SubPicProviderExWrapper.h"
#include "SimpleSubPicWrapper.h"

#define CSUBPICQUEUE_THREAD_PROC_WAIT_TIMEOUT 20
#define CSUBPICQUEUE_LOOKUP_WAIT_TIMEOUT 40
#define CSUBPICQUEUE_UPDATEQUEUE_WAIT_TIMEOUT 100

//
// CSubPicQueueImpl
//

CSubPicQueueImpl::CSubPicQueueImpl(ISubPicExAllocator* const pAllocator, HRESULT* phr, const int* const prefered_colortype /*=NULL*/, const int prefered_colortype_num /*=0*/)
    : CUnknown(NAME("CSubPicQueueImpl"), nullptr), m_fps(25.0), m_rtNow(0), m_rtNowLast(0), m_pAllocator(pAllocator)
{
    if (phr)
    {
        *phr = S_OK;
    }

    if (!m_pAllocator)
    {
        if (phr)
        {
            *phr = E_FAIL;
        }
        return;
    }
    for (int i{ 0 }; i < prefered_colortype_num; ++i)
    {
        m_prefered_colortype.AddTail(prefered_colortype[i]);
    }
    if (m_prefered_colortype.IsEmpty())
    {
        m_prefered_colortype.AddTail(MSP_AYUV_PLANAR);
        m_prefered_colortype.AddTail(MSP_AYUV);
        m_prefered_colortype.AddTail(MSP_XY_AUYV);
        m_prefered_colortype.AddTail(MSP_RGBA);
    }
}

CSubPicQueueImpl::~CSubPicQueueImpl()

{
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    return QI(ISubPicQueue)
        QI(ISimpleSubPicProvider) __super::NonDelegatingQueryInterface(riid, ppv);
}

// ISubPicQueue

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::SetSubPicProvider(ISubPicProvider* pSubPicProvider)
{
    if (pSubPicProvider != nullptr)
    {
        return SetSubPicProviderEx(CSubPicProviderExWrapper::GetSubPicProviderExWrapper(pSubPicProvider));
    }
    else
    {
        return SetSubPicProviderEx(nullptr);
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::GetSubPicProvider(ISubPicProvider** pSubPicProvider)
{
    if (!pSubPicProvider)
    {
        return E_POINTER;
    }

    CAutoLock cAutoLock(&m_csSubPicProvider);

    if (m_pSubPicProviderEx)
    {
        *pSubPicProvider = m_pSubPicProviderEx;
        (*pSubPicProvider)->AddRef();
    }

    return !!*pSubPicProvider ? S_OK : E_FAIL;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::SetFPS(const double fps)
{
    m_fps = fps;

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::SetTime(const REFERENCE_TIME rtNow)
{
    m_rtNow = rtNow;

    return S_OK;
}

// ISubPicQueueEx

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::SetSubPicProvider(IUnknown* subpic_provider)
{
    if (subpic_provider != nullptr)
    {
        const CComQIPtr<ISubPicProviderEx> tmp{ subpic_provider };
        if (tmp)
        {
            return SetSubPicProviderEx(tmp);
        }
        else
        {
            const CComQIPtr<ISubPicProvider> tmp2{ subpic_provider };
            if (tmp2)
            {
                return SetSubPicProvider(tmp);
            }
        }
        return E_NOTIMPL;
    }
    else
    {
        return SetSubPicProviderEx(nullptr);
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueImpl::GetSubPicProvider(IUnknown** subpic_provider)
{
    if (!subpic_provider)
    {
        return E_POINTER;
    }

    CAutoLock cAutoLock(&m_csSubPicProvider);

    if (m_pSubPicProviderEx)
    {
        *subpic_provider = m_pSubPicProviderEx;
        (*subpic_provider)->AddRef();
    }

    return !!*subpic_provider ? S_OK : E_FAIL;
}

// private

[[nodiscard]] HRESULT CSubPicQueueImpl::SetSubPicProviderEx(ISubPicProviderEx* const pSubPicProviderEx)
{
    //	if(m_pSubPicProvider != pSubPicProvider)
    {
        CAutoLock cAutoLock(&m_csSubPicProvider);
        m_pSubPicProviderEx = pSubPicProviderEx;

        if ((m_pSubPicProviderEx != nullptr) && (m_pAllocator != nullptr))
        {
            POSITION pos{ m_prefered_colortype.GetHeadPosition() };
            while (pos != nullptr)
            {
                const int color_type{ m_prefered_colortype.GetNext(pos) };
                if (m_pSubPicProviderEx->IsColorTypeSupported(color_type) &&
                    m_pAllocator->IsSpdColorTypeSupported(color_type))
                {
                    m_pAllocator->SetSpdColorType(color_type);
                    break;
                }
            }
        }
    }
    static_cast<void>(Invalidate());

    return S_OK;
}

[[nodiscard]] HRESULT CSubPicQueueImpl::GetSubPicProviderEx(ISubPicProviderEx** pSubPicProviderEx)
{
    if (!pSubPicProviderEx)
    {
        return E_POINTER;
    }

    CAutoLock cAutoLock(&m_csSubPicProvider);

    if (m_pSubPicProviderEx)
    {
        *pSubPicProviderEx = m_pSubPicProviderEx;
        (*pSubPicProviderEx)->AddRef();
    }

    return !!*pSubPicProviderEx ? S_OK : E_FAIL;
}

[[nodiscard]] HRESULT CSubPicQueueImpl::RenderTo(ISubPicEx* const pSubPic, REFERENCE_TIME rtStart, REFERENCE_TIME rtStop, const double fps, const BOOL bIsAnimated)
{
    HRESULT hr{ E_FAIL };

    if (!pSubPic)
    {
        return hr;
    }

    CComPtr<ISubPicProviderEx> pSubPicProviderEx;
    if (FAILED(GetSubPicProviderEx(&pSubPicProviderEx)) || !pSubPicProviderEx)
    {
        return hr;
    }

    if (FAILED(pSubPicProviderEx->Lock()))
    {
        return hr;
    }

    SubPicDesc spd;
    if (SUCCEEDED(pSubPic->Lock(spd)))
    {
        const DWORD color{ 0xFF000000U };
        //		if(spd.type == MSP_YUY2 || spd.type == MSP_YV12 || spd.type == MSP_IYUV)
        //		{
        //			color = 0xFF801080;
        //			//color = 0xFF000000;
        //		}
        //		else if(spd.type == MSP_AYUV)
        //		{
        //			color = 0xFF108080;
        //		}
        //		else
        //		{
        //			color = 0xFF000000;
        //		}
        if (SUCCEEDED(pSubPic->ClearDirtyRect(color)))
        {
            CAtlList<CRect> rectList;

            hr = pSubPicProviderEx->RenderEx(spd, bIsAnimated ? rtStart : ((rtStart + rtStop) / 2), fps, rectList);

            DbgLog((LOG_TRACE, 3, "CSubPicQueueImpl::RenderTo => GetStartPosition"));
            const POSITION pos{ pSubPicProviderEx->GetStartPosition(rtStart, fps) };

            DbgLog((LOG_TRACE, 3, "CSubPicQueueImpl::RenderTo => GetStartStop rtStart:%lu", static_cast<ULONG>(rtStart) / 10000));
            pSubPicProviderEx->GetStartStop(pos, fps, rtStart, rtStop);
            DbgLog((LOG_TRACE, 3, "rtStart:%lu", static_cast<ULONG>(rtStart) / 10000));

            // DbgLog((LOG_TRACE, 3, TEXT("rtStart=%lu rtStop=%lu pos:%x fps:%f"), (ULONG)rtStart/10000, (ULONG)rtStop/10000, pos, fps));

            pSubPic->SetStart(rtStart);
            pSubPic->SetStop(rtStop);

            pSubPic->UnlockEx(&rectList);
        }
    }

    pSubPicProviderEx->Unlock();

    return hr;
}

//
// CSubPicQueue
//

CSubPicQueue::CSubPicQueue(const int nMaxSubPic, const BOOL bDisableAnim, ISubPicExAllocator* const pAllocator, HRESULT* phr)
    : CSubPicQueueImpl(pAllocator, phr), m_nMaxSubPic(nMaxSubPic), m_bDisableAnim(bDisableAnim), m_rtQueueStart(0)
{
    // InitTracer;
    DbgLog((LOG_TRACE, 3, "CSubPicQueue::CSubPicQueue"));
    // Trace(_T("SubPicQueue constructing\n"));

    if (phr && FAILED(*phr))
    {
        return;
    }

    if (m_nMaxSubPic < 1)
    {
        if (phr)
        {
            *phr = E_INVALIDARG;
        }
        return;
    }

    m_fBreakBuffering = false;
    for (int i{ 0 }; i < EVENT_COUNT; ++i)
    {
        m_ThreadEvents[i] = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    }
    for (int i{ 0 }; i < QueueEvents_COUNT; ++i)
    {
        m_QueueEvents[i] = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    }
    if (m_nMaxSubPic > 0)
    {
        SetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
    }


    // m_subPos = NULL;

    CAMThread::Create();
}

CSubPicQueue::~CSubPicQueue()
{
    m_fBreakBuffering = true;
    // SetEvent(m_ThreadEvents[EVENT_EXIT]);
    CAMThread::CallWorker(EVENT_EXIT);
    CAMThread::Close();
    for (int i{ 0 }; i < QueueEvents_COUNT; ++i)
    {
        CloseHandle(m_QueueEvents[i]);
    }
    for (int i{ 0 }; i < EVENT_COUNT; ++i)
    {
        CloseHandle(m_ThreadEvents[i]);
    }
    DbgLog((LOG_TRACE, 3, "CSubPicQueue::~CSubPicQueue"));
    // ReleaseTracer;
}

// ISubPicQueue

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueue::SetFPS(const double fps)
{
    const HRESULT hr{ __super::SetFPS(fps) };
    if (FAILED(hr))
    {
        return hr;
    }

    // SetEvent(m_ThreadEvents[EVENT_TIME]);
    // CallWorker(EVENT_TIME);
    UpdateQueue();

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueue::SetTime(const REFERENCE_TIME rtNow)
{
    const HRESULT hr{ __super::SetTime(rtNow) };
    if (FAILED(hr))
    {
        return hr;
    }

    // SetEvent(m_ThreadEvents[EVENT_TIME]);
    // DbgLog((LOG_LOCKING, 3, "SetTime::CallWorker(EVENT_TIME)"));
    // CallWorker(EVENT_TIME);
    UpdateQueue();

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueue::Invalidate(const REFERENCE_TIME rtInvalidate)
{
    {
        //		CAutoLock cQueueLock(&m_csQueueLock);
        //		RemoveAll();

        m_rtInvalidate = rtInvalidate;
        m_fBreakBuffering = true;
        UpdateQueue();
    }

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CSubPicQueue::LookupSubPic(const REFERENCE_TIME rtNow, ISubPic** ppSubPic)
{
    *ppSubPic = nullptr;
    // if(SUCCEEDED(GetSubPicProvider(&pSubPicProvider)) && pSubPicProvider)
    {
        //	if(pSubPicProvider->GetStartPosition(rtNow, fps))
        {
            CAutoLock cQueueLock(&m_csQueueLock);
            const int count{ static_cast<int>(m_Queue.GetCount()) };
            if (count > 0)
            {
                if (WaitForSingleObject(m_QueueEvents[QueueEvents_NOTEMPTY], CSUBPICQUEUE_LOOKUP_WAIT_TIMEOUT) == WAIT_OBJECT_0)
                {
                    POSITION pos{ m_Queue.GetHeadPosition() };
                    while (pos)
                    {
                        CComPtr<ISubPic> pSubPic{ m_Queue.GetNext(pos) };
                        // DbgLog((LOG_TRACE, 3, "picStart:%lu picStop:%lu rtNow:%lu", (ULONG)pSubPic->GetStart()/10000, (ULONG)pSubPic->GetStop()/10000, (ULONG)rtNow/10000));
                        if (pSubPic->GetStart() > rtNow)
                        {
                            break;
                        }
                        else if (rtNow < pSubPic->GetStop())
                        {
                            *ppSubPic = pSubPic.Detach();
                            break;
                        }
                    }
                    const int queueCount{ static_cast<int>(m_Queue.GetCount()) };
                    if (queueCount > 0)
                    {
                        SetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
                    }
                    else
                    { // important
                        ResetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
                    }
                    if (count < m_nMaxSubPic)
                    {
                        SetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
                    }
                    else
                    { // important
                        ResetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
                    }

                    // DbgLog((LOG_TRACE, 3, "CSubPicQueue LookupSubPic return"));
                }
            }
        }
    }

    return (!!*ppSubPic);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CSubPicQueue::LookupSubPic(const REFERENCE_TIME now /*[in]*/, ISimpleSubPic** output_subpic /*[out]*/)
{
    // ToDo: fix me
    return false;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueue::GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop)
{
    CAutoLock cQueueLock(&m_csQueueLock);

    nSubPics = m_Queue.GetCount();
    rtNow = m_rtNow;
    rtStart = m_rtQueueStart;
    rtStop = m_Queue.GetCount() > 0 ? m_Queue.GetTail()->GetStop() : rtStart;

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueue::GetStats(const int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop)
{
    CAutoLock cQueueLock(&m_csQueueLock);

    rtStart = rtStop = -1;

    if ((nSubPic >= 0) && (nSubPic < static_cast<int>(m_Queue.GetCount())))
    {
        if (const POSITION pos{ m_Queue.FindIndex(nSubPic) })
        {
            rtStart = m_Queue.GetAt(pos)->GetStart();
            rtStop = m_Queue.GetAt(pos)->GetStop();
        }
    }
    else
    {
        return E_INVALIDARG;
    }

    return S_OK;
}

// private

[[nodiscard]] REFERENCE_TIME CSubPicQueue::UpdateQueue()
{
    // DbgLog((LOG_TRACE, 3, "CSubPicQueue UpdateQueue"));
    REFERENCE_TIME rtNow{ 0 };


    // if(WaitForMultipleObjects(QueueEvents_COUNT, m_QueueEvents, true, CSUBPICQUEUE_UPDATEQUEUE_WAIT_TIMEOUT))
    {
        CAutoLock cQueueLock(&m_csQueueLock);
        rtNow = m_rtNow;
        int count{ static_cast<int>(m_Queue.GetCount()) };
        if (rtNow < m_rtQueueStart)
        {
            m_Queue.RemoveAll();
            count = 0;
        }
        else
        {
            while ((count > 0) && (rtNow >= m_Queue.GetHead()->GetStop()))
            {
                m_Queue.RemoveHead();
                --count;
            }
        }
        if (count > 0)
        {
            rtNow = m_Queue.GetTail()->GetStop();
        }
        m_rtQueueStart = m_rtNow;
        if (count > 0)
        {
            SetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
        }
        else
        { // important
            ResetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
        }
        if (count < m_nMaxSubPic)
        {
            SetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
        }
        else
        { // important
            ResetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
        }
    }
    return (rtNow);
}

[[nodiscard]] int CSubPicQueue::GetQueueCount()
{
    CAutoLock cQueueLock(&m_csQueueLock);

    return m_Queue.GetCount();
}
void CSubPicQueue::AppendQueue(ISubPic* const pSubPic)
{
    CAutoLock cQueueLock(&m_csQueueLock);

    m_Queue.AddTail(pSubPic);
}

// overrides

[[nodiscard]] DWORD CSubPicQueue::ThreadProc()
{
    const BOOL bDisableAnim{ m_bDisableAnim };
    SetThreadPriority(m_hThread, bDisableAnim ? THREAD_PRIORITY_LOWEST : THREAD_PRIORITY_ABOVE_NORMAL /*THREAD_PRIORITY_BELOW_NORMAL*/);

    // Trace(_T("CSubPicQueue Thread Start\n"));
    DbgLog((LOG_TRACE, 3, "CSubPicQueue Thread Start"));
    // while((WaitForMultipleObjects(EVENT_COUNT, m_ThreadEvents, FALSE, INFINITE) - WAIT_OBJECT_0) == EVENT_TIME)
    DWORD request;
    while (true)
    {
        if (CheckRequest(&request))
        {
            if (request == EVENT_EXIT)
            {
                break;
            }
        }
        if (WaitForSingleObject(m_QueueEvents[QueueEvents_NOTFULL], CSUBPICQUEUE_THREAD_PROC_WAIT_TIMEOUT) != WAIT_OBJECT_0)
        {
            continue;
        }

        bool failed{ true };
        bool reachEnd{ false };
        CComPtr<ISubPicEx> pSubPic;
        CComPtr<ISubPicEx> pStatic;
        CComPtr<ISubPicProviderEx> pSubPicProviderEx;

        const double fps{ m_fps };
        [[maybe_unused]] const int nMaxSubPic{ m_nMaxSubPic };

        m_csQueueLock.Lock();
        REFERENCE_TIME rtNow{ 0 };
        if (m_Queue.GetCount() > 0)
        {
            rtNow = m_Queue.GetTail()->GetStop();
        }
        if (rtNow < m_rtNow)
        {
            rtNow = m_rtNow;
        }
        const CComPtr<ISubPicExAllocator> pAllocator{ m_pAllocator };
        m_csQueueLock.Unlock();

        // for(int i=0;i<1;++i)
        {
            if (FAILED(pAllocator->AllocDynamicEx(&pSubPic)) || (pAllocator->IsDynamicWriteOnly() && FAILED(pAllocator->GetStaticEx(&pStatic))))
            {
                break;
            }

            if (SUCCEEDED(GetSubPicProviderEx(&pSubPicProviderEx)) && pSubPicProviderEx && SUCCEEDED(pSubPicProviderEx->Lock()))
            {
                REFERENCE_TIME rtStart, rtStop;

                // DbgLog((LOG_TRACE, 3, "CSubPicQueue::ThreadProc => GetStartPosition"));
                const POSITION pos{ pSubPicProviderEx->GetStartPosition(rtNow, fps) };

                // DbgLog((LOG_TRACE, 3, "pos:%x, m_fBreakBuffering:%d GetCount():%d nMaxSubPic:%d", pos, m_fBreakBuffering, GetCount(), nMaxSubPic));

                if (pos != nullptr) //! m_fBreakBuffering
                {
                    reachEnd = false;
                    ASSERT(m_Queue.GetCount() < static_cast<std::size_t>(nMaxSubPic));

                    // DbgLog((LOG_TRACE, 3, "CSubPicQueue::ThreadProc => GetStartStop"));
                    pSubPicProviderEx->GetStartStop(pos, fps, rtStart, rtStop);

                    // DbgLog((LOG_TRACE, 3, "rtStart=%lu rtStop=%lu fps=%f rtNow=%lu m_rtNow=%lu", (ULONG)rtStart/10000, (ULONG)rtStop/10000,
                    //	fps, (ULONG)rtNow/10000, (ULONG)m_rtNow/10000));

                    if (m_rtNow >= rtStop)
                    {
                        break;
                    }
                    // if(rtStart >= m_rtNow + 60*10000000i64) // we are already one minute ahead, this should be enough
                    //	break;

                    if (rtNow < rtStop)
                    {
                        const bool bIsAnimated{ pSubPicProviderEx->IsAnimated(pos) && !bDisableAnim };
                        if (pAllocator->IsDynamicWriteOnly())
                        // if(true)
                        {
                            const HRESULT hr{ RenderTo(pStatic, rtStart, rtStop, fps, bIsAnimated) };
                            if (FAILED(hr) || (S_OK != hr) // subpic was probably empty
                                || FAILED(pStatic->CopyTo(pSubPic)))
                            {
                                break;
                            }
                        }
                        else
                        {
                            const HRESULT hr{ RenderTo(pSubPic, rtStart, rtStop, fps, bIsAnimated) };
                            if (FAILED(hr) || (S_OK != hr)) // subpic was probably empty
                            {
                                break;
                            }
                        }
                        /*DbgLog((LOG_TRACE, 3, "picStart:%lu picStop:%lu seg:%d idx:%d pos:%x",
                            (ULONG)pSubPic->GetStart()/10000,
                            (ULONG)pSubPic->GetStop()/10000,
                            (int)pos >> 16, (int)pos & ((1<<16)-1)));*/
                        failed = false;
                    }
                }
                else
                {
                    reachEnd = true;
                }
                pSubPicProviderEx->Unlock();
                pSubPicProviderEx = nullptr;
            }
        }

        m_csQueueLock.Lock();
        if (!failed)
        {
            m_Queue.AddTail(pSubPic);
        }
        const int count{ static_cast<int>(m_Queue.GetCount()) };
        if (count > 0)
        {
            SetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
        }
        else
        { // important
            ResetEvent(m_QueueEvents[QueueEvents_NOTEMPTY]);
        }
        if (count < m_nMaxSubPic)
        {
            SetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
        }
        else
        { // important
            ResetEvent(m_QueueEvents[QueueEvents_NOTFULL]);
        }
        m_csQueueLock.Unlock();

        if (reachEnd)
        {
            Sleep(CSUBPICQUEUE_THREAD_PROC_WAIT_TIMEOUT);
        }

        // if(failed)
        //{
        //	if(pSubPicProvider!=NULL)
        //		pSubPicProvider->Unlock();
        //	ReleaseSemaphore(m_semNotFull, 1, NULL);
        // }
        // else
        //	ReleaseSemaphore(m_semNotEmpty, 1, NULL);

        // DbgLog((LOG_LOCKING, 3, "ReleaseMutex m_mtxResetNotFull"));
        // ReleaseMutex(m_mtxResetNotFull);
    }

    // Trace(_T("CSubPicQueue Thread Return\n"));
    DbgLog((LOG_TRACE, 3, "CSubPicQueue Thread Return"));
    Reply(EVENT_EXIT);
    return (0);
}

//
// CSubPicQueueNoThread
//

CSubPicQueueNoThread::CSubPicQueueNoThread(ISubPicExAllocator* const pAllocator, HRESULT* const phr, const int* const prefered_colortype /*=NULL*/, const int prefered_colortype_num /*=0*/)
    : CSubPicQueueImpl(pAllocator, phr, prefered_colortype, prefered_colortype_num)
{
}

CSubPicQueueNoThread::~CSubPicQueueNoThread()

{
}

// ISubPicQueue

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueNoThread::Invalidate(const REFERENCE_TIME rtInvalidate)
{
    CAutoLock cQueueLock(&m_csLock);

    if (m_pSubPic && (m_pSubPic->GetStop() >= rtInvalidate))
    {
        m_pSubPic = nullptr;
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CSubPicQueueNoThread::LookupSubPic(const REFERENCE_TIME rtNow, ISubPic** ppSubPic)
{
    if (ppSubPic != nullptr)
    {
        ISubPicEx* temp;
        const bool result{ LookupSubPicEx(rtNow, &temp) };
        *ppSubPic = temp;
        return result;
    }
    else
    {
        return LookupSubPicEx(rtNow, nullptr);
    }
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(bool) CSubPicQueueNoThread::LookupSubPic(const REFERENCE_TIME now /*[in]*/, ISimpleSubPic** output_subpic /*[out]*/)
{
    if (output_subpic != nullptr)
    {
        CComPtr<ISubPicEx> temp;
        const bool result{ LookupSubPicEx(now, &temp) };
        (*output_subpic = DEBUG_NEW SimpleSubPicWrapper(temp))->AddRef();
        return result;
    }
    else
    {
        return LookupSubPicEx(now, nullptr);
    }
}


[[nodiscard]] bool CSubPicQueueNoThread::LookupSubPicEx(const REFERENCE_TIME rtNow, ISubPicEx** ppSubPic)
{
    if (!ppSubPic)
    {
        return (false);
    }

    *ppSubPic = nullptr;

    CComPtr<ISubPicEx> pSubPic;

    {
        CAutoLock cAutoLock(&m_csLock);

        if (!m_pSubPic)
        {
            if (FAILED(m_pAllocator->AllocDynamicEx(&m_pSubPic)))
            {
                return false;
            }
        }

        pSubPic = m_pSubPic;
    }

    if ((pSubPic->GetStart() <= rtNow) && (rtNow < pSubPic->GetStop()))
    {
        (*ppSubPic = pSubPic)->AddRef();
    }
    else
    {
        CComPtr<ISubPicProvider> pSubPicProvider;
        if (SUCCEEDED(GetSubPicProvider(&pSubPicProvider)) && pSubPicProvider && SUCCEEDED(pSubPicProvider->Lock()))
        {
            const double fps{ m_fps };

            if (const POSITION pos{ pSubPicProvider->GetStartPosition(rtNow, fps) })
            {
                const REFERENCE_TIME rtStart{ pSubPicProvider->GetStart(pos, fps) };
                const REFERENCE_TIME rtStop{ pSubPicProvider->GetStop(pos, fps) };

                if ((rtStart <= rtNow) && (rtNow < rtStop))
                {
                    SIZE MaxTextureSize, VirtualSize;
                    POINT VirtualTopLeft;
                    HRESULT hr2;
                    if (SUCCEEDED(hr2 = pSubPicProvider->GetTextureSize(pos, MaxTextureSize, VirtualSize, VirtualTopLeft)))
                    {
                        m_pAllocator->SetMaxTextureSize(MaxTextureSize);
                    }
                    if (m_pAllocator->IsDynamicWriteOnly())
                    {
                        CComPtr<ISubPicEx> pStatic;
                        if (SUCCEEDED(m_pAllocator->GetStaticEx(&pStatic)) && SUCCEEDED(RenderTo(pStatic, rtNow, rtNow + 1, fps, true)) && SUCCEEDED(pStatic->CopyTo(pSubPic)))
                        {
                            (*ppSubPic = pSubPic)->AddRef();
                        }
                    }
                    else
                    {
                        if (SUCCEEDED(RenderTo(m_pSubPic, rtNow, rtNow + 1, fps, true)))
                        {
                            (*ppSubPic = pSubPic)->AddRef();
                        }
                    }
                }
            }

            pSubPicProvider->Unlock();

            if (*ppSubPic)
            {
                CAutoLock cAutoLock(&m_csLock);

                m_pSubPic = *ppSubPic;
            }
        }
    }
    return (!!*ppSubPic);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueNoThread::GetStats(int& nSubPics, REFERENCE_TIME& rtNow, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop)
{
    CAutoLock cAutoLock(&m_csLock);

    nSubPics = 0;
    rtNow = m_rtNow;
    rtStart = rtStop = 0;

    if (m_pSubPic)
    {
        nSubPics = 1;
        rtStart = m_pSubPic->GetStart();
        rtStop = m_pSubPic->GetStop();
    }

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CSubPicQueueNoThread::GetStats(const int nSubPic, REFERENCE_TIME& rtStart, REFERENCE_TIME& rtStop)
{
    CAutoLock cAutoLock(&m_csLock);

    if (!m_pSubPic || (nSubPic != 0))
    {
        return E_INVALIDARG;
    }

    rtStart = m_pSubPic->GetStart();
    rtStop = m_pSubPic->GetStop();

    return S_OK;
}
