#pragma once

#include "../../../subtitles/SubtitleInputPin.h"

class XySubFilter;

class SubtitleInputPin2 : public CSubtitleInputPin
{
public:
    SubtitleInputPin2(XySubFilter* const pFilter, CCritSec* const pLock, CCritSec* const pSubLock, HRESULT* const phr);

protected:
    virtual void AddSubStream(ISubStream* pSubStream);
    virtual void RemoveSubStream(ISubStream* pSubStream);
    virtual void InvalidateSubtitle(const REFERENCE_TIME rtStart, ISubStream* pSubStream);

    [[nodiscard]] DECLSPEC_NOTHROW STDMETHODIMP_(CSubtitleInputPinHelper*) CreateHelper(const CMediaType& mt, IPin* pReceivePin);

    [[nodiscard]] HRESULT CheckMediaType(const CMediaType* pmt);

protected:
    XySubFilter* xy_sub_filter;
};
