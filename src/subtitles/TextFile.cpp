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

#include <atlbase.h>
#include <afxinet.h>

#include "TextFile.h"
#include "Utf8.h"

CTextFile::CTextFile(const enc e)
    : m_encoding(e), m_defaultencoding(e), m_offset(0), m_bufferPos(0), m_bufferCount(0)
{
}

[[nodiscard]] bool CTextFile::Open(const LPCTSTR lpszFileName)
{
    if (!__super::Open(lpszFileName, modeRead | typeBinary | shareDenyNone))
    {
        return false;
    }

    m_encoding = m_defaultencoding;
    m_offset = 0;
    m_bufferCount = false;

    if (__super::GetLength() >= 2)
    {
        WORD w;
        if (sizeof(w) != Read(&w, sizeof(w)))
        {
            return Close(), false;
        }

        if (w == 0xfeff)
        {
            m_encoding = LE16;
            m_offset = 2;
        }
        else if (w == 0xfffe)
        {
            m_encoding = BE16;
            m_offset = 2;
        }
        else if ((w == 0xbbef) && (__super::GetLength() >= 3))
        {
            BYTE b;
            if (sizeof(b) != Read(&b, sizeof(b)))
            {
                return Close(), false;
            }

            if (b == 0xbf)
            {
                m_encoding = UTF8;
                m_offset = 3;
            }
        }
    }

    if (m_offset == 0)
    { // No BOM detected, ensure the file is read from the beginning
        static_cast<void>(Seek(0, begin));
    }

    return true;
}

[[nodiscard]] bool CTextFile::Save(const LPCTSTR lpszFileName, const enc e)
{
    if (!__super::Open(lpszFileName, modeCreate | modeWrite | shareDenyWrite | (e == DEFAULT_ENCODING ? typeText : typeBinary)))
    {
        return (false);
    }

    if (e == UTF8)
    {
        const std::array<BYTE, 3U> b{ 0xef, 0xbb, 0xbf };
        Write(b.data(), static_cast<UINT>(b.size()));
    }
    else if (e == LE16)
    {
        const std::array<BYTE, 2U> b{ 0xff, 0xfe };
        Write(b.data(), static_cast<UINT>(b.size()));
    }
    else if (e == BE16)
    {
        const std::array<BYTE, 2U> b{ 0xfe, 0xff };
        Write(b.data(), static_cast<UINT>(b.size()));
    }

    m_encoding = e;

    return true;
}

void CTextFile::SetEncoding(const enc e)

{
    m_encoding = e;
}

[[nodiscard]] CTextFile::enc CTextFile::GetEncoding()

{
    return m_encoding;
}

[[nodiscard]] bool CTextFile::IsUnicode()

{
    return m_encoding != DEFAULT_ENCODING;
}

// CFile

[[nodiscard]] CString CTextFile::GetFilePath() const

{
    // to avoid a CException coming from CTime
    return m_strFileName; // __super::GetFilePath();
}

// CStdioFile

[[nodiscard]] ULONGLONG CTextFile::GetPosition() const
{
    return (__super::GetPosition() - m_offset - (m_bufferCount ? m_bufferCount - m_bufferPos : 0));
}

[[nodiscard]] ULONGLONG CTextFile::GetLength() const
{
    return (__super::GetLength() - m_offset);
}

[[nodiscard]] ULONGLONG CTextFile::Seek(LONGLONG lOff, const UINT nFrom)
{
    ULONGLONG pos{ GetPosition() };
    const ULONGLONG len{ GetLength() };

    switch (nFrom)
    {
    default:
    case begin:
        break;
    case current:
        lOff = pos + lOff;
        break;
    case end:
        lOff = len - lOff;
        break;
    }

    lOff = max(static_cast<LONGLONG>(min(static_cast<ULONGLONG>(lOff), len)), 0ll) + m_offset;

    pos = __super::Seek(lOff, begin) - m_offset;
    m_bufferCount = 0;

    return pos;
}

