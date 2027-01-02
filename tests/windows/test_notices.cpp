//******************************************************************************
///
/// @file tests/windows/test_notices.cpp
///
/// What a user is told the first time (windows/pvnotices.h): which notices are
/// due after a render, that they come in one window, and that the window is as
/// high as its text, and as wide as a path in it. Also the texts of other boxes.
/// The windows here are never shown.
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

#include <windows.h>

#include <set>
#include <string>
#include <vector>

#include "pvcommands.h"
#include "pvnotices.h"
#include "resource.h"

#include "check.h"

using namespace povwin ;

namespace
{

std::set<std::string>   SwitchedOff ;           // the notices that the user of these tests has ticked away

bool Off (const char *Key)
{
  return (SwitchedOff.count (Key) != 0) ;
}

// the end of a user's first render: to its end, with a file, seen behind the text, with a sound
RenderEnd FirstRender (void)
{
  RenderEnd             end = {} ;

  end.Finished = true ;
  end.File = "C:\\Scenes\\lamps.png" ;
  end.BehindText = true ;
  end.Sound = true ;
  return (end) ;
}

// the window that comes after such a render
NoticeWindow After (const RenderEnd &End)
{
  return (InOneWindow (NoticesAfter (End), Off)) ;
}

// the first keys of the notices in a window: "a b c"
std::string Said (const NoticeWindow &Window)
{
  std::string           said ;

  for (const std::string &key : Window.Keys)
    said += (said.empty () ? "" : " ") + key ;
  return (said) ;
}

bool Has (const std::string &Text, const std::string &Part)
{
  return (Text.find (Part) != std::string::npos) ;
}

}
// end of the anonymous namespace

TEST_GROUP (NoticesOfTheFirstRender)
{
  SwitchedOff.clear () ;
  const NoticeWindow    w = After (FirstRender ()) ;

  // one window for all of them, and first of all where the picture is
  CHECK_EQ (Said (w), std::string ("OutputFileLocation PictureBehindText RenderCompleteSound")) ;
  CHECK_EQ (w.Title, std::string ("POV-Ray - About This Render")) ;
  CHECK (Has (w.Text, "C:\\Scenes\\lamps.png")) ;
  // each says where it is changed
  CHECK (Has (w.Text, CommandPath (CM_UNDERLAYSETTINGS))) ;
  CHECK (Has (w.Text, CommandPath (CM_RENDERSOUNDS))) ;
  CHECK (Has (w.Text, CommandPath (CM_MENURENDEREND))) ;
  CHECK (w.Text.find ("lamps.png") < w.Text.find ("behind the text")) ;
  CHECK (w.Text.find ("behind the text") < w.Text.find ("sound")) ;
  // the help is asked for the pages of all of them
  CHECK_EQ (w.Help, std::string ("Output_File_Name;Render Window Menu;sounds")) ;
}

TEST_GROUP (NoticesStandApart)
{
  SwitchedOff.clear () ;
  const std::vector<Notice> notices = NoticesAfter (FirstRender ()) ;
  const NoticeWindow    w = InOneWindow (notices, Off) ;
  std::string           all ;

  CHECK_EQ (notices.size (), (size_t) 3) ;
  for (const Notice &n : notices)
  {
    CHECK_CONTEXT ("%s", n.Keys [0].c_str ()) ;
    CHECK (!n.Text.empty () && n.Text [0] != '\n' && n.Text [n.Text.size () - 1] == '.') ;
    CHECK (!Has (n.Text, "\n\n\n")) ;
    CHECK_EQ (n.Title.compare (0, 10, "POV-Ray - "), 0) ;
    all += (all.empty () ? "" : "\n\n") + n.Text ;
  }
  CHECK_EQ (w.Text, all) ;
}

TEST_GROUP (NoticesTickedAway)
{
  // what the user no longer wants to be told is left out, and what is left comes with its own title
  SwitchedOff = { "PictureBehindText", "OutputFileLocation" } ;
  NoticeWindow          w = After (FirstRender ()) ;

  CHECK_EQ (Said (w), std::string ("RenderCompleteSound")) ;
  CHECK (w.Title != "POV-Ray - About This Render") ;
  CHECK_EQ (w.Title.compare (0, 10, "POV-Ray - "), 0) ;
  CHECK_EQ (w.Help, std::string ("sounds")) ;
  CHECK (!Has (w.Text, "lamps.png")) ;

  // the sounds are one matter: who has ticked away the message about one of them knows where they are chosen
  const char *const     sounds [] = { "RenderCompleteSound", "RenderErrorSound", "ParserErrorSound" } ;
  for (const char *sound : sounds)
  {
    CHECK_CONTEXT ("%s", sound) ;
    SwitchedOff = { "PictureBehindText", "OutputFileLocation", sound } ;
    w = After (FirstRender ()) ;
    CHECK_EQ (Said (w), std::string ("")) ;
    CHECK (w.Text.empty ()) ;
  }

  // everything that the window has named is stored, and then it does not come again
  SwitchedOff.clear () ;
  w = After (FirstRender ()) ;
  SwitchedOff.insert (w.Keys.begin (), w.Keys.end ()) ;
  CHECK_EQ (SwitchedOff.size (), (size_t) 3) ;
  CHECK (After (FirstRender ()).Keys.empty ()) ;
}

