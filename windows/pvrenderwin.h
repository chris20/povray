//******************************************************************************
///
/// @file windows/pvrenderwin.h
///
/// The two windows that show a picture, the render window and that of a picture
/// file: which is in front, which of them is on the screen, and why not. Without
/// a window, so that it can be tested: the windows themselves are in
/// pvdisplay.cpp.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.
///
/// POV-Ray is free software: you can redistribute it and/or modify
/// it under the terms of the GNU Affero General Public License as
/// published by the Free Software Foundation, either version 3 of the
/// License, or (at your option) any later version.
///
/// POV-Ray is distributed in the hope that it will be useful,
/// but WITHOUT ANY WARRANTY; without even the implied warranty of
/// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
/// GNU Affero General Public License for more details.
///
/// You should have received a copy of the GNU Affero General Public License
/// along with this program.  If not, see <http://www.gnu.org/licenses/>.
///
/// ----------------------------------------------------------------------------
///
/// POV-Ray is based on the popular DKB raytracer version 2.12.
/// DKBTrace was originally written by David K. Buck.
/// DKBTrace Ver 2.0-2.12 were written by David K. Buck & Aaron A. Collins.
///
/// @endparblock
///
//******************************************************************************

#ifndef PVRENDERWIN_H_INCLUDED
#define PVRENDERWIN_H_INCLUDED

#include <memory>

namespace povwin
{

// The render window shows the last render. A picture file that the user opens (Render > Open Picture) has a window of its own,
// which is in front of the render window as long as it is open; the render window is only hidden meanwhile, and keeps its
// picture.
//
// There are several reasons why the render window is not on the screen, and they come and go independently: the user has closed
// it, its picture is behind the text of the editor instead, the main window has taken it along into the taskbar, a picture file
// is open. Each is kept by itself, so that the end of one does not bring back a window that another one keeps away.
//
// The program says what happens, and then shows and hides its windows as this says (ApplyWindows () in pvdisplay.cpp). Only the
// UI thread uses it.
template <class Display> class RenderWindows
{
  public:
    RenderWindows (void) : m_Asked (false), m_Closed (false), m_Kept (false), m_Away (false), m_PassKeyboard (false) {}

    // ---- the render window

    // A render starts, with no picture file open any more. A render window that is on the screen stays there; any other waits
    // until the render asks for it. HadKeyboard: the window that was in front had the keyboard (TakesKeyboard ()).
    void RenderStarts (bool HadKeyboard)
    {
      m_PassKeyboard = HadKeyboard ;
      if (m_Closed || m_Kept)
        m_Asked = false ;
      m_Closed = m_Kept = false ;
    }

    // The render asks for its window: when the scene has been parsed, in an animation for every frame. BehindText: its picture
    // is to be seen behind the text instead ([RenderWindow] UnderlayHideRenderWindow), so that a window that is not on the
    // screen yet does not come. What the user has closed since the render started stays closed.
    void RenderAsks (bool BehindText)
    {
      if (m_Closed || RenderShown ())
        return ;
      m_Asked = true ;
      m_Kept = BehindText ;
    }

    // Whether a window that comes because its render has asked for it takes the keyboard, for this one time. Setting says so
    // ([RenderWindow] TakesKeyboard); or it stands in for a window that had the keyboard when the render started: whoever starts
    // a render there goes on working there. But not once the user has pressed a key or a mouse button since.
    bool TakesKeyboard (bool Setting)
    {
      const bool takes = Setting || m_PassKeyboard ;
      m_PassKeyboard = false ;
      return (takes) ;
    }

    // the user has pressed a key or a mouse button somewhere in the program
    void UserInput (void) { m_PassKeyboard = false ; }

    // the window has been destroyed: the next one waits until its render asks for it
    void RenderWindowGone (void) { m_Asked = m_Kept = false ; }

    // the user closes it, or Auto Close does
    void Close (void)
    {
      m_Closed = true ;
      m_Kept = false ;
    }

    // [RenderWindow] UnderlayHideRenderWindow is chosen, or taken back, while the picture is behind the text
    void Keep (bool Hidden)
    {
      m_Asked = true ;
      m_Kept = Hidden ;
    }

    // ---- a picture file

    // It is open from now on. The one that was open before it is given back, for its window to go.
    std::shared_ptr<Display> OpenPicture (const std::shared_ptr<Display>& Picture)
    {
      std::shared_ptr<Display> before = Picture ;
      before.swap (m_Picture) ;
      return (before) ;
    }

    // the one that was open, or none
    std::shared_ptr<Display> ClosePicture (void) { return (OpenPicture (nullptr)) ; }

    // ---- both

    // the user has the window in front shown, wherever the main window is
    void Show (void)
    {
      m_Away = false ;
      if (m_Picture != nullptr)
        return ;
      m_Asked = true ;
      m_Closed = m_Kept = false ;
    }

    // the main window is minimized or in the tray, and has taken its windows with it; or it is back
    void MainWindowAway (bool Away) { m_Away = Away ; }

    // ---- the answers

    bool Away (void) const { return (m_Away) ; }
    // the picture file that is open, or NULL
    Display *Picture (void) const { return (m_Picture.get ()) ; }
    // whose window is in front, or NULL; Render is the display of the last render
    Display *Front (const std::shared_ptr<Display>& Render) const { return (m_Picture != nullptr ? m_Picture.get () : Render.get ()) ; }

    bool PictureOnScreen (void) const { return (m_Picture != nullptr && !m_Away) ; }
    bool RenderOnScreen (void) const { return (RenderShown () && m_Picture == nullptr && !m_Away) ; }
    // the render window is on the screen but for a picture file in front of it and a main window that has taken it along
    bool RenderShown (void) const { return (m_Asked && !m_Closed && !m_Kept) ; }
    // it is kept hidden because its picture is behind the text
    bool RenderKept (void) const { return (m_Kept) ; }

  private:
    bool                      m_Asked ;             // for the render window: by its render, or by the user
    bool                      m_Closed ;
    bool                      m_Kept ;
    bool                      m_Away ;
    bool                      m_PassKeyboard ;      // to the window that the render asks for
    std::shared_ptr<Display>  m_Picture ;
} ;

}

#endif
