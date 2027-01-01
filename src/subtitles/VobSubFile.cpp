/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2015 see Authors.txt
 *
 * This file is part of MPC-HC.
 *
 * MPC-HC is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-HC is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "stdafx.h"
#include <winioctl.h>
#include <algorithm>
#include "TextFile.h"
#include "VobSubFile.h"
#ifndef USE_UNRAR_STATIC
#include "unrar.h"
#else
#include "unrar/dll.hpp"
#endif
#include "RTS.h"
#include <array>

//

struct lang_type
{
    unsigned short id;
    LPCSTR lang_long;
};
std::array<lang_type, 144U> lang_tbl{{
    { TwoCc('-', '-'),   "(Not detected)" },
    { TwoCc('c', 'c'),   "Closed Caption" },
    { TwoCc('a', 'a'),             "Afar" },
    { TwoCc('a', 'b'),        "Abkhazian" },
    { TwoCc('a', 'f'),        "Afrikaans" },
    { TwoCc('a', 'm'),          "Amharic" },
    { TwoCc('a', 'r'),           "Arabic" },
    { TwoCc('a', 's'),         "Assamese" },
    { TwoCc('a', 'y'),           "Aymara" },
    { TwoCc('a', 'z'),      "Azerbaijani" },
    { TwoCc('b', 'a'),          "Bashkir" },
    { TwoCc('b', 'e'),     "Byelorussian" },
    { TwoCc('b', 'g'),        "Bulgarian" },
    { TwoCc('b', 'h'),           "Bihari" },
    { TwoCc('b', 'i'),          "Bislama" },
    { TwoCc('b', 'n'),  "Bengali; Bangla" },
    { TwoCc('b', 'o'),          "Tibetan" },
    { TwoCc('b', 'r'),           "Breton" },
    { TwoCc('c', 'a'),          "Catalan" },
    { TwoCc('c', 'o'),         "Corsican" },
    { TwoCc('c', 's'),            "Czech" },
    { TwoCc('c', 'y'),            "Welsh" },
    { TwoCc('d', 'a'),            "Dansk" },
    { TwoCc('d', 'e'),          "Deutsch" },
    { TwoCc('d', 'z'),          "Bhutani" },
    { TwoCc('e', 'l'),            "Greek" },
    { TwoCc('e', 'n'),          "English" },
    { TwoCc('e', 'o'),        "Esperanto" },
    { TwoCc('e', 's'),          "Espanol" },
    { TwoCc('e', 't'),         "Estonian" },
    { TwoCc('e', 'u'),           "Basque" },
    { TwoCc('f', 'a'),          "Persian" },
    { TwoCc('f', 'i'),          "Finnish" },
    { TwoCc('f', 'j'),             "Fiji" },
    { TwoCc('f', 'o'),          "Faroese" },
    { TwoCc('f', 'r'),         "Francais" },
    { TwoCc('f', 'y'),          "Frisian" },
    { TwoCc('g', 'a'),            "Irish" },
    { TwoCc('g', 'd'),     "Scots Gaelic" },
    { TwoCc('g', 'l'),         "Galician" },
    { TwoCc('g', 'n'),          "Guarani" },
    { TwoCc('g', 'u'),         "Gujarati" },
    { TwoCc('h', 'a'),            "Hausa" },
    { TwoCc('h', 'e'),           "Hebrew" },
    { TwoCc('h', 'i'),            "Hindi" },
    { TwoCc('h', 'r'),         "Hrvatski" },
    { TwoCc('h', 'u'),        "Hungarian" },
    { TwoCc('h', 'y'),         "Armenian" },
    { TwoCc('i', 'a'),      "Interlingua" },
    { TwoCc('i', 'd'),       "Indonesian" },
    { TwoCc('i', 'e'),      "Interlingue" },
    { TwoCc('i', 'k'),          "Inupiak" },
    { TwoCc('i', 'n'),       "Indonesian" },
    { TwoCc('i', 's'),         "Islenska" },
    { TwoCc('i', 't'),         "Italiano" },
    { TwoCc('i', 'u'),        "Inuktitut" },
    { TwoCc('i', 'w'),           "Hebrew" },
    { TwoCc('j', 'a'),         "Japanese" },
    { TwoCc('j', 'i'),          "Yiddish" },
    { TwoCc('j', 'w'),         "Javanese" },
    { TwoCc('k', 'a'),         "Georgian" },
    { TwoCc('k', 'k'),           "Kazakh" },
    { TwoCc('k', 'l'),      "Greenlandic" },
    { TwoCc('k', 'm'),        "Cambodian" },
    { TwoCc('k', 'n'),          "Kannada" },
    { TwoCc('k', 'o'),           "Korean" },
    { TwoCc('k', 's'),         "Kashmiri" },
    { TwoCc('k', 'u'),          "Kurdish" },
    { TwoCc('k', 'y'),          "Kirghiz" },
    { TwoCc('l', 'a'),            "Latin" },
    { TwoCc('l', 'n'),          "Lingala" },
    { TwoCc('l', 'o'),         "Laothian" },
    { TwoCc('l', 't'),       "Lithuanian" },
    { TwoCc('l', 'v'), "Latvian, Lettish" },
    { TwoCc('m', 'g'),         "Malagasy" },
    { TwoCc('m', 'i'),            "Maori" },
    { TwoCc('m', 'k'),       "Macedonian" },
    { TwoCc('m', 'l'),        "Malayalam" },
    { TwoCc('m', 'n'),        "Mongolian" },
    { TwoCc('m', 'o'),        "Moldavian" },
    { TwoCc('m', 'r'),          "Marathi" },
    { TwoCc('m', 's'),            "Malay" },
    { TwoCc('m', 't'),          "Maltese" },
    { TwoCc('m', 'y'),          "Burmese" },
    { TwoCc('n', 'a'),            "Nauru" },
    { TwoCc('n', 'e'),           "Nepali" },
    { TwoCc('n', 'l'),       "Nederlands" },
    { TwoCc('n', 'o'),            "Norsk" },
    { TwoCc('o', 'c'),          "Occitan" },
    { TwoCc('o', 'm'),     "(Afan) Oromo" },
    { TwoCc('o', 'r'),            "Oriya" },
    { TwoCc('p', 'a'),          "Punjabi" },
    { TwoCc('p', 'l'),           "Polish" },
    { TwoCc('p', 's'),   "Pashto, Pushto" },
    { TwoCc('p', 't'),        "Portugues" },
    { TwoCc('q', 'u'),          "Quechua" },
    { TwoCc('r', 'm'),   "Rhaeto-Romance" },
    { TwoCc('r', 'n'),          "Kirundi" },
    { TwoCc('r', 'o'),         "Romanian" },
    { TwoCc('r', 'u'),          "Russian" },
    { TwoCc('r', 'w'),      "Kinyarwanda" },
    { TwoCc('s', 'a'),         "Sanskrit" },
    { TwoCc('s', 'd'),           "Sindhi" },
    { TwoCc('s', 'g'),           "Sangho" },
    { TwoCc('s', 'h'),   "Serbo-Croatian" },
    { TwoCc('s', 'i'),        "Sinhalese" },
    { TwoCc('s', 'k'),           "Slovak" },
    { TwoCc('s', 'l'),        "Slovenian" },
    { TwoCc('s', 'm'),           "Samoan" },
    { TwoCc('s', 'n'),            "Shona" },
    { TwoCc('s', 'o'),           "Somali" },
    { TwoCc('s', 'q'),         "Albanian" },
    { TwoCc('s', 'r'),          "Serbian" },
    { TwoCc('s', 's'),          "Siswati" },
    { TwoCc('s', 't'),          "Sesotho" },
    { TwoCc('s', 'u'),        "Sundanese" },
    { TwoCc('s', 'v'),          "Svenska" },
    { TwoCc('s', 'w'),          "Swahili" },
    { TwoCc('t', 'a'),            "Tamil" },
    { TwoCc('t', 'e'),           "Telugu" },
    { TwoCc('t', 'g'),            "Tajik" },
    { TwoCc('t', 'h'),             "Thai" },
    { TwoCc('t', 'i'),         "Tigrinya" },
    { TwoCc('t', 'k'),          "Turkmen" },
    { TwoCc('t', 'l'),          "Tagalog" },
    { TwoCc('t', 'n'),         "Setswana" },
    { TwoCc('t', 'o'),            "Tonga" },
    { TwoCc('t', 'r'),          "Turkish" },
    { TwoCc('t', 's'),           "Tsonga" },
    { TwoCc('t', 't'),            "Tatar" },
    { TwoCc('t', 'w'),              "Twi" },
    { TwoCc('u', 'g'),           "Uighur" },
    { TwoCc('u', 'k'),        "Ukrainian" },
    { TwoCc('u', 'r'),             "Urdu" },
    { TwoCc('u', 'z'),            "Uzbek" },
    { TwoCc('v', 'i'),       "Vietnamese" },
    { TwoCc('v', 'o'),          "Volapuk" },
    { TwoCc('w', 'o'),            "Wolof" },
    { TwoCc('x', 'h'),            "Xhosa" },
    { TwoCc('y', 'i'),          "Yiddish" }, // formerly ji
    { TwoCc('y', 'o'),           "Yoruba" },
    { TwoCc('z', 'a'),           "Zhuang" },
    { TwoCc('z', 'h'),          "Chinese" },
    { TwoCc('z', 'u'),             "Zulu" },
}};

int find_lang(const unsigned short id)
{
    int lo{ 0 }, hi{ static_cast<int>(lang_tbl.size()) - 1 };

    while (lo < hi)
    {
        const int mid{ (lo + hi) >> 1 };

        if (id < lang_tbl[mid].id)
        {
            hi = mid;
        }
        else if (id > lang_tbl[mid].id)
        {
            lo = mid + 1;
        }
        else
        {
            return mid;
        }
    }

    return (id == lang_tbl[lo].id ? lo : 0);
}

[[nodiscard]] CString FindLangFromId(const WORD id)
{
    return CString(lang_tbl[find_lang(id)].lang_long);
}

//
// CVobSubFile
//

CVobSubFile::CVobSubFile(CCritSec* const pLock)
    : CSubPicProviderImpl(pLock), m_sub(1024 * 1024), m_iLang(0)
{
}

CVobSubFile::~CVobSubFile()
{
}

//

bool CVobSubFile::Copy(CVobSubFile& vsf)
{
    Close();

    // Only the settings are shared by value. The decoded image owns its buffers.
    static_cast<VobSubOptions&>(*this) = vsf;
    m_title = vsf.m_title;
    m_iLang = vsf.m_iLang;

    m_sub.SetLength(vsf.m_sub.GetLength());
    m_sub.SeekToBegin();

    for (std::size_t i{ 0U }; i < m_langs.size(); ++i)
    {
        SubLang& src{ vsf.m_langs[i] };
        SubLang& dst{ m_langs[i] };

        dst.id = src.id;
        dst.name = src.name;
        dst.alt = src.alt;

        for (std::size_t j{ 0U }; j < src.subpos.GetCount(); ++j)
        {
            SubPos sp{ src.subpos[j] };
            if (!sp.fValid)
            {
                continue;
            }

            sp.filepos = m_sub.GetPosition();
            std::size_t packetSize, dataSize;
            CAutoVectorPtr<BYTE> packet;
            packet.Attach(vsf.GetPacket(j, packetSize, dataSize, i, &m_sub));
            if (!packet)
            {
                Close();
                return false;
            }
            dst.subpos.Add(sp);
        }
    }

    m_sub.SetLength(m_sub.GetPosition());

    return true;
}

//

void CVobSubFile::TrimExtension(CString& fn)
{
    const int i{ fn.ReverseFind('.') };
    if (i > 0)
    {
        const CString ext{ fn.Mid(i).MakeLower() };
        if ((ext == _T(".ifo")) || (ext == _T(".idx")) || (ext == _T(".sub")) || (ext == _T(".sst")) || (ext == _T(".son")) || (ext == _T(".rar")))
        {
            fn = fn.Left(i);
        }
    }
}

