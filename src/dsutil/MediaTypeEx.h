#pragma once

class CMediaTypeEx : public CMediaType
{
public:
    explicit CMediaTypeEx();
    explicit CMediaTypeEx(const CMediaType& mt) { CMediaType::operator=(mt); }

    [[nodiscard]] CString ToString(IPin* const pPin = nullptr);

    [[nodiscard]] static CString GetVideoCodecName(const GUID& subtype, const DWORD biCompression);
    [[nodiscard]] static CString GetAudioCodecName(const GUID& subtype, const WORD wFormatTag);
    [[nodiscard]] static CString GetSubtitleCodecName(const GUID& subtype);

    void Dump(CAtlList<CString>& sl);
};
