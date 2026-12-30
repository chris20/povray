//******************************************************************************
///
/// @file windows/pvunderlaydlg.cpp
///
/// The render shown under the text of a pane: its sub-menu (Options > Render
/// Window > Render Underlay, and the render window's menus) and the small
/// window with its settings.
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

// Every change made here takes effect at once and is stored at once: it goes through UnderlayApply, which writes the keys
// that changed and nothing else, and the panes follow.
//
// The settings have a small window, "Picture Behind the Text" (CM_UNDERLAYSETTINGS), that stays open beside the text while
// the user works and renders. It is a dialog without a message loop of its own, made when it is opened and gone when it
// is closed, and the main window is its owner: so it stays in front of that, is hidden with it when it is minimized (as it
// is on its way to the icon beside the clock), comes back with it and ends with it. The main message loop gives it its
// messages (UnderlayWindowMessage). There is no OK and no Cancel: a list's choice, a button, the slider, a check box and a
// number (as soon as its field holds a valid one) are applied as they change, and Close only closes. What a menu changes
// the window shows, and the other way round (UnderlayMenus sets both).

#include <windows.h>
#include <commctrl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "pvengine.h"
#include "resource.h"
#include "pvbeside.h"
#include "pvdpi.h"
#include "pvedit.h"
#include "pvunderlaygui.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern HWND             main_window ;
extern HMENU            hMenuBar ;
extern HMENU            hPopupMenus ;

