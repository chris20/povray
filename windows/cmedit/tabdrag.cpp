//******************************************************************************
///
/// @file windows/cmedit/tabdrag.cpp
///
/// Dragging an editor tab to a new place in the standard tab control.
/// PROTOTYPE, round 4 (24 Nov 2026).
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

#include "cmedit.h"
#include "cscintilla.h"
#include "editorinterface.h"
#include "tabdrag.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"

#include <windowsx.h>

// How it works. The standard tab control has no drag support of its own, but it gives everything needed: TCM_HITTEST
// and TCM_GETITEMRECT for where each tab is, and its up-down child for scrolling a one-row strip. A press on a file tab
// is held back from the control while this loop takes the mouse capture and reads the thread's messages itself, as
// DragDetect and the list-view header's column drag do. A release within the drag distance is a plain click: the
// control is then given the press and the release, and selects the tab as it always did. Past the drag distance it is
// a drag: the place the tab would land is shown by a thin bar at the edge of the tab under the pointer; releasing the
// button moves the tab (MoveEditorTab) and selects it; Escape, the right button or a lost capture cancel. Nothing
// moves while the pointer moves, and the tab is selected only at the end: with several rows of tabs (TCS_MULTILINE,
// POV-Ray's default) the control moves the selected tab's row next to the page, so selecting on the press, or moving
// tabs live, would rearrange the rows under the pointer. A bar over a still strip is steadier.
//
// Learned from (no code taken): Notepad++ and most browsers move tabs by dragging, with the tab sliding live in a one-row
// strip, and keep Ctrl+Shift+PageUp / PageDown for moving the current tab one place (browsers, Notepad++ 8.x); the
// list-view header control's column drag shows an insertion bar rather than moving the columns live. Our bar follows
// the header's way because of the multi-row strip.

TabDragResult           LastTabDrag ;

static inline int IMin (int a, int b) { return (a < b ? a : b) ; }
static inline int IMax (int a, int b) { return (a > b ? a : b) ; }

static bool             DragActive ;
static bool             CaptureLost ;
static HWND             hMark ;
static const char       MarkClass [] = "POVEditTabDropMark" ;

extern HINSTANCE        hInstance ;
extern WNDPROC          OldTabWndProc ;

bool TabDragActive (void)
{
  return (DragActive) ;
}

void TabDragCaptureChanged (HWND NewCapture)
{
  if (DragActive && NewCapture != NULL)
    CaptureLost = true ;
}

//------------------------------------------------------------------------------------------------------------------------
// geometry

static HWND UpDownOf (HWND Tab)
{
  HWND h = FindWindowEx (Tab, NULL, UPDOWN_CLASS, NULL) ;
  return (h != NULL && IsWindowVisible (h) ? h : NULL) ;
}

// the part of the strip in which tabs can be seen: to the left of the up-down control when there is one
static int VisibleRight (HWND Tab)
{
  RECT        client ;
  RECT        ud ;
  HWND        updown = UpDownOf (Tab) ;

  GetClientRect (Tab, &client) ;
  if (updown == NULL)
    return (client.right) ;
  GetWindowRect (updown, &ud) ;
  MapWindowPoints (NULL, Tab, (POINT *) &ud, 2) ;
  return (ud.left) ;
}

int TabDropTargetAt (HWND Tab, POINT Client, int Fixed)
{
  TCHITTESTINFO ht ;
  RECT          r ;
  int           count = TabCtrl_GetItemCount (Tab) ;
  int           right = VisibleRight (Tab) ;
  int           best = -1 ;
  int           bestDistance = 0 ;

  if (count <= 0)
    return (-1) ;
  ht.pt = Client ;
  ht.flags = 0 ;
  int hit = TabCtrl_HitTest (Tab, &ht) ;
  if (hit >= 0)
    return (hit >= Fixed ? hit : -1) ;
  // between tabs, past the end of a row, or a little above or below the strip: the nearest tab of the nearest row.
  // More than one tab height away from the strip is no target at all (the drop is cancelled).
  for (int i = 0 ; i < count ; i++)
  {
    if (!TabCtrl_GetItemRect (Tab, i, &r) || r.right <= 0 || r.left >= right)
      continue ;                                    // scrolled out of a one-row strip
    int height = r.bottom - r.top ;
    int dy = Client.y < r.top ? r.top - Client.y : Client.y >= r.bottom ? Client.y - r.bottom + 1 : 0 ;
    if (dy > height)
      continue ;
    int dx = Client.x < r.left ? r.left - Client.x : Client.x >= r.right ? Client.x - r.right + 1 : 0 ;
    int distance = dy * 4096 + dx ;                 // the row first, then along it
    if (best < 0 || distance < bestDistance)
    {
      best = i ;
      bestDistance = distance ;
    }
  }
  return (best >= Fixed ? best : -1) ;
}