bool CVobSubFile::Open(CString fn)
{
    TrimExtension(fn);

    do
    {
        Close();

        int ver{ 0 };
        if (!ReadIdx(fn + _T(".idx"), ver) || (m_iLang >= m_langs.size()))
        {
            break;
        }

        if ((ver < 6) && !ReadIfo(fn + _T(".ifo")))
        {
            break;
        }

        if (!ReadSub(fn + _T(".sub")) && !ReadRar(fn + _T(".rar")))
        {
            break;
        }

        m_title = fn;

        for (std::size_t i{ 0U }; i < m_langs.size(); ++i)
        {
            CAtlArray<SubPos>& sp{ m_langs[i].subpos };

            for (std::size_t j{ 0U }; j < sp.GetCount(); ++j)
            {
                sp[j].stop = sp[j].start;
                sp[j].fForced = false;

                std::size_t packetSize{ 0U }, dataSize{ 0U };
                BYTE* const buff{ GetPacket(j, packetSize, dataSize, i) };
                if (!buff)
                {
                    sp[j].fValid = false;
                    continue;
                }

                sp[j].fValid = m_img.GetPacketInfo(buff, packetSize, dataSize);
                delete[] buff;
                if (!sp[j].fValid)
                {
                    continue;
                }
                sp[j].displayOffset = m_img.displayOffset;
                sp[j].stop = m_img.stopOffset >= 0 ? sp[j].start + m_img.stopOffset : _I64_MAX;
                sp[j].fForced = m_img.fForced;
                sp[j].fAnimated = m_img.fAnimated;
            }

            // The following packet can arrive before its start-display command.
            // End the previous image at the visible transition, not at packet arrival.
            __int64 next{ _I64_MAX };
            for (std::size_t j{ sp.GetCount() }; j > 0; --j)
            {
                SubPos& current{ sp[j - 1] };
                if (!current.fValid)
                {
                    continue;
                }
                current.stop = min(current.stop, next);
                if (current.stop == _I64_MAX)
                {
                    current.stop = current.DisplayStart() + 3000;
                }
                next = min(next, current.DisplayStart());
            }
        }

        return true;
    } while (false);

    Close();

    return false;
}

bool CVobSubFile::Save(CString fn, const int delay, SubFormat sf)
{
    TrimExtension(fn);

    CVobSubFile vsf(nullptr);
    if (!vsf.Copy(*this))
    {
        return false;
    }

    switch (sf)
    {
    case VobSub:
        return vsf.SaveVobSub(fn, delay);
    case WinSubMux:
        return vsf.SaveWinSubMux(fn, delay);
    case Scenarist:
        return vsf.SaveScenarist(fn, delay);
    case Maestro:
        return vsf.SaveMaestro(fn, delay);
    default:
        break;
    }

    return false;
}

void CVobSubFile::Close()
{
    InitSettings();
    m_title.Empty();
    m_sub.SetLength(0);
    m_img.Invalidate();
    m_iLang = static_cast<std::size_t>(-1);
    for (int i{ 0 }; i < 32; ++i)
    {
        m_langs[i].id = 0;
        m_langs[i].name.Empty();
        m_langs[i].alt.Empty();
        m_langs[i].subpos.RemoveAll();
    }
}

//

bool CVobSubFile::ReadIdx(const CString fn, int& ver)
{
    CWebTextFile f;
    if (!f.Open(fn))
    {
        return false;
    }

    bool fError{ false };

    int id{ -1 }, vobid{ -1 }, cellid{ -1 };
    __int64 delay{ 0 };
    __int64 celltimestamp{ 0 };

    CString str;
    for (std::ptrdiff_t line{ 0 }; !fError && f.ReadString(str); ++line)
    {
        str.Trim();

        if (line == 0)
        {
            const TCHAR* const buff{ _T("VobSub index file, v") };

            const TCHAR* const s{ str };

            const int i{ str.Find(buff) };
            if ((i < 0) || (_stscanf_s(&s[i + _tcslen(buff)], _T("%d"), &ver) != 1) || (ver > VOBSUBIDXVER))
            {
                TRACE(_T("[CVobSubFile::ReadIdx] Wrong file version!\n"));
                fError = true;
                continue;
            }
        }
        else if (!str.GetLength())
        {
            continue;
        }
        else if (str[0] == _T('#'))
        {
            const TCHAR* const buff{ _T("Vob/Cell ID:") };

            const TCHAR* const s{ str };

            const int i{ str.Find(buff) };
            if (i >= 0)
            {
                _stscanf_s(&s[i + _tcslen(buff)], _T("%d, %d (PTS: %I64d)"), &vobid, &cellid, &celltimestamp);
            }

            continue;
        }

        int i{ str.Find(':') };
        if (i <= 0)
        {
            continue;
        }

        const CString entry{ str.Left(i).MakeLower() };

        str = str.Mid(i + 1);
        str.Trim();
        if (str.IsEmpty())
        {
            continue;
        }

        if (entry == _T("size"))
        {
            int x, y;
            if ((_stscanf_s(str, _T("%dx%d"), &x, &y) != 2) || (x <= 0) || (y <= 0))
            {
                return false;
            }
            m_size.cx = x;
            m_size.cy = y;
        }
        else if (entry == _T("org"))
        {
            if (_stscanf_s(str, _T("%d,%d"), &m_x, &m_y) != 2)
            {
                fError = true;
            }
            else
            {
                m_org = CPoint(m_x, m_y);
            }
        }
        else if (entry == _T("scale"))
        {
            if (ver < 5)
            {
                int scale{ 100 };
                if (_stscanf_s(str, _T("%d%%"), &scale) != 1)
                {
                    fError = true;
                }
                m_scale_x = m_scale_y = scale;
            }
            else
            {
                if (_stscanf_s(str, _T("%d%%,%d%%"), &m_scale_x, &m_scale_y) != 2)
                {
                    fError = true;
                }
            }
        }
        else if (entry == _T("alpha"))
        {
            if (_stscanf_s(str, _T("%d"), &m_alpha) != 1)
            {
                fError = true;
            }
        }
        else if (entry == _T("smooth"))
        {
            str.MakeLower();

            if ((str.Find(_T("old")) >= 0) || (str.Find(_T("2")) >= 0))
            {
                m_fSmooth = 2;
            }
            else if ((str.Find(_T("on")) >= 0) || (str.Find(_T("1")) >= 0))
            {
                m_fSmooth = 1;
            }
            else if ((str.Find(_T("off")) >= 0) || (str.Find(_T("0")) >= 0))
            {
                m_fSmooth = 0;
            }
            else
            {
                fError = true;
            }
        }
        else if (entry == _T("fadein/out"))
        {
            if (_stscanf_s(str, _T("%d,%d"), &m_fadein, &m_fadeout) != 2)
            {
                fError = true;
            }
        }
        else if (entry == _T("align"))
        {
            str.MakeLower();

            int k{ 0 };
            CString token;
            for (int j{ 0 }; j < 3; ++j)
            {
                token = str.Tokenize(_T(" "), k);
                if (token.IsEmpty())
                {
                    break;
                }

                if (j == 0)
                {
                    if ((token == _T("on")) || (token == _T("1")))
                    {
                        m_fAlign = true;
                    }
                    else if ((token == _T("off")) || (token == _T("0")))
                    {
                        m_fAlign = false;
                    }
                    else
                    {
                        fError = true;
                        break;
                    }
                }
                else if (j == 1)
                {
                    if (token == _T("at"))
                    {
                        --j;
                        continue;
                    }

                    if (token == _T("left"))
                    {
                        m_alignhor = 0;
                    }
                    else if (token == _T("center"))
                    {
                        m_alignhor = 1;
                    }
                    else if (token == _T("right"))
                    {
                        m_alignhor = 2;
                    }
                    else
                    {
                        fError = true;
                        break;
                    }
                }
                else if (j == 2)
                {
                    if (token == _T("top"))
                    {
                        m_alignver = 0;
                    }
                    else if (token == _T("center"))
                    {
                        m_alignver = 1;
                    }
                    else if (token == _T("bottom"))
                    {
                        m_alignver = 2;
                    }
                    else
                    {
                        fError = true;
                        break;
                    }
                }
            }
        }
        else if (entry == _T("time offset"))
        {
            bool fNegative{ false };
            if (str[0] == '-')
            {
                fNegative = true;
            }
            str.TrimLeft(_T("+-"));

            TCHAR c;
            int hh, mm, ss, ms;
            const int n{ _stscanf_s(str, _T("%d%c%d%c%d%c%d"), &hh, &c, 1, &mm, &c, 1, &ss, &c, 1, &ms) };

            switch (n)
            {
            case 1: // We have read only one integer, interpret it as an offset expressed in milliseconds
                m_toff = hh * (fNegative ? -1 : 1);
                break;
            case 7: // We have read 4 integers + 3 separators, interpret them as hh:mm:ss.ms
                m_toff = (hh * 3600000LL + mm * 60000LL + ss * 1000LL + ms) * (fNegative ? -1 : 1);
                break;
            default:
                fError = true;
                m_toff = 0;
                break;
            }
        }
        else if (entry == _T("forced subs"))
        {
            str.MakeLower();

            if ((str.Find(_T("on")) >= 0) || (str.Find(_T("1")) >= 0))
            {
                m_fOnlyShowForcedSubs = true;
            }
            else if ((str.Find(_T("off")) >= 0) || (str.Find(_T("0")) >= 0))
            {
                m_fOnlyShowForcedSubs = false;
            }
            else
            {
                fError = true;
            }
        }
        else if (entry == _T("langidx"))
        {
            int iLang{ -1 };
            if (_stscanf_s(str, _T("%d"), &iLang) != 1)
            {
                fError = true;
            }
            m_iLang = (static_cast<std::size_t>(iLang) >= m_langs.size()) ? static_cast<std::size_t>(-1) : static_cast<std::size_t>(iLang);
        }
        else if (entry == _T("palette"))
        {
            if (_stscanf_s(str, _T("%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x"),
                           reinterpret_cast<unsigned int*>(&m_orgpal[0]), reinterpret_cast<unsigned int*>(&m_orgpal[1]), reinterpret_cast<unsigned int*>(&m_orgpal[2]), reinterpret_cast<unsigned int*>(&m_orgpal[3]),
                           reinterpret_cast<unsigned int*>(&m_orgpal[4]), reinterpret_cast<unsigned int*>(&m_orgpal[5]), reinterpret_cast<unsigned int*>(&m_orgpal[6]), reinterpret_cast<unsigned int*>(&m_orgpal[7]),
                           reinterpret_cast<unsigned int*>(&m_orgpal[8]), reinterpret_cast<unsigned int*>(&m_orgpal[9]), reinterpret_cast<unsigned int*>(&m_orgpal[10]), reinterpret_cast<unsigned int*>(&m_orgpal[11]),
                           reinterpret_cast<unsigned int*>(&m_orgpal[12]), reinterpret_cast<unsigned int*>(&m_orgpal[13]), reinterpret_cast<unsigned int*>(&m_orgpal[14]), reinterpret_cast<unsigned int*>(&m_orgpal[15])) != 16)
            {
                fError = true;
            }
        }
        else if (entry == _T("custom colors"))
        {
            str.MakeLower();

            if ((str.Find(_T("on")) == 0) || (str.Find(_T("1")) == 0))
            {
                m_fCustomPal = true;
            }
            else if ((str.Find(_T("off")) == 0) || (str.Find(_T("0")) == 0))
            {
                m_fCustomPal = false;
            }
            else
            {
                fError = true;
            }

            i = str.Find(_T("tridx:"));
            if (i < 0)
            {
                fError = true;
                continue;
            }
            str = str.Mid(i + static_cast<int>(_tcslen(_T("tridx:"))));

            int tridx;
            if (_stscanf_s(str, _T("%x"), &tridx) != 1)
            {
                fError = true;
                continue;
            }
            tridx = ((tridx & 0x1000) >> 12) | ((tridx & 0x100) >> 7) | ((tridx & 0x10) >> 2) | ((tridx & 1) << 3);

            i = str.Find(_T("colors:"));
            if (i < 0)
            {
                fError = true;
                continue;
            }
            str = str.Mid(i + static_cast<int>(_tcslen(_T("colors:"))));

            std::array<RGBQUAD, 4U> pal{};
            if (_stscanf_s(str, _T("%x,%x,%x,%x"), reinterpret_cast<unsigned int*>(&pal[0]), reinterpret_cast<unsigned int*>(&pal[1]), reinterpret_cast<unsigned int*>(&pal[2]), reinterpret_cast<unsigned int*>(&pal[3])) != 4)
            {
                fError = true;
                continue;
            }

            SetCustomPal(pal.data(), tridx);
        }
        else if (entry == _T("id"))
        {
            str.MakeLower();

            const WORD langid{ static_cast<WORD>(((str[0] & 0xff) << 8) | (str[1] & 0xff)) };

            i = str.Find(_T("index:"));
            if (i < 0)
            {
                fError = true;
                continue;
            }
            str = str.Mid(i + static_cast<int>(_tcslen(_T("index:"))));

            if ((_stscanf_s(str, _T("%d"), &id) != 1) || (id < 0) || (static_cast<std::size_t>(id) >= m_langs.size()))
            {
                fError = true;
                continue;
            }
            if (m_iLang == static_cast<std::size_t>(-1))
            {
                m_iLang = static_cast<std::size_t>(id);
            }

            m_langs[id].id = langid;
            m_langs[id].name = lang_tbl[find_lang(langid)].lang_long;
            m_langs[id].alt = lang_tbl[find_lang(langid)].lang_long;

            delay = 0;
        }
        else if ((id >= 0) && (entry == _T("alt")))
        {
            m_langs[id].alt = str;
        }
        else if ((id >= 0) && (entry == _T("delay")))
        {
            bool fNegative{ false };
            if (str[0] == '-')
            {
                fNegative = true;
            }
            str.TrimLeft(_T("+-"));

            TCHAR c;
            int hh, mm, ss, ms;
            if (_stscanf_s(str, _T("%d%c%d%c%d%c%d"), &hh, &c, 1, &mm, &c, 1, &ss, &c, 1, &ms) != 4 + 3)
            {
                fError = true;
                continue;
            }

            delay += (hh * 3600000LL + mm * 60000LL + ss * 1000LL + ms) * (fNegative ? -1 : 1);
        }
        else if ((id >= 0) && (entry == _T("timestamp")))
        {
            SubPos sb;

            sb.vobid = static_cast<char>(vobid);
            sb.cellid = static_cast<char>(cellid);
            sb.celltimestamp = celltimestamp;
            sb.fValid = true;

            bool fNegative{ false };
            if (str[0] == '-')
            {
                fNegative = true;
            }
            str.TrimLeft(_T("+-"));

            TCHAR c;
            int hh, mm, ss, ms;
            if (_stscanf_s(str, _T("%d%c%d%c%d%c%d"), &hh, &c, 1, &mm, &c, 1, &ss, &c, 1, &ms) != 4 + 3)
            {
                fError = true;
                continue;
            }

            sb.start = (hh * 3600000LL + mm * 60000LL + ss * 1000LL + ms) * (fNegative ? -1 : 1) + delay;

            i = str.Find(_T("filepos:"));
            if (i < 0)
            {
                fError = true;
                continue;
            }
            str = str.Mid(i + static_cast<int>(_tcslen(_T("filepos:"))));

            if (_stscanf_s(str, _T("%I64x"), &sb.filepos) != 1)
            {
                fError = true;
                continue;
            }

            if ((delay < 0) && !m_langs[id].subpos.IsEmpty())
            {
                const __int64 ts{ m_langs[id].subpos[m_langs[id].subpos.GetCount() - 1].start };

                if (sb.start < ts)
                {
                    delay += ts - sb.start;
                    sb.start = ts;
                }
            }

            const int maxDelay{ 1024 * 0xffff / 90 };
            if ((sb.start < _I64_MIN / 10000) || (sb.start > _I64_MAX / 10000 - maxDelay - 3000))
            {
                return false;
            }
            m_langs[id].subpos.Add(sb);
        }
        else
        {
            fError = true;
        }
    }

    return !fError;
}

bool CVobSubFile::ReadSub(const CString fn)
{
    CFile f;
    if (!f.Open(fn, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone))
    {
        return false;
    }

    m_sub.SetLength(f.GetLength());
    m_sub.SeekToBegin();
    std::array<BYTE, 2048U> buff{};
    while (f.Read(buff.data(), sizeof(buff)) == sizeof(buff))
    {
        m_sub.Write(buff.data(), sizeof(buff));
    }

    m_sub.SetLength(m_sub.GetPosition());
    return m_sub.GetLength() != 0;
}

struct RarSubBuffer
{
    BYTE* data;
    std::size_t remaining;
};

static int CALLBACK MyCallbackProc(const UINT msg, const LPARAM UserData, const LPARAM P1, const LPARAM P2)
{
    if (msg == UCM_PROCESSDATA)
    {
        auto& output{ *reinterpret_cast<RarSubBuffer*>(UserData) };
        if (static_cast<std::size_t>(P2) > output.remaining)
        {
            return -1;
        }
        std::memcpy(output.data, reinterpret_cast<const void*>(P1), static_cast<std::size_t>(P2));
        output.data += P2;
        output.remaining -= P2;
    }

    return 1;
}

bool CVobSubFile::ReadRar(const CString fn)
{
#ifndef USE_UNRAR_STATIC
#ifdef _WIN64
    HMODULE h{ LoadLibrary(_T("unrar64.dll")) };
#else
    HMODULE h{ LoadLibrary(_T("unrar.dll")) };
#endif
    if (!h)
    {
        return (false);
    }

    RAROpenArchiveEx OpenArchiveEx{ reinterpret_cast<RAROpenArchiveEx>(GetProcAddress(h, "RAROpenArchiveEx")) };
    RARCloseArchive CloseArchive{ reinterpret_cast<RARCloseArchive>(GetProcAddress(h, "RARCloseArchive")) };
    RARReadHeaderEx ReadHeaderEx{ reinterpret_cast<RARReadHeaderEx>(GetProcAddress(h, "RARReadHeaderEx")) };
    RARProcessFile ProcessFile{ reinterpret_cast<RARProcessFile>(GetProcAddress(h, "RARProcessFile")) };
    RARSetCallback SetCallback{ reinterpret_cast<RARSetCallback>(GetProcAddress(h, "RARSetCallback")) };

    if (!(OpenArchiveEx && CloseArchive && ReadHeaderEx && ProcessFile && SetCallback))
    {
        FreeLibrary(h);
        return false;
    }

#else

#define OpenArchiveEx RAROpenArchiveEx
#define CloseArchive RARCloseArchive
#define ReadHeaderEx RARReadHeaderEx
#define ProcessFile RARProcessFile
#define SetCallback RARSetCallback
#endif /* USE_UNRAR_STATIC */

    RAROpenArchiveDataEx OpenArchiveData;
    ZeroMemory(&OpenArchiveData, sizeof(OpenArchiveData));

    OpenArchiveData.ArcNameW = const_cast<LPTSTR>(static_cast<LPCTSTR>(fn));
    std::array<char, MAX_PATH> fnA{};
    std::size_t size;
    if (wcstombs_s(&size, fnA.data(), fnA.size(), fn, fn.GetLength()))
    {
        fnA[0] = 0;
    }
    OpenArchiveData.ArcName = fnA.data();
    OpenArchiveData.OpenMode = RAR_OM_EXTRACT;
    OpenArchiveData.CmtBuf = 0;
    RarSubBuffer output{};
    OpenArchiveData.Callback = MyCallbackProc;
    OpenArchiveData.UserData = reinterpret_cast<LPARAM>(&output);
    const HANDLE hArcData{ OpenArchiveEx(&OpenArchiveData) };
    if (!hArcData)
    {
#ifndef USE_UNRAR_STATIC
        FreeLibrary(h);
#endif
        return false;
    }

    RARHeaderDataEx HeaderDataEx;
    HeaderDataEx.CmtBuf = nullptr;

    while (ReadHeaderEx(hArcData, &HeaderDataEx) == 0)
    {
        const CString subfn(HeaderDataEx.FileNameW);

        if (((HeaderDataEx.Flags & RHDF_DIRECTORY) != 0) || (subfn.Right(4).CompareNoCase(_T(".sub")) != 0))
        {
            if (ProcessFile(hArcData, RAR_SKIP, nullptr, nullptr) != 0)
            {
                break;
            }
            continue;
        }

        CAutoVectorPtr<BYTE> buff;
        if ((HeaderDataEx.UnpSizeHigh != 0) || (HeaderDataEx.UnpSize == 0) || (!buff.Allocate(HeaderDataEx.UnpSize)))
        {
            CloseArchive(hArcData);
#ifndef USE_UNRAR_STATIC
            FreeLibrary(h);
#endif
            return false;
        }

        output.data = buff;
        output.remaining = HeaderDataEx.UnpSize;

        if ((ProcessFile(hArcData, RAR_TEST, nullptr, nullptr) != 0) || (output.remaining != 0))
        {
            CloseArchive(hArcData);
#ifndef USE_UNRAR_STATIC
            FreeLibrary(h);
#endif

            return false;
        }

        m_sub.SetLength(HeaderDataEx.UnpSize);
        m_sub.SeekToBegin();
        m_sub.Write(buff, HeaderDataEx.UnpSize);
        m_sub.SeekToBegin();

        break;
    }

    CloseArchive(hArcData);
#ifndef USE_UNRAR_STATIC
    FreeLibrary(h);
#endif

    return m_sub.GetLength() != 0;
}

bool CVobSubFile::ReadIfo(const CString fn)
{
    CFile f;
    if (!f.Open(fn, CFile::modeRead | CFile::typeBinary | CFile::shareDenyNone))
    {
        return false;
    }

    /* PGC1 */

    DWORD pos, offset;
    f.Seek(0xcc, CFile::begin);
    if (f.Read(&pos, 4) != 4)
    {
        return false;
    }
    const __int64 pgc{ _byteswap_ulong(pos) * 0x800LL };
    f.Seek(pgc + 0x0c, CFile::begin);
    if (f.Read(&offset, 4) != 4)
    {
        return false;
    }

    f.Seek(pgc + _byteswap_ulong(offset) + 0xa4, CFile::begin);
    for (std::size_t i{ 0U }; i < 16; ++i)
    {
        std::array<BYTE, 4U> entry{};
        if (f.Read(entry.data(), sizeof(entry)) != sizeof(entry))
        {
            return false;
        }
        BYTE y{ entry[1] }, u{ entry[2] }, v{ entry[3] };

        y = (y - 16) * 255 / 219;

        m_orgpal[i].rgbRed = static_cast<BYTE>(min(max(1.0 * y + 1.4022 * (u - 128), 0), 255));
        m_orgpal[i].rgbGreen = static_cast<BYTE>(min(max(1.0 * y - 0.3456 * (u - 128) - 0.7145 * (v - 128), 0), 255));
        m_orgpal[i].rgbBlue = static_cast<BYTE>(min(max(1.0 * y + 1.7710 * (v - 128), 0), 255));
    }

    return true;
}

bool CVobSubFile::WriteIdx(const CString fn, const int delay)
{
    CTextFile f;
    if (!f.Save(fn, CTextFile::DEFAULT_ENCODING))
    {
        return false;
    }

    CString str;
    str.Format(_T("# VobSub index file, v%d (do not modify this line!)\n"), VOBSUBIDXVER);

    f.WriteString(str);
    f.WriteString(_T("# \n"));
    f.WriteString(_T("# To repair desyncronization, you can insert gaps this way:\n"));
    f.WriteString(_T("# (it usually happens after vob id changes)\n"));
    f.WriteString(_T("# \n"));
    f.WriteString(_T("#\t delay: [sign]hh:mm:ss:ms\n"));
    f.WriteString(_T("# \n"));
    f.WriteString(_T("# Where:\n"));
    f.WriteString(_T("#\t [sign]: +, - (optional)\n"));
    f.WriteString(_T("#\t hh: hours (0 <= hh)\n"));
    f.WriteString(_T("#\t mm/ss: minutes/seconds (0 <= mm/ss <= 59)\n"));
    f.WriteString(_T("#\t ms: milliseconds (0 <= ms <= 999)\n"));
    f.WriteString(_T("# \n"));
    f.WriteString(_T("#\t Note: You can't position a sub before the previous with a negative value.\n"));
    f.WriteString(_T("# \n"));
    f.WriteString(_T("# You can also modify timestamps or delete a few subs you don't like.\n"));
    f.WriteString(_T("# Just make sure they stay in increasing order.\n"));
    f.WriteString(_T("\n"));
    f.WriteString(_T("\n"));

    // Settings

    f.WriteString(_T("# Settings\n\n"));

    f.WriteString(_T("# Original frame size\n"));
    str.Format(_T("size: %ldx%ld\n\n"), m_size.cx, m_size.cy);
    f.WriteString(str);

    f.WriteString(_T("# Origin, relative to the upper-left corner, can be overloaded by aligment\n"));
    str.Format(_T("org: %d, %d\n\n"), m_x, m_y);
    f.WriteString(str);

    f.WriteString(_T("# Image scaling (hor,ver), origin is at the upper-left corner or at the alignment coord (x, y)\n"));
    str.Format(_T("scale: %d%%, %d%%\n\n"), m_scale_x, m_scale_y);
    f.WriteString(str);

    f.WriteString(_T("# Alpha blending\n"));
    str.Format(_T("alpha: %d%%\n\n"), m_alpha);
    f.WriteString(str);

    f.WriteString(_T("# Smoothing for very blocky images (use OLD for no filtering)\n"));
    str.Format(_T("smooth: %s\n\n"), m_fSmooth == 0 ? _T("OFF") : m_fSmooth == 1 ? _T("ON")
                                                                                 : _T("OLD"));
    f.WriteString(str);

    f.WriteString(_T("# In millisecs\n"));
    str.Format(_T("fadein/out: %d, %d\n\n"), m_fadein, m_fadeout);
    f.WriteString(str);

    f.WriteString(_T("# Force subtitle placement relative to (org.x, org.y)\n"));
    str.Format(_T("align: %s %s %s\n\n"),
               m_fAlign ? _T("ON at") : _T("OFF at"),
               m_alignhor == 0 ? _T("LEFT") : m_alignhor == 1 ? _T("CENTER")
                                          : m_alignhor == 2   ? _T("RIGHT")
                                                              : _T(""),
               m_alignver == 0 ? _T("TOP") : m_alignver == 1 ? _T("CENTER")
                                         : m_alignver == 2   ? _T("BOTTOM")
                                                             : _T(""));
    f.WriteString(str);

    f.WriteString(_T("# For correcting non-progressive desync. (in millisecs or hh:mm:ss:ms)\n"));
    f.WriteString(_T("# Note: Not effective in DirectVobSub, use \"delay: ... \" instead.\n"));
    str.Format(_T("time offset: %u\n\n"), m_toff);
    f.WriteString(str);

    f.WriteString(_T("# ON: displays only forced subtitles, OFF: shows everything\n"));
    str.Format(_T("forced subs: %s\n\n"), m_fOnlyShowForcedSubs ? _T("ON") : _T("OFF"));
    f.WriteString(str);

    f.WriteString(_T("# The original palette of the DVD\n"));
    str.Format(_T("palette: %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x, %06x\n\n"),
               *(reinterpret_cast<unsigned int*>(&m_orgpal[0])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[1])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[2])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[3])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[4])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[5])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[6])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[7])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[8])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[9])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[10])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[11])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[12])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[13])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[14])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_orgpal[15])) & 0xffffff);
    f.WriteString(str);

    const int tridx{ (!!(m_tridx & 1)) * 0x1000 + (!!(m_tridx & 2)) * 0x100 + (!!(m_tridx & 4)) * 0x10 + (!!(m_tridx & 8)) };

    f.WriteString(_T("# Custom colors (transp idxs and the four colors)\n"));
    str.Format(_T("custom colors: %s, tridx: %04x, colors: %06x, %06x, %06x, %06x\n\n"),
               m_fCustomPal ? _T("ON") : _T("OFF"),
               tridx,
               *(reinterpret_cast<unsigned int*>(&m_cuspal[0])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_cuspal[1])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_cuspal[2])) & 0xffffff,
               *(reinterpret_cast<unsigned int*>(&m_cuspal[3])) & 0xffffff);
    f.WriteString(str);

    f.WriteString(_T("# Language index in use\n"));
    str.Format(_T("langidx: %Iu\n\n"), m_iLang);
    f.WriteString(str);

    if (delay)
    {
        str.Format(_T("delay: %s%02d:%02d:%02d:%03d\n\n"),
                   delay < 0 ? _T("-") : _T(""),
                   std::abs(delay / 1000 / 60 / 60) % 60,
                   std::abs(delay / 1000 / 60) % 60,
                   std::abs(delay / 1000) % 60,
                   std::abs(delay % 1000));
        f.WriteString(str);
    }

    // Subs

    for (std::size_t i{ 0U }; i < m_langs.size(); ++i)
    {
        SubLang& sl{ m_langs[i] };

        CAtlArray<SubPos>& sp{ sl.subpos };
        if (sp.IsEmpty() && !sl.id)
        {
            continue;
        }

        str.Format(_T("# %s\n"), sl.name.GetString());
        f.WriteString(str);

        ASSERT(sl.id);
        if (!sl.id)
        {
            sl.id = TwoCc('-', '-');
        }
        str.Format(_T("id: %c%c, index: %Iu\n"), sl.id >> 8, sl.id & 0xff, i);
        f.WriteString(str);

        str = _T("# Uncomment next line to activate alternative name in DirectVobSub / Windows Media Player 6.x\n");
        f.WriteString(str);
        str.Format(_T("alt: %s\n"), sl.alt.GetString());
        if (sl.name == sl.alt)
        {
            str = _T("# ") + str;
        }
        f.WriteString(str);

        char vobid{ -1 }, cellid{ -1 };

        for (std::size_t j{ 0U }; j < sp.GetCount(); ++j)
        {
            if (!sp[j].fValid)
            {
                continue;
            }

            if ((sp[j].vobid != vobid) || (sp[j].cellid != cellid))
            {
                str.Format(_T("# Vob/Cell ID: %d, %d (PTS: %I64d)\n"), sp[j].vobid, sp[j].cellid, sp[j].celltimestamp);
                f.WriteString(str);
                vobid = sp[j].vobid;
                cellid = sp[j].cellid;
            }

            str.Format(_T("timestamp: %s%02d:%02d:%02d:%03d, filepos: %09I64x\n"),
                       sp[j].start < 0 ? _T("-") : _T(""),
                       std::abs(static_cast<int>((sp[j].start / 1000 / 60 / 60) % 60)),
                       std::abs(static_cast<int>((sp[j].start / 1000 / 60) % 60)),
                       std::abs(static_cast<int>((sp[j].start / 1000) % 60)),
                       std::abs(static_cast<int>((sp[j].start) % 1000)),
                       sp[j].filepos);
            f.WriteString(str);
        }

        f.WriteString(_T("\n"));
    }

    return true;
}

bool CVobSubFile::WriteSub(const CString fn)
{
    CFile f;
    if (!f.Open(fn, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary | CFile::shareDenyWrite))
    {
        return false;
    }

    if (m_sub.GetLength() == 0)
    {
        return true; // nothing to do...
    }

    m_sub.SeekToBegin();

    int len;
    std::array<BYTE, 2048U> buff{};
    while (((len = m_sub.Read(buff.data(), sizeof(buff))) > 0) && (*reinterpret_cast<DWORD*>(buff.data()) == 0xba010000))
    {
        f.Write(buff.data(), len);
    }

    return true;
}

//

BYTE* CVobSubFile::GetPacket(const std::size_t idx, std::size_t& packetSize, std::size_t& dataSize, const std::size_t iLang, CMemFile* const sectorCopy)
{
    if (iLang >= m_langs.size())
    {
        return nullptr;
    }
    const auto& positions{ m_langs[iLang].subpos };
    if ((idx >= positions.GetCount()) || (positions[idx].filepos < 0) || (static_cast<ULONGLONG>(positions[idx].filepos) >= m_sub.GetLength()))
    {
        return nullptr;
    }
    m_sub.Seek(positions[idx].filepos, CFile::begin);

    CAutoVectorPtr<BYTE> packet;
    std::size_t copied{ 0U };
    std::array<BYTE, 2048U> sector{};
    while (m_sub.Read(sector.data(), sizeof(sector)) == sizeof(sector))
    {
        if (std::memcmp(sector.data(), "\x00\x00\x01\xba", 4) || std::memcmp(sector.data() + 14, "\x00\x00\x01\xbd", 4))
        {
            return nullptr;
        }
        const std::size_t payload{ static_cast<std::size_t>(0x18 + sector[0x16]) };
        const std::size_t end{ static_cast<std::size_t>(0x14 + (sector[0x12] << 8) + sector[0x13]) };
        if ((end <= payload) || (end > sizeof(sector)))
        {
            return nullptr;
        }
        if (sector[payload - 1] != (iLang | 0x20))
        {
            if (!copied)
            {
                return nullptr;
            }
            continue;
        }
        const BYTE* const data{ sector.data() + payload };
        if (!copied)
        {
            if (!(sector[0x15] & 0x80) || (sector[0x16] < 5) || (end - payload < 4))
            {
                return nullptr;
            }
            packetSize = (data[0] << 8) | data[1];
            dataSize = (data[2] << 8) | data[3];
            if ((packetSize < 4) || !packet.Allocate(packetSize))
            {
                return nullptr;
            }
        }
        else if (sector[0x15] & 0x80)
        {
            return nullptr;
        }
        if (sectorCopy)
        {
            sectorCopy->Write(sector.data(), sizeof(sector));
        }
        const std::size_t count{ min(packetSize - copied, end - payload) };
        std::memcpy(packet + copied, data, count);
        copied += count;
        if (copied == packetSize)
        {
            return packet.Detach();
        }
    }
    return nullptr;
}

const CVobSubFile::SubPos* CVobSubFile::GetFrameInfo(const std::size_t idx) const
{
    if (m_iLang >= m_langs.size())
    {
        return nullptr;
    }
    const CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };

    if ((idx >= sp.GetCount()) || !sp[idx].fValid || (m_fOnlyShowForcedSubs && !sp[idx].fForced))
    {
        return nullptr;
    }

    return &sp[idx];
}

bool CVobSubFile::GetFrame(const std::size_t idx, const REFERENCE_TIME rt /*= -1*/)
{
    if (m_iLang >= m_langs.size())
    {
        return false;
    }
    CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };

    // Empty intervals can still carry valid packets for lossless IDX/SUB copies,
    // but they have no frame to render or export as a timed bitmap.
    if ((idx >= sp.GetCount()) || !sp[idx].fValid || (sp[idx].stop <= sp[idx].DisplayStart()))
    {
        return false;
    }

    if ((m_img.iLang != m_iLang) || (m_img.iIdx != idx) || (sp[idx].fAnimated && (sp[idx].start + m_img.tCurrent <= rt)))
    {
        std::size_t packetSize{ 0U }, dataSize{ 0U };
        CAutoVectorPtr<BYTE> buff;
        buff.Attach(GetPacket(idx, packetSize, dataSize, m_iLang));
        if (!buff || (packetSize == 0) || (dataSize == 0))
        {
            return false;
        }

        const bool ret{ m_img.Decode(buff, packetSize, dataSize, rt >= 0 ? static_cast<int>(rt - sp[idx].start) : INT_MAX,
                                m_fCustomPal, m_tridx, m_orgpal.data(), m_cuspal.data(), true) };

        if (!ret)
        {
            return false;
        }

        m_img.iIdx = idx;
        m_img.iLang = m_iLang;
    }

    return (m_fOnlyShowForcedSubs ? m_img.fForced : true);
}

bool CVobSubFile::GetFrameByTimeStamp(const __int64 time)
{
    return GetFrame(GetFrameIdxByTimeStamp(time));
}

std::size_t CVobSubFile::GetFrameIdxByTimeStamp(const __int64 time)
{
    if ((m_iLang >= m_langs.size()) || m_langs[m_iLang].subpos.IsEmpty())
    {
        return static_cast<std::size_t>(-1);
    }

    CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };

    std::size_t first{ 0U }, last{ sp.GetCount() };
    while (first < last)
    {
        const std::size_t mid{ first + (last - first) / 2 };
        if (sp[mid].start <= time)
        {
            first = mid + 1;
        }
        else
        {
            last = mid;
        }
    }
    while (first > 0)
    {
        const SubPos& candidate{ sp[--first] };
        if (candidate.fValid && (candidate.DisplayStart() <= time))
        {
            return first;
        }
    }
    return static_cast<std::size_t>(-1);
}

//

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);
    *ppv = nullptr;

    return QI(IPersist)
        QI(ISubStream)
            QI(ISubPicProvider) __super::NonDelegatingQueryInterface(riid, ppv);
}

// ISubPicProvider

DECLSPEC_NOTHROW STDMETHODIMP_(POSITION)
    CVobSubFile::GetStartPosition(REFERENCE_TIME rt, const double fps)
{
    rt /= 10000;

    std::size_t i{ GetFrameIdxByTimeStamp(rt) };

    const SubPos* const sp{ GetFrameInfo(i) };
    if (!sp)
    {
        return nullptr;
    }

    if (rt >= sp->stop)
    {
        if (!GetFrameInfo(++i))
        {
            return nullptr;
        }
    }

    return reinterpret_cast<POSITION>(static_cast<INT_PTR>(i + 1));
}

DECLSPEC_NOTHROW STDMETHODIMP_(POSITION)
    CVobSubFile::GetNext(POSITION pos)
{
    const std::size_t i{ static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos)) };
    return (GetFrameInfo(i) ? reinterpret_cast<POSITION>(static_cast<INT_PTR>(i + 1)) : nullptr);
}

DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME)
    CVobSubFile::GetStart(POSITION pos, const double fps)
{
    const std::size_t i{ static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos)) - 1 };
    const SubPos* const sp{ GetFrameInfo(i) };
    return (sp ? 10000i64 * sp->DisplayStart() : 0);
}

DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME)
    CVobSubFile::GetStop(POSITION pos, const double fps)
{
    const std::size_t i{ static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos)) - 1 };
    const SubPos* const sp{ GetFrameInfo(i) };
    return (sp ? 10000i64 * sp->stop : 0);
}

DECLSPEC_NOTHROW STDMETHODIMP_(bool)
    CVobSubFile::IsAnimated(POSITION pos)
{
    const std::size_t i{ static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos)) - 1 };
    const SubPos* const sp{ GetFrameInfo(i) };
    return (sp ? sp->fAnimated : false);
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::Render(SubPicDesc& spd, REFERENCE_TIME rt, const double fps, RECT& bbox)
{
    if (spd.bpp != 32)
    {
        return E_INVALIDARG;
    }

    rt /= 10000;

    const std::size_t idx{ GetFrameIdxByTimeStamp(rt) };
    const SubPos* const sp{ GetFrameInfo(idx) };
    if (!sp || (rt >= sp->stop) || !GetFrame(idx, rt))
    {
        return E_FAIL;
    }

    return __super::Render(spd, bbox);
}

