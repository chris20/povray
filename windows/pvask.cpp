//******************************************************************************
///
/// @file windows/pvask.cpp
///
/// A question that must be answered, with a button of its own for each answer
/// (see pvask.h).
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

// The task dialog is in version 6 of the common controls (Windows Vista and later), which the program's manifest asks
// for. This file compiles against the Vista headers on its own, for the declarations, as pvabout.cpp does; the rest of
// the program targets Windows XP. The function is looked up at run time: where it is missing, or fails, the caller is
// told so and asks in a plain message box.

#undef WINVER
#undef _WIN32_WINNT
#define WINVER       0x0600
#define _WIN32_WINNT 0x0600

#include <windows.h>
#include <commctrl.h>

#include <string.h>

#include <string>
#include <vector>

#include "pvask.h"

namespace povwin
{

namespace
{

typedef HRESULT (WINAPI *TaskDialogIndirectFn) (const TASKDIALOGCONFIG *, int *, int *, BOOL *) ;

// the id of the first answer's button; Windows' common buttons have the ids of a message box (IDOK and so on), below it
const int FirstChoiceButton = 100 ;

std::wstring Wide (const std::string& text)
{
  if (text.empty ())
    return (std::wstring ()) ;
  int length = MultiByteToWideChar (CP_ACP, 0, text.c_str (), -1, NULL, 0) ;   // counts the terminating zero
  if (length <= 1)
    return (std::wstring ()) ;
  std::wstring result ((size_t) length, L'\0') ;
  MultiByteToWideChar (CP_ACP, 0, text.c_str (), -1, &result [0], length) ;
  result.resize ((size_t) length - 1) ;
  return (result) ;
}

// Text for a button: there Windows reads an ampersand as the mark of an underlined letter, so one that is meant as
// itself (in a folder's name, say) is doubled.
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

}

int AskChoices (HWND Owner, HINSTANCE Instance, int Icon, const char *Title, const char *Heading, const char *Text,
                const std::vector<AskChoice>& Choices, int Default)
{
  HMODULE               controls = GetModuleHandleW (L"comctl32.dll") ;
  TaskDialogIndirectFn  show = NULL ;

  // The program's own calls into the common controls go through the SDK's isolation-aware wrappers (the projects define
  // ISOLATION_AWARE_ENABLED), which load the library at the first of them. A question asked before that, as the one in
  // the first lines of WinMain is, finds no library yet: so it is loaded here. The program's manifest makes that
  // version 6. It is not freed: the program uses it for as long as it runs.
  if (controls == NULL)
    controls = LoadLibraryW (L"comctl32.dll") ;
  if (controls != NULL)
    show = (TaskDialogIndirectFn) GetProcAddress (controls, "TaskDialogIndirect") ;
  if (show == NULL || Choices.empty ())
    return (-1) ;

  std::wstring                    title = Wide (Title) ;
  std::wstring                    heading = Wide (Heading) ;
  std::wstring                    text = Wide (Text) ;
  std::vector<std::wstring>       labels (Choices.size ()) ;
  std::vector<TASKDIALOG_BUTTON>  buttons (Choices.size ()) ;

  for (size_t i = 0 ; i < Choices.size () ; i++)
  {
    // a command link: the first line is its text, what follows the line feed its note
    labels [i] = Plain (Wide (Choices [i].Text)) ;
    if (!Choices [i].Note.empty ())
      labels [i] += L"\n" + Plain (Wide (Choices [i].Note)) ;
    buttons [i].nButtonID = FirstChoiceButton + (int) i ;
    buttons [i].pszButtonText = labels [i].c_str () ;
  }

  TASKDIALOGCONFIG      page ;
  int                   pressed = 0 ;

  memset (&page, 0, sizeof (page)) ;
  page.cbSize = sizeof (page) ;
  page.hwndParent = Owner ;
  page.hInstance = Instance ;
  // no TDF_ALLOW_DIALOG_CANCELLATION and no common button: the box has no close box, and Esc does nothing
  page.dwFlags = TDF_USE_COMMAND_LINKS | (Owner != NULL ? TDF_POSITION_RELATIVE_TO_WINDOW : 0) ;
  HICON icon = Icon != 0 ? LoadIcon (Instance, MAKEINTRESOURCE (Icon)) : NULL ;
  if (icon != NULL)
  {
    page.dwFlags |= TDF_USE_HICON_MAIN ;
    page.hMainIcon = icon ;                         // a shared icon: not destroyed
  }
  page.pszWindowTitle = title.c_str () ;
  page.pszMainInstruction = heading.c_str () ;
  page.pszContent = text.c_str () ;
  page.cButtons = (UINT) buttons.size () ;
  page.pButtons = &buttons [0] ;
  page.nDefaultButton = FirstChoiceButton + (Default >= 0 && (size_t) Default < Choices.size () ? Default : 0) ;

  if (FAILED (show (&page, &pressed, NULL, NULL)))
    return (-1) ;
  if (pressed < FirstChoiceButton || (size_t) (pressed - FirstChoiceButton) >= Choices.size ())
    return (-1) ;
  return (pressed - FirstChoiceButton) ;
}

}
