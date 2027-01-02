//******************************************************************************
///
/// @file windows/pvfind.cpp
///
/// The window that finds a command or a setting by words.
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

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commctrl.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvbeside.h"
#include "pvcommands.h"
#include "pvdpi.h"
#include "pvedit.h"
#include "pvfind.h"
#include "pvhitlist.h"
#include "pvprefs.h"
#include "pvsearch.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern HWND             main_window ;
extern HMENU            hMenuBar ;

namespace
{

const int               MostHits = 8 ;

// what the window sends itself
const UINT              CloseMessage = WM_APP + 1 ; // another window of the program is used
const UINT              DoMessage = WM_APP + 2 ;    // wParam is the hit that was clicked
const UINT              ScaleMessage = WM_APP + 3 ; // the monitor has another scale

HWND                    Window ;                    // NULL while it is closed
HWND                    Before ;                    // had the keyboard when it was opened, and gets it back
FindIndex               Index ;
std::vector<int>        Found ;                     // the places in Index
HitList                 Hits ;
HFONT                   NameFont ;                  // of the names in the list

// ---- the menu bar ------------------------------------------------------------------------------------------------------

// The states of this moment, as for a menu that opens now. (What Copy acts on, for one, depends on what has the keyboard.)
void UpdateBar (void)
{
  MenuIsOpen (true) ;
  SendMessage (main_window, WM_INITMENU, (WPARAM) hMenuBar, 0) ;
  MenuIsOpen (false) ;
}

bool Possible (const FindEntry &entry)
{
  if (entry.Kind != fkCommand)
    return (true) ;
  UINT state = GetMenuState (hMenuBar, entry.Id, MF_BYCOMMAND) ;
  return (state != (UINT) -1 && (state & (MF_GRAYED | MF_DISABLED)) == 0) ;
}

// the key as the menu shows it; the pages of the Preferences have commands too
std::string KeyOf (const FindEntry &entry)
{
  char                  text [512] = "" ;

  if (entry.Kind == fkPage)
    return (EditMenuKeyText (CM_FIRSTPREFSPAGE + entry.Id)) ;
  if (entry.Kind == fkSetting)
    return ("") ;
  GetMenuString (hMenuBar, entry.Id, text, sizeof (text), MF_BYCOMMAND) ;
  const char *key = strchr (text, '\t') ;
  return (key != NULL ? key + 1 : "") ;
}

// ---- the window --------------------------------------------------------------------------------------------------------

std::string Typed (void)
{
  char                  text [256] = "" ;

  GetDlgItemText (Window, IDC_FIND_TEXT, text, sizeof (text)) ;
  return (text) ;
}

// the text in the field is another one
void Look (void)
{
  std::string           typed = Typed () ;
  bool                  empty = FindWords (typed).empty () ;
  std::vector<HitLine>  lines ;

  Found = FindIn (Index, typed, MostHits) ;
  for (int i : Found)
  {
    bool possible = Possible (Index [i]) ;
    HitLine line = { Index [i].Name, FindPlaceText (Index [i], possible), KeyOf (Index [i]), !possible } ;
    lines.push_back (line) ;
  }
  Hits.Show (lines) ;
  SetDlgItemText (Window, IDC_FIND_NOTE, empty ? "Type a word or two.\n\nAn entry of a menu is carried out. A setting is shown in the Preferences." :
                                                 "Nothing found. Try another word.") ;
  ShowWindow (GetDlgItem (Window, IDC_FIND_HITS), Found.empty () ? SW_HIDE : SW_SHOWNA) ;
  ShowWindow (GetDlgItem (Window, IDC_FIND_NOTE), Found.empty () ? SW_SHOWNA : SW_HIDE) ;
  SetDlgItemText (Window, IDC_FIND_LOOKUP, FindLookUpText (typed).c_str ()) ;
  EnableWindow (GetDlgItem (Window, IDC_FIND_LOOKUP), !empty) ;
}

// The list has the height of its lines, whatever font the dialog has; so the places below it, and the window, are worked out.
void PlaceControls (void)
{
  RECT                  field = { 7, 7, 293, 20 } ;
  RECT                  below = { 7, 4, 7, 14 } ;   // at the sides, between field and list, below the list and the button; the button's height
  RECT                  outside, inside, frame ;
  HWND                  list = GetDlgItem (Window, IDC_FIND_HITS) ;

  MapDialogRect (Window, &field) ;
  MapDialogRect (Window, &below) ;
  GetWindowRect (list, &outside) ;
  GetClientRect (list, &inside) ;
  int width = field.right - field.left ;
  int top = field.bottom + below.top ;
  int height = MostHits * Hits.LineHeight () + (outside.bottom - outside.top) - inside.bottom ;
  int button = top + height + field.top ;
  SetWindowPos (list, NULL, field.left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE) ;
  SetWindowPos (GetDlgItem (Window, IDC_FIND_NOTE), NULL, field.left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE) ;
  SetWindowPos (GetDlgItem (Window, IDC_FIND_LOOKUP), NULL, field.left, button, width, below.bottom, SWP_NOZORDER | SWP_NOACTIVATE) ;
  WindowFrameForDpi (&frame, GetWindowLong (Window, GWL_STYLE), DpiForWindowOrSystem (Window)) ;
  SetWindowPos (Window, NULL, 0, 0, field.right + field.left + frame.left + frame.right,
                button + below.bottom + field.top + frame.top + frame.bottom, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

// over the middle of the main window, and all of it on the monitor
void PlaceWindow (void)
{
  MONITORINFO           monitor = { sizeof (monitor) } ;
  RECT                  r, over ;

  GetMonitorInfo (MonitorFromWindow (main_window, MONITOR_DEFAULTTONEAREST), &monitor) ;
  const RECT &work = monitor.rcWork ;
  GetWindowRect (Window, &r) ;
  if (IsIconic (main_window) || !GetWindowRect (main_window, &over))
    over = work ;
  int width = r.right - r.left ;
  int height = r.bottom - r.top ;
  SetWindowPos (Window, NULL, std::max (work.left, std::min ((over.left + over.right - width) / 2, work.right - width)),
                std::max (work.top, std::min ((over.top + over.bottom - height) / 2, work.bottom - height)), 0, 0,
                SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

// for the scale of the monitor that the window is on
void MakeFont (void)
{
  HFONT                 font = (HFONT) SendMessage (Window, WM_GETFONT, 0, 0) ;
  LOGFONT               lf ;

  if (NameFont != NULL)
    DeleteObject (NameFont) ;
  GetObject (font, sizeof (lf), &lf) ;
  lf.lfWeight = FW_BOLD ;
  NameFont = CreateFontIndirect (&lf) ;
  Hits.Attach (GetDlgItem (Window, IDC_FIND_HITS), font, NameFont, DpiForWindowOrSystem (Window)) ;
}

// The keyboard goes back to where it was, unless the user has taken it somewhere else.
void Close (bool giveBack)
{
  HWND                  window = Window ;

  if (window == NULL)
    return ;
  Window = NULL ;                                   // (what follows activates another window, which would close this one again)
  if (giveBack && IsWindow (Before) && IsWindowVisible (Before) && IsWindowEnabled (Before))
    SetFocus (Before) ;
  DestroyWindow (window) ;
}

void Do (int hit)
{
  if (hit < 0 || hit >= (int) Found.size () || !Possible (Index [Found [hit]]))
    return ;
  const FindEntry entry = Index [Found [hit]] ;     // (a copy: all this goes with the window)
  Close (true) ;
  if (entry.Kind == fkPage)
    ShowPreferences (entry.Id) ;
  else if (entry.Kind == fkSetting)
    ShowPreferencesAt (entry.Id) ;
  else
  {
    // the keyboard is where it was, and something may have ended since
    UpdateBar () ;
    if (Possible (entry))
      PostMessage (main_window, WM_COMMAND, (WPARAM) entry.Id, 0) ;
    else
      say_status_message (StatusMessage, ("\"" + entry.Name + "\" is not possible now.").c_str ()) ;
  }
}

void LookUp (void)
{
  static std::string    word ;                      // (the help may read it after this has returned)

  word = Typed () ;
  if (FindWords (word).empty ())
    return ;
  Close (true) ;
  SendMessage (main_window, KEYWORD_LOOKUP_MESSAGE, 0, (LPARAM) word.c_str ()) ;
}

INT_PTR CALLBACK WindowProc (HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         Window = dlg ;
         MakeFont () ;
         SendDlgItemMessage (dlg, IDC_FIND_TEXT, EM_SETCUEBANNER, TRUE, (LPARAM) L"What do you want to do, or to set?") ;
         SendDlgItemMessage (dlg, IDC_FIND_TEXT, EM_LIMITTEXT, 200, 0) ;
         PlaceControls () ;
         PlaceWindow () ;
         Look () ;
         return (FALSE) ;

    case WM_DPICHANGED :
         PostMessage (dlg, ScaleMessage, 0, 0) ;    // (once the dialog manager has done its own part)
         break ;

    case ScaleMessage :
         if (dlg != Window)
           break ;
         MakeFont () ;
         PlaceControls () ;
         return (TRUE) ;

    case WM_ACTIVATE :
         // (not for a window of another program: who looks something up there comes back to this one)
         if (LOWORD (wParam) == WA_INACTIVE && lParam != 0 && GetWindowThreadProcessId ((HWND) lParam, NULL) == GetCurrentThreadId ())
           PostMessage (dlg, CloseMessage, 0, 0) ;
         break ;

    case CloseMessage :
         if (dlg == Window)
           Close (false) ;
         return (TRUE) ;

    case DoMessage :
         if (dlg == Window)
           Do ((int) wParam) ;
         return (TRUE) ;

    case WM_DRAWITEM :
         if (wParam != IDC_FIND_HITS)
           break ;
         Hits.Draw ((const DRAWITEMSTRUCT *) lParam) ;
         return (TRUE) ;

    case WM_HELP :
         LookUp () ;
         return (TRUE) ;

    case WM_COMMAND :
         if (dlg != Window)
           break ;
         switch (LOWORD (wParam))
         {
           case IDC_FIND_TEXT :
                if (HIWORD (wParam) == EN_CHANGE)
                  Look () ;
                break ;

           case IDC_FIND_LOOKUP :
                LookUp () ;
                break ;

           case IDOK :
                Do (Hits.Chosen ()) ;
                break ;

           case IDCANCEL :
                Close (true) ;
                break ;
         }
         return (TRUE) ;

    case WM_DESTROY :
         if (dlg == Window)
           Window = NULL ;                          // (it goes with the main window)
         Found.clear () ;
         Index.clear () ;
         if (NameFont != NULL)
           DeleteObject (NameFont) ;
         NameFont = NULL ;
         break ;
  }
  return (FALSE) ;
}

}
// end of the anonymous namespace

void ShowFindCommand (void)
{
  if (Window == NULL)
  {
    Before = GetFocus () ;
    UpdateBar () ;
    FindAddCommands (Index, [] (int list) { return (MenuListCommands (hMenuBar, list)) ; }) ;
    FindAddSettings (Index) ;
    CreateDialogParam (hInstance, MAKEINTRESOURCE (IDD_FINDCOMMAND), main_window, WindowProc, 0) ;
    if (Window == NULL)
    {
      Index.clear () ;
      return ;
    }
    ShowWindow (Window, SW_SHOW) ;
  }
  SetActiveWindow (Window) ;
  SetFocus (GetDlgItem (Window, IDC_FIND_TEXT)) ;
  SendDlgItemMessage (Window, IDC_FIND_TEXT, EM_SETSEL, 0, -1) ;
}

bool FindCommandMessage (MSG *Message)
{
  HWND                  list = GetDlgItem (Window, IDC_FIND_HITS) ;

  if (Window == NULL || (Message->hwnd != Window && !IsChild (Window, Message->hwnd)))
    return (false) ;
  if (TypedAstray (Message))
    return (true) ;
  if (Message->message == WM_KEYDOWN && Message->hwnd == GetDlgItem (Window, IDC_FIND_TEXT) && Hits.Moves ((UINT) Message->wParam))
    return (true) ;
  // the wheel moves the list, whatever has the keyboard
  if (Message->message == WM_MOUSEWHEEL && Message->hwnd != list)
    Message->hwnd = list ;
  if (Message->message == WM_LBUTTONUP && Message->hwnd == list && Hits.At (Message->lParam) >= 0)
    PostMessage (Window, DoMessage, Hits.At (Message->lParam), 0) ;     // (once the list has done its own part)
  return (IsDialogMessage (Window, Message) != FALSE) ;
}

}