// IPersist

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::GetClassID(CLSID* pClassID)
{
    return pClassID ? *pClassID = __uuidof(this), S_OK : E_POINTER;
}

// ISubStream

DECLSPEC_NOTHROW STDMETHODIMP_(int)
    CVobSubFile::GetStreamCount()
{
    int iStreamCount{ 0 };
    for (int i{ 0 }; i < 32; ++i)
    {
        if (m_langs[i].subpos.GetCount())
        {
            ++iStreamCount;
        }
    }
    return iStreamCount;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::GetStreamInfo(int iStream, WCHAR** ppName, LCID* pLCID)
{
    for (int i{ 0 }; i < 32; ++i)
    {
        const SubLang& sl{ m_langs[i] };

        if (sl.subpos.IsEmpty() || (iStream-- > 0))
        {
            continue;
        }

        if (ppName)
        {
            *ppName = reinterpret_cast<WCHAR*>(CoTaskMemAlloc((sl.alt.GetLength() + 1) * sizeof(WCHAR)));
            if (!(*ppName))
            {
                return E_OUTOFMEMORY;
            }

            wcscpy_s(*ppName, sl.alt.GetLength() + 1, CStringW(sl.alt));
        }

        if (pLCID)
        {
            *pLCID = 0; // TODO: make lcid out of "sl.id"
        }

        return S_OK;
    }

    return E_FAIL;
}

DECLSPEC_NOTHROW STDMETHODIMP_(int)
    CVobSubFile::GetStream()
{
    int iStream{ 0 };

    if (m_iLang < m_langs.size())
    {
        for (std::size_t i{ 0U }; i < m_iLang; ++i)
        {
            if (!m_langs[i].subpos.IsEmpty())
            {
                ++iStream;
            }
        }
    }

    return iStream;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::SetStream(int iStream)
{
    for (std::size_t i{ 0U }; i < m_langs.size(); ++i)
    {
        const CAtlArray<SubPos>& sp{ m_langs[i].subpos };

        if (sp.IsEmpty() || (iStream-- > 0))
        {
            continue;
        }

        m_iLang = i;

        m_img.Invalidate();

        break;
    }

    return iStream < 0 ? S_OK : E_FAIL;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubFile::Reload()
{
    CFileStatus s;
    if (!CFile::GetStatus(m_title + _T(".idx"), s))
    {
        return E_FAIL;
    }
    return !m_title.IsEmpty() && Open(m_title) ? S_OK : E_FAIL;
}

// StretchBlt

static void PixelAtBiLinear(RGBQUAD& c, const int x, const int y, CVobSubImage& src)
{
    const int w{ src.rect.Width() };
    const int h{ src.rect.Height() };

    const int x1{ (x >> 16) };
    const int y1{ (y >> 16) * w };
    const int x2{ min(x1 + 1, w - 1) };
    const int y2{ min(y1 + w, (h - 1) * w) };

    RGBQUAD* const ptr{ src.lpPixels };

    const RGBQUAD c11{ ptr[y1 + x1] };
    const RGBQUAD c12{ ptr[y1 + x2] };
    const RGBQUAD c21{ ptr[y2 + x1] };
    const RGBQUAD c22{ ptr[y2 + x2] };

    const __int64 u2{ x & 0xffff };
    const __int64 v2{ y & 0xffff };
    const __int64 u1{ 0x10000 - u2 };
    const __int64 v1{ 0x10000 - v2 };

    const int v1u1{ static_cast<int>(v1 * u1 >> 16) * c11.rgbReserved };
    const int v1u2{ static_cast<int>(v1 * u2 >> 16) * c12.rgbReserved };
    const int v2u1{ static_cast<int>(v2 * u1 >> 16) * c21.rgbReserved };
    const int v2u2{ static_cast<int>(v2 * u2 >> 16) * c22.rgbReserved };

    c.rgbRed = (c11.rgbRed * v1u1 + c12.rgbRed * v1u2 + c21.rgbRed * v2u1 + c22.rgbRed * v2u2) >> 24;
    c.rgbGreen = (c11.rgbGreen * v1u1 + c12.rgbGreen * v1u2 + c21.rgbGreen * v2u1 + c22.rgbGreen * v2u2) >> 24;
    c.rgbBlue = (c11.rgbBlue * v1u1 + c12.rgbBlue * v1u2 + c21.rgbBlue * v2u1 + c22.rgbBlue * v2u2) >> 24;
    c.rgbReserved = static_cast<BYTE>((v1u1 + v1u2 + v2u1 + v2u2) >> 16);
}

static void StretchBlt(SubPicDesc& spd, CRect dstrect, CVobSubImage& src)
{
    if (dstrect.IsRectEmpty())
    {
        return;
    }

    if ((dstrect & CRect(0, 0, spd.w, spd.h)).IsRectEmpty())
    {
        return;
    }

    const int sw{ src.rect.Width() };
    const int sh{ src.rect.Height() };
    int dw{ dstrect.Width() };
    int dh{ dstrect.Height() };

    int srcx{ 0 },srcy{ 0 },srcdx{ (sw << 16) / dw >> 1 },srcdy{ (sh << 16) / dh >> 1 };

    if (dstrect.left < 0)
    {
        srcx = -dstrect.left * (srcdx << 1);
        dstrect.left = 0;
    }
    if (dstrect.top < 0)
    {
        srcy = -dstrect.top * (srcdy << 1);
        dstrect.top = 0;
    }
    if (dstrect.right > spd.w)
    {
        dstrect.right = spd.w;
    }
    if (dstrect.bottom > spd.h)
    {
        dstrect.bottom = spd.h;
    }

    if ((dstrect & CRect(0, 0, spd.w, spd.h)).IsRectEmpty())
    {
        return;
    }

    dw = dstrect.Width();
    dh = dstrect.Height();

    for (int y{ dstrect.top }; y < dstrect.bottom; ++y, srcy += (srcdy << 1))
    {
        RGBQUAD* ptr{ reinterpret_cast<RGBQUAD*>(&(reinterpret_cast<BYTE*>(spd.bits))[y * spd.pitch]) + dstrect.left };
        RGBQUAD* const endptr{ ptr + dw };

        for (int sx{ srcx }; ptr < endptr; sx += (srcdx << 1), ++ptr)
        {
            //          PixelAtBiLinear(*ptr, sx, srcy, src);
            ////
            std::array<RGBQUAD, 4U> cc{};

            PixelAtBiLinear(cc[0], sx, srcy, src);
            PixelAtBiLinear(cc[1], sx + srcdx, srcy, src);
            PixelAtBiLinear(cc[2], sx, srcy + srcdy, src);
            PixelAtBiLinear(cc[3], sx + srcdx, srcy + srcdy, src);

            ptr->rgbRed = (cc[0].rgbRed + cc[1].rgbRed + cc[2].rgbRed + cc[3].rgbRed) >> 2;
            ptr->rgbGreen = (cc[0].rgbGreen + cc[1].rgbGreen + cc[2].rgbGreen + cc[3].rgbGreen) >> 2;
            ptr->rgbBlue = (cc[0].rgbBlue + cc[1].rgbBlue + cc[2].rgbBlue + cc[3].rgbBlue) >> 2;
            ptr->rgbReserved = (cc[0].rgbReserved + cc[1].rgbReserved + cc[2].rgbReserved + cc[3].rgbReserved) >> 2;
            ////
            ptr->rgbRed = ptr->rgbRed * ptr->rgbReserved >> 8;
            ptr->rgbGreen = ptr->rgbGreen * ptr->rgbReserved >> 8;
            ptr->rgbBlue = ptr->rgbBlue * ptr->rgbReserved >> 8;
            ptr->rgbReserved = ~ptr->rgbReserved;
        }
    }
}

//
// CVobSubSettings
//

void CVobSubSettings::InitSettings()
{
    m_size.SetSize(720, 480);
    m_toff = m_x = m_y = 0;
    m_org.SetPoint(0, 0);
    m_scale_x = m_scale_y = m_alpha = 100;
    m_fadein = m_fadeout = 50;
    m_fSmooth = 0;
    m_fAlign = false;
    m_alignhor = m_alignver = 0;
    m_fOnlyShowForcedSubs = false;
    m_fCustomPal = false;
    m_tridx = 0;
    ZeroMemory(m_orgpal.data(), sizeof(m_orgpal));
    ZeroMemory(m_cuspal.data(), sizeof(m_cuspal));
}

bool CVobSubSettings::GetCustomPal(RGBQUAD* const cuspal, int& tridx)
{
    std::memcpy(cuspal, m_cuspal.data(), sizeof(RGBQUAD) * 4);
    tridx = m_tridx;
    return m_fCustomPal;
}

void CVobSubSettings::SetCustomPal(const RGBQUAD* const cuspal, const int tridx)
{
    std::memcpy(m_cuspal.data(), cuspal, sizeof(RGBQUAD) * 4);
    m_tridx = tridx & 0xf;
    for (int i{ 0 }; i < 4; ++i)
    {
        m_cuspal[i].rgbReserved = (tridx & (1 << i)) ? 0 : 0xff;
    }
    m_img.Invalidate();
}

void CVobSubSettings::GetDestrect(CRect& r)
{
    const int w{ MulDiv(m_img.rect.Width(), m_scale_x, 100) };
    const int h{ MulDiv(m_img.rect.Height(), m_scale_y, 100) };

    if (!m_fAlign)
    {
        r.left = MulDiv(m_img.rect.left, m_scale_x, 100);
        r.right = MulDiv(m_img.rect.right, m_scale_x, 100);
        r.top = MulDiv(m_img.rect.top, m_scale_y, 100);
        r.bottom = MulDiv(m_img.rect.bottom, m_scale_y, 100);
    }
    else
    {
        switch (m_alignhor)
        {
        case 0:
            r.left = 0;
            r.right = w;
            break; // left
        case 1:
            r.left = -(w >> 1);
            r.right = -(w >> 1) + w;
            break; // center
        case 2:
            r.left = -w;
            r.right = 0;
            break; // right
        default:
            r.left = MulDiv(m_img.rect.left, m_scale_x, 100);
            r.right = MulDiv(m_img.rect.right, m_scale_x, 100);
            break;
        }

        switch (m_alignver)
        {
        case 0:
            r.top = 0;
            r.bottom = h;
            break; // top
        case 1:
            r.top = -(h >> 1);
            r.bottom = -(h >> 1) + h;
            break; // center
        case 2:
            r.top = -h;
            r.bottom = 0;
            break; // bottom
        default:
            r.top = MulDiv(m_img.rect.top, m_scale_y, 100);
            r.bottom = MulDiv(m_img.rect.bottom, m_scale_y, 100);
            break;
        }
    }

    r += m_org;
}

void CVobSubSettings::GetDestrect(CRect& r, const int w, const int h)
{
    GetDestrect(r);

    r.left = MulDiv(r.left, w, m_size.cx);
    r.right = MulDiv(r.right, w, m_size.cx);
    r.top = MulDiv(r.top, h, m_size.cy);
    r.bottom = MulDiv(r.bottom, h, m_size.cy);
}

void CVobSubSettings::SetAlignment(const bool fAlign, const int x, const int y, const int hor /*= 1*/, const int ver /*= 1*/)
{
    m_fAlign = fAlign;
    if (fAlign)
    {
        m_org.x = MulDiv(m_size.cx, x, 100);
        m_org.y = MulDiv(m_size.cy, y, 100);
        m_alignhor = min(max(hor, 0), 2);
        m_alignver = min(max(ver, 0), 2);
    }
    else
    {
        m_org.x = m_x;
        m_org.y = m_y;
    }
}

HRESULT CVobSubSettings::Render(SubPicDesc& spd, RECT& bbox)
{
    CRect r;
    GetDestrect(r, spd.w, spd.h);
    StretchBlt(spd, r, m_img);
    r &= CRect(CPoint(0, 0), CSize(spd.w, spd.h));
    bbox = r;
    return !r.IsRectEmpty() ? S_OK : S_FALSE;
}

/////////////////////////////////////////////////////////

static bool CompressFile(const CString fn)
{
    BOOL b{ FALSE };

    const HANDLE h{ CreateFile(fn, GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0) };
    if (h != INVALID_HANDLE_VALUE)
    {
        unsigned short us{ COMPRESSION_FORMAT_DEFAULT };
        DWORD nBytesReturned;
        b = DeviceIoControl(h, FSCTL_SET_COMPRESSION, static_cast<LPVOID>(&us), 2, nullptr, 0, static_cast<LPDWORD>(&nBytesReturned), nullptr);
        CloseHandle(h);
    }

    return !!b;
}

bool CVobSubFile::SaveVobSub(const CString fn, const int delay)
{
    return WriteIdx(fn + _T(".idx"), delay) && WriteSub(fn + _T(".sub"));
}

bool CVobSubFile::SaveWinSubMux(CString fn, const int delay)
{
    TrimExtension(fn);

    CStdioFile f;
    if (!f.Open(fn + _T(".sub"), CFile::modeCreate | CFile::modeWrite | CFile::typeText | CFile::shareDenyWrite))
    {
        return false;
    }

    m_img.Invalidate();

    CAutoVectorPtr<BYTE> p4bpp;
    if (!p4bpp.Allocate(720 * 576 / 2))
    {
        return false;
    }

    CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };
    for (std::size_t i{ 0U }; i < sp.GetCount(); ++i)
    {
        if (!GetFrame(i))
        {
            continue;
        }

        std::array<int, 4U> pal{ 0, 1, 2, 3 };

        for (int j{ 0 }; j < 5; ++j)
        {
            if ((j == 4) || !m_img.pal[j].tr)
            {
                j &= 3;
                std::memset(p4bpp, (j << 4) | j, 720 * 576 / 2);
                pal[j] ^= pal[0], pal[0] ^= pal[j], pal[j] ^= pal[0];
                break;
            }
        }

        std::array<int, 4U> tr{ m_img.pal[pal[0]].tr, m_img.pal[pal[1]].tr, m_img.pal[pal[2]].tr, m_img.pal[pal[3]].tr };

        std::array<DWORD, 4U + 12U> uipal{};

        if (!m_fCustomPal)
        {
            uipal[0] = *(reinterpret_cast<DWORD*>(&m_img.orgpal[m_img.pal[pal[0]].pal]));
            uipal[1] = *(reinterpret_cast<DWORD*>(&m_img.orgpal[m_img.pal[pal[1]].pal]));
            uipal[2] = *(reinterpret_cast<DWORD*>(&m_img.orgpal[m_img.pal[pal[2]].pal]));
            uipal[3] = *(reinterpret_cast<DWORD*>(&m_img.orgpal[m_img.pal[pal[3]].pal]));
        }
        else
        {
            uipal[0] = *(reinterpret_cast<DWORD*>(&m_img.cuspal[pal[0]])) & 0xffffff;
            uipal[1] = *(reinterpret_cast<DWORD*>(&m_img.cuspal[pal[1]])) & 0xffffff;
            uipal[2] = *(reinterpret_cast<DWORD*>(&m_img.cuspal[pal[2]])) & 0xffffff;
            uipal[3] = *(reinterpret_cast<DWORD*>(&m_img.cuspal[pal[3]])) & 0xffffff;
        }

        CAtlMap<DWORD, BYTE> palmap;
        palmap[uipal[0]] = 0;
        palmap[uipal[1]] = 1;
        palmap[uipal[2]] = 2;
        palmap[uipal[3]] = 3;

        uipal[0] = 0xff; // blue background

        const int w{ m_img.rect.Width() - 2 };
        const int h{ m_img.rect.Height() - 2 };
        const int pitch{ (((w + 1) >> 1) + 3) & ~3 };

        for (std::ptrdiff_t y{ 0 }; y < h; ++y)
        {
            DWORD* p{ reinterpret_cast<DWORD*>(&m_img.lpPixels[(y + 1) * (w + 2) + 1]) };

            for (std::ptrdiff_t x{ 0 }; x < w; ++x, ++p)
            {
                BYTE c{ 0U };

                if (*p & 0xff000000)
                {
                    const DWORD uic{ *p & 0xffffff };
                    palmap.Lookup(uic, c);
                }

                BYTE& c4bpp{ p4bpp[(h - y - 1) * pitch + (x >> 1)] };
                c4bpp = (x & 1) ? ((c4bpp & 0xf0) | c) : ((c4bpp & 0x0f) | (c << 4));
            }
        }

        int t1{ static_cast<int>(sp[i].DisplayStart()) + delay };
        const int t2{ static_cast<int>(sp[i].stop) + delay };

        ASSERT(t2 > t1);

        if (t2 <= 0)
        {
            continue;
        }
        if (t1 < 0)
        {
            t1 = 0;
        }

        CString bmpfn;
        bmpfn.Format(_T("%s_%06u.bmp"), fn.GetString(), i + 1);

        CString str;
        str.Format(_T("%s\t%02d:%02d:%02d:%02d %02d:%02d:%02d:%02d\t%03d %03d %03d %03d %d %d %d %d\n"),
                   bmpfn.GetString(),
                   t1 / 1000 / 60 / 60, (t1 / 1000 / 60) % 60, (t1 / 1000) % 60, (t1 % 1000) / 10,
                   t2 / 1000 / 60 / 60, (t2 / 1000 / 60) % 60, (t2 / 1000) % 60, (t2 % 1000) / 10,
                   m_img.rect.Width(), m_img.rect.Height(), m_img.rect.left, m_img.rect.top,
                   (tr[0] << 4) | tr[0], (tr[1] << 4) | tr[1], (tr[2] << 4) | tr[2], (tr[3] << 4) | tr[3]);
        f.WriteString(str);

        BITMAPFILEHEADER fhdr{
            0x4d42,
            sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD) + pitch * h,
            0, 0,
            sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD)
        };

        BITMAPINFOHEADER ihdr{
            sizeof(BITMAPINFOHEADER),
            w, h, 1, 4, 0,
            0,
            pitch * h, 0,
            16, 4
        };

        CFile bmp;
        if (bmp.Open(bmpfn, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary | CFile::shareDenyWrite))
        {
            bmp.Write(&fhdr, sizeof(fhdr));
            bmp.Write(&ihdr, sizeof(ihdr));
            bmp.Write(uipal.data(), sizeof(RGBQUAD) * 16);
            bmp.Write(p4bpp, pitch * h);
            bmp.Close();

            CompressFile(bmpfn);
        }
    }

    return true;
}

bool CVobSubFile::SaveScenarist(CString fn, const int delay)
{
    TrimExtension(fn);

    CStdioFile f;
    if (!f.Open(fn + _T(".sst"), CFile::modeCreate | CFile::modeWrite | CFile::typeText | CFile::shareDenyWrite))
    {
        return false;
    }

    m_img.Invalidate();

    fn.Replace('\\', '/');
    CString title{ fn.Mid(fn.ReverseFind('/') + 1) };

    std::array<TCHAR, MAX_PATH> buff{};
    TCHAR* pFilePart{ buff.data() };
    if (GetFullPathName(fn, MAX_PATH, buff.data(), &pFilePart) == 0)
    {
        return false;
    }

    CString fullpath{ CString(buff.data()).Left(static_cast<int>(pFilePart - buff.data())) };
    fullpath.TrimRight(_T("\\/"));
    if (fullpath.IsEmpty())
    {
        return false;
    }

    CString str, str2;
    str += _T("st_format\t2\n");
    str += _T("Display_Start\t%s\n");
    str += _T("TV_Type\t\t%s\n");
    str += _T("Tape_Type\tNON_DROP\n");
    str += _T("Pixel_Area\t(0 %d)\n");
    str += _T("Directory\t%s\n");
    str += _T("Subtitle\t%s\n");
    str += _T("Display_Area\t(0 2 719 %d)\n");
    str += _T("Contrast\t(15 15 15 0)\n");
    str += _T("\n");
    str += _T("PA\t(0 0 255 - - - )\n");
    str += _T("E1\t(255 0 0 - - - )\n");
    str += _T("E2\t(0 0 0 - - - )\n");
    str += _T("BG\t(255 255 255 - - - )\n");
    str += _T("\n");
    str += _T("SP_NUMBER\tSTART\tEND\tFILE_NAME\n");
    str2.Format(str.GetString(),
                !m_fOnlyShowForcedSubs ? _T("non_forced") : _T("forced"),
                m_size.cy == 480 ? _T("NTSC") : _T("PAL"),
                m_size.cy - 3,
                fullpath.GetString(),
                title.GetString(),
                m_size.cy == 480 ? 479 : 574);

    f.WriteString(str2);

    f.Flush();

    std::array<RGBQUAD, 16U> pal{{
        { 255,   0,   0, 0 },
        {   0,   0, 255, 0 },
        {   0,   0,   0, 0 },
        { 255, 255, 255, 0 },
        {   0, 255,   0, 0 },
        { 255,   0, 255, 0 },
        {   0, 255, 255, 0 },
        { 125, 125,   0, 0 },
        { 125, 125, 125, 0 },
        { 225, 225, 225, 0 },
        {   0,   0, 125, 0 },
        {   0, 125,   0, 0 },
        { 125,   0,   0, 0 },
        { 255,   0, 222, 0 },
        {   0, 125, 222, 0 },
        { 125,   0, 125, 0 },
    }};

    BITMAPFILEHEADER fhdr{
        0x4d42,
        sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD) + 360 * (m_size.cy - 2),
        0, 0,
        sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD)
    };

    BITMAPINFOHEADER ihdr{
        sizeof(BITMAPINFOHEADER),
        720, m_size.cy - 2, 1, 4, 0,
        static_cast<DWORD>(360 * (m_size.cy - 2)),
        0, 0,
        16, 4
    };

    const bool fCustomPal{ m_fCustomPal };
    m_fCustomPal = true;
    std::array<RGBQUAD, 4U> tempCusPal{};
    std::array<RGBQUAD, 4U + 12U> newCusPal{{
        { 255,   0,   0, 0 },
        {   0,   0, 255, 0 },
        {   0,   0,   0, 0 },
        { 255, 255, 255, 0 }
    }};
    std::memcpy(tempCusPal.data(), m_cuspal.data(), sizeof(tempCusPal));
    std::memcpy(m_cuspal.data(), newCusPal.data(), sizeof(m_cuspal));

    CAutoVectorPtr<BYTE> p4bpp;
    if (!p4bpp.Allocate((m_size.cy - 2) * 360))
    {
        return false;
    }

    std::array<BYTE, 16U> colormap{};

    for (std::size_t i{ 0U }; i < 16; ++i)
    {
        BYTE idx{ 0U };
        int maxdif{ 255 * 255 * 3 + 1 };

        for (std::size_t j{ 0U }; (j < 16) && maxdif; ++j)
        {
            const int rdif{ pal[j].rgbRed - m_orgpal[i].rgbRed };
            const int gdif{ pal[j].rgbGreen - m_orgpal[i].rgbGreen };
            const int bdif{ pal[j].rgbBlue - m_orgpal[i].rgbBlue };

            const int dif{ rdif * rdif + gdif * gdif + bdif * bdif };
            if (dif < maxdif)
            {
                maxdif = dif;
                idx = static_cast<BYTE>(j);
            }
        }

        colormap[i] = idx + 1;
    }

    std::array<int, 4U> pc{ 1, 1, 1, 1 };
    std::array<int, 4U> pa{ 15, 15, 15, 0 };

    CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };
    for (std::size_t i{ 0U }, k{ 0U }; i < sp.GetCount(); ++i)
    {
        if (!GetFrame(i))
        {
            continue;
        }

        for (int j{ 0 }; j < 5; ++j)
        {
            if ((j == 4) || !m_img.pal[j].tr)
            {
                j &= 3;
                std::memset(p4bpp, (j << 4) | j, (m_size.cy - 2) * 360);
                break;
            }
        }

        for (std::ptrdiff_t y{ max(m_img.rect.top + 1, 2l) }; y < m_img.rect.bottom - 1; ++y)
        {
            ASSERT(m_size.cy - y - 1 >= 0);
            if (m_size.cy - y - 1 < 0)
            {
                break;
            }

            DWORD* p{ reinterpret_cast<DWORD*>(&m_img.lpPixels[(y - m_img.rect.top) * m_img.rect.Width() + 1]) };

            for (std::ptrdiff_t x{ m_img.rect.left + 1 }; x < m_img.rect.right - 1; ++x, ++p)
            {
                const DWORD rgb{ *p & 0xffffff };
                const BYTE c{ static_cast<BYTE>(rgb == 0x0000ff ? 0 : rgb == 0xff0000 ? 1
                                           : rgb == 0x000000   ? 2
                                                               : 3) };
                BYTE& c4bpp{ p4bpp[(m_size.cy - y - 1) * 360 + (x >> 1)] };
                c4bpp = (x & 1) ? ((c4bpp & 0xf0) | c) : ((c4bpp & 0x0f) | (c << 4));
            }
        }

        CString bmpfn;
        bmpfn.Format(_T("%s_%04u.bmp"), fn.GetString(), i + 1);
        title = bmpfn.Mid(bmpfn.ReverseFind('/') + 1);

        // E1, E2, P, Bg
        std::array<int, 4U> c{ colormap[m_img.pal[1].pal], colormap[m_img.pal[2].pal], colormap[m_img.pal[0].pal], colormap[m_img.pal[3].pal] };
        c[0] ^= c[1], c[1] ^= c[0], c[0] ^= c[1];

        if (std::memcmp(pc.data(), c.data(), sizeof(c)))
        {
            std::memcpy(pc.data(), c.data(), sizeof(c));
            str.Format(_T("Color\t (%d %d %d %d)\n"), c[0], c[1], c[2], c[3]);
            f.WriteString(str);
        }

        // E1, E2, P, Bg
        std::array<int, 4U> a{ m_img.pal[1].tr, m_img.pal[2].tr, m_img.pal[0].tr, m_img.pal[3].tr };
        a[0] ^= a[1], a[1] ^= a[0], a[0] ^= a[1];

        if (std::memcmp(pa.data(), a.data(), sizeof(a)))
        {
            std::memcpy(pa.data(), a.data(), sizeof(a));
            str.Format(_T("Contrast (%d %d %d %d)\n"), a[0], a[1], a[2], a[3]);
            f.WriteString(str);
        }

        int t1{ static_cast<int>(sp[i].DisplayStart()) + delay };
        const int h1{ t1 / 1000 / 60 / 60 };
        const int m1{ (t1 / 1000 / 60) % 60 };
        const int s1{ (t1 / 1000) % 60 };
        const int f1{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t1 % 1000) / 1000)) };

        const int t2{ static_cast<int>(sp[i].stop) + delay };
        int h2{ t2 / 1000 / 60 / 60 }, m2{ (t2 / 1000 / 60) % 60 }, s2{ (t2 / 1000) % 60 };
        int f2{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t2 % 1000) / 1000)) };

        if (t2 <= 0)
        {
            continue;
        }
        if (t1 < 0)
        {
            t1 = 0;
        }

        if ((h1 == h2) && (m1 == m2) && (s1 == s2) && (f1 == f2))
        {
            ++f2;
            if (f2 == (m_size.cy == 480 ? 30 : 25))
            {
                f2 = 0;
                ++s2;
                if (s2 == 60)
                {
                    s2 = 0;
                    ++m2;
                    if (m2 == 60)
                    {
                        m2 = 0;
                        ++h2;
                    }
                }
            }
        }

        if (i + 1 < sp.GetCount())
        {
            const int t3{ static_cast<int>(sp[i + 1].DisplayStart()) + delay };
            const int h3{ t3 / 1000 / 60 / 60 };
            const int m3{ (t3 / 1000 / 60) % 60 };
            const int s3{ (t3 / 1000) % 60 };
            const int f3{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t3 % 1000) / 1000)) };

            if ((h3 == h2) && (m3 == m2) && (s3 == s2) && (f3 == f2))
            {
                --f2;
                if (f2 == -1)
                {
                    f2 = (m_size.cy == 480 ? 29 : 24);
                    --s2;
                    if (s2 == -1)
                    {
                        s2 = 59;
                        --m2;
                        if (m2 == -1)
                        {
                            m2 = 59;
                            if (h2 > 0)
                            {
                                --h2;
                            }
                        }
                    }
                }
            }
        }

        if ((h1 == h2) && (m1 == m2) && (s1 == s2) && (f1 == f2))
        {
            continue;
        }

        str.Format(_T("%04u\t%02d:%02d:%02d:%02d\t%02d:%02d:%02d:%02d\t%s\n"),
                   ++k,
                   h1, m1, s1, f1,
                   h2, m2, s2, f2,
                   title.GetString());
        f.WriteString(str);

        CFile bmp;
        if (bmp.Open(bmpfn, CFile::modeCreate | CFile::modeWrite | CFile::modeRead | CFile::typeBinary))
        {
            bmp.Write(&fhdr, sizeof(fhdr));
            bmp.Write(&ihdr, sizeof(ihdr));
            bmp.Write(newCusPal.data(), sizeof(RGBQUAD) * 16);
            bmp.Write(p4bpp, 360 * (m_size.cy - 2));
            bmp.Close();

            CompressFile(bmpfn);
        }
    }

    m_fCustomPal = fCustomPal;
    std::memcpy(m_cuspal.data(), tempCusPal.data(), sizeof(m_cuspal));

    return true;
}