TEST_GROUP (NoticesWithoutAFile)
{
  RenderEnd             end = FirstRender () ;

  SwitchedOff.clear () ;
  end.File.clear () ;
  NoticeWindow          w = After (end) ;
  CHECK_EQ (Said (w), std::string ("OutputFileOff PictureBehindText RenderCompleteSound")) ;
  CHECK (Has (w.Text, CommandPath (CM_COMMANDLINE))) ;
  CHECK (Has (w.Help, "Output_To_File")) ;

  // that one is a notice of its own: it still comes when all the others have been ticked away
  SwitchedOff = { "OutputFileLocation", "PictureBehindText", "RenderCompleteSound" } ;
  w = After (end) ;
  CHECK_EQ (Said (w), std::string ("OutputFileOff")) ;
}

TEST_GROUP (NoticesOfAStoppedRender)
{
  RenderEnd             end = FirstRender () ;

  SwitchedOff.clear () ;
  // nothing about a file, for the picture is not finished
  end.Finished = false ;
  CHECK_EQ (Said (After (end)), std::string ("PictureBehindText RenderCompleteSound")) ;
  end.File.clear () ;
  CHECK_EQ (Said (After (end)), std::string ("PictureBehindText RenderCompleteSound")) ;
}

TEST_GROUP (NoticesNothingDue)
{
  RenderEnd             end = {} ;

  SwitchedOff.clear () ;
  CHECK (NoticesAfter (end).empty ()) ;
  const NoticeWindow    w = After (end) ;
  CHECK (w.Keys.empty () && w.Text.empty () && w.Title.empty () && w.Help.empty ()) ;
}

TEST_GROUP (NoticesOfTheRenderWindow)
{
  RenderEnd             end = FirstRender () ;

  SwitchedOff.clear () ;
  end.Moved = end.Hdr = true ;
  const NoticeWindow    w = After (end) ;
  CHECK_EQ (Said (w), std::string ("OutputFileLocation PictureBehindText RenderwinPlacement HdrDisplay RenderCompleteSound")) ;
  CHECK (Has (w.Text, CommandPath (CM_PREFSRENDERWINDOW))) ;
  CHECK (Has (w.Text, CommandPath (CM_HDRDISPLAY))) ;
  // three of them have the same page in the help: it is asked for once
  CHECK_EQ (w.Help, std::string ("Output_File_Name;Render Window Menu;sounds")) ;
}

// There is nothing to render: what the user can do about it.

TEST_GROUP (NoticesNoSceneInTheTab)
{
  const std::string     text = NoSceneInTab (true) ;

  CHECK (Has (text, "tab")) ;
  CHECK (Has (text, CommandPath (CM_SAMPLESCENE))) ;                // somebody new has no scene of their own yet
  CHECK (!Has (CommandPath (CM_SAMPLESCENE), "...")) ;
  CHECK (Has (NoSceneInTab (false), "tab")) ;
  CHECK (!Has (NoSceneInTab (false), CommandPath (CM_SAMPLESCENE))) ;
  CHECK (Has (NoFileInTab (), "Save it")) ;
  // they are shown on the status line and in the message pane too
  for (const std::string &s : { text, NoSceneInTab (false), NoFileInTab (), NoSceneInFile ("C:\\povray.ini") })
    CHECK (!Has (s, "\n")) ;
}

TEST_GROUP (NoticesNoSceneInTheFile)
{
  static const struct { const char *File, *Name ; } cases [] =
  {
    { "C:\\Users\\Me\\.povray\\3.8\\povray.ini", "povray.ini" },
    { "C:/Scenes/100% %s.ini",                       "100% %s.ini" },
    { "sizes.ini",                                   "sizes.ini" },
  } ;

  for (const auto &c : cases)
  {
    const std::string   text = NoSceneInFile (c.File) ;

    CHECK_CONTEXT ("%s", text.c_str ()) ;
    CHECK_EQ (text.find (std::string (c.Name) + " "), (size_t) 0) ;  // its name first, as its tab has it
    CHECK (Has (text, "Input_File_Name")) ;                         // what such a file needs
    CHECK (Has (text, "tab")) ;                                     // or did they want to render what another tab has?
  }
}

