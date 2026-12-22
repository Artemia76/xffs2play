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

#include <cstddef>
#include <string>
#include <vector>

namespace xffs2play
{
    ///
    /// Cut a UTF-8 text into lines of at most pColumns characters, for a fixed-width font.
    /// Lines end after a space or a path separator when there is one in their second half.
    /// At most pMaxLines lines: the last one ends with "..." if the text does not fit.
    ///
    inline std::vector<std::string> WrapText(const std::string& pText, std::size_t pColumns, std::size_t pMaxLines)
    {
        std::vector<std::string> lines;
        if (pColumns < 4) return lines;     // no room for "..." and a character

        // Byte offset of the character pCount characters after pStart (never inside a UTF-8 sequence)
        const auto advance = [&pText](std::size_t pStart, std::size_t pCount)
        {
            while (pCount > 0 && pStart < pText.size())
            {
                ++pStart;
                while (pStart < pText.size() && (static_cast<unsigned char>(pText[pStart]) & 0xC0) == 0x80) ++pStart;
                --pCount;
            }
            return pStart;
        };

        std::size_t start = 0;
        while (start < pText.size() && lines.size() < pMaxLines)
        {
            std::size_t end = advance(start, pColumns);
            if (end < pText.size())
            {
                if (lines.size() + 1 == pMaxLines)
                {
                    lines.push_back(pText.substr(start, advance(start, pColumns - 3) - start) + "...");
                    return lines;
                }
                const std::size_t cut = pText.find_last_of(" /\\", end - 1);
                if (cut != std::string::npos && cut + 1 > advance(start, pColumns / 2)) end = cut + 1;
            }
            lines.push_back(pText.substr(start, end - start));
            start = end;
        }
        return lines;
    }
}
