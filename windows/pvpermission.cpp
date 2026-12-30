//******************************************************************************
///
/// @file windows/pvpermission.cpp
///
/// The questions to the user when a scene wants more than it may (see pvpermission.h).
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
#include <commctrl.h>

#include <string.h>

#include <string>

#include "pvpermission.h"

namespace povwin
{

namespace
{

// Looked up at run time, as in pvabout.cpp: only version 6 of the common controls has it.
typedef HRESULT (WINAPI *TaskDialogIndirectFn) (const TASKDIALOGCONFIG *, int *, int *, BOOL *) ;

const int               ThisTimeButton = 101 ;
const int               AlwaysButton = 102 ;
const int               NoButton = 103 ;

struct Question
{
  unsigned              Seconds ;               // 0: no limit
  unsigned              Shown ;                 // the seconds left, as the footer says them
} ;

std::wstring FooterText (unsigned Seconds)
{
  return (L"The file queue goes on in " + std::to_wstring (Seconds) + (Seconds == 1 ? L" second." : L" seconds.")) ;
}

HRESULT CALLBACK QuestionProc (HWND box, UINT message, WPARAM wParam, LPARAM lParam, LONG_PTR data)
{
  Question              *question = (Question *) data ;

  if (message == TDN_TIMER && question->Seconds != 0)
  {
    unsigned passed = (unsigned) (wParam / 1000) ;
    if (passed >= question->Seconds)
      SendMessageW (box, TDM_CLICK_BUTTON, NoButton, 0) ;
    else if (question->Seconds - passed != question->Shown)
    {
      question->Shown = question->Seconds - passed ;
      SendMessageW (box, TDM_SET_ELEMENT_TEXT, TDE_FOOTER, (LPARAM) FooterText (question->Shown).c_str ()) ;
    }
  }
  return (S_OK) ;
}

std::wstring Wide (const char *Text)
{
  wchar_t               text [1024] = L"" ;

  if (Text != NULL)
    MultiByteToWideChar (CP_ACP, 0, Text, -1, text, sizeof (text) / sizeof (text [0]) - 1) ;
  return (text) ;
}

// Shows a question whose answers are explained on their buttons; NoButton is the default one, and what closing the window means.
// Seconds: after that time without an answer it is a no; 0: it stays. Plain: how the same is asked where there is no such window (a
// question to be answered with yes or no; yes is the first of the buttons then).
int Ask (HWND Owner, const wchar_t *Title, const std::wstring& Text, const TASKDIALOG_BUTTON *Buttons, int Count, unsigned Seconds, const wchar_t *Plain)
{
  std::wstring          footer = FooterText (Seconds) ;
  Question              question = { Seconds, Seconds } ;
  HMODULE               controls = GetModuleHandleW (L"comctl32.dll") ;
  TaskDialogIndirectFn  show = NULL ;
  TASKDIALOGCONFIG      page ;
  int                   pressed = NoButton ;

  memset (&page, 0, sizeof (page)) ;
  page.cbSize = sizeof (page) ;
  page.hwndParent = Owner ;
  page.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW ;
  page.pszWindowTitle = L"POV-Ray" ;
  page.pszMainIcon = TD_INFORMATION_ICON ;
  page.pszMainInstruction = Title ;
  page.pszContent = Text.c_str () ;
  page.cButtons = Count ;
  page.pButtons = Buttons ;
  page.nDefaultButton = NoButton ;
  if (Seconds != 0)
  {
    page.dwFlags |= TDF_CALLBACK_TIMER ;
    page.pszFooter = footer.c_str () ;
    page.pfCallback = QuestionProc ;
    page.lpCallbackData = (LONG_PTR) &question ;
  }

  if (controls != NULL)
    show = (TaskDialogIndirectFn) GetProcAddress (controls, "TaskDialogIndirect") ;
  if (show != NULL && SUCCEEDED (show (&page, &pressed, NULL, NULL)))
    return (pressed == IDCANCEL ? NoButton : pressed) ;

  // no task dialog: a plain question, without a limit of time
  return (MessageBoxW (Owner, (Text + L"\n\n" + Plain).c_str (), Title, MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES ?
          Buttons [0].nButtonID : NoButton) ;
}

}

CameraAnswer AskForCamera (HWND Owner, const char *Scene, unsigned Seconds)
{
  const TASKDIALOG_BUTTON buttons [] =
  {
    { ThisTimeButton,   L"Allow it this &time\nThe scene is rendered again now, with the camera." },
    { AlwaysButton,     L"&Always allow it\nThis scene and all others may use the camera from now on. You can change that at any time under "
                        L"Options > Scene Permissions." },
    { NoButton,         L"&Do not allow it\nThe scene is not rendered." }
  } ;
  std::wstring          name = Wide (Scene) ;

  name.erase (0, name.find_last_of (L"\\/") + 1) ;               // (npos + 1 = 0)
  const int pressed = Ask (Owner, L"This scene wants to use the camera",
                           (name.empty () ? std::wstring (L"The scene") : name) + L" uses pictures from the camera of this computer. Scenes may not do "
                           L"that at present, so the render has stopped.",
                           buttons, sizeof (buttons) / sizeof (buttons [0]), Seconds, L"May it use the camera this time?") ;
  return (pressed == ThisTimeButton ? caThisTime : pressed == AlwaysButton ? caAlways : caNo) ;
}

bool AskForFolder (HWND Owner, const char *Folder, unsigned Seconds)
{
  const TASKDIALOG_BUTTON buttons [] =
  {
    { AlwaysButton,     L"&Allow this folder\nScenes may write into it, and into the folders in it, from now on. You can change that at any time under "
                        L"Options > Scene Permissions." },
    { NoButton,         L"&Do not allow it\nThe scene is not rendered." }
  } ;

  return (Ask (Owner, L"The picture is to go into a folder where scenes may not write", Wide (Folder) + L"\n\nA scene can always write into the "
               L"folder it is in. Every other folder has to be allowed once.",
               buttons, sizeof (buttons) / sizeof (buttons [0]), Seconds, L"May scenes write into this folder?") == AlwaysButton) ;
}

}
