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

#pragma once

#include "Exception.h"

namespace ssf
{
    class Stream
    {
    public:
        enum
        {
            EOS = -1
        };
        enum encoding_t
        {
            none,
            unknown,
            utf8,
            utf16le,
            utf16be,
            wchar
        };

    protected:
        int m_line, m_col;
        encoding_t m_encoding;

    public:
        explicit Stream();
        virtual ~Stream();

        [[nodiscard]] static bool IsWhiteSpace(const int c, const LPCWSTR morechars = nullptr);

        void ThrowError(const LPCTSTR fmt, ...);
    };

    class InputStream : public Stream
    {
        CAtlList<int> m_queue;
        int PushChar(), PopChar();

        int NextChar();

    protected:
        virtual int NextByte() = 0;

    public:
        explicit InputStream();
        ~InputStream();

        int PeekChar(), GetChar();

        int SkipWhiteSpace(const LPCWSTR morechars = nullptr);
    };

    class FileInputStream : public InputStream
    {
        FILE* m_file;

    protected:
        int NextByte();

    public:
        explicit FileInputStream(const TCHAR* const fn);
        ~FileInputStream();
    };

    class MemoryInputStream : public InputStream
    {
        BYTE* m_pBytes;
        int m_pos, m_len;
        bool m_fFree;

    protected:
        int NextByte();

    public:
        MemoryInputStream(BYTE* const pBytes, const int len, const bool fCopy, const bool fFree);
        ~MemoryInputStream();
    };

    class WCharInputStream : public InputStream
    {
        CStringW m_str;
        int m_pos;

    protected:
        int NextByte();

    public:
        explicit WCharInputStream(const CStringW str);
    };

    class OutputStream : public Stream
    {
        bool m_bof;

    protected:
        virtual void NextByte(const int b) = 0;

    public:
        explicit OutputStream(const encoding_t e);
        virtual ~OutputStream();

        void PutChar(const WCHAR c);
        void PutString(const LPCWSTR fmt, ...);
    };

    class WCharOutputStream : public OutputStream
    {
        CStringW m_str;

    protected:
        void NextByte(const int b);

    public:
        explicit WCharOutputStream();

        [[nodiscard]] constexpr const CStringW& GetString() const { return m_str; }
    };

    class DebugOutputStream : public OutputStream
    {
        CStringW m_str;

    protected:
        void NextByte(const int b);

    public:
        explicit DebugOutputStream();
        ~DebugOutputStream();
    };
}