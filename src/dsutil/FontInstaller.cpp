#include "stdafx.h"
#include ".\FontInstaller.h"
#include <array>

CFontInstaller::CFontInstaller()
{
    if (const HMODULE hGdi{ GetModuleHandle(_T("gdi32.dll")) })
    {
        pAddFontMemResourceEx = reinterpret_cast<HANDLE(WINAPI*)(PVOID, DWORD, PVOID, DWORD*)>(GetProcAddress(hGdi, "AddFontMemResourceEx"));
        pAddFontResourceEx = reinterpret_cast<int(WINAPI*)(LPCTSTR, DWORD, PVOID)>(GetProcAddress(hGdi, "AddFontResourceExA"));
        pRemoveFontMemResourceEx = reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(GetProcAddress(hGdi, "RemoveFontMemResourceEx"));
        pRemoveFontResourceEx = reinterpret_cast<BOOL(WINAPI*)(LPCTSTR, DWORD, PVOID)>(GetProcAddress(hGdi, "RemoveFontResourceExA"));
    }

    if (const HMODULE hGdi{ GetModuleHandle(_T("kernel32.dll")) })
    {
        pMoveFileEx = reinterpret_cast<BOOL(WINAPI*)(LPCTSTR, LPCTSTR, DWORD)>(GetProcAddress(hGdi, "MoveFileExA"));
    }
}

CFontInstaller::~CFontInstaller()
{
    UninstallFonts();
}

[[nodiscard]] bool CFontInstaller::InstallFont(const CAtlArray<BYTE>& data)
{
    return InstallFont(data.GetData(), data.GetCount());
}

[[nodiscard]] bool CFontInstaller::InstallFont(const void* const pData, const UINT len)
{
    return InstallFontFile(pData, len) || InstallFontMemory(pData, len);
}

void CFontInstaller::UninstallFonts()
{
    if (pRemoveFontMemResourceEx)
    {
        POSITION pos{ m_fonts.GetHeadPosition() };
        while (pos)
        {
            pRemoveFontMemResourceEx(m_fonts.GetNext(pos));
        }
        m_fonts.RemoveAll();
    }

    if (pRemoveFontResourceEx)
    {
        POSITION pos{ m_files.GetHeadPosition() };
        while (pos)
        {
            const CString fn{ m_files.GetNext(pos) };
            pRemoveFontResourceEx(fn, FR_PRIVATE, 0);
            if (!DeleteFile(fn) && pMoveFileEx)
            {
                pMoveFileEx(fn, nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
            }
        }

        m_files.RemoveAll();
    }
}

[[nodiscard]] bool CFontInstaller::InstallFontMemory(const void* const pData, const UINT len)
{
    if (!pAddFontMemResourceEx)
    {
        return false;
    }

    DWORD nFonts{ 0U };
    const HANDLE hFont{ pAddFontMemResourceEx(const_cast<PVOID>(pData), len, nullptr, &nFonts) };
    if (hFont && (nFonts > 0))
    {
        m_fonts.AddTail(hFont);
    }
    return hFont && (nFonts > 0);
}

[[nodiscard]] bool CFontInstaller::InstallFontFile(const void* const pData, const UINT len)
{
    if (!pAddFontResourceEx)
    {
        return false;
    }

    CFile f;
    std::array<TCHAR, MAX_PATH> path{};
    std::array<TCHAR, MAX_PATH> fn{};
    if (!GetTempPath(MAX_PATH, path.data()) || !GetTempFileName(path.data(), _T("g_font"), 0, fn.data()))
    {
        return false;
    }

    if (f.Open(fn.data(), CFile::modeWrite))
    {
        f.Write(pData, len);
        f.Close();

        if (pAddFontResourceEx(fn.data(), FR_PRIVATE, 0) > 0)
        {
            m_files.AddTail(fn.data());
            return true;
        }
    }

    DeleteFile(fn.data());
    return false;
}
