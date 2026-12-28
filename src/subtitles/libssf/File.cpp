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
#include "File.h"

#ifndef iswcsym
#define iswcsym(c) (iswalnum(c) || ((c) == '_'))
#endif

namespace ssf
{
    File::File()
    {
    }

    File::~File()
    {
    }

    void File::Parse(InputStream& s, const LPCWSTR predef)
    {
        Reference* const pRef{ CreateRootRef() };

        SetPredefined(true);

        WCharInputStream predefStream(predef);
        try
        {
            ParseDefs(predefStream, pRef);
        }
        catch (Exception& e)
        {
            ASSERT(0);
            TRACE(_T("%s\n"), e.ToString());
        }

        SetPredefined(false);

        ParseDefs(s, pRef);

        Commit();

        if (s.PeekChar() != Stream::EOS)
        {
            TRACE(_T("Warning: parsing ended before EOF!\n"));
        }
    }

    void File::ParseDefs(InputStream& s, Reference* const pParentRef)
    {
        while ((s.SkipWhiteSpace(L";") != '}') && (s.PeekChar() != Stream::EOS))
        {
            NodePriority priority{ PNormal };
            CAtlList<CStringW> types;
            CStringW name;

            int c{ s.SkipWhiteSpace() };

            if (c == '*')
            {
                s.GetChar();
                priority = PLow;
            }
            else if (c == '!')
            {
                s.GetChar();
                priority = PHigh;
            }

            ParseTypes(s, types);

            if (s.SkipWhiteSpace() == '#')
            {
                s.GetChar();
                ParseName(s, name);
            }

            if (types.IsEmpty())
            {
                if (name.IsEmpty())
                {
                    s.ThrowError(_T("syntax error"));
                }
                types.AddTail(L"?");
            }

            Reference* pRef{ pParentRef };

            while (types.GetCount() > 1U)
            {
                pRef = CreateRef(CreateDef(pRef, types.RemoveHead()));
            }

            Definition* pDef{ nullptr };

            if (!types.IsEmpty())
            {
                pDef = CreateDef(pRef, types.RemoveHead(), name, priority);
            }

            c = s.SkipWhiteSpace(L":=");

            if ((c == '"') || (c == '\''))
            {
                ParseQuotedString(s, pDef);
            }
            else if (iswdigit(static_cast<wint_t>(c)) || (c == '+') || (c == '-'))
            {
                ParseNumber(s, pDef);
            }
            else if (pDef->IsType(L"@"))
            {
                ParseBlock(s, pDef);
            }
            else
            {
                ParseRefs(s, pDef);
            }
        }

        s.GetChar();
    }

    void File::ParseTypes(InputStream& s, CAtlList<CStringW>& types)
    {
        types.RemoveAll();

        CStringW str;

        for (int c{ s.SkipWhiteSpace() }; iswcsym(static_cast<wint_t>(c)) || (c == '.') || (c == '@'); c = s.PeekChar())
        {
            c = s.GetChar();

            if (c == '.')
            {
                if (str.IsEmpty())
                {
                    s.ThrowError(_T("'type' cannot be an empty string"));
                }
                if (!iswcsym(static_cast<wint_t>(s.PeekChar())))
                {
                    s.ThrowError(_T("unexpected dot after type '%s'"), str.GetString());
                }

                types.AddTail(str);
                str.Empty();
            }
            else
            {
                if (str.IsEmpty() && iswdigit(static_cast<wint_t>(c)))
                {
                    s.ThrowError(_T("'type' cannot start with a number"));
                }
                if ((!str.IsEmpty() || !types.IsEmpty()) && (c == '@'))
                {
                    s.ThrowError(_T("unexpected @ in 'type'"));
                }

                str += static_cast<WCHAR>(c);
            }
        }

        if (!str.IsEmpty())
        {
            types.AddTail(str);
        }
    }

    void File::ParseName(InputStream& s, CStringW& name)
    {
        name.Empty();

        for (int c{ s.SkipWhiteSpace() }; iswcsym(static_cast<wint_t>(c)); c = s.PeekChar())
        {
            if (name.IsEmpty() && iswdigit(static_cast<wint_t>(c)))
            {
                s.ThrowError(_T("'name' cannot start with a number"));
            }
            name += static_cast<WCHAR>(s.GetChar());
        }
    }

