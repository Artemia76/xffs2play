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

#pragma once

#include <string>

namespace xffs2play
{
    ///
    /// Path of a Windows drive in the form used by X-Plane itself (D:\folder/file).
    /// X-Plane takes D:/folder/file for an old Mac path and loads D//folder/file: no CSL model is found.
    /// The other paths are unchanged.
    ///
    inline std::string NativePath(std::string pPath)
    {
        const bool drive = pPath.size() > 2 && pPath[1] == ':'
                           && ((pPath[0] >= 'A' && pPath[0] <= 'Z') || (pPath[0] >= 'a' && pPath[0] <= 'z'));
        if (drive && pPath[2] == '/') pPath[2] = '\\';
        return pPath;
    }
}