void CTextFile::WriteString(const LPCWSTR lpsz /*CStringW str*/)
{
    CStringW str{ lpsz };

    if (m_encoding == DEFAULT_ENCODING)
    {
        __super::WriteString(str);
    }
    else if (m_encoding == UTF8)
    {
        str.Replace(L"\n", L"\r\n");
        const CW2AEX<1024> utf8(str, CP_UTF8);
        Write(utf8, std::strlen(utf8));
    }
    else if (m_encoding == LE16)
    {
        str.Replace(L"\n", L"\r\n");
        Write(static_cast<LPCWSTR>(str), str.GetLength() * 2);
    }
    else if (m_encoding == BE16)
    {
        str.Replace(L"\n", L"\r\n");
        for (unsigned int i{ 0U }, l{ static_cast<unsigned int>(str.GetLength()) }; i < l; ++i)
        {
            str.SetAt(i, ((str[i] >> 8) & 0x00ff) | ((str[i] << 8) & 0xff00));
        }
        Write(static_cast<LPCWSTR>(str), str.GetLength() * 2);
    }
}

[[nodiscard]] bool CTextFile::ReadLine()
{
    m_convertedBuffer.clear();
    const ULONGLONG startPos{ GetPosition() };

    while (true)
    {
        if (m_bufferPos >= m_bufferCount)
        {
            m_bufferCount = Read(m_readbuffer.data(), static_cast<UINT>(m_readbuffer.size()));
            if (!m_bufferCount)
            {
                return true;
            }
            m_bufferPos = 0;
        }

        int c{ NextChar() };
        if (c == '\r')
        {
            continue;
        }
        if (c == '\n')
        {
            return false;
        }
        if ((c >= 0) && (c < 0x10000))
        {
            m_convertedBuffer.push_back(static_cast<wchar_t>(c));
            continue;
        }
        if ((c > 0) && (c <= 0x10FFFF))
        {
            c -= 0x10000;
            m_convertedBuffer.push_back(0xD800 | (c >> 10));
            m_convertedBuffer.push_back(0xDC00 | (c & 0x3FF));
            continue;
        }

        if (c == CHARERR_NEED_MORE)
        {
            const std::size_t count{ m_bufferCount - m_bufferPos };
            std::memmove(m_readbuffer.data(), m_readbuffer.data() + m_bufferPos, count);
            m_bufferCount = count + Read(m_readbuffer.data() + count, static_cast<UINT>(m_readbuffer.size() - count));
            m_bufferPos = 0;
            if (m_bufferCount != count)
            {
                continue;
            }
            // A truncated sequence at EOF is invalid, not an empty line.
            m_bufferPos = count;
            c = CHARERR_REOPEN;
        }

        if ((c == CHARERR_REOPEN) && !m_offset && (m_encoding == UTF8))
        {
            // Only unmarked UTF-8 is a guess. Reread this line as legacy bytes.
            m_encoding = DEFAULT_ENCODING;
            m_convertedBuffer.clear();
            static_cast<void>(Seek(startPos, begin));
            continue;
        }

        XY_LOG_ERROR("Invalid character at byte " << GetPosition());
        m_convertedBuffer.push_back(L'?');
    }
}

