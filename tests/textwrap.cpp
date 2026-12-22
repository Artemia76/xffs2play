/****************************************************************************
**
** Copyright (C) 2018 FSFranceSimulateur team.
** Contact: https://github.com/Artemia76/xffs2play
**
** XFFS2Play is free software; you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation; either version 3 of the License, or
** (at your option) any later version.
**
** XFFS2Play is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** The license is as published by the Free Software
** Foundation and appearing in the file LICENSE.GPL3
** included in the packaging of this software. Please review the following
** information to ensure the GNU General Public License requirements will
** be met: https://www.gnu.org/licenses/gpl-3.0.html.
****************************************************************************/

// Test of WrapText, used by the debug window

#include <cstdio>
#include <string>
#include <vector>

#include "tools/textwrap.h"

using Lines = std::vector<std::string>;

static bool Check(const char* pName, const Lines& pResult, const Lines& pExpected)
{
    if (pResult == pExpected) return true;
    std::printf("FAILED: %s\n", pName);
    for (const std::string& line : pResult) std::printf("  [%s]\n", line.c_str());
    return false;
}

int main()
{
    using xffs2play::WrapText;
    bool ok = true;
    ok &= Check("empty", WrapText("", 10, 3), {});
    ok &= Check("exact width", WrapText("0123456789", 10, 3), { "0123456789" });
    ok &= Check("cut after separator", WrapText("D:/Steam/X-Plane 12/CSL", 12, 5), { "D:/Steam/", "X-Plane 12/", "CSL" });
    ok &= Check("no separator", WrapText("abcdefghijkl", 5, 5), { "abcde", "fghij", "kl" });
    ok &= Check("separator too early", WrapText("a/bcdefghijkl", 10, 5), { "a/bcdefghi", "jkl" });
    ok &= Check("too long", WrapText("abcdefghijkl", 5, 2), { "abcde", "fg..." });
    ok &= Check("UTF-8 kept whole", WrapText("\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", 4, 5),
                { "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9", "\xC3\xA9" });
    ok &= Check("no room", WrapText("abc", 0, 5), {});
    ok &= Check("no line", WrapText("abc", 10, 0), {});
    if (ok) std::printf("OK: WrapText\n");
    return ok ? 0 : 1;
}