    void File::ParseQuotedString(InputStream& s, Definition* const pDef)
    {
        CStringW v;

        const int quote{ s.SkipWhiteSpace() };
        if ((quote != '"') && (quote != '\''))
        {
            s.ThrowError(_T("expected qouted string"));
        }
        s.GetChar();

        for (int c{ s.PeekChar() }; c != Stream::EOS; c = s.PeekChar())
        {
            c = s.GetChar();
            if (c == quote)
            {
                pDef->SetAsValue(Definition::string, v);
                return;
            }
            if (c == '\n')
            {
                s.ThrowError(_T("qouted string terminated unexpectedly by a new-line character"));
            }
            if (c == '\\')
            {
                c = s.GetChar();
            }
            if (c == Stream::EOS)
            {
                s.ThrowError(_T("qouted string terminated unexpectedly by EOS"));
            }
            v += static_cast<WCHAR>(c);
        }

        s.ThrowError(_T("unterminated quoted string"));
    }

    void File::ParseNumber(InputStream& s, Definition* const pDef)
    {
        CStringW v, u;

        for (int c{ s.SkipWhiteSpace() }; iswxdigit(static_cast<wint_t>(c)) || std::wcschr(L"+-.x:", static_cast<wchar_t>(c)); c = s.PeekChar())
        {
            if ((((c == '+') || (c == '-')) && !v.IsEmpty()) || ((c == '.') && (v.IsEmpty() || (v.Find('.') >= 0) || (v.Find('x') >= 0))) || ((c == 'x') && (v != '0')) || ((((c >= 'a') && (c <= 'f')) || ((c >= 'A') && (c <= 'F'))) && (v.Find(L"0x") != 0)) || ((c == ':') && v.IsEmpty()))
            {
                s.ThrowError(_T("unexpected character '%c' in number"), static_cast<TCHAR>(c));
            }

            v += static_cast<WCHAR>(s.GetChar());
        }

        if (v.IsEmpty())
        {
            s.ThrowError(_T("invalid number"));
        }

        for (int c{ s.SkipWhiteSpace() }; iswcsym(static_cast<wint_t>(c)); c = s.PeekChar())
        {
            u += static_cast<WCHAR>(s.GetChar());
        }

        pDef->SetAsNumber(v, u);
    }

    void File::ParseBlock(InputStream& s, Definition* const pDef)
    {
        CStringW v;

        const int c{ s.SkipWhiteSpace(L":=") };
        if (c != '{')
        {
            s.ThrowError(_T("expected '{'"));
        }
        s.GetChar();

        int depth{ 0 };

        for (int blockChar{ s.PeekChar() }; blockChar != Stream::EOS; blockChar = s.PeekChar())
        {
            blockChar = s.GetChar();
            if ((blockChar == '}') && (depth == 0))
            {
                pDef->SetAsValue(Definition::block, v);
                return;
            }
            if (blockChar == '\\')
            {
                v += static_cast<WCHAR>(blockChar);
                blockChar = s.GetChar();
            }
            else if (blockChar == '{')
            {
                ++depth;
            }
            else if (blockChar == '}')
            {
                --depth;
            }
            if (blockChar == Stream::EOS)
            {
                s.ThrowError(_T("block terminated unexpectedly by EOS"));
            }
            v += static_cast<WCHAR>(blockChar);
        }

        s.ThrowError(_T("unterminated block"));
    }

    void File::ParseRefs(InputStream& s, Definition* const pParentDef, const LPCWSTR term)
    {
        int c{ s.SkipWhiteSpace() };

        do
        {
            if (pParentDef->IsValue())
            {
                s.ThrowError(_T("cannot mix references with other values"));
            }

            if (c == '{')
            {
                s.GetChar();
                ParseDefs(s, CreateRef(pParentDef));
            }
            else if (iswcsym(static_cast<wint_t>(c)))
            {
                CStringW str;
                ParseName(s, str);

                // TODO: allow spec references: parent.<type>, self.<type>, child.<type>

                Definition* const pDef{ GetDefByName(str) };
                if (!pDef)
                {
                    s.ThrowError(_T("cannot find definition of '%s'"), str.GetString());
                }

                if (!pParentDef->IsVisible(pDef))
                {
                    s.ThrowError(_T("cannot access '%s' from here"), str.GetString());
                }

                pParentDef->AddTail(pDef);
            }
            else if (!std::wcschr(term, static_cast<wchar_t>(c)) && (c != Stream::EOS))
            {
                s.ThrowError(_T("unexpected character '%c'"), static_cast<TCHAR>(c));
            }

            c = s.SkipWhiteSpace();
        } while (!std::wcschr(term, static_cast<wchar_t>(c)) && (c != Stream::EOS));
    }
}
