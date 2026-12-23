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

// Test of NativePath, applied to the CSL folders given by FFS2Play

#include <cstdio>

#include "tools/nativepath.h"

static bool Check(const char* pPath, const char* pExpected)
{
    const std::string result = xffs2play::NativePath(pPath);
    if (result == pExpected) return true;
    std::printf("FAILED: %s gives %s\n", pPath, result.c_str());
    return false;
}

int main()
{
    bool ok = true;
    ok &= Check("D:/X-Plane 12/CSL", "D:\\X-Plane 12/CSL");
    ok &= Check("d:\\X-Plane 12\\CSL", "d:\\X-Plane 12\\CSL");
    ok &= Check("/home/user/CSL", "/home/user/CSL");
    ok &= Check("//server/CSL", "//server/CSL");
    ok &= Check("Resources/plugins/CSL", "Resources/plugins/CSL");
    ok &= Check("", "");
    ok &= Check("D:", "D:");
    if (ok) std::printf("OK: NativePath\n");
    return ok ? 0 : 1;
}
