//******************************************************************************
///
/// @file windows/pvhelp.cpp
///
/// The program's help: the help file, or the same pages on the web.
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

#include "pvhelp.h"

#include <htmlhelp.h>
#include <shellapi.h>
#include <shlwapi.h>

#include "pvfilename.h"
#include "pvhelppages.h"

#pragma comment (lib, "shlwapi")

namespace povwin
{

namespace
{

const DWORD             HeldDown = 1000 ;           // in milliseconds: how soon after the last one a press of F1 is the same one

std::string             HelpFile ;
std::string             HelpWord ;
HelpAsker               Asker ;

// Topics that the index of the help file doesn't have: where they are in it.
const struct
{
  const char    *Word ;
  const char    *Topic ;
}
Topics [] =
{
  { "Contributors to POV-Ray",      "t2_5.html#t2_5_6" },
} ;

bool HaveHelpFile (void)
{
  const DWORD   attributes = GetFileAttributesA (HelpFile.c_str ()) ;

  return (Asker.Site.empty () && attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) ;
}

// Windows takes the address of a page on this computer for the name of a file, and drops what stands behind the name. So the browser is given
// such an address in the way in which Windows gives it those of the web. false: there is no command for that (an app from the store has none).
bool OpenInBrowser (const std::string &Page)
{
  WCHAR                 command [2048] ;
  DWORD                 size = sizeof (command) / sizeof (command [0]) ;
  STARTUPINFOW          startup = { sizeof (startup) } ;
  PROCESS_INFORMATION   process ;

  if (FAILED (AssocQueryStringW (ASSOCF_IS_PROTOCOL, ASSOCSTR_COMMAND, L"https", L"open", command, &size)))
    return (false) ;
  std::wstring          line = BrowserCommand (command, Page) ;
  // (with the usual priority, or it would get the one of this program, which can be low)
  if (!CreateProcessW (NULL, &line [0], NULL, NULL, FALSE, NORMAL_PRIORITY_CLASS, NULL, NULL, &startup, &process))
    return (false) ;
  CloseHandle (process.hThread) ;
  CloseHandle (process.hProcess) ;
  return (true) ;
}

void OpenPage (const std::string &Page)
{
  static std::string    last ;
  static DWORD          when ;
  static bool           opening ;
  const bool            again = Page == last && GetTickCount () - when < HeldDown ;
  bool                  opened = true ;

  // One press of F1 comes twice: as the key, and then as Windows' own request for help. A key that is held down repeats
  // itself until the browser comes to the front. Each would open one more page. With a browser that is not running yet
  // the call can take longer than a second, so the time counts from its end, and what comes meanwhile is dropped, too.
  if (opening)
    return ;
  opening = true ;
  if (!again)
    opened = (Page.compare (0, 5, "file:") == 0 && OpenInBrowser (Page)) ||
             (INT_PTR) ShellExecuteA (NULL, NULL, Page.c_str (), NULL, NULL, SW_SHOWNORMAL) > 32 ;
  opening = false ;
  last = Page ;
  when = GetTickCount () ;
  if (!opened)
    MessageBoxA (GetActiveWindow (), ("This page of the help could not be opened in a browser:\n\n" + Page).c_str (),
                 "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION) ;
}

}
// end of the anonymous namespace

void SetHelpFile (const std::string &Name)
{
  HelpFile = Name ;
}

void SetHelpAsker (const std::string &Version, const std::string &Build, const std::string &Before)
{
  Asker.Version = Version ;
  Asker.Build = Build ;
  Asker.Before = Before ;
}

std::string SetHelpSite (const std::string &Setting)
{
  const std::wstring    wide = WideIniText (Setting) ;
  std::string           text (3 * wide.size (), '\0') ;                 // (no character takes more in UTF-8)

  text.resize (WideCharToMultiByte (CP_UTF8, 0, wide.c_str (), (int) wide.size (), &text [0], (int) text.size (), NULL, NULL)) ;
  Asker.Site = HelpSite (text) ;
  return (Asker.Site) ;
}

void SetHelpWord (const std::string &Word)
{
  HelpWord = Word ;
}

void ShowHelp (const std::string &Word)
{
  HelpWord = Word ;
  ShowHelpOnThatWord () ;
}

void ShowHelpOnThatWord (void)
{
  if (HaveHelpFile ())
    ShowInHelpFile (NULL, HelpWord) ;
  else
    OpenPage (HelpAddress (HelpWord, Asker)) ;
}

void ShowHelpContents (void)
{
  if (HaveHelpFile ())
    HtmlHelpA (NULL, HelpFile.c_str (), HH_DISPLAY_TOC, 0) ;
  else
    OpenPage (HelpAddress ("", Asker)) ;
}

bool ShowInHelpFile (HWND Owner, const std::string &Word)
{
  static std::string    words ;                     // (these two have to stay: HTML Help works on a thread of its own)
  static HH_AKLINK      link ;

  if (!HaveHelpFile ())
    return (false) ;
  for (const auto &topic : Topics)
    if (Word == topic.Word)
      return (HtmlHelpA (Owner, (HelpFile + "::/" + topic.Topic).c_str (), HH_DISPLAY_TOPIC, 0) != NULL) ;
  words = Word ;
  link.cbStruct = sizeof (link) ;
  link.pszKeywords = words.c_str () ;
  link.pszWindow = "POV-Ray Help" ;
  link.fIndexOnFail = TRUE ;                        // the index, at the word that comes nearest
  return (HtmlHelpA (Owner, HelpFile.c_str (), HH_KEYWORD_LOOKUP, (DWORD_PTR) &link) != NULL) ;
}

}