[[nodiscard]] int CTextFile::NextChar()
{
    if (m_encoding == UTF8)
    {
        const unsigned char c{ m_readbuffer[m_bufferPos++] };
        if (Utf8::isSingleByte(c))
        {
            return c;
        }
        if (!Utf8::isFirstOfMultibyte(c))
        {
            return CHARERR_REOPEN;
        }

        const int nContinuationBytes{ Utf8::continuationBytes(c) };
        if (m_bufferCount - m_bufferPos < static_cast<std::size_t>(nContinuationBytes))
        {
            --m_bufferPos;
            return CHARERR_NEED_MORE;
        }

        unsigned char* const rdbuf{ m_readbuffer.data() + m_bufferPos - 1U };
        if (!Utf8::isValid(rdbuf, nContinuationBytes + 1))
        {
            return CHARERR_REOPEN;
        }
        m_bufferPos += nContinuationBytes;

        switch (nContinuationBytes)
        {
        case 1: // 110xxxxx 10xxxxxx
            return (rdbuf[0U] & 0x1f) << 6 | (rdbuf[1U] & 0x3f);
        case 2: // 1110xxxx 10xxxxxx 10xxxxxx
            return (rdbuf[0U] & 0x0f) << 12 | (rdbuf[1U] & 0x3f) << 6 | (rdbuf[2U] & 0x3f);
        case 3: // 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
            return (rdbuf[0U] & 0x07) << 18 | (rdbuf[1U] & 0x3f) << 12 | (rdbuf[2U] & 0x3f) << 6 | (rdbuf[3U] & 0x3f);
        }
    }

    if (m_encoding == DEFAULT_ENCODING)
    {
        return m_readbuffer[m_bufferPos++];
    }

    if (m_encoding == LE16)
    {
        if (m_bufferCount - m_bufferPos < 2)
        {
            return CHARERR_NEED_MORE;
        }
        const unsigned char c1{ m_readbuffer[m_bufferPos++] };
        const unsigned char c2{ m_readbuffer[m_bufferPos++] };
        return (c2 << 8) + c1;
    }

    if (m_encoding == BE16)
    {
        if (m_bufferCount - m_bufferPos < 2)
        {
            return CHARERR_NEED_MORE;
        }
        const unsigned char c1{ m_readbuffer[m_bufferPos++] };
        const unsigned char c2{ m_readbuffer[m_bufferPos++] };
        return (c1 << 8) + c2;
    }

    return CHARERR_REOPEN;
}

[[nodiscard]] BOOL CTextFile::ReadString(CStringW& str)
{
    const bool fEOF{ ReadLine() };

    str.Empty();
    if (!m_convertedBuffer.empty())
    {
        str.Append(&m_convertedBuffer[0U], m_convertedBuffer.size());
    }
    return !fEOF || !m_convertedBuffer.empty();
}

//
// CWebTextFile
//
CWebTextFile::CWebTextFile(const CTextFile::enc e, const LONGLONG llMaxSize)
    : CTextFile(e), m_llMaxSize(llMaxSize)
{
}

[[nodiscard]] bool CWebTextFile::Open(const LPCTSTR lpszFileName)
{
    CString fn{ lpszFileName };

    if (fn.Find(_T("http://")) != 0)
    {
        return __super::Open(lpszFileName);
    }

    try
    {
        CInternetSession is;

        const CAutoPtr<CStdioFile> f(is.OpenURL(fn, 1, INTERNET_FLAG_TRANSFER_BINARY | INTERNET_FLAG_EXISTING_CONNECT));
        if (!f)
        {
            return (false);
        }

        std::array<TCHAR, MAX_PATH> path{};
        GetTempPath(MAX_PATH, path.data());

        fn = CString(path.data()) + fn.Mid(fn.ReverseFind('/') + 1);
        const int i{ fn.Find(_T("?")) };
        if (i > 0)
        {
            fn = fn.Left(i);
        }
        CFile temp;
        if (!temp.Open(fn, modeCreate | modeWrite | typeBinary | shareDenyWrite))
        {
            f->Close();
            return (false);
        }

        std::array<BYTE, 1024U> buff{};
        int len, total{ 0 };
        while (((len = f->Read(buff.data(), 1024)) == 1024) && ((m_llMaxSize < 0) || ((total += 1024) < m_llMaxSize)))
        {
            temp.Write(buff.data(), len);
        }
        if (len > 0)
        {
            temp.Write(buff.data(), len);
        }

        m_tempfn = fn;

        f->Close(); // must close it because the desctructor doesn't seem to do it and we will get an exception when "is" is destroying
    }
    catch (CInternetException* ie)
    {
        ie->Delete();
        return (false);
    }

    return __super::Open(m_tempfn);
}

[[nodiscard]] bool CWebTextFile::Save(const LPCTSTR lpszFileName, const enc e)
{
    // CWebTextFile is read-only...
    ASSERT(0);
    return (false);
}

void CWebTextFile::Close()
{
    __super::Close();

    if (!m_tempfn.IsEmpty())
    {
        _tremove(m_tempfn);
        m_tempfn.Empty();
    }
}
