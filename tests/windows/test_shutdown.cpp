//******************************************************************************
///
/// @file tests/windows/test_shutdown.cpp
///
/// Tests of the reason that Windows shows while the program keeps it from
/// shutting down (windows/pvshutdown).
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

#include "pvfilename.h"
#include "pvshutdown.h"

#include "check.h"

using namespace povwin ;

namespace
{

// the reason that Windows has for a window; "(none)" without one
std::wstring ReasonOf (HWND Window)
{
  wchar_t       text [MAX_STR_BLOCKREASON + 1] = L"" ;
  DWORD         length = MAX_STR_BLOCKREASON + 1 ;

  if (!ShutdownBlockReasonQuery (Window, text, &length))
    return (L"(none)") ;
  return (text) ;
}

} // namespace

TEST_GROUP (ShutdownWhyNotYet)
{
  typedef std::vector<std::string> Names ;
  static const struct
  {
    bool        Rendering ;
    bool        Saving ;
    Names       Unsaved ;
    const char  *Reason ;
  } cases [] =
  {
    { false, false, Names (),                      "" },
    { true,  false, Names (),                      "A render is running." },
    { true,  true,  Names (1, "scene.pov"),        "A render is running." },                                   // it is asked about first
    { false, true,  Names (),                      "A window for saving a file is open." },
    { false, true,  Names (1, "scene.pov"),        "A window for saving a file is open." },
    { false, false, Names (1, "scene.pov"),        "'scene.pov' has changes that are not saved." },
    { false, false, Names (1, "Untitled"),         "'Untitled' has changes that are not saved." },
    { false, false, Names (2, "scene.pov"),        "2 files have changes that are not saved." },
    { false, false, Names (11, "scene.pov"),       "11 files have changes that are not saved." },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
    CHECK_EQ (WhyNotYet (cases [i].Rendering, cases [i].Saving, cases [i].Unsaved), std::string (cases [i].Reason)) ;

  // a long name leaves the end of the sentence visible: Windows cuts the text off
  const std::string text = WhyNotYet (false, false, Names (1, std::string (240, 'n') + ".pov")) ;
  CHECK_EQ (text, "'" + std::string (57, 'n') + "...' has changes that are not saved.") ;
  CHECK (text.size () < MAX_STR_BLOCKREASON) ;
}

TEST_GROUP (ShutdownReasonOfTheWindow)
{
  HWND          window = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, GetModuleHandle (NULL), NULL) ;      // (never shown)
  const std::string name = "'B\xfcro.pov'" ;

  CHECK (window != NULL) ;
  CHECK (ReasonOf (window) == L"(none)") ;
  SetShutdownReason (window, "") ;                  // nothing to take back
  CHECK (ReasonOf (window) == L"(none)") ;
  SetShutdownReason (window, "A render is running.") ;
  CHECK (ReasonOf (window) == L"A render is running.") ;
  SetShutdownReason (window, name) ;                // another one takes its place
  CHECK (ReasonOf (window) == WideText (name.c_str ()) && ReasonOf (window).size () == name.size ()) ;
  SetShutdownReason (window, "") ;
  CHECK (ReasonOf (window) == L"(none)") ;
  DestroyWindow (window) ;
}
