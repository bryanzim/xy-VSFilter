#include "stdafx.h"
#include "DSUtil.h"
#include "DSMPropertyBag.h"

//
// IDSMPropertyBagImpl
//

IDSMPropertyBagImpl::IDSMPropertyBagImpl()
{
}

IDSMPropertyBagImpl::~IDSMPropertyBagImpl()

{
}

// IPropertyBag

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::Read(const LPCOLESTR pszPropName, VARIANT* pVar, IErrorLog* pErrorLog)
{
    CheckPointer(pVar, E_POINTER);
    if (pVar->vt != VT_EMPTY)
    {
        return E_INVALIDARG;
    }
    const CStringW value{ Lookup(pszPropName) };
    if (value.IsEmpty())
    {
        return E_FAIL;
    }
    CComVariant(value).Detach(pVar);
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::Write(const LPCOLESTR pszPropName, VARIANT* pVar)
{
    return SetProperty(pszPropName, pVar);
}

// IPropertyBag2

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::Read(const ULONG cProperties, PROPBAG2* pPropBag, IErrorLog* pErrLog, VARIANT* pvarValue, HRESULT* phrError)
{
    CheckPointer(pPropBag, E_POINTER);
    CheckPointer(pvarValue, E_POINTER);
    CheckPointer(phrError, E_POINTER);
    for (ULONG i{ 0U }; i < cProperties; phrError[i] = S_OK, ++i)
    {
        CComVariant(Lookup(pPropBag[i].pstrName)).Detach(pvarValue);
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::Write(const ULONG cProperties, PROPBAG2* pPropBag, VARIANT* pvarValue)
{
    CheckPointer(pPropBag, E_POINTER);
    CheckPointer(pvarValue, E_POINTER);
    for (ULONG i{ 0U }; i < cProperties; ++i)
    {
        static_cast<void>(SetProperty(pPropBag[i].pstrName, &pvarValue[i]));
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::CountProperties(ULONG* pcProperties)
{
    CheckPointer(pcProperties, E_POINTER);
    *pcProperties = GetSize();
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::GetPropertyInfo(ULONG iProperty, const ULONG cProperties, PROPBAG2* pPropBag, ULONG* pcProperties)
{
    CheckPointer(pPropBag, E_POINTER);
    CheckPointer(pcProperties, E_POINTER);
    for (ULONG i{ 0U }; i < cProperties; ++i, ++iProperty, ++(*pcProperties))
    {
        const CStringW key{ GetKeyAt(iProperty) };
        pPropBag[i].pstrName = static_cast<BSTR>(CoTaskMemAlloc((key.GetLength() + 1) * sizeof(WCHAR)));
        if (!pPropBag[i].pstrName)
        {
            return E_FAIL;
        }
        std::wcscpy(pPropBag[i].pstrName, key);
    }
    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMPropertyBagImpl::LoadObject(const LPCOLESTR pstrName, const DWORD dwHint, IUnknown* pUnkObject, IErrorLog* pErrLog)

{
    return E_NOTIMPL;
}

// IDSMProperyBag

[[nodiscard]] HRESULT IDSMPropertyBagImpl::SetProperty(const LPCWSTR key, const LPCWSTR value)
{
    CheckPointer(key, E_POINTER);
    CheckPointer(value, E_POINTER);
    if (!Lookup(key).IsEmpty())
    {
        static_cast<void>(SetAt(key, value));
    }
    else
    {
        static_cast<void>(Add(key, value));
    }
    return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::SetProperty(const LPCWSTR key, VARIANT* var)
{
    CheckPointer(key, E_POINTER);
    CheckPointer(var, E_POINTER);
    if ((var->vt & (VT_BSTR | VT_BYREF)) != VT_BSTR)
    {
        return E_INVALIDARG;
    }
    return SetProperty(key, var->bstrVal);
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::GetProperty(const LPCWSTR key, BSTR* value)
{
    CheckPointer(key, E_POINTER);
    CheckPointer(value, E_POINTER);
    const int i{ FindKey(key) };
    if (i < 0)
    {
        return E_FAIL;
    }
    *value = GetValueAt(i).AllocSysString();
    return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::DelAllProperties()
{
    RemoveAll();
    return S_OK;
}

[[nodiscard]] HRESULT IDSMPropertyBagImpl::DelProperty(const LPCWSTR key)
{
    return Remove(key) ? S_OK : S_FALSE;
}

//
// CDSMResource
//

CCritSec CDSMResource::m_csResources;
CAtlMap<DWORD_PTR, CDSMResource*> CDSMResource::m_resources;

CDSMResource::CDSMResource()
    : tag(0), mime(_T("application/octet-stream"))
{
    CAutoLock cAutoLock(&m_csResources);
    m_resources.SetAt(reinterpret_cast<DWORD_PTR>(this), this);
}

CDSMResource::CDSMResource(const CDSMResource& r)
{
    *this = r;

    CAutoLock cAutoLock(&m_csResources);
    m_resources.SetAt(reinterpret_cast<DWORD_PTR>(this), this);
}

CDSMResource::CDSMResource(const LPCWSTR name, const LPCWSTR desc, const LPCWSTR mime, BYTE* const pData, const int len, const DWORD_PTR tag)
{
    this->name = name;
    this->desc = desc;
    this->mime = mime;
    data.SetCount(len);
    std::memcpy(data.GetData(), pData, data.GetCount());
    this->tag = tag;

    CAutoLock cAutoLock(&m_csResources);
    m_resources.SetAt(reinterpret_cast<DWORD_PTR>(this), this);
}

CDSMResource::~CDSMResource()
{
    CAutoLock cAutoLock(&m_csResources);
    m_resources.RemoveKey(reinterpret_cast<DWORD_PTR>(this));
}

void CDSMResource::operator=(const CDSMResource& r)
{
    tag = r.tag;
    name = r.name;
    desc = r.desc;
    mime = r.mime;
    data.Copy(r.data);
}

//
// IDSMResourceBagImpl
//

IDSMResourceBagImpl::IDSMResourceBagImpl()
{
}

// IDSMResourceBag

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(DWORD) IDSMResourceBagImpl::ResGetCount()
{
    return m_resources.GetCount();
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMResourceBagImpl::ResGet(const DWORD iIndex, BSTR* ppName, BSTR* ppDesc, BSTR* ppMime, BYTE** ppData, DWORD* pDataLen, DWORD_PTR* pTag)
{
    if (ppData)
    {
        CheckPointer(pDataLen, E_POINTER);
    }

    if (iIndex >= m_resources.GetCount())
    {
        return E_INVALIDARG;
    }

    CDSMResource& r{ m_resources[iIndex] };

    if (ppName)
    {
        *ppName = r.name.AllocSysString();
    }
    if (ppDesc)
    {
        *ppDesc = r.desc.AllocSysString();
    }
    if (ppMime)
    {
        *ppMime = r.mime.AllocSysString();
    }
    if (ppData)
    {
        *pDataLen = r.data.GetCount();
        std::memcpy(*ppData = reinterpret_cast<BYTE*>(CoTaskMemAlloc(*pDataLen)), r.data.GetData(), *pDataLen);
    }
    if (pTag)
    {
        *pTag = r.tag;
    }

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMResourceBagImpl::ResSet(const DWORD iIndex, const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* pData, const DWORD len, const DWORD_PTR tag)
{
    if (iIndex >= m_resources.GetCount())
    {
        return E_INVALIDARG;
    }

    CDSMResource& r{ m_resources[iIndex] };

    if (pName)
    {
        r.name = pName;
    }
    if (pDesc)
    {
        r.desc = pDesc;
    }
    if (pMime)
    {
        r.mime = pMime;
    }
    if (pData || (len == 0))
    {
        r.data.SetCount(len);
        if (pData)
        {
            std::memcpy(r.data.GetData(), pData, r.data.GetCount());
        }
    }
    r.tag = tag;

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMResourceBagImpl::ResAppend(const LPCWSTR pName, const LPCWSTR pDesc, const LPCWSTR pMime, BYTE* pData, const DWORD len, const DWORD_PTR tag)
{
    return ResSet(m_resources.Add(CDSMResource()), pName, pDesc, pMime, pData, len, tag);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMResourceBagImpl::ResRemoveAt(const DWORD iIndex)
{
    if (iIndex >= m_resources.GetCount())
    {
        return E_INVALIDARG;
    }

    m_resources.RemoveAt(iIndex);

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMResourceBagImpl::ResRemoveAll(const DWORD_PTR tag)
{
    if (tag)
    {
        for (int i{ static_cast<int>(m_resources.GetCount() - 1) }; i >= 0; --i)
        {
            if (m_resources[i].tag == tag)
            {
                m_resources.RemoveAt(i);
            }
        }
    }
    else
    {
        m_resources.RemoveAll();
    }

    return S_OK;
}

//
// CDSMChapter
//

CDSMChapter::CDSMChapter()
{
    order = counter++;
    rt = 0;
}

CDSMChapter::CDSMChapter(const REFERENCE_TIME rt, const LPCWSTR name)
{
    order = counter++;
    this->rt = rt;
    this->name = name;
}

void CDSMChapter::operator=(const CDSMChapter& c)
{
    order = c.counter;
    rt = c.rt;
    name = c.name;
}

int CDSMChapter::counter{ 0 };

[[nodiscard]] int CDSMChapter::Compare(const void* const a, const void* const b)

{
    const CDSMChapter* const ca{ reinterpret_cast<const CDSMChapter*>(a) };
    const CDSMChapter* const cb{ reinterpret_cast<const CDSMChapter*>(b) };

    if (ca->rt > cb->rt)
    {
        return 1;
    }
    else if (ca->rt < cb->rt)
    {
        return -1;
    }

    return ca->order - cb->order;
}

//
// IDSMChapterBagImpl
//

IDSMChapterBagImpl::IDSMChapterBagImpl()
{
    m_fSorted = false;
}

// IDSMRChapterBag

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(DWORD) IDSMChapterBagImpl::ChapGetCount()
{
    return m_chapters.GetCount();
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapGet(const DWORD iIndex, REFERENCE_TIME* prt, BSTR* ppName)
{
    if (iIndex >= m_chapters.GetCount())
    {
        return E_INVALIDARG;
    }

    const CDSMChapter& c{ m_chapters[iIndex] };

    if (prt)
    {
        *prt = c.rt;
    }
    if (ppName)
    {
        *ppName = c.name.AllocSysString();
    }

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapSet(const DWORD iIndex, const REFERENCE_TIME rt, const LPCWSTR pName)
{
    if (iIndex >= m_chapters.GetCount())
    {
        return E_INVALIDARG;
    }

    CDSMChapter& c{ m_chapters[iIndex] };

    c.rt = rt;
    if (pName)
    {
        c.name = pName;
    }

    m_fSorted = false;

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapAppend(const REFERENCE_TIME rt, const LPCWSTR pName)
{
    return ChapSet(m_chapters.Add(CDSMChapter()), rt, pName);
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapRemoveAt(const DWORD iIndex)
{
    if (iIndex >= m_chapters.GetCount())
    {
        return E_INVALIDARG;
    }

    m_chapters.RemoveAt(iIndex);

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapRemoveAll()
{
    m_chapters.RemoveAll();

    m_fSorted = false;

    return S_OK;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(long) IDSMChapterBagImpl::ChapLookup(REFERENCE_TIME* prt, BSTR* ppName)
{
    CheckPointer(prt, -1);

    ChapSort();

    const int i{ range_bsearch(m_chapters, *prt) };
    if (i < 0)
    {
        return -1;
    }

    *prt = m_chapters[i].rt;
    if (ppName)
    {
        *ppName = m_chapters[i].name.AllocSysString();
    }

    return i;
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP IDSMChapterBagImpl::ChapSort()
{
    if (m_fSorted)
    {
        return S_FALSE;
    }
    std::qsort(m_chapters.GetData(), m_chapters.GetCount(), sizeof(CDSMChapter), CDSMChapter::Compare);
    m_fSorted = true;
    return S_OK;
}

//
// CDSMChapterBag
//

CDSMChapterBag::CDSMChapterBag(const LPUNKNOWN pUnk, HRESULT* const phr)
    : CUnknown(_T("CDSMChapterBag"), nullptr)
{
}

[[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP CDSMChapterBag::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);

    return QI(IDSMChapterBag) __super::NonDelegatingQueryInterface(riid, ppv);
}
