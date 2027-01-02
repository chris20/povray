//******************************************************************************
///
/// @file windows/pvnotices.h
///
/// What a user is told the first time that it matters, each with "Don't tell me
/// again": which of these notices are due after a render, and one window for all
/// of them.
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

#ifndef POVRAY_WINDOWS_PVNOTICES_H
#define POVRAY_WINDOWS_PVNOTICES_H

#include <windows.h>

#include <string>
#include <vector>

// A user's first render has something to tell about its file, about the picture behind the text and about the sound. Each of these is a
// notice with a key of its own in [DontShowAgain], so that one that comes later is not missed; but those that are due at the same time
// come in one window, and nobody has to close one after the other.

namespace povwin
{

struct Notice
{
  std::vector<std::string> Keys ;       // the first is stored when the notice is ticked away; it is not due if any of them is stored
  std::string   Title ;                 // of the window, if the notice comes alone
  std::string   Text ;
  std::string   Help ;                  // the word by which the help finds the page about it
} ;

// what there may be to say about, at the end of a render
struct RenderEnd
{
  bool          Finished ;              // it was rendered to its end
  std::string   File ;                  // of a finished one: where its picture is; empty if it was not written to a file
  bool          BehindText ;            // the picture is seen behind the text
  bool          Moved ;                 // the render window no longer opens where the user had left it
  bool          Hdr ;                   // the render window has shown a picture in HDR
  bool          Sound ;                 // a sound was played
} ;

// all that such an end may have to say, in the order in which it is read
std::vector<Notice> NoticesAfter (const RenderEnd &End) ;

struct NoticeWindow
{
  std::vector<std::string> Keys ;       // to be stored when it is ticked away; none: there is nothing to say, and no window
  std::string   Title ;
  std::string   Text ;
  std::string   Help ;                  // the words of all of them, with a semicolon between, as HTML Help takes them
} ;

// one window for those notices that the user has not ticked away
NoticeWindow InOneWindow (const std::vector<Notice> &Notices, bool (*TickedAway) (const char *Key)) ;

// Why there is nothing to render, and what the user can do. The tab in front has a text of the program itself, such as the list of changes,
// or nothing; it has a text that was never saved; or an INI file was to be rendered, and it names no scene. Samples: there are some.
std::string NoSceneInTab (bool Samples) ;
std::string NoFileInTab (void) ;
std::string NoSceneInFile (const std::string &IniFile) ;

// The question before an include file is rendered that a scene has used: File is the include file, Other that scene. The last four are the names of
// the buttons: Other each time and for the rest of the session, Other now, File itself each time, and nothing at all.
std::string AlternateFileText (const std::string &File, const std::string &Other, const std::string &Always, const std::string &Once,
                               const std::string &Never, const std::string &Neither) ;

// Makes a window as high as the text in one of its controls needs, at the width that the control has; what stands below the text moves
// along. The control is a static with SS_EDITCONTROL (a long name without spaces is broken, not cut off) and SS_NOPREFIX.
void FitToText (HWND Window, int Control) ;
// Before that: makes the window and the control wider where one of these Lines of the text would be broken, but the window not wider than Most.
// What stands below the text stays in the middle.
void WidenForLines (HWND Window, int Control, const std::string &Lines, int Most) ;

}

#endif // POVRAY_WINDOWS_PVNOTICES_H
