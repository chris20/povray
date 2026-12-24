//******************************************************************************
///
/// @file windows/pvabout.cpp
///
/// The About box of POV-Ray for Windows: a task dialog of Windows' own.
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

// The box is Windows' task dialog: the program's icon, its name as the heading, then the version, who built it, the
// copyright, the paragraph on warranty and license, and a row of links; below them the buttons. Windows lays it out,
// at the scaling of the screen the owner is on, so there is no picture and no pixel position in it.
//
// The task dialog is in version 6 of the common controls (Windows Vista and later), which the program's manifest asks
// for. This file compiles against the Vista headers on its own, for the declarations; the rest of the program targets
// Windows XP. The function is looked up at run time, as the DPI functions are in pvdpi.cpp: where it is missing, or
// fails, the same text is shown in a plain message box, without the links and the extra buttons.

#undef WINVER
#undef _WIN32_WINNT
#define WINVER       0x0600
#define _WIN32_WINNT 0x0600

#include <windows.h>
#include <commctrl.h>

#include <string.h>

#include <string>

#include "pvabout.h"

namespace povwin
{

namespace
{

typedef HRESULT (WINAPI *TaskDialogIndirectFn) (const TASKDIALOGCONFIG *, int *, int *, BOOL *) ;

// the ids of the box's own buttons; Windows' common buttons have the ids of a message box (IDOK and so on)
const int CopyDetailsButton = 100 ;
const int CheckForUpdatesButton = 101 ;

// the width of the box in dialog units: the row of links fits on one line
const int BoxWidth = 262 ;

struct AboutLink
{
  const wchar_t   *Id ;         // the link's href, which Windows hands back when the link is clicked
  const wchar_t   *Text ;
  AboutBoxChoice  Choice ;
  bool            NeedsHelp ;   // opens a topic of the help file
} ;

const AboutLink Links [] =
{
  { L"license",   L"License",           abLicense,        false },
  { L"credits",   L"Credits",           abCredits,        true  },
  { L"libraries", L"Libraries",         abLibraries,      true  },
  { L"site",      L"povray.org",        abWebSite,        false },
  { L"report",    L"Report a problem",  abReportProblem,  true  }
} ;

const size_t LinkCount = sizeof (Links) / sizeof (Links [0]) ;

// what stands between two links: three spaces, a middle dot, three spaces (written out so that the file stays ASCII)
const wchar_t LinkSeparator [] = { L' ', L' ', L' ', 0x00B7, L' ', L' ', L' ', 0 } ;

// what a page of the box is made from
struct BoxState
{
  const AboutBoxInfo    *Info ;
  std::wstring          Title ;
  std::wstring          Name ;
  std::wstring          Content ;
  HICON                 Icon ;
  bool                  Copied ;        // "Copy details" was pressed, and the details were copied
} ;

std::wstring Wide (const char *text)
{
  if (text == NULL || *text == '\0')
    return (std::wstring ()) ;
  int length = MultiByteToWideChar (CP_ACP, 0, text, -1, NULL, 0) ;   // counts the terminating zero
  if (length <= 1)
    return (std::wstring ()) ;
  std::wstring result ((size_t) length, L'\0') ;
  MultiByteToWideChar (CP_ACP, 0, text, -1, &result [0], length) ;
  result.resize ((size_t) length - 1) ;
  return (result) ;
}

// Text for the part of the box that holds the links: there Windows reads an ampersand as the mark of an underlined
// letter, so one that is meant as itself (in a builder's name, say) is doubled.
std::wstring Plain (const std::wstring& text)
{
  std::wstring          result ;

  for (size_t i = 0 ; i < text.length () ; i++)
  {
    result += text [i] ;
    if (text [i] == L'&')
      result += L'&' ;
  }
  return (result) ;
}

HRESULT CALLBACK BoxProc (HWND box, UINT message, WPARAM wParam, LPARAM lParam, LONG_PTR data) ;

// The page of the box: as it is first shown and, once the details were copied, with a button that says so. `buttons`
// has room for two; it and `state` must live as long as `page` is in use.
void FillPage (TASKDIALOGCONFIG& page, TASKDIALOG_BUTTON *buttons, const BoxState& state)
{
  UINT                  count = 0 ;

  if (state.Info->UpdateCheck)
  {
    buttons [count].nButtonID = CheckForUpdatesButton ;
    buttons [count++].pszButtonText = L"Check for &updates" ;
  }
  // the second text is the longer one, so that the button never shrinks away from under the pointer
  buttons [count].nButtonID = CopyDetailsButton ;
  buttons [count++].pszButtonText = state.Copied ? L"Details copied" : L"&Copy details" ;

  memset (&page, 0, sizeof (page)) ;
  page.cbSize = sizeof (page) ;
  page.hwndParent = state.Info->Owner ;
  page.hInstance = state.Info->Instance ;
  page.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW ;
  if (state.Icon != NULL)
  {
    page.dwFlags |= TDF_USE_HICON_MAIN ;
    page.hMainIcon = state.Icon ;
  }
  page.dwCommonButtons = TDCBF_OK_BUTTON ;
  page.pszWindowTitle = state.Title.c_str () ;
  page.pszMainInstruction = state.Name.c_str () ;
  page.pszContent = state.Content.c_str () ;
  page.cButtons = count ;
  page.pButtons = buttons ;
  page.nDefaultButton = IDOK ;
  page.pfCallback = BoxProc ;
  page.lpCallbackData = (LONG_PTR) &state ;
  page.cxWidth = BoxWidth ;
}

HRESULT CALLBACK BoxProc (HWND box, UINT message, WPARAM wParam, LPARAM lParam, LONG_PTR data)
{
  BoxState              *state = (BoxState *) data ;

  switch (message)
  {
    case TDN_HYPERLINK_CLICKED :
         for (size_t i = 0 ; i < LinkCount ; i++)
         {
           if (lstrcmpW ((const wchar_t *) lParam, Links [i].Id) == 0)
           {
             state->Info->Chosen (box, Links [i].Choice) ;
             break ;
           }
         }
         break ;

    case TDN_BUTTON_CLICKED :
         if (wParam == (WPARAM) CopyDetailsButton)
         {
           if (state->Info->Chosen (box, abCopyDetails) && !state->Copied)
           {
             // the same page once more, on which the button says that it was done
             TASKDIALOGCONFIG  page ;
             TASKDIALOG_BUTTON buttons [2] ;

             state->Copied = true ;
             FillPage (page, buttons, *state) ;
             SendMessageW (box, TDM_NAVIGATE_PAGE, 0, (LPARAM) &page) ;
           }
           return (S_FALSE) ;           // the box stays open
         }
         break ;
  }
  return (S_OK) ;
}

}

bool ShowAboutDialog (const AboutBoxInfo& Info)
{
  BoxState              state ;
  std::wstring          text = Wide (Info.Version) + L"\n" + Wide (Info.Build) + L"\n" + Wide (Info.Copyright) + L"\n\n" + Wide (Info.Legal) ;
  HMODULE               controls = GetModuleHandleW (L"comctl32.dll") ;
  TaskDialogIndirectFn  show = NULL ;

  state.Info = &Info ;
  state.Name = Wide (Info.Name) ;
  state.Title = L"About " + state.Name ;
  state.Icon = NULL ;
  state.Copied = false ;

  if (controls != NULL)
    show = (TaskDialogIndirectFn) GetProcAddress (controls, "TaskDialogIndirect") ;
  if (show != NULL)
  {
    state.Content = Plain (text) + L" You may view a copy of the license through the License link below.\n\n" ;
    bool first = true ;
    for (size_t i = 0 ; i < LinkCount ; i++)
    {
      if (Links [i].NeedsHelp && !Info.HelpLinks)
        continue ;
      if (!first)
        state.Content += LinkSeparator ;
      first = false ;
      state.Content += L"<a href=\"" ;
      state.Content += Links [i].Id ;
      state.Content += L"\">" ;
      state.Content += Links [i].Text ;
      state.Content += L"</a>" ;
    }
    state.Icon = (HICON) LoadImageW (Info.Instance, MAKEINTRESOURCEW (Info.Icon), IMAGE_ICON, Info.IconSize, Info.IconSize, LR_DEFAULTCOLOR) ;

    TASKDIALOGCONFIG  page ;
    TASKDIALOG_BUTTON buttons [2] ;
    int               pressed = 0 ;

    FillPage (page, buttons, state) ;
    HRESULT result = show (&page, &pressed, NULL, NULL) ;
    if (state.Icon != NULL)
      DestroyIcon (state.Icon) ;
    if (SUCCEEDED (result))
      return (pressed == CheckForUpdatesButton) ;
  }

  // no task dialog: the same text in a plain box
  MessageBoxW (Info.Owner, (state.Name + L"\n" + text + L" " + Wide (Info.LicenseElsewhere)).c_str (), state.Title.c_str (), MB_OK | MB_ICONINFORMATION) ;
  return (false) ;
}

}