namespace
{

// the rows of the small window's lists: the panes (upOff to upBoth) and the sizes (UnderlaySize), in the order of their values
const char              *PaneRows [] = { "Off", "Editor", "Messages", "Both" } ;
const char              *SizeRows [] = { "Fit", "Fill", "Actual Size" } ;
const int               PaneCount = sizeof (PaneRows) / sizeof (PaneRows [0]) ;
const int               SizeCount = sizeof (SizeRows) / sizeof (SizeRows [0]) ;

// the small window's own keys, beside the settings' in [RenderWindow]: where the user left it, and whether its lower part
// is folded out
const char              WindowLeft [] = "UnderlayWindowLeft" ;
const char              WindowTop [] = "UnderlayWindowTop" ;
const char              WindowMore [] = "UnderlayWindowMore" ;
const char              *WindowKeys [] = { WindowLeft, WindowTop, WindowMore, NULL } ;

const char              WindowTitle [] = "Picture Behind the Text" ;
const int               WindowMargin = 12 ;         // its distance from the edges of the text the first time (at 96 dpi)

// its timers, and how long after a step of the slider each fires (ms)
const UINT_PTR          StrengthTimer = 1 ;         // the picture takes the strength the slider shows
const UINT              StrengthPause = 10 ;
const UINT_PTR          StoreTimer = 2 ;            // the slider has rested: the strength is stored
const UINT              StorePause = 500 ;

// what it sends itself, to be done once the dialog manager has done its own part
const UINT              LayOutMessage = WM_APP ;    // the controls have been scaled for another monitor: LayOut
const UINT              FocusMessage = WM_APP + 1 ; // the keyboard is back in the control that had it: KeepFocus

HWND                    Window ;                    // the small window; NULL while it is closed
bool                    Filling ;                   // its controls are being made, or set from the settings: what they
                                                    // report meanwhile changes nothing
bool                    More ;                      // its lower part is folded out
POINT                   Home ;                      // where it was opened, or the user left it (its top left corner) ...
POINT                   Put ;                       // ... and where the program put it last: found elsewhere, the user moved it
bool                    StrengthDue ;               // the slider was moved, and StrengthTimer runs

// The sub-menu's items in one menu and its sub-menus. Windows' functions that act on an item by its command act on the
// first such item only, and the popup menus hold this sub-menu twice: so every copy is found here by its first item.
void MarkMenu (HMENU menu, const UnderlaySettings &s, bool highContrast)
{
  int count = GetMenuItemCount (menu) ;

  for (int i = 0 ; i < count ; i++)
  {
    HMENU sub = GetSubMenu (menu, i) ;
    if (sub != NULL)
    {
      MarkMenu (sub, s, highContrast) ;
      continue ;
    }
    if (GetMenuItemID (menu, i) != CM_UNDERLAYOFF || i + 6 >= count)
      continue ;
    // Off, Editor, Messages, Both, a separator, Keep Render Window Hidden: the radio items follow the panes chosen,
    // the tick the setting; all are greyed while high contrast is on, the tick also while no pane is chosen
    CheckMenuRadioItem (menu, i, i + 3, i + s.Panes, MF_BYPOSITION) ;
    for (int k = 0 ; k < 4 ; k++)
      EnableMenuItem (menu, i + k, MF_BYPOSITION | (highContrast ? MF_GRAYED : MF_ENABLED)) ;
    if (GetMenuItemID (menu, i + 5) == CM_UNDERLAYHIDEWINDOW)
    {
      CheckMenuItem (menu, i + 5, MF_BYPOSITION | (s.HideRenderWindow ? MF_CHECKED : MF_UNCHECKED)) ;
      EnableMenuItem (menu, i + 5, MF_BYPOSITION | (highContrast || s.Panes == upOff ? MF_GRAYED : MF_ENABLED)) ;
    }
    i += 6 ;
  }
}

// every Peek at Render item of a menu and its sub-menus enabled or greyed
void EnablePeek (HMENU menu, bool enabled)
{
  int count = GetMenuItemCount (menu) ;

  for (int i = 0 ; i < count ; i++)
  {
    HMENU sub = GetSubMenu (menu, i) ;
    if (sub != NULL)
      EnablePeek (sub, enabled) ;
    else if (GetMenuItemID (menu, i) == CM_RENDERPEEK)
      EnableMenuItem (menu, i, MF_BYPOSITION | (enabled ? MF_ENABLED : MF_GRAYED)) ;
  }
}

// a control's place in the small window's client area
RECT PlaceOf (HWND control)
{
  RECT r ;

  GetWindowRect (control, &r) ;
  MapWindowPoints (NULL, Window, (POINT *) &r, 2) ;
  return (r) ;
}

// whether a control belongs to the lower part, which More folds out
bool InLowerPart (HWND control)
{
  int id = GetDlgCtrlID (control) ;

  return (id != IDC_UNDERLAYFOLD && id != IDC_UNDERLAYDEFAULTS && id != IDCANCEL &&
          PlaceOf (control).top >= PlaceOf (GetDlgItem (Window, IDC_UNDERLAYFOLD)).top) ;
}

// What the dialog manager does not do, for the scale the window has: the nine buttons exactly square and evenly apart, the
// lower part seen or not, the two buttons at the end below it or in its place, and the window's height. Two controls
// that are never seen say where the nine buttons and the lower part are; they are scaled with all others.
void LayOut (void)
{
  RECT square = PlaceOf (GetDlgItem (Window, IDC_UNDERLAYSQUARE)) ;
  RECT fold = PlaceOf (GetDlgItem (Window, IDC_UNDERLAYFOLD)) ;
  int gap = ScaleForDpi (2, DpiForWindowOrSystem (Window)) ;
  int side = (square.bottom - square.top - 2 * gap) / 3 ;
  int end = More ? fold.bottom : fold.top ;

  for (int i = 0 ; i < UnderlayPositionCount ; i++)
    SetWindowPos (GetDlgItem (Window, IDC_UNDERLAYPOSITION + i), NULL, square.left + (i % 3) * (side + gap),
                  square.top + (i / 3) * (side + gap), side, side, SWP_NOZORDER | SWP_NOACTIVATE) ;
  for (HWND c = GetWindow (Window, GW_CHILD) ; c != NULL ; c = GetWindow (c, GW_HWNDNEXT))
  {
    int id = GetDlgCtrlID (c) ;
    if (id == IDC_UNDERLAYDEFAULTS || id == IDCANCEL)
      SetWindowPos (c, NULL, PlaceOf (c).left, end, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
    else if (InLowerPart (c))
      ShowWindow (c, More ? SW_SHOWNA : SW_HIDE) ;
  }
  SetDlgItemText (Window, IDC_UNDERLAYMORE, More ? "<< L&ess" : "Mor&e >>") ;
  // the margin below the last buttons is the one at the left
  RECT last = PlaceOf (GetDlgItem (Window, IDCANCEL)) ;
  RECT client ;
  RECT window ;
  GetClientRect (Window, &client) ;
  GetWindowRect (Window, &window) ;
  int height = window.bottom - window.top - client.bottom + last.bottom + fold.left ;
  if (height != window.bottom - window.top)
    SetWindowPos (Window, NULL, 0, 0, window.right - window.left, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

// the work area of the monitor a rectangle is on; of the nearest one when it is on none
RECT WorkArea (const RECT &where)
{
  MONITORINFO mi ;

  mi.cbSize = sizeof (mi) ;
  if (!GetMonitorInfo (MonitorFromRect (&where, MONITOR_DEFAULTTONEAREST), &mi))
    SystemParametersInfo (SPI_GETWORKAREA, 0, &mi.rcWork, 0) ;
  return (mi.rcWork) ;
}

void MoveTo (int left, int top)
{
  SetWindowPos (Window, NULL, left, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
  Put.x = left ;
  Put.y = top ;
}

// where the user has moved the window, stored
void StorePlace (void)
{
  UnderlayKeys keys ;
  RECT r ;

  if (!GetWindowRect (Window, &r) || (r.left == Put.x && r.top == Put.y))
    return ;
  Home.x = Put.x = r.left ;
  Home.y = Put.y = r.top ;
  keys [WindowLeft] = Home.x ;
  keys [WindowTop] = Home.y ;
  WriteUnderlayKeys (keys) ;
}

// The window put where it opens: where the user left it, and the first time at the end of the text that the picture leaves
// free; wholly inside the monitor's work area.
void PlaceWindow (const UnderlayKeys &keys)
{
  bool known = keys.count (WindowLeft) != 0 && keys.count (WindowTop) != 0 ;

  // (twice: on a monitor with another scale it has another size once it is there)
  for (int i = 0 ; i < 2 ; i++)
  {
    RECT r ;
    GetWindowRect (Window, &r) ;
    if (known)
      OffsetRect (&r, keys.find (WindowLeft)->second - r.left, keys.find (WindowTop)->second - r.top) ;
    else
    {
      RECT text ;
      if (!UnderlayTextArea (&text))
      {
        GetClientRect (main_window, &text) ;
        MapWindowPoints (main_window, NULL, (POINT *) &text, 2) ;
      }
      r = UnderlayWindowFirst (text, UnderlayCurrent ().Position, r.right - r.left, r.bottom - r.top,
                               ScaleForDpi (WindowMargin, DpiForWindowOrSystem (Window))) ;
    }
    UnderlayWindowInside (&r, WorkArea (r)) ;
    MoveTo (r.left, r.top) ;
    Home = Put ;
    LayOut () ;
  }
  // it is to open here again, wherever the picture is by then
  if (!known)
  {
    Put.x = INT_MIN ;
    StorePlace () ;
  }
}

// The keyboard must not stay in a control that has become gray: it goes to Show behind, or to Close when that is gray too.
// While another window is the active one nothing is done (WM_ACTIVATE comes later).
void KeepFocus (void)
{
  HWND focus = GetFocus () ;
  HWND panes = GetDlgItem (Window, IDC_UNDERLAYPANES) ;

  if (GetActiveWindow () != Window)
    return ;
  if (focus != NULL && focus != Window && IsWindowEnabled (focus))
    return ;
  SendMessage (Window, WM_NEXTDLGCTL, (WPARAM) (IsWindowEnabled (panes) ? panes : GetDlgItem (Window, IDCANCEL)), TRUE) ;
}

// While high contrast is on everything but Close is gray; while Show behind is Off, everything but Show behind, Restore
// Defaults and Close. The texts beside the controls go with them, and so does the lower part while it is folded away: the
// letter of a text that is only hidden would still be taken, and press the next button that can be used. The line that
// says why no picture is seen stays readable.
void EnableControls (void)
{
  bool highContrast = UnderlayHighContrast () ;
  bool off = UnderlayCurrent ().Panes == upOff ;
  HWND panes = GetDlgItem (Window, IDC_UNDERLAYPANES) ;
  HWND label = GetWindow (panes, GW_HWNDPREV) ;     // (a control's text is just before it)

  for (HWND c = GetWindow (Window, GW_CHILD) ; c != NULL ; c = GetWindow (c, GW_HWNDNEXT))
  {
    int id = GetDlgCtrlID (c) ;
    bool on = !highContrast && !off ;
    if (id == IDCANCEL || id == IDC_UNDERLAYSIGHT)
      on = true ;
    else if (c == panes || c == label || id == IDC_UNDERLAYDEFAULTS)
      on = !highContrast ;
    else if (!More && InLowerPart (c))
      on = false ;
    if ((IsWindowEnabled (c) != FALSE) != on)
      EnableWindow (c, on) ;
  }
  KeepFocus () ;
}

// the line of text that says why no picture is seen, or a weaker one
void ShowSight (void)
{
  std::string text = UnderlaySightText (UnderlaySightNow ()) ;
  char shown [200] ;

  GetDlgItemText (Window, IDC_UNDERLAYSIGHT, shown, sizeof (shown)) ;
  if (text != shown)
    SetDlgItemText (Window, IDC_UNDERLAYSIGHT, text.c_str ()) ;
}

int SliderStrength (void)
{
  return ((int) SendDlgItemMessage (Window, IDC_UNDERLAYSTRENGTH, TBM_GETPOS, 0, 0)) ;
}

void ShowPercent (void)
{
  char text [16] ;

  sprintf (text, "%d%%", SliderStrength ()) ;
  SetDlgItemText (Window, IDC_UNDERLAYPERCENT, text) ;
}

// a number field's value, when it holds a valid one
bool FieldValue (int id, int most, int *value)
{
  BOOL ok ;
  UINT v = GetDlgItemInt (Window, id, &ok, FALSE) ;

  if (!ok || v > (UINT) most)
    return (false) ;
  *value = (int) v ;
  return (true) ;
}

void SetField (int id, int spin, int value)
{
  bool filling = Filling ;

  Filling = true ;
  SendDlgItemMessage (Window, spin, UDM_SETPOS32, 0, value) ;
  SetDlgItemInt (Window, id, value, FALSE) ;
  Filling = filling ;
}

// every control set from the settings in effect
void Fill (void)
{
  UnderlaySettings s = UnderlayCurrent () ;
  int value ;

  Filling = true ;
  SendDlgItemMessage (Window, IDC_UNDERLAYPANES, CB_SETCURSEL, s.Panes, 0) ;
  SendDlgItemMessage (Window, IDC_UNDERLAYSIZE, CB_SETCURSEL, s.Size, 0) ;
  CheckRadioButton (Window, IDC_UNDERLAYPOSITION, IDC_UNDERLAYPOSITION + UnderlayPositionCount - 1,
                    IDC_UNDERLAYPOSITION + s.Position) ;
  // (a slider that is being dragged is ahead of the settings)
  if (!StrengthDue)
  {
    SendDlgItemMessage (Window, IDC_UNDERLAYSTRENGTH, TBM_SETPOS, TRUE, s.Strength) ;
    ShowPercent () ;
  }
  CheckDlgButton (Window, IDC_UNDERLAYCONTRAST, s.MinContrast > 10 ? BST_CHECKED : BST_UNCHECKED) ;
  CheckDlgButton (Window, IDC_UNDERLAYHIDE, s.HideRenderWindow ? BST_CHECKED : BST_UNCHECKED) ;
  // (a number that is being typed stays as it is typed)
  if (!FieldValue (IDC_UNDERLAYLINE, 100, &value) || value != s.Line)
    SetField (IDC_UNDERLAYLINE, IDC_UNDERLAYLINESPIN, s.Line) ;
  if (!FieldValue (IDC_UNDERLAYFADE, 10, &value) || value != s.LineFade)
    SetField (IDC_UNDERLAYFADE, IDC_UNDERLAYFADESPIN, s.LineFade) ;
  EnableControls () ;
  Filling = false ;
  ShowSight () ;
}

// The strength the slider shows taken over by the picture; and stored, when the slider was let go or has rested.
void TakeStrength (bool store)
{
  UnderlaySettings s = UnderlayCurrent () ;

  KillTimer (Window, StrengthTimer) ;
  StrengthDue = false ;
  s.Strength = SliderStrength () ;
  UnderlayApply (s, store) ;
  if (store)
    KillTimer (Window, StoreTimer) ;
  else
    SetTimer (Window, StoreTimer, StorePause, NULL) ;
  ShowSight () ;
}

// changed settings applied and stored; the menus and the window follow
void Change (const UnderlaySettings &s)
{
  UnderlayApply (s) ;
  UnderlayMenus () ;
}

// the lower part folded out or in
void Fold (void)
{
  UnderlayKeys keys ;
  RECT r ;
  HWND focus = GetFocus () ;

  StorePlace () ;
  // from a field that goes, the keyboard goes to the button that was used
  if (More && focus != NULL && IsChild (Window, focus) && InLowerPart (focus))
    SendMessage (Window, WM_NEXTDLGCTL, (WPARAM) GetDlgItem (Window, IDC_UNDERLAYMORE), TRUE) ;
  More = !More ;
  keys [WindowMore] = More ? 1 : 0 ;
  WriteUnderlayKeys (keys) ;
  LayOut () ;
  // The window stays where it is. Only at the end of the screen it goes up, as far as its lower part needs to be seen; and
  // folded in again, it goes back.
  GetWindowRect (Window, &r) ;
  OffsetRect (&r, Home.x - r.left, Home.y - r.top) ;
  RECT work = WorkArea (r) ;
  if (More && r.bottom > work.bottom)
    OffsetRect (&r, 0, -(r.bottom - work.bottom < r.top - work.top ? r.bottom - work.bottom : r.top - work.top)) ;
  if (r.left != Put.x || r.top != Put.y)
    MoveTo (r.left, r.top) ;
  EnableControls () ;
}

void RestoreDefaults (void)
{
  // (the question is asked for the small window; the main window has to wait for the answer as well)
  bool waits = EnableWindow (main_window, FALSE) != FALSE ;
  int answer = MessageBox (Window, "Set everything in this window back to its default?\n\nThe picture is not shown behind "
                           "the text then, until you choose it again.", WindowTitle, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) ;
  if (!waits)
    EnableWindow (main_window, TRUE) ;
  if (answer == IDYES && Window != NULL)
    Change (UnderlayDefaults ()) ;
}

void Command (int id, int code)
{
  UnderlaySettings s = UnderlayCurrent () ;
  int value ;

  switch (id)
  {
    case IDC_UNDERLAYPANES :
    case IDC_UNDERLAYSIZE :
         // (also when a list closes: Esc may have taken it back to another row, which it does not report)
         if (code != CBN_SELCHANGE && code != CBN_CLOSEUP)
           return ;
         value = (int) SendDlgItemMessage (Window, id, CB_GETCURSEL, 0, 0) ;
         if (value < 0)
           return ;
         if (id == IDC_UNDERLAYPANES)
           s.Panes = value ;
         else
           s.Size = value ;
         break ;

    case IDC_UNDERLAYCONTRAST :
         // ticked: protected (above 10); a value of 10 becomes 30, any other stays until the box is unticked
         if (IsDlgButtonChecked (Window, IDC_UNDERLAYCONTRAST) != BST_CHECKED)
           s.MinContrast = 10 ;
         else if (s.MinContrast <= 10)
           s.MinContrast = 30 ;
         break ;

    case IDC_UNDERLAYHIDE :
         s.HideRenderWindow = IsDlgButtonChecked (Window, IDC_UNDERLAYHIDE) == BST_CHECKED ? 1 : 0 ;
         break ;

    case IDC_UNDERLAYLINE :
         if (code == EN_KILLFOCUS)
           SetField (id, IDC_UNDERLAYLINESPIN, s.Line) ;
         if (code != EN_CHANGE || !FieldValue (id, 100, &s.Line))
           return ;
         break ;

    case IDC_UNDERLAYFADE :
         if (code == EN_KILLFOCUS)
           SetField (id, IDC_UNDERLAYFADESPIN, s.LineFade) ;
         if (code != EN_CHANGE || !FieldValue (id, 10, &s.LineFade))
           return ;
         break ;

    case IDC_UNDERLAYMORE :
         Fold () ;
         return ;

    case IDC_UNDERLAYDEFAULTS :
         RestoreDefaults () ;
         return ;

    default :
         if (id < IDC_UNDERLAYPOSITION || id >= IDC_UNDERLAYPOSITION + UnderlayPositionCount)
           return ;
         s.Position = id - IDC_UNDERLAYPOSITION ;
         break ;
  }
  if (!UnderlaySameSettings (s, UnderlayCurrent ()))
    Change (s) ;
}

// One of the nine buttons, its frame being there already: a mark where the picture stands, in place of the button's text,
// which is its name for a screen reader.
void DrawMark (HWND button, HDC dc, int position)
{
  RECT r ;
  bool chosen = SendMessage (button, BM_GETCHECK, 0, 0) == BST_CHECKED ;
  int color = !IsWindowEnabled (button) ? COLOR_GRAYTEXT : chosen ? COLOR_HIGHLIGHT : COLOR_BTNTEXT ;

  GetClientRect (button, &r) ;
  int side = r.bottom ;
  if (GetFocus () == button && (SendMessage (button, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0)
  {
    RECT focus = r ;
    InflateRect (&focus, -side / 9, -side / 9) ;
    DrawFocusRect (dc, &focus) ;
  }
  InflateRect (&r, -side / 5, -side / 5) ;
  RECT mark = UnderlayPositionMark (position, r, side / 4) ;
  FillRect (dc, &mark, GetSysColorBrush (color)) ;
}

INT_PTR CALLBACK SmallWindowProc (HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
    {
         UnderlayKeys keys = ReadUnderlayKeys (WindowKeys) ;
         Window = dlg ;
         for (int i = 0 ; i < PaneCount ; i++)
           SendDlgItemMessage (dlg, IDC_UNDERLAYPANES, CB_ADDSTRING, 0, (LPARAM) PaneRows [i]) ;
         for (int i = 0 ; i < SizeCount ; i++)
           SendDlgItemMessage (dlg, IDC_UNDERLAYSIZE, CB_ADDSTRING, 0, (LPARAM) SizeRows [i]) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYSTRENGTH, TBM_SETRANGE, FALSE, MAKELPARAM (0, 100)) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYSTRENGTH, TBM_SETPAGESIZE, 0, 10) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYLINESPIN, UDM_SETRANGE32, 0, 100) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYFADESPIN, UDM_SETRANGE32, 0, 10) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYLINE, EM_LIMITTEXT, 3, 0) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYFADE, EM_LIMITTEXT, 2, 0) ;
         More = keys.count (WindowMore) != 0 && keys [WindowMore] != 0 ;
         StrengthDue = false ;
         Fill () ;
         LayOut () ;
         PlaceWindow (keys) ;
         return (TRUE) ;
    }

    case WM_COMMAND :
         if (LOWORD (wParam) == IDCANCEL)
           DestroyWindow (dlg) ;
         else if (Window != NULL && !Filling)
           Command (LOWORD (wParam), HIWORD (wParam)) ;
         return (TRUE) ;

    case WM_HSCROLL :
         // The percentage follows the slider at once. The picture follows from a timer, which takes the place that the
         // slider has by then: so the slider never waits, and the panes are painted between two steps.
         ShowPercent () ;
         if (LOWORD (wParam) == TB_ENDTRACK)
           TakeStrength (true) ;
         else if (!StrengthDue)
           StrengthDue = SetTimer (dlg, StrengthTimer, StrengthPause, NULL) != 0 ;
         return (TRUE) ;

    case WM_TIMER :
         TakeStrength (wParam == StoreTimer) ;
         return (TRUE) ;

    case WM_NOTIFY :
    {
         const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *) lParam ;
         int position = (int) draw->hdr.idFrom - IDC_UNDERLAYPOSITION ;
         if (draw->hdr.code != NM_CUSTOMDRAW || position < 0 || position >= UnderlayPositionCount)
           break ;
         if (draw->dwDrawStage == CDDS_PREPAINT)
           DrawMark (draw->hdr.hwndFrom, draw->hdc, position) ;
         SetWindowLongPtr (dlg, DWLP_MSGRESULT, draw->dwDrawStage == CDDS_PREPAINT ? CDRF_SKIPDEFAULT : CDRF_DODEFAULT) ;
         return (TRUE) ;
    }