// An include file is to be rendered: the scene that used it last may be meant.

TEST_GROUP (NoticesAlternateFile)
{
  const std::string     file = "C:\\Scenes\\R&D 100%s\\shapes.inc" ;
  const std::string     other = "\\\\server\\My Scenes\\{x} room.pov" ;
  const std::string     text = AlternateFileText (file, other, "Yes, For Now", "Yes, Once", "No, Never", "Nothing") ;

  CHECK_CONTEXT ("%s", text.c_str ()) ;
  // both files with their folders, the other one on a line of its own; from there on they go by their names
  CHECK_EQ (text.find ("You have requested to render '" + file + "'.\n"), (size_t) 0) ;
  CHECK (Has (text, "\n\t" + other + "\n")) ;
  CHECK (Has (text, "POV-Ray will render {x} room.pov instead of shapes.inc.")) ;
  // each answer is explained by the name that its button has
  for (const char *button : { "\"Yes, For Now\"", "\"Yes, Once\"", "\"No, Never\"", "\"Nothing\"" })
    CHECK (Has (text, button)) ;
}

TEST_GROUP (NoticesKeepTheName)
{
  RenderEnd             end = FirstRender () ;

  SwitchedOff.clear () ;
  end.File = "\\\\server\\R&D\\100% done; {x}\\b\xe4r %s.png" ;
  CHECK (Has (After (end).Text, end.File)) ;
  // a semicolon in it does not get into the words for the help
  CHECK_EQ (After (end).Help, std::string ("Output_File_Name;Render Window Menu;sounds")) ;
}

namespace
{

// A window as such a message has it: a heading, the text, a check box and a button below it. Never shown.
class TextWindow
{
  public:
    TextWindow () :
      m_Font (CreateFont (-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, "Arial")),
      m_Window (CreateWindowEx (0, "Static", "", WS_POPUP | WS_CAPTION, 40, 50, 420, 160, NULL, NULL, GetModuleHandle (NULL), NULL))
    {
      Heading = Make ("Static", 0, 10, 4, 300, 10, 1) ;
      Text = Make ("Static", SS_NOPREFIX | SS_EDITCONTROL, 10, 20, 390, 16, TextId) ;
      Tick = Make ("Button", BS_AUTOCHECKBOX, 10, 50, 200, 16, 3) ;
      Button = Make ("Button", 0, 100, 80, 90, 24, 4) ;
    }
    ~TextWindow () { DestroyWindow (m_Window) ; DeleteObject (m_Font) ; }

    // sets the text and has the window fitted to it
    void Say (const std::string &What)
    {
      SetWindowText (Text, What.c_str ()) ;
      FitToText (m_Window, TextId) ;
    }

    // makes the window wide enough for these lines, if it gets no wider than Most
    void Widen (const std::string &Lines, int Most)
    {
      WidenForLines (m_Window, TextId, Lines, Most) ;
    }

    int Wide (void) const
    {
      RECT              r ;

      GetWindowRect (m_Window, &r) ;
      return (r.right - r.left) ;
    }

    RECT Place (HWND Child) const
    {
      RECT              r ;

      GetWindowRect (Child, &r) ;
      MapWindowPoints (NULL, m_Window, (POINT *) &r, 2) ;
      return (r) ;
    }

    SIZE Size (void) const
    {
      RECT              r ;

      GetClientRect (m_Window, &r) ;
      const SIZE        size = { r.right, r.bottom } ;
      return (size) ;
    }

    // how high a line of the text is
    int Line (void) const
    {
      const HDC         dc = GetDC (Text) ;
      const HGDIOBJ     old = SelectObject (dc, m_Font) ;
      TEXTMETRIC        tm ;

      GetTextMetrics (dc, &tm) ;
      SelectObject (dc, old) ;
      ReleaseDC (Text, dc) ;
      return (tm.tmHeight) ;
    }

    static const int    TextId = 2 ;

    HWND                Heading ;
    HWND                Text ;
    HWND                Tick ;
    HWND                Button ;

  private:
    HFONT               m_Font ;
    HWND                m_Window ;

    HWND Make (const char *Class, DWORD Style, int X, int Y, int Width, int Height, int Id)
    {
      const HWND        child = CreateWindowEx (0, Class, "", WS_CHILD | WS_VISIBLE | Style, X, Y, Width, Height, m_Window, (HMENU) (INT_PTR) Id,
                                                GetModuleHandle (NULL), NULL) ;

      SendMessage (child, WM_SETFONT, (WPARAM) m_Font, FALSE) ;
      return (child) ;
    }

