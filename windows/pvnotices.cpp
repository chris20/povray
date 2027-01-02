//******************************************************************************
///
/// @file windows/pvnotices.cpp
///
/// What a user is told the first time that it matters: see pvnotices.h.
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

#include <string>
#include <vector>

#include "pvcommands.h"
#include "pvnotices.h"
#include "resource.h"

namespace povwin
{

namespace
{

Notice Make (const std::vector<std::string> &Keys, const char *Title, const std::string &Text, const char *Help)
{
  Notice                notice ;

  notice.Keys = Keys ;
  notice.Title = std::string ("POV-Ray - ") + Title ;
  notice.Text = Text ;
  notice.Help = Help ;
  return (notice) ;
}

}
// end of the anonymous namespace

// Each text is read alone or among the others: it says what it is about in its first words, and where that is changed.
std::vector<Notice> NoticesAfter (const RenderEnd &End)
{
  std::vector<Notice>   due ;

  // (two notices: who has read where the files go may still not know why there is none)
  if (End.Finished && !End.File.empty ())
    due.push_back (Make ({ "OutputFileLocation" }, "Output File",
                         "Your output file has been written to the following location:\n\n" + End.File + "\n\n"
                         "Help tells how to control where files are written.", "Output_File_Name")) ;
  else if (End.Finished)
    due.push_back (Make ({ "OutputFileOff" }, "No Output File",
                         "The picture was not written to a file, since file output is turned off. To have it written, choose a type of file in " +
                         CommandPath (CM_COMMANDLINE) + ".", "Output_To_File")) ;

  if (End.BehindText)
    due.push_back (Make ({ "PictureBehindText" }, "Picture Behind the Text",
                         "The picture of a render is shown behind the text, while it is rendered and afterwards. To make it weaker or stronger, to put "
                         "it elsewhere, or to switch it off, use " + CommandPath (CM_UNDERLAYSETTINGS) + ".", "Render Window Menu")) ;

  if (End.Moved)
    due.push_back (Make ({ "RenderwinPlacement" }, "Render Window",
                         "The render window now opens beside the main window, on the side with more room, at the first render after POV-Ray starts. To "
                         "choose the side, or to have it open where you last left it, use " + CommandPath (CM_PREFSRENDERWINDOW) + ".",
                         "Render Window Menu")) ;

  if (End.Hdr)
    due.push_back (Make ({ "HdrDisplay" }, "HDR Display",
                         "This monitor is in HDR mode, so the render window shows pictures in high dynamic range: up to white they look as before, and "
                         "highlights brighter than white are shown brighter. To switch this off, or to limit how bright highlights are shown, use " +
                         CommandPath (CM_HDRDISPLAY) + ".", "Render Window Menu")) ;

  // one notice for the three sounds, whichever was the first to be heard; it has the keys of the three that there have been
  if (End.Sound)
    due.push_back (Make ({ "RenderCompleteSound", "RenderErrorSound", "ParserErrorSound" }, "Sounds",
                         "The sound that is played when a render ends can be chosen, or switched off, with " + CommandPath (CM_RENDERSOUNDS) + ". "
                         "POV-Ray can do other things then, such as display a message or exit: see " + CommandPath (CM_MENURENDEREND) + ".", "sounds")) ;
  return (due) ;
}

NoticeWindow InOneWindow (const std::vector<Notice> &Notices, bool (*TickedAway) (const char *Key))
{
  NoticeWindow          window ;

  for (const Notice &notice : Notices)
  {
    bool off = false ;
    for (const std::string &key : notice.Keys)
      off = off || TickedAway (key.c_str ()) ;
    if (off)
      continue ;
    window.Title = window.Keys.empty () ? notice.Title : "POV-Ray - About This Render" ;
    window.Text += (window.Text.empty () ? "" : "\n\n") + notice.Text ;
    if ((";" + window.Help + ";").find (";" + notice.Help + ";") == std::string::npos)
      window.Help += (window.Help.empty () ? "" : ";") + notice.Help ;
    window.Keys.push_back (notice.Keys [0]) ;
  }
  return (window) ;
}

std::string NoSceneInTab (bool Samples)
{
  return ("There is no scene in this tab. Choose the tab of a scene, or open one first" +
          (Samples ? ": " + CommandPath (CM_SAMPLESCENE) + " has many that came with POV-Ray." : std::string ("."))) ;
}

std::string NoFileInTab (void)
{
  return ("The text in this tab has no file yet, and only a file can be rendered. Save it first.") ;
}

std::string NoSceneInFile (const std::string &IniFile)
{
  return (IniFile.substr (IniFile.find_last_of ("\\/") + 1) + " doesn't name a scene, so there is nothing to render. An INI file names its scene in "
          "a line such as Input_File_Name=scene.pov. To render a scene that is open in the editor, choose its tab first.") ;
}

std::string AlternateFileText (const std::string &File, const std::string &Other, const std::string &Always, const std::string &Once,
                               const std::string &Never, const std::string &Neither)
{
  const std::string     name = File.substr (File.find_last_of ("\\/") + 1) ;
  const std::string     other = Other.substr (Other.find_last_of ("\\/") + 1) ;

  return ("You have requested to render '" + File + "'.\n\n"
          "This is an include file that has been used by another render during this session. The most recent use of " + name + " was when rendering the "
          "below file:\n\n"
          "\t" + Other + "\n\n"
          "If you prefer, POV-Ray will render " + other + " instead of " + name + ".\n\n"
          "If you select \"" + Always + "\", POV will render " + other + " and remember your choice for this session. "
          "If you select \"" + Once + "\", you will be asked next time you render " + name + ". "
          "If you select \"" + Never + "\", POV will render " + name + " and won't bug you about it for the remainder of this session. "
          "With \"" + Neither + "\" neither of them is rendered.") ;
}

// how large these words are in a control as it draws them; broken into lines at a width, or not (0)
static SIZE Measured (HWND Text, const char *Words, int Width)
{
  const HDC             dc = GetDC (Text) ;
  const HGDIOBJ         old = SelectObject (dc, (HFONT) SendMessage (Text, WM_GETFONT, 0, 0)) ;
  RECT                  r = { 0, 0, Width, 0 } ;

  DrawText (dc, *Words == '\0' ? " " : Words, -1, &r, DT_CALCRECT | DT_EXPANDTABS | DT_NOPREFIX | (Width > 0 ? DT_WORDBREAK | DT_EDITCONTROL : 0)) ;
  SelectObject (dc, old) ;
  ReleaseDC (Text, dc) ;
  const SIZE            size = { r.right, r.bottom } ;
  return (size) ;
}

void WidenForLines (HWND Window, int Control, const std::string &Lines, int Most)
{
  const HWND            text = GetDlgItem (Window, Control) ;
  RECT                  window ;
  RECT                  now ;
  RECT                  r ;

  GetWindowRect (Window, &window) ;
  GetWindowRect (text, &now) ;
  MapWindowPoints (NULL, Window, (POINT *) &now, 2) ;

  // (a little more than they measure: a line that only just fits may be broken all the same)
  const int             wide = Measured (text, Lines.c_str (), 0).cx + 10 - (now.right - now.left) ;
  const int             room = Most - (window.right - window.left) ;
  const int             more = wide < room ? wide : room ;
  if (more <= 0)
    return ;
  for (HWND child = GetWindow (Window, GW_CHILD) ; child != NULL ; child = GetWindow (child, GW_HWNDNEXT))
  {
    GetWindowRect (child, &r) ;
    MapWindowPoints (NULL, Window, (POINT *) &r, 2) ;
    if (child == text)
      SetWindowPos (child, NULL, 0, 0, r.right - r.left + more, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
    else if (r.top >= now.bottom)
      SetWindowPos (child, NULL, r.left + more / 2, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
  }
  SetWindowPos (Window, NULL, 0, 0, window.right - window.left + more, window.bottom - window.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

void FitToText (HWND Window, int Control)
{
  const HWND            text = GetDlgItem (Window, Control) ;
  std::vector<char>     words ((size_t) GetWindowTextLength (text) + 1) ;
  RECT                  now ;
  RECT                  r ;

  GetWindowText (text, &words [0], (int) words.size ()) ;
  GetWindowRect (text, &now) ;
  MapWindowPoints (NULL, Window, (POINT *) &now, 2) ;

  const int             more = Measured (text, &words [0], now.right - now.left).cy - (now.bottom - now.top) ;
  if (more == 0)
    return ;
  for (HWND child = GetWindow (Window, GW_CHILD) ; child != NULL ; child = GetWindow (child, GW_HWNDNEXT))
  {
    GetWindowRect (child, &r) ;
    MapWindowPoints (NULL, Window, (POINT *) &r, 2) ;
    if (child == text)
      SetWindowPos (child, NULL, 0, 0, r.right - r.left, r.bottom - r.top + more, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
    else if (r.top >= now.bottom)
      SetWindowPos (child, NULL, r.left, r.top + more, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
  }
  GetWindowRect (Window, &r) ;
  SetWindowPos (Window, NULL, 0, 0, r.right - r.left, r.bottom - r.top + more, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

}