bool CVobSubFile::SaveMaestro(CString fn, const int delay)
{
    TrimExtension(fn);

    CStdioFile f;
    if (!f.Open(fn + _T(".son"), CFile::modeCreate | CFile::modeWrite | CFile::typeText | CFile::shareDenyWrite))
    {
        return false;
    }

    m_img.Invalidate();

    fn.Replace('\\', '/');
    CString title{ fn.Mid(fn.ReverseFind('/') + 1) };

    std::array<TCHAR, MAX_PATH> buff{};
    TCHAR* pFilePart{ buff.data() };
    if (GetFullPathName(fn, MAX_PATH, buff.data(), &pFilePart) == 0)
    {
        return false;
    }

    CString fullpath{ CString(buff.data()).Left(static_cast<int>(pFilePart - buff.data())) };
    fullpath.TrimRight(_T("\\/"));
    if (fullpath.IsEmpty())
    {
        return false;
    }

    CString str, str2;
    str += _T("st_format\t2\n");
    str += _T("Display_Start\t%s\n");
    str += _T("TV_Type\t\t%s\n");
    str += _T("Tape_Type\tNON_DROP\n");
    str += _T("Pixel_Area\t(0 %d)\n");
    str += _T("Directory\t%s\n");
    str += _T("Subtitle\t%s\n");
    str += _T("Display_Area\t(0 2 719 %d)\n");
    str += _T("Contrast\t(15 15 15 0)\n");
    str += _T("\n");
    str += _T("SP_NUMBER\tSTART\tEND\tFILE_NAME\n");
    str2.Format(str.GetString(),
                !m_fOnlyShowForcedSubs ? _T("non_forced") : _T("forced"),
                m_size.cy == 480 ? _T("NTSC") : _T("PAL"),
                m_size.cy - 3,
                fullpath.GetString(),
                title.GetString(),
                m_size.cy == 480 ? 479 : 574);

    f.WriteString(str2);

    f.Flush();

    BITMAPFILEHEADER fhdr{
        0x4d42,
        sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD) + 360 * (m_size.cy - 2),
        0, 0,
        sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 16 * sizeof(RGBQUAD)
    };

    BITMAPINFOHEADER ihdr{
        sizeof(BITMAPINFOHEADER),
        720, m_size.cy - 2, 1, 4, 0,
        static_cast<DWORD>(360 * (m_size.cy - 2)),
        0, 0,
        16, 4
    };

    const bool fCustomPal{ m_fCustomPal };
    m_fCustomPal = true;
    std::array<RGBQUAD, 4U> tempCusPal{};
    std::array<RGBQUAD, 4U + 12U> newCusPal{{
        { 255,   0,   0, 0 },
        {   0,   0, 255, 0 },
        {   0,   0,   0, 0 },
        { 255, 255, 255, 0 }
    }};
    std::memcpy(tempCusPal.data(), m_cuspal.data(), sizeof(tempCusPal));
    std::memcpy(m_cuspal.data(), newCusPal.data(), sizeof(m_cuspal));

    CAutoVectorPtr<BYTE> p4bpp;
    if (!p4bpp.Allocate((m_size.cy - 2) * 360))
    {
        return false;
    }

    std::array<BYTE, 16U> colormap{};
    for (BYTE i{ 0U }; i < 16; ++i)
    {
        colormap[i] = i;
    }

    CFile spf;
    if (spf.Open(fn + _T(".spf"), CFile::modeCreate | CFile::modeWrite | CFile::typeBinary))
    {
        for (std::size_t i{ 0U }; i < 16; ++i)
        {
            COLORREF c{ static_cast<COLORREF>((m_orgpal[i].rgbBlue << 16) | (m_orgpal[i].rgbGreen << 8) | m_orgpal[i].rgbRed) };
            spf.Write(&c, sizeof(COLORREF));
        }

        spf.Close();
    }

    std::array<int, 4U> pc{ 1, 1, 1, 1 };
    std::array<int, 4U> pa{ 15, 15, 15, 0 };

    CAtlArray<SubPos>& sp{ m_langs[m_iLang].subpos };
    for (std::size_t i{ 0U }, k{ 0U }; i < sp.GetCount(); ++i)
    {
        if (!GetFrame(i))
        {
            continue;
        }

        for (int j{ 0 }; j < 5; ++j)
        {
            if ((j == 4) || !m_img.pal[j].tr)
            {
                j &= 3;
                std::memset(p4bpp, (j << 4) | j, (m_size.cy - 2) * 360);
                break;
            }
        }

        for (std::ptrdiff_t y{ max(m_img.rect.top + 1, 2l) }; y < m_img.rect.bottom - 1; ++y)
        {
            ASSERT(m_size.cy - y - 1 >= 0);
            if (m_size.cy - y - 1 < 0)
            {
                break;
            }

            DWORD* p{ reinterpret_cast<DWORD*>(&m_img.lpPixels[(y - m_img.rect.top) * m_img.rect.Width() + 1]) };

            for (std::ptrdiff_t x{ m_img.rect.left + 1 }; x < m_img.rect.right - 1; ++x, ++p)
            {
                const DWORD rgb{ *p & 0xffffff };
                const BYTE c{ static_cast<BYTE>(rgb == 0x0000ff ? 0 : rgb == 0xff0000 ? 1
                                           : rgb == 0x000000   ? 2
                                                               : 3) };
                BYTE& c4bpp{ p4bpp[(m_size.cy - y - 1) * 360 + (x >> 1)] };
                c4bpp = (x & 1) ? ((c4bpp & 0xf0) | c) : ((c4bpp & 0x0f) | (c << 4));
            }
        }

        CString bmpfn;
        bmpfn.Format(_T("%s_%04u.bmp"), fn.GetString(), i + 1);
        title = bmpfn.Mid(bmpfn.ReverseFind('/') + 1);

        // E1, E2, P, Bg
        std::array<int, 4U> c{ colormap[m_img.pal[1].pal], colormap[m_img.pal[2].pal], colormap[m_img.pal[0].pal], colormap[m_img.pal[3].pal] };

        if (std::memcmp(pc.data(), c.data(), sizeof(c)))
        {
            std::memcpy(pc.data(), c.data(), sizeof(c));
            str.Format(_T("Color\t (%d %d %d %d)\n"), c[0], c[1], c[2], c[3]);
            f.WriteString(str);
        }

        // E1, E2, P, Bg
        std::array<int, 4U> a{ m_img.pal[1].tr, m_img.pal[2].tr, m_img.pal[0].tr, m_img.pal[3].tr };

        if (std::memcmp(pa.data(), a.data(), sizeof(a)))
        {
            std::memcpy(pa.data(), a.data(), sizeof(a));
            str.Format(_T("Contrast (%d %d %d %d)\n"), a[0], a[1], a[2], a[3]);
            f.WriteString(str);
        }

        int t1{ static_cast<int>(sp[i].DisplayStart()) + delay };
        const int h1{ t1 / 1000 / 60 / 60 };
        const int m1{ (t1 / 1000 / 60) % 60 };
        const int s1{ (t1 / 1000) % 60 };
        const int f1{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t1 % 1000) / 1000)) };

        const int t2{ static_cast<int>(sp[i].stop) + delay };
        int h2{ t2 / 1000 / 60 / 60 }, m2{ (t2 / 1000 / 60) % 60 }, s2{ (t2 / 1000) % 60 };
        int f2{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t2 % 1000) / 1000)) };

        if (t2 <= 0)
        {
            continue;
        }
        if (t1 < 0)
        {
            t1 = 0;
        }

        if ((h1 == h2) && (m1 == m2) && (s1 == s2) && (f1 == f2))
        {
            ++f2;
            if (f2 == (m_size.cy == 480 ? 30 : 25))
            {
                f2 = 0;
                ++s2;
                if (s2 == 60)
                {
                    s2 = 0;
                    ++m2;
                    if (m2 == 60)
                    {
                        m2 = 0;
                        ++h2;
                    }
                }
            }
        }

        if (i < sp.GetCount() - 1)
        {
            const int t3{ static_cast<int>(sp[i + 1].DisplayStart()) + delay };
            const int h3{ t3 / 1000 / 60 / 60 };
            const int m3{ (t3 / 1000 / 60) % 60 };
            const int s3{ (t3 / 1000) % 60 };
            const int f3{ static_cast<int>(((m_size.cy == 480 ? 29.97 : 25) * (t3 % 1000) / 1000)) };

            if ((h3 == h2) && (m3 == m2) && (s3 == s2) && (f3 == f2))
            {
                --f2;
                if (f2 == -1)
                {
                    f2 = (m_size.cy == 480 ? 29 : 24);
                    --s2;
                    if (s2 == -1)
                    {
                        s2 = 59;
                        --m2;
                        if (m2 == -1)
                        {
                            m2 = 59;
                            if (h2 > 0)
                            {
                                --h2;
                            }
                        }
                    }
                }
            }
        }

        if ((h1 == h2) && (m1 == m2) && (s1 == s2) && (f1 == f2))
        {
            continue;
        }

        str.Format(_T("%04u\t%02d:%02d:%02d:%02d\t%02d:%02d:%02d:%02d\t%s\n"),
                   ++k,
                   h1, m1, s1, f1,
                   h2, m2, s2, f2,
                   title.GetString());
        f.WriteString(str);

        CFile bmp;
        if (bmp.Open(bmpfn, CFile::modeCreate | CFile::modeWrite | CFile::typeBinary))
        {
            bmp.Write(&fhdr, sizeof(fhdr));
            bmp.Write(&ihdr, sizeof(ihdr));
            bmp.Write(newCusPal.data(), sizeof(RGBQUAD) * 16);
            bmp.Write(p4bpp, 360 * (m_size.cy - 2));
            bmp.Close();

            CompressFile(bmpfn);
        }
    }

    m_fCustomPal = fCustomPal;
    std::memcpy(m_cuspal.data(), tempCusPal.data(), sizeof(m_cuspal));

    return true;
}