    case WM_EXITSIZEMOVE :
         StorePlace () ;
         break ;

    case WM_DPICHANGED :
         PostMessage (dlg, LayOutMessage, 0, 0) ;
         break ;

    case WM_ACTIVATE :
         if (LOWORD (wParam) != WA_INACTIVE)
           PostMessage (dlg, FocusMessage, 0, 0) ;
         break ;

    case LayOutMessage :
         LayOut () ;
         return (TRUE) ;

    case FocusMessage :
         KeepFocus () ;
         return (TRUE) ;

    case WM_DESTROY :
         // (a window whose controls could not all be made goes before it was ever set up)
         if (Window == NULL)
           break ;
         StorePlace () ;
         TakeStrength (true) ;
         Window = NULL ;
         break ;
  }
  return (FALSE) ;
}

void OpenWindow (void)
{
  if (Window == NULL)
  {
    Filling = true ;
    if (CreateDialogParam (hInstance, MAKEINTRESOURCE (IDD_UNDERLAY), main_window, SmallWindowProc, 0) == NULL)
      return ;
  }
  ShowWindow (Window, SW_SHOW) ;
  // (from whichever of the program's windows has the keyboard: they all belong to this thread)
  SetActiveWindow (Window) ;
}

}
// end of the anonymous namespace