    TextWindow (const TextWindow&) ;
    void operator= (const TextWindow&) ;
} ;

int High (const RECT &r)
{
  return (r.bottom - r.top) ;
}

}
// end of the anonymous namespace

TEST_GROUP (NoticesWindowAsHighAsItsText)
{
  TextWindow            w ;
  const int             line = w.Line () ;

  w.Say ("One line.") ;
  const SIZE            size = w.Size () ;
  const RECT            heading = w.Place (w.Heading) ;
  const RECT            text = w.Place (w.Text) ;
  const RECT            tick = w.Place (w.Tick) ;
  const RECT            button = w.Place (w.Button) ;
  CHECK_EQ (High (text), line) ;

  // four lines more: what stands below the text goes down by as much, and the window ends as much lower
  w.Say ("One line.\n\nAnd another one.\n\nAnd one more.") ;
  CHECK_EQ (High (w.Place (w.Text)), 5 * line) ;
  CHECK_EQ (w.Place (w.Text).top, text.top) ;
  CHECK_EQ (w.Place (w.Text).right, text.right) ;
  CHECK_EQ (w.Place (w.Heading).top, heading.top) ;
  CHECK_EQ (w.Place (w.Tick).top, tick.top + 4 * line) ;
  CHECK_EQ (w.Place (w.Button).top, button.top + 4 * line) ;
  CHECK_EQ (w.Place (w.Button).left, button.left) ;
  CHECK_EQ (High (w.Place (w.Button)), High (button)) ;
  CHECK_EQ (w.Size ().cy, size.cy + 4 * line) ;
  CHECK_EQ (w.Size ().cx, size.cx) ;

  // and back
  w.Say ("Only this.") ;
  CHECK_EQ (High (w.Place (w.Text)), line) ;
  CHECK_EQ (w.Place (w.Button).top, button.top) ;
  CHECK_EQ (w.Size ().cy, size.cy) ;

  // no text at all keeps the room for a line
  w.Say ("") ;
  CHECK_EQ (High (w.Place (w.Text)), line) ;
}

TEST_GROUP (NoticesWindowAsWideAsAPath)
{
  const std::string     path = "C:\\" + std::string (20, 'w') + "\\" + std::string (20, 'm') + "\\room.pov" ;
  const std::string     lines = "You have requested to render this:\n\t" + path ;
  TextWindow            w ;
  const int             line = w.Line () ;
  const int             wide = w.Wide () ;
  const RECT            text = w.Place (w.Text) ;
  const RECT            button = w.Place (w.Button) ;
  const RECT            heading = w.Place (w.Heading) ;

  // what fits already changes nothing
  w.Widen ("A short line.\nAnd another one.", 5000) ;
  CHECK_EQ (w.Wide (), wide) ;
  CHECK_EQ (w.Place (w.Text).right, text.right) ;

  w.Say (lines) ;
  CHECK (High (w.Place (w.Text)) > 2 * line) ;
  w.Widen (lines, 5000) ;
  const int             more = w.Wide () - wide ;
  CHECK (more > 0) ;
  w.Say (lines) ;
  CHECK_EQ (High (w.Place (w.Text)), 2 * line) ;
  CHECK_EQ (w.Place (w.Text).left, text.left) ;
  CHECK_EQ (w.Place (w.Text).right, text.right + more) ;
  // what stands below the text stays in the middle, what stands above it where it is
  CHECK_EQ (w.Place (w.Button).left, button.left + more / 2) ;
  CHECK_EQ (w.Place (w.Heading).left, heading.left) ;

  // no wider than the screen: then the path is broken
  w.Widen ("\t" + path + path + path + path, wide + more + 40) ;
  CHECK_EQ (w.Wide (), wide + more + 40) ;
  w.Widen ("\t" + path + path + path + path, wide) ;
  CHECK_EQ (w.Wide (), wide + more + 40) ;
}

TEST_GROUP (NoticesLongNamesAreBroken)
{
  TextWindow            w ;
  const int             line = w.Line () ;

  // words are broken at spaces
  w.Say ("The picture of a render is shown behind the text, while it is rendered and afterwards. To make it weaker or stronger, use the menu.") ;
  CHECK (High (w.Place (w.Text)) >= 2 * line && High (w.Place (w.Text)) <= 4 * line) ;

  // a name without any is broken where the line is full: none of it is cut off
  w.Say ("C:\\" + std::string (250, 'w') + ".png") ;
  CHECK (High (w.Place (w.Text)) >= 5 * line) ;

  // an ampersand counts as it is: with 60 of them the line is longer than with none
  w.Say (std::string (60, '&') + std::string (20, 'i')) ;
  CHECK (High (w.Place (w.Text)) >= 2 * line) ;
}