//
// CVobSubStream
//

CVobSubStream::CVobSubStream(CCritSec* const pLock)
    : CSubPicProviderImpl(pLock)
{
    InitSettings();
}

CVobSubStream::~CVobSubStream()
{
}

void CVobSubStream::Open(CString name, BYTE* pData, const int len)
{
    CAutoLock cAutoLock(&m_csSubPics);

    m_name = name;
    if (!len)
    {
        return;
    }

    CAtlList<CString> lines;
    Explode(CString(CStringA(reinterpret_cast<CHAR*>(pData), len)), lines, '\n');
    while (lines.GetCount())
    {
        CAtlList<CString> sl;
        Explode(lines.RemoveHead(), sl, ':', 2);
        if (sl.GetCount() != 2)
        {
            continue;
        }
        const CString key{ sl.GetHead() };
        const CString value{ sl.GetTail() };
        if (key == _T("size"))
        {
            int width, height;
            if ((_stscanf_s(value, _T("%dx %d"), &width, &height) == 2) && (width > 0) && (height > 0))
            {
                m_size.SetSize(width, height);
            }
        }
        else if (key == _T("org"))
        {
            _stscanf_s(value, _T("%d, %d"), &m_org.x, &m_org.y);
        }
        else if (key == _T("scale"))
        {
            _stscanf_s(value, _T("%d%%, %d%%"), &m_scale_x, &m_scale_y);
        }
        else if (key == _T("alpha"))
        {
            _stscanf_s(value, _T("%d%%"), &m_alpha);
        }
        else if (key == _T("smooth"))
        {
            m_fSmooth =
                (value == _T("0")) || (value == _T("OFF")) ? 0 : (value == _T("1")) || (value == _T("ON")) ? 1
                                                             : (value == _T("2")) || (value == _T("OLD"))  ? 2
                                                                                                           : 0;
        }
        else if (key == _T("align"))
        {
            Explode(value, sl, ' ');
            if (sl.GetCount() == 4)
            {
                sl.RemoveAt(sl.FindIndex(1));
            }
            if (sl.GetCount() == 3)
            {
                m_fAlign = sl.RemoveHead() == _T("ON");
                const CString hor{ sl.GetHead() };
                const CString ver{ sl.GetTail() };
                m_alignhor = hor == _T("LEFT") ? 0 : hor == _T("CENTER") ? 1
                                                 : hor == _T("RIGHT")    ? 2
                                                                         : 1;
                m_alignver = ver == _T("TOP") ? 0 : ver == _T("CENTER") ? 1
                                                                        : /*ver == _T("BOTTOM") ? 2 :*/ 2;
            }
        }
        else if (key == _T("fade in/out"))
        {
            _stscanf_s(value, _T("%d, %d"), &m_fadein, &m_fadeout);
        }
        else if (key == _T("time offset"))
        {
            m_toff = _tcstol(value, nullptr, 10);
        }
        else if (key == _T("forced subs"))
        {
            m_fOnlyShowForcedSubs = (value == _T("1")) || (value == _T("ON"));
        }
        else if (key == _T("palette"))
        {
            Explode(value, sl, ',', 16);
            for (std::size_t i{ 0U }; (i < 16) && sl.GetCount(); ++i)
            {
                *reinterpret_cast<DWORD*>(&m_orgpal[i]) = _tcstol(sl.RemoveHead(), nullptr, 16);
            }
        }
        else if (key == _T("custom colors"))
        {
            m_fCustomPal = Explode(value, sl, ',', 3) == _T("ON");
            if (sl.GetCount() == 3)
            {
                sl.RemoveHead();
                CAtlList<CString> tridx, colors;

                Explode(sl.RemoveHead(), tridx, ':', 2);
                int _tridx{ 1 };
                if ((tridx.GetCount() == 2) && (tridx.RemoveHead() == _T("tridx")))
                {
                    std::array<TCHAR, 4U> tr{};
                    _stscanf_s(tridx.RemoveHead(), _T("%c%c%c%c"), &tr[0], 1, &tr[1], 1, &tr[2], 1, &tr[3], 1);
                    for (std::size_t i{ 0U }; i < 4; ++i)
                    {
                        _tridx |= ((tr[i] == '1') ? 1 : 0) << i;
                    }
                }

                Explode(sl.RemoveHead(), colors, ':', 2);
                if ((colors.GetCount() == 2) && (colors.RemoveHead() == _T("colors")))
                {
                    Explode(colors.RemoveHead(), colors, ',', 4);

                    std::array<RGBQUAD, 4U> pal{};
                    for (std::size_t i{ 0U }; (i < 4) && colors.GetCount(); ++i)
                    {
                        *reinterpret_cast<DWORD*>(&pal[i]) = _tcstol(colors.RemoveHead(), nullptr, 16);
                    }

                    SetCustomPal(pal.data(), _tridx);
                }
            }
        }
    }
}

void CVobSubStream::Add(const REFERENCE_TIME tStart, const REFERENCE_TIME tStop, BYTE* const pData, const int len)
{
    if ((len <= 4) || (((pData[0] << 8) | pData[1]) != len))
    {
        return;
    }

    CVobSubImage vsi;
    if (!vsi.GetPacketInfo(pData, len, (pData[2] << 8) | pData[3]))
    {
        return;
    }

    CAutoPtr<SubPic> p(DEBUG_NEW SubPic());
    p->packetTime = tStart;
    p->tStart = tStart + 10000i64 * vsi.displayOffset;
    p->tStop = vsi.stopOffset >= 0 ? (tStart + 10000i64 * vsi.stopOffset) : tStop;
    if (p->tStop < p->tStart)
    {
        return;
    }
    p->fAnimated = vsi.fAnimated;
    p->fForced = vsi.fForced;
    p->pData.SetCount(len);
    std::memcpy(p->pData.GetData(), pData, p->pData.GetCount());

    CAutoLock cAutoLock(&m_csSubPics);
    while (m_subpics.GetCount() && (m_subpics.GetTail()->tStart >= p->tStart))
    {
        m_subpics.RemoveTailNoReturn();
        m_img.iIdx = static_cast<std::size_t>(-1);
    }

    // Match the external IDX path: switch at the visible start, not packet arrival.
    if (m_subpics.GetCount() && (m_subpics.GetTail()->tStop > p->tStart))
    {
        TRACE(_T("[CVobSubStream::Add] Vobsub timestamp overlap detected! ")
              _T("Subpicture #%d, StopTime %I64d > %I64d (Next StartTime), making them equal!\n"),
              m_subpics.GetCount(), m_subpics.GetTail()->tStop, p->tStart);
        m_subpics.GetTail()->tStop = p->tStart;
    }

    // A zero-duration SPU closes the previous picture without displaying a new one.
    if (p->tStop > p->tStart)
    {
        m_subpics.AddTail(p);
    }
}

void CVobSubStream::RemoveAll()
{
    CAutoLock cAutoLock(&m_csSubPics);
    m_subpics.RemoveAll();
    m_img.iIdx = static_cast<std::size_t>(-1);
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubStream::NonDelegatingQueryInterface(REFIID riid, void** ppv)
{
    CheckPointer(ppv, E_POINTER);
    *ppv = nullptr;

    return QI(IPersist)
        QI(ISubStream)
            QI(ISubPicProvider) __super::NonDelegatingQueryInterface(riid, ppv);
}

// ISubPicProvider

DECLSPEC_NOTHROW STDMETHODIMP_(POSITION)
    CVobSubStream::GetStartPosition(const REFERENCE_TIME rt, const double fps)
{
    CAutoLock cAutoLock(&m_csSubPics);
    POSITION pos{ m_subpics.GetTailPosition() };
    for (; pos; m_subpics.GetPrev(pos))
    {
        SubPic* const sp{ m_subpics.GetAt(pos) };
        if (sp->tStart <= rt)
        {
            if (sp->tStop <= rt)
            {
                m_subpics.GetNext(pos);
            }
            break;
        }
    }
    return pos;
}

DECLSPEC_NOTHROW STDMETHODIMP_(POSITION)
    CVobSubStream::GetNext(POSITION pos)
{
    CAutoLock cAutoLock(&m_csSubPics);
    m_subpics.GetNext(pos);
    return pos;
}

DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME)
    CVobSubStream::GetStart(POSITION pos, const double fps)
{
    CAutoLock cAutoLock(&m_csSubPics);
    return m_subpics.GetAt(pos)->tStart;
}

DECLSPEC_NOTHROW STDMETHODIMP_(REFERENCE_TIME)
    CVobSubStream::GetStop(POSITION pos, const double fps)
{
    CAutoLock cAutoLock(&m_csSubPics);
    return m_subpics.GetAt(pos)->tStop;
}

DECLSPEC_NOTHROW STDMETHODIMP_(bool)
    CVobSubStream::IsAnimated(POSITION pos)
{
    CAutoLock cAutoLock(&m_csSubPics);
    return m_subpics.GetAt(pos)->fAnimated;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubStream::Render(SubPicDesc& spd, const REFERENCE_TIME rt, const double fps, RECT& bbox)
{
    CAutoLock cAutoLock(&m_csSubPics);
    if (spd.bpp != 32)
    {
        return E_INVALIDARG;
    }

    for (POSITION pos{ m_subpics.GetTailPosition() }; pos; m_subpics.GetPrev(pos))
    {
        SubPic* const sp{ m_subpics.GetAt(pos) };
        if ((sp->tStart <= rt) && (rt < sp->tStop))
        {
            if ((m_fOnlyShowForcedSubs) && (!sp->fForced))
            {
                return E_FAIL;
            }
            if ((m_img.iIdx != static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos))) || (sp->fAnimated && (sp->packetTime + m_img.tCurrent * 10000i64 <= rt)))
            {
                BYTE* const pData{ sp->pData.GetData() };
                if (!m_img.Decode(
                        pData, sp->pData.GetCount(), (pData[2] << 8) | pData[3], static_cast<int>((rt - sp->packetTime) / 10000i64),
                        m_fCustomPal, m_tridx, m_orgpal.data(), m_cuspal.data(), true))
                {
                    return E_FAIL;
                }
                m_img.iIdx = static_cast<std::size_t>(reinterpret_cast<INT_PTR>(pos));
            }

            if ((m_fOnlyShowForcedSubs) && (!m_img.fForced))
            {
                return E_FAIL;
            }

            return __super::Render(spd, bbox);
        }
    }

    return E_FAIL;
}

// IPersist

DECLSPEC_NOTHROW STDMETHODIMP CVobSubStream::GetClassID(CLSID* pClassID)
{
    return pClassID ? *pClassID = __uuidof(this), S_OK : E_POINTER;
}

// ISubStream

DECLSPEC_NOTHROW STDMETHODIMP_(int)
    CVobSubStream::GetStreamCount()
{
    return 1;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubStream::GetStreamInfo(const int i, WCHAR** ppName, LCID* pLCID)
{
    CAutoLock cAutoLock(&m_csSubPics);

    if (ppName)
    {
        *ppName = reinterpret_cast<WCHAR*>(CoTaskMemAlloc((m_name.GetLength() + 1) * sizeof(WCHAR)));
        if (!(*ppName))
        {
            return E_OUTOFMEMORY;
        }
        wcscpy_s(*ppName, m_name.GetLength() + 1, CStringW(m_name));
    }

    if (pLCID)
    {
        *pLCID = 0; // TODO
    }

    return S_OK;
}

DECLSPEC_NOTHROW STDMETHODIMP_(int)
    CVobSubStream::GetStream()
{
    return 0;
}

DECLSPEC_NOTHROW STDMETHODIMP CVobSubStream::SetStream(const int iStream)
{
    return iStream == 0 ? S_OK : E_FAIL;
}