void UnderlayMenus (void)
{
  UnderlaySettings s = UnderlayCurrent () ;
  bool hc = UnderlayHighContrast () ;

  if (hMenuBar != NULL)
    MarkMenu (hMenuBar, s, hc) ;
  if (hPopupMenus != NULL)
    MarkMenu (hPopupMenus, s, hc) ;
  if (Window != NULL)
    Fill () ;
}

void UnderlayPeekMenu (bool InMenuLoop)
{
  bool enabled = !InMenuLoop || UnderlayPeekAvailable () ;
  HMENU shown = main_window != NULL ? GetMenu (main_window) : NULL ;

  if (hMenuBar != NULL)
    EnablePeek (hMenuBar, enabled) ;
  if (hPopupMenus != NULL)
    EnablePeek (hPopupMenus, enabled) ;
  if (shown != NULL && shown != hMenuBar)
    EnablePeek (shown, enabled) ;
}

bool UnderlayWindowMessage (MSG *Message)
{
  if (Window == NULL || Message == NULL || (Message->hwnd != Window && !IsChild (Window, Message->hwnd)))
    return (false) ;
  if (TypedAstray (Message))
    return (true) ;
  if (Message->message == WM_KEYDOWN || Message->message == WM_SYSKEYDOWN)
  {
    UINT key = (UINT) Message->wParam ;
    int position = GetDlgCtrlID (Message->hwnd) - IDC_UNDERLAYPOSITION ;
    // the accelerators of the main window are applied by the caller, the keys of the editor's commands here
    if (UnderlayKeyOfProgram (key, GetKeyState (VK_CONTROL) < 0))
      return (EditBesideKey (key)) ;
    // The arrow keys move among the nine buttons as they stand. (The dialog manager would take them for one row.) The
    // button that gets the keyboard reports it as a click, which applies its position.
    if (Message->message == WM_KEYDOWN && position >= 0 && position < UnderlayPositionCount && key >= VK_LEFT && key <= VK_DOWN)
    {
      position = UnderlayPositionMoved (position, key) ;
      CheckRadioButton (Window, IDC_UNDERLAYPOSITION, IDC_UNDERLAYPOSITION + UnderlayPositionCount - 1,
                        IDC_UNDERLAYPOSITION + position) ;
      SendMessage (Window, WM_CHANGEUISTATE, MAKEWPARAM (UIS_CLEAR, UISF_HIDEFOCUS), 0) ;
      SetFocus (GetDlgItem (Window, IDC_UNDERLAYPOSITION + position)) ;
      Command (IDC_UNDERLAYPOSITION + position, BN_CLICKED) ;
      return (true) ;
    }
  }
  return (IsDialogMessage (Window, Message) != FALSE) ;
}

void UnderlayWindowTick (void)
{
  if (Window != NULL)
    ShowSight () ;
}

void UnderlayCommand (UINT Id)
{
  UnderlaySettings s = UnderlayCurrent () ;

  switch (Id)
  {
    case CM_UNDERLAYOFF :
    case CM_UNDERLAYEDITOR :
    case CM_UNDERLAYMESSAGES :
    case CM_UNDERLAYBOTH :
         s.Panes = (int) (Id - CM_UNDERLAYOFF) ;
         break ;

    case CM_UNDERLAYHIDEWINDOW :
         s.HideRenderWindow = s.HideRenderWindow ? 0 : 1 ;
         break ;

    case CM_UNDERLAYSETTINGS :
         OpenWindow () ;
         return ;

    default :
         return ;
  }
  UnderlayApply (s) ;
  UnderlayMenus () ;
}

}
// end of namespace povwin