bool TabScrollBy (HWND Tab, int Direction)
{
  HWND        updown = UpDownOf (Tab) ;
  int         low = 0 ;
  int         high = 0 ;

  if (updown == NULL || Direction == 0)
    return (false) ;
  SendMessage (updown, UDM_GETRANGE32, (WPARAM) &low, (LPARAM) &high) ;
  int pos = (int) SendMessage (updown, UDM_GETPOS32, 0, NULL) ;
  int next = pos + (Direction < 0 ? -1 : 1) ;
  if (next < IMin (low, high) || next > IMax (low, high))
    return (false) ;
  // what a click on the arrows does: the tab control scrolls on WM_HSCROLL with the new first tab in the high word
  SendMessage (Tab, WM_HSCROLL, MAKEWPARAM (SB_THUMBPOSITION, next), (LPARAM) updown) ;
  SendMessage (updown, UDM_SETPOS32, 0, next) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the insertion bar: a small child window of the tab control, so the control's own painting never has to know of it

static LRESULT CALLBACK MarkWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  if (message == WM_NCHITTEST)
    return (HTTRANSPARENT) ;
  return (DefWindowProc (hWnd, message, wParam, lParam)) ;
}

static void ShowMark (HWND Tab, int From, int To)
{
  RECT        r ;

  if (To < 0 || To == From || !TabCtrl_GetItemRect (Tab, To, &r))
  {
    if (hMark != NULL)
      ShowWindow (hMark, SW_HIDE) ;
    return ;
  }
  if (hMark == NULL)
  {
    WNDCLASSEX wc ;
    memset (&wc, 0, sizeof (wc)) ;
    wc.cbSize = sizeof (wc) ;
    wc.lpfnWndProc = MarkWndProc ;
    wc.hInstance = hInstance ;
    wc.hbrBackground = (HBRUSH) (COLOR_HIGHLIGHT + 1) ;
    wc.lpszClassName = MarkClass ;
    RegisterClassEx (&wc) ;                         // a second registration fails harmlessly
    hMark = CreateWindowEx (0, MarkClass, "", WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS, 0, 0, 1, 1, Tab, NULL, hInstance, NULL) ;
    if (hMark == NULL)
      return ;
  }
  int dpi = DpiForWindowOrSystem (Tab) ;
  int w = IMax (2, ScaleForDpi (3, dpi)) ;
  int x = To > From ? r.right : r.left ;            // the side the dragged tab will be on
  x = IMax (0, IMin (x - w / 2, VisibleRight (Tab) - w)) ;
  SetWindowPos (hMark, HWND_TOP, x, r.top, w, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW) ;
  UpdateWindow (hMark) ;
}

