/****************************************************************************
**
** Copyright (C) 2018 FSFranceSimulateur team.
** Contact: https://github.com/ffs2/xffs2play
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

#include "tools/log.h"
#include "gui/mainframe.h"
#include "tools/textwrap.h"
#include "tools/version.h"

namespace xffs2play
{
    ///
    /// Static Pointer for Singleton
    ///
    MainFrame* MainFrame::m_ptMainFrame = nullptr;

    MainFrame* MainFrame::Instance()
    {
        if (m_ptMainFrame == nullptr)
        {
            m_ptMainFrame = new MainFrame();
        }
        return m_ptMainFrame;
    }

    ///
    /// True if the debug window is shown; a window closed with its
    /// close box is destroyed here
    ///
    bool MainFrame::Exists()
    {
        if (m_ptMainFrame == nullptr) return false;
        if (XPLMGetWindowIsVisible(m_ptMainFrame->m_Window)) return true;
        Kill();
        return false;
    }

    ///
    /// Kill Method to delete SingleTon
    ///
    void MainFrame::Kill()
    {
        if (m_ptMainFrame != nullptr)
        {
            delete m_ptMainFrame;
            m_ptMainFrame = nullptr;
        }
    }

    ///
    /// Private Constructor for MainFrame Singleton
    ///
    MainFrame::MainFrame()
    {
        m_Log = CLogger::Instance();
#ifdef XFFS_DEBUG
        m_Log->Log(_("Call MainFrame Constructor"), LEVEL_DEBUG);
#endif
#ifdef XPLM300
        XPLMGetScreenBoundsGlobal(
            &m_GlobalDesktopBounds[0],
            &m_GlobalDesktopBounds[3],
            &m_GlobalDesktopBounds[2],
            &m_GlobalDesktopBounds[1]
        );
        XPLMCreateWindow_t params;
        params.structSize = sizeof(params);
        params.left = m_GlobalDesktopBounds[0] + 50;
        params.bottom = m_GlobalDesktopBounds[1] + 150;
        params.right = params.left + 400;
        params.top = params.bottom + 200;
        params.visible = 1;
        params.drawWindowFunc = &MainFrame::DrawWindowCallback;
        params.handleMouseClickFunc = &MainFrame::HandleMouseClickCallback;
        params.handleRightClickFunc = &MainFrame::HandleMouseClickCallback;
        params.handleMouseWheelFunc = &MainFrame::HandleMouseWheelCallback;
        params.handleKeyFunc = &MainFrame::HandleKeyCallback;
        params.handleCursorFunc = &MainFrame::HandleCursorCallback;
        params.refcon = NULL;
        params.layer = xplm_WindowLayerFloatingWindows;
        params.decorateAsFloatingWindow = 1;
        m_Window = XPLMCreateWindowEx(&params);
#else
        m_Window = XPLMCreateWindow(
            50, 600, 300, 200,
            1,
            &MainFrame::DrawWindowCallback,
            &MainFrame::HandleKeyCallback,
            &MainFrame::HandleMouseClickCallback,
            NULL);
#endif
#ifdef XPLM300
        // Position the window as a "free" floating window, which the user can drag around
        XPLMSetWindowPositioningMode(m_Window, xplm_WindowPositionFree, -1);
        // Limit resizing our window: maintain a minimum width/height of 100 boxels and a max width/height of 300 boxels
        XPLMSetWindowResizingLimits(m_Window, 400, 200, 600, 300);
        XPLMSetWindowTitle(m_Window, VER_PRODNAME_STR);
#endif
        m_PlaneX = XPLMFindDataRef("sim/flightmodel/position/local_x");
        m_PlaneY = XPLMFindDataRef("sim/flightmodel/position/local_y");
        m_PlaneZ = XPLMFindDataRef("sim/flightmodel/position/local_z");
    }

    ///
    /// Private Destructor for MainFrame Singleton
    ///
    MainFrame::~MainFrame()
    {
        XPLMDestroyWindow(m_Window);
        m_Window = nullptr;
#ifdef XFFS_DEBUG
        m_Log->Log(_("Call MainFrame Destructor"), LEVEL_DEBUG);
#endif
    }

    ///
    /// CallBack for drawing window
    ///
    void MainFrame::DrawWindowCallback(
        XPLMWindowID pWindowID,
        void* /*pRefCon*/)
    {
        if (m_ptMainFrame!=nullptr)
        {
            if (pWindowID == m_ptMainFrame->m_Window) m_ptMainFrame->DrawWindow();
        }
    }

    ///
    /// Drawing Window
    ///
    void MainFrame::DrawWindow()
    {
        XPLMSetGraphicsState(
            0 /* no fog */,
            0 /* 0 texture units */,
            0 /* no lighting */,
            0 /* no alpha testing */,
            1 /* do alpha blend */,
            0 /* no depth testing */,
            0 /* no depth writing */
        );

        float color[] = { 1.0, 1.0, 1.0 };/* RGB White */
        double X=XPLMGetDatad(m_PlaneX);
        double Y=XPLMGetDatad(m_PlaneY);
        double Z=XPLMGetDatad(m_PlaneZ);
        XPLMGetWindowGeometry(m_Window, &m_Left, &m_Top, &m_Right, &m_Bottom);

        // We now use an XPLMGraphics routine to draw a translucent dark
        // rectangle that is our window's shape
        XPLMDrawTranslucentDarkBox(m_Left, m_Top, m_Right, m_Bottom);

        // Long texts (CSL paths in the log) continue on the next lines, inside the window
        int charWidth = 0, charHeight = 0;
        XPLMGetFontDimensions(xplmFont_Basic, &charWidth, &charHeight, nullptr);
        if (charWidth <= 0) return;
        const int columns = (m_Right - m_Left - 2 * MARGIN) / charWidth;
        int y = m_Top - FIELD_HEIGHT;
        const auto drawField = [&](const std::string& pText)
        {
            const int room = y - (m_Bottom + MARGIN);
            if (columns <= 0 || room < 0) return;
            for (const std::string& line : WrapText(pText, static_cast<std::size_t>(columns),
                                                    static_cast<std::size_t>(room / LINE_HEIGHT + 1)))
            {
                XPLMDrawString(color, m_Left + MARGIN, y, const_cast<char*>(line.c_str()), nullptr, xplmFont_Basic);
                y -= LINE_HEIGHT;
            }
            y -= FIELD_HEIGHT - LINE_HEIGHT;
        };
        drawField(_("Version=") + VER_PRODNAME_STR + _("-") + VER_FILEVERSION_STR);
        drawField(_("X=") + std::to_string(X));
        drawField(_("Y=") + std::to_string(Y));
        drawField(_("Z=") + std::to_string(Z));
        drawField(_("Mode=") + SimController::Instance()->GetMode());
        drawField(_("Log=") + m_LastMessage);
    }

    ///
    /// Handle KeyBoard
    ///
    void MainFrame::HandleKeyCallback(
        XPLMWindowID,
        char,
        XPLMKeyFlags,
        char,
        void*,
        int)
    {
    }

    ///
    /// Handle Mouse Click
    ///
    int MainFrame::HandleMouseClickCallback(
        XPLMWindowID,
        int,
        int,
        XPLMMouseStatus,
        void*)
    {
        return 1;
    }

    ///
    /// Callback to get last Log Message
    ///
    void MainFrame::OnLogMessage(const std::string& pMessage)
    {
        m_LastMessage = pMessage;
        // Log lines end with a line feed, which is not to be drawn
        while (!m_LastMessage.empty() && m_LastMessage.back() == '\n') m_LastMessage.pop_back();
    }
}