static void HideMark (void)
{
  if (hMark != NULL)
  {
    DestroyWindow (hMark) ;
    hMark = NULL ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// the loop

static POINT ToTabClient (HWND Tab, const MSG &msg)
{
  POINT pt = { GET_X_LPARAM (msg.lParam), GET_Y_LPARAM (msg.lParam) } ;
  if (msg.hwnd != Tab && msg.hwnd != NULL)
    MapWindowPoints (msg.hwnd, Tab, &pt, 1) ;
  return (pt) ;
}

bool TabDragTrack (HWND Tab, int FromTab, POINT Start, int Fixed, WPARAM DownWParam, LPARAM DownLParam)
{
  int         dpi = DpiForWindowOrSystem (Tab) ;
  int         cx = IMax (1, SystemMetricForDpi (SM_CXDRAG, dpi)) ;
  int         cy = IMax (1, SystemMetricForDpi (SM_CYDRAG, dpi)) ;
  int         edge = ScaleForDpi (16, dpi) ;        // the scroll zone at each end of a one-row strip
  bool        dragging = false ;
  bool        done = false ;
  bool        moved = false ;
  bool        click = false ;
  int         target = -1 ;
  MSG         up = {} ;
  POINT       last = Start ;
  DWORD       lastScroll = 0 ;
  MSG         msg ;

  if (DragActive || Tab == NULL)
    return (false) ;
  LastTabDrag.From = FromTab ;
  LastTabDrag.To = -1 ;
  LastTabDrag.Dragged = false ;
  LastTabDrag.Cancelled = false ;
  LastTabDrag.Scrolls = 0 ;
  DragActive = true ;
  CaptureLost = false ;
  SetCapture (Tab) ;
  HWND tooltip = TabCtrl_GetToolTips (Tab) ;

  while (!done)
  {
    if (CaptureLost || GetCapture () != Tab)
    {
      LastTabDrag.Cancelled = true ;
      break ;
    }
    if (!PeekMessage (&msg, NULL, 0, 0, PM_REMOVE))
    {
      // nothing waiting: scroll a one-row strip while the pointer rests at either end, then wait a little
      if (dragging && UpDownOf (Tab) != NULL && GetTickCount () - lastScroll >= 250)
      {
        int direction = last.x < edge ? -1 : last.x >= VisibleRight (Tab) - edge ? 1 : 0 ;
        if (direction != 0 && TabScrollBy (Tab, direction))
        {
          LastTabDrag.Scrolls++ ;
          lastScroll = GetTickCount () ;
          target = TabDropTargetAt (Tab, last, Fixed) ;
          ShowMark (Tab, FromTab, target) ;
        }
      }
      MsgWaitForMultipleObjects (0, NULL, FALSE, 50, QS_ALLINPUT) ;
      continue ;
    }
    switch (msg.message)
    {
      case WM_QUIT :
           PostQuitMessage ((int) msg.wParam) ;     // for the outer loop
           LastTabDrag.Cancelled = true ;
           done = true ;
           break ;

      case WM_MOUSEMOVE :
           last = ToTabClient (Tab, msg) ;
           if ((msg.wParam & MK_LBUTTON) == 0)
           {
             // the release was missed (it happened outside, before the capture): end as a release here
             click = !dragging ;
             up = msg ;
             up.message = WM_LBUTTONUP ;
             done = true ;
             break ;
           }
           if (!dragging && (abs (last.x - Start.x) > cx / 2 || abs (last.y - Start.y) > cy / 2))
           {
             dragging = true ;                      // the drag rectangle is centred on the press, as DragDetect's is
             LastTabDrag.Dragged = true ;
             if (tooltip != NULL)
               SendMessage (tooltip, TTM_POP, 0, 0) ;
           }
           if (dragging)
           {
             target = TabDropTargetAt (Tab, last, Fixed) ;
             ShowMark (Tab, FromTab, target) ;
             SetCursor (LoadCursor (NULL, target >= 0 ? IDC_ARROW : IDC_NO)) ;
           }
           break ;

      case WM_LBUTTONUP :
           last = ToTabClient (Tab, msg) ;
           if (dragging)
             target = TabDropTargetAt (Tab, last, Fixed) ;
           else
           {
             click = true ;
             up = msg ;
           }
           done = true ;
           break ;

      case WM_RBUTTONDOWN :
      case WM_MBUTTONDOWN :
           LastTabDrag.Cancelled = true ;
           done = true ;
           break ;

      case WM_KEYDOWN :
      case WM_SYSKEYDOWN :
           if (msg.wParam == VK_ESCAPE)
           {
             LastTabDrag.Cancelled = true ;
             done = true ;
           }
           break ;                                  // other keys are dropped while the button is held

      case WM_KEYUP :
      case WM_SYSKEYUP :
      case WM_CHAR :
      case WM_SYSCHAR :
      case WM_DEADCHAR :
      case WM_SYSDEADCHAR :
           break ;

      default :
           TranslateMessage (&msg) ;
           DispatchMessage (&msg) ;
           break ;
    }
  }

  DragActive = false ;
  if (GetCapture () == Tab)
    ReleaseCapture () ;
  HideMark () ;
  if (click && !LastTabDrag.Cancelled)
  {
    // a plain click: the control gets the press and the release now, and selects the tab as it always did
    CallWindowProc (OldTabWndProc, Tab, WM_LBUTTONDOWN, DownWParam, DownLParam) ;
    CallWindowProc (OldTabWndProc, Tab, WM_LBUTTONUP, up.wParam, up.lParam) ;
    return (false) ;
  }
  if (dragging && !LastTabDrag.Cancelled && target >= 0 && target != FromTab)
  {
    moved = MoveEditorTab (FromTab, target) ;
    if (moved)
      LastTabDrag.To = target ;
  }
  if (dragging && !LastTabDrag.Cancelled && target >= 0)
  {
    // the dragged tab becomes the current one, as a press on it would have made it (only now, after the move, so a
    // strip of several rows re-flows once, not under the pointer while it moves)
    TabCtrl_SetCurSel (Tab, moved ? target : FromTab) ;
    TabIndexChanged () ;
  }
  return (moved) ;
}
