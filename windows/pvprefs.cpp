//******************************************************************************
///
/// @file windows/pvprefs.cpp
///
/// The windows with the program's settings (pvprefs.h).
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

// The window stays open beside the main window while the user works and renders: it is a dialog without a message loop of its
// own, and the main message loop gives it its messages (PreferencesMessage). It has a list of pages at the left, and at the
// right the page chosen. There is no OK and no Cancel: every change applies at once. While there are words in the field above
// the list of pages, the settings that they find stand in place of the page.
//
// A page is a dialog within the window. It is made when it is shown for the first time, from the table of settings
// (pvprefsdata.h) with a template in memory; where everything stands is worked out by pvprefslayout.h, and again when the
// window is made wider. Lists with their buttons are dialogs of their own within the page (pvprefsparts.h). What a control
// shows and sets is in pvprefsvalues.h, so that nothing here knows a setting by its name. While a page is shown it follows
// what happens elsewhere: a command of a menu, a settings file that is saved in the editor.

#define POVWIN_FILE

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <htmlhelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvbeside.h"
#include "pvcommands.h"
#include "pvdpi.h"
#include "pvedit.h"
#include "pvhitlist.h"
#include "pvprefs.h"
#include "pvprefsdata.h"
#include "pvprefslayout.h"
#include "pvprefsparts.h"
#include "pvprefsvalues.h"
#include "pvsearch.h"
#include "pvunderlaygui.h"
#include "cmedit/options.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern HWND             main_window ;
extern HH_AKLINK        hh_aklink ;
extern char             engineHelpPath [_MAX_PATH] ;

static_assert (ppCount == CM_LASTPREFSPAGE - CM_FIRSTPREFSPAGE + 1 && ppTools == CM_PREFSTOOLS - CM_FIRSTPREFSPAGE,
               "the pages of the Preferences and the numbers of their entries") ;

namespace
{

// the places in the window, in dialog units
const int               Edge = 7 ;
const int               ListWidth = 112 ;           // of the list of pages
const int               ListLine = 11 ;             // the height of a page's name in it ...
const int               ListGap = 5 ;               // ... and the space above a group of them
const int               NameHeight = 13 ;           // of the name of the page
const int               SearchHeight = 13 ;         // of the field for the search
const int               SearchSpace = 4 ;           // below it
const int               ButtonHeight = 14 ;
const int               CloseWidth = 50 ;
const int               RestoreWidth = 140 ;
const int               AreaLeft = Edge + ListWidth + 2 * Edge ;
const int               AreaTop = Edge + NameHeight + Edge ;
const int               BottomHeight = Edge + ButtonHeight + Edge ;
const int               LeastHeight = 230 ;         // of the inside of the window
const int               FirstHeight = 340 ;

const int               MostHits = 14 ;             // of a search

// its timers, and how long each waits (ms)
const UINT_PTR          FollowTimer = 1 ;           // what is shown follows what is set elsewhere
const UINT              FollowPause = 250 ;
const UINT_PTR          TypedTimer = 2 ;            // the typing rests: the number is taken
const UINT              TypedPause = 400 ;
const UINT_PTR          StrengthTimer = 3 ;         // the picture takes the strength the slider shows
const UINT              StrengthPause = 10 ;
const UINT_PTR          StoreTimer = 4 ;            // the slider rests: the strength is stored
const UINT              StorePause = 500 ;

// what it sends itself
const UINT              RebuildMessage = WM_APP + 1 ; // the scale is another: the pages are made again
const UINT              OpenFileMessage = WM_APP + 2 ; // it closes, and FileToOpen opens in the editor
const UINT              FocusMessage = WM_APP + 3 ; // the keyboard is back
const UINT              OpenHitMessage = WM_APP + 4 ; // wParam is the hit of the search that was clicked

const char              IniSection [] = "Preferences" ; // where it stands and the page shown last, in pvengine.ini

struct PageWindow
{
  HWND                  Dialog ;                    // NULL: not made yet
  std::vector<PrefPiece> Pieces ;
  std::map<int, HWND>   Parts ;                     // the dialogs within it: the number of the control, the window
  int                   Width ;                     // it was worked out for, in dialog units
  int                   Height ;                    // of all that is on it, in dialog units
  int                   Top ;                       // how far it is scrolled down, in pixels
} ;

HWND                    Window ;                    // NULL while it is closed
PageWindow              Pages [ppCount] ;
int                     Current = -1 ;              // the page that is shown
bool                    Filling ;                   // the controls are being set from the values: what they report changes nothing
int                     Typed ;                     // the field with a number that was typed and is not taken yet; or 0
bool                    StrengthDue ;               // the slider was moved, and StrengthTimer runs
bool                    StoreDue ;                  // the picture has the slider's strength, and it is not stored yet
int                     Marked = -1 ;               // the row with a frame around it, because the user was led to it; -1: none
RECT                    MarkedPlace ;               // that frame on the page, in pixels from its top
HWND                    LastFocus ;                 // (seen by ShowFocus)
std::string             FileToOpen ;
FindIndex               Settings ;                  // what the search looks in
std::vector<int>        Found ;                     // what it has found there
bool                    Searching ;                 // it is shown in place of the page
HitList                 Hits ;
HFONT                   TitleFont ;                 // of the titles of groups
HFONT                   NameFont ;                  // of the name of the page
std::unique_ptr<PrefFonts> Fonts ;

// ---- small things ------------------------------------------------------------------------------------------------------

int Dpi (void)
{
  return (DpiForWindowOrSystem (Window)) ;
}

HFONT WindowFont (void)
{
  return ((HFONT) SendMessage (Window, WM_GETFONT, 0, 0)) ;
}

HFONT FontFrom (HFONT font, int weight, int percent)
{
  LOGFONT lf ;

  GetObject (font, sizeof (lf), &lf) ;
  lf.lfWeight = weight ;
  lf.lfHeight = MulDiv (lf.lfHeight, percent, 100) ;
  lf.lfWidth = 0 ;
  return (CreateFontIndirect (&lf)) ;
}

void DropFonts (void)
{
  Fonts.reset () ;
  if (TitleFont != NULL)
    DeleteObject (TitleFont) ;
  if (NameFont != NULL)
    DeleteObject (NameFont) ;
  TitleFont = NameFont = NULL ;
}

// the fonts for the scale of the monitor that the window is on
void MakeFonts (void)
{
  DropFonts () ;
  TitleFont = FontFrom (WindowFont (), FW_BOLD, 100) ;
  NameFont = FontFrom (WindowFont (), FW_BOLD, 140) ;
  Fonts.reset (new PrefFonts (WindowFont (), TitleFont)) ;
  SendDlgItemMessage (Window, IDC_PREFS_NAME, WM_SETFONT, (WPARAM) NameFont, TRUE) ;
  Hits.Attach (GetDlgItem (Window, IDC_PREFS_HITS), WindowFont (), TitleFont, Dpi ()) ;
}

int ClientHeight (HWND window)
{
  RECT r ;

  GetClientRect (window, &r) ;
  return (r.bottom) ;
}

bool HasText (HWND control, const std::string &text)
{
  std::vector<char> shown (GetWindowTextLength (control) + 2) ;

  GetWindowText (control, &shown [0], (int) shown.size ()) ;
  return (text == &shown [0]) ;
}

int ReadNumber (const char *name, int otherwise)
{
  char text [32] ;

  GetHKCU (IniSection, name, "", text, sizeof (text)) ;
  return (*text != '\0' ? atoi (text) : otherwise) ;
}

// ---- the template of a page --------------------------------------------------------------------------------------------

// A dialog template in memory (DLGTEMPLATEEX and DLGITEMTEMPLATEEX of the Windows SDK): numbers of 16 bits, each control
// beginning at a multiple of 32 bits.
class PageTemplate
{
public:
  PageTemplate (int width, int height)
  {
    Word (1) ;                                      // version
    Word (0xffff) ;                                 // extended
    Long (0) ;                                      // help
    Long (WS_EX_CONTROLPARENT) ;
    Long (DS_SETFONT | DS_FIXEDSYS | DS_CONTROL | WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL) ;
    Word (0) ;                                      // the number of controls (Control counts them)
    Word (0) ;
    Word (0) ;
    Word (width) ;
    Word (height) ;
    Word (0) ;                                      // no menu, the usual class, no title
    Word (0) ;
    Word (0) ;
    Word (8) ;                                      // the font of all dialogs of the program
    Word (FW_NORMAL) ;
    Word (MAKEWORD (FALSE, DEFAULT_CHARSET)) ;
    Text ("MS Shell Dlg") ;
  }

  void Control (const char *windowClass, DWORD style, const std::string &text, const PrefPiece &place, int height)
  {
    if ((m_Words.size () & 1) != 0)
      Word (0) ;
    Long (0) ;
    Long (0) ;
    Long (style | WS_CHILD | WS_VISIBLE) ;
    Word (place.X) ;
    Word (place.Y) ;
    Word (place.Width) ;
    Word (height) ;
    Long (place.Id) ;
    Text (windowClass) ;
    Text (text.c_str ()) ;
    Word (0) ;
    m_Words [8]++ ;
  }

  const DLGTEMPLATE *Template (void) const
  {
    return ((const DLGTEMPLATE *) &m_Words [0]) ;
  }

private:
  void Word (int value)
  {
    m_Words.push_back ((WORD) value) ;
  }

  void Long (DWORD value)
  {
    m_Words.push_back (LOWORD (value)) ;
    m_Words.push_back (HIWORD (value)) ;
  }

  void Text (const char *text)
  {
    std::vector<WCHAR> wide (MultiByteToWideChar (CP_ACP, 0, text, -1, NULL, 0)) ;

    MultiByteToWideChar (CP_ACP, 0, text, -1, &wide [0], (int) wide.size ()) ;
    m_Words.insert (m_Words.end (), wide.begin (), wide.end ()) ;
  }

  std::vector<WORD>     m_Words ;
} ;

// (the height of a list that drops down is the one it has then)
int PieceHeight (const PrefPiece &p)
{
  return (p.Kind == peCombo ? 10 * p.Height : p.Height) ;
}

void AddControl (PageTemplate &page, const PrefPiece &p)
{
  const PrefRow         &row = PrefRows [p.Row] ;
  // the arrow keys go from one choice to the next, and not to what follows them; Tab stops once in each group
  const DWORD           group = p.Choice > 0 ? 0 : WS_GROUP ;
  const DWORD           stop = p.Choice > 0 ? 0 : WS_TABSTOP ;
  const DWORD           lines = p.Height > 10 ? BS_MULTILINE | BS_TOP : 0 ;

  switch (p.Kind)
  {
    case peTitle :
    case peSentence :
         page.Control ("STATIC", SS_LEFT | SS_NOPREFIX | group, p.Text, p, p.Height) ;
         break ;

    case peLabel :
         page.Control ("STATIC", SS_LEFT | group, p.Text, p, p.Height) ;
         break ;

    case peCheck :
         page.Control ("BUTTON", BS_AUTOCHECKBOX | group | stop | lines, p.Text, p, p.Height) ;
         break ;

    case peRadio :
         page.Control ("BUTTON", BS_AUTORADIOBUTTON | group | stop | lines, p.Text, p, p.Height) ;
         break ;

    case peCombo :
         page.Control ("COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL | group | stop, "", p, PieceHeight (p)) ;
         break ;

    case peEdit :
         page.Control ("EDIT", ES_AUTOHSCROLL | WS_BORDER | group | stop | (row.Low >= 0 ? ES_NUMBER : 0), "", p, p.Height) ;
         break ;

    case peArrows :
         page.Control (UPDOWN_CLASS, UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_AUTOBUDDY | UDS_ARROWKEYS | UDS_NOTHOUSANDS, "", p, p.Height) ;
         break ;

    case peSlider :
         page.Control (TRACKBAR_CLASS, TBS_HORZ | TBS_BOTH | TBS_NOTICKS | group | stop, "", p, p.Height) ;
         break ;

    case pePath :
         page.Control ("EDIT", ES_AUTOHSCROLL | ES_READONLY | WS_BORDER | group | stop, "", p, p.Height) ;
         break ;

    case pePercent :
    case peText :
         page.Control ("STATIC", SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS | group, "", p, p.Height) ;
         break ;

    case peButton :
         page.Control ("BUTTON", BS_PUSHBUTTON | group | stop, p.Text, p, p.Height) ;
         break ;

    case pePlace :
         page.Control ("BUTTON", BS_AUTORADIOBUTTON | BS_PUSHLIKE | group | stop, UnderlayPositionName (p.Choice), p, p.Height) ;
         break ;

    case pePart :
         break ;                                    // (a dialog of its own)
  }
}

// ---- the places on a page ----------------------------------------------------------------------------------------------

// where the pages stand in the window
RECT AreaPlace (void)
{
  RECT r ;

  GetClientRect (Window, &r) ;
  r.left = Fonts->AcrossToPixels (AreaLeft) ;
  r.top = Fonts->DownToPixels (AreaTop) ;
  r.right = std::max<LONG> (r.right - Fonts->AcrossToPixels (Edge), r.left + 1) ;
  r.bottom = std::max<LONG> (r.bottom - Fonts->DownToPixels (BottomHeight), r.top + 1) ;
  return (r) ;
}

int ScrollBarWidth (void)
{
  return (SystemMetricForDpi (SM_CXVSCROLL, Dpi ())) ;
}

// How wide a page can be, in dialog units. The room for a scroll bar is always left, so that a page is as wide with it as
// without.
int RoomForPage (void)
{
  RECT area = AreaPlace () ;

  return (std::max<int> (PrefPageWidth, (area.right - area.left - ScrollBarWidth ()) * 4 / Fonts->AcrossToPixels (4) - 2)) ;
}

// the size of a dialog in pvengine.rc, in dialog units
void PartSize (int dialog, int *width, int *height)
{
  HRSRC resource = FindResource (hInstance, MAKEINTRESOURCE (dialog), RT_DIALOG) ;
  const WORD *words = resource != NULL ? (const WORD *) LockResource (LoadResource (hInstance, resource)) : NULL ;

  // (behind version, signature, help, two styles, the number of controls, and the place)
  *width = words != NULL ? words [11] : 10 ;
  *height = words != NULL ? words [12] : 10 ;
}

void WorkOut (int number, PageWindow &page)
{
  PrefScreen screen ;

  screen.Measure = [] (const std::string &text, bool bold, int width, int *across, int *down)
  {
    Fonts->Measure (text, bold, width, across, down) ;
  } ;
  screen.PartSize = PartSize ;
  screen.Choices = [] (const PrefRow &row) { return (PrefChoices (row)) ; } ;
  screen.Shown = PrefShown ;
  page.Width = RoomForPage () ;
  page.Height = PrefLayOut (number, page.Width, screen, page.Pieces) ;
}

HWND ControlOf (const PageWindow &page, const PrefPiece &piece)
{
  std::map<int, HWND>::const_iterator part = page.Parts.find (piece.Id) ;

  return (part != page.Parts.end () ? part->second : GetDlgItem (page.Dialog, piece.Id)) ;
}

void SetScrollBar (PageWindow &page)
{
  SCROLLINFO info = { sizeof (info), SIF_PAGE | SIF_RANGE | SIF_POS } ;

  info.nPage = ClientHeight (page.Dialog) ;
  info.nMax = std::max (0, Fonts->DownToPixels (page.Height) - 1) ;
  page.Top = std::max (0, std::min (page.Top, info.nMax + 1 - (int) info.nPage)) ;
  info.nPos = page.Top ;
  SetScrollInfo (page.Dialog, SB_VERT, &info, TRUE) ;
}

// everything on a page put where it belongs
void PlacePieces (PageWindow &page)
{
  SetScrollBar (page) ;
  for (const PrefPiece &p : page.Pieces)
  {
    HWND control = ControlOf (page, p) ;
    int left = Fonts->AcrossToPixels (p.X) ;
    int top = Fonts->DownToPixels (p.Y) ;
    if (p.Kind == peArrows)
      SendMessage (control, UDM_SETBUDDY, (WPARAM) GetDlgItem (page.Dialog, p.Id - PrefExtraOffset), 0) ;    // (it goes to its field)
    else
      SetWindowPos (control, NULL, left, top - page.Top, Fonts->AcrossToPixels (p.X + p.Width) - left,
                    Fonts->DownToPixels (p.Y + PieceHeight (p)) - top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS) ;
  }
  InvalidateRect (page.Dialog, NULL, TRUE) ;
}

void ScrollPage (PageWindow &page, int top)
{
  int before = page.Top ;

  page.Top = top ;
  SetScrollBar (page) ;
  if (page.Top != before)
    ScrollWindowEx (page.Dialog, 0, before - page.Top, NULL, NULL, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE) ;
}

// a control's place on its page, in pixels from the top of all that is on it
RECT PlaceOnPage (const PageWindow &page, HWND control)
{
  RECT r ;

  GetWindowRect (control, &r) ;
  MapWindowPoints (NULL, page.Dialog, (POINT *) &r, 2) ;
  OffsetRect (&r, 0, page.Top) ;
  return (r) ;
}

// scrolled as little as shows this place, with a little of what is around it
void ScrollTo (PageWindow &page, const RECT &r)
{
  int space = Fonts->DownToPixels (10) ;
  int height = ClientHeight (page.Dialog) ;

  if (r.top - space < page.Top || r.bottom - r.top + 2 * space > height)
    ScrollPage (page, r.top - space) ;
  else if (r.bottom + space > page.Top + height)
    ScrollPage (page, r.bottom + space - height) ;
}

// ---- values and controls -----------------------------------------------------------------------------------------------

void ShowPercent (HWND page, int id)
{
  std::string text = std::to_string (SendDlgItemMessage (page, id, TBM_GETPOS, 0, 0)) + "%" ;

  if (!HasText (GetDlgItem (page, id + PrefExtraOffset), text))
    SetDlgItemText (page, id + PrefExtraOffset, text.c_str ()) ;
}

// the choices of a list put into it, where they are not those of the table
void FillChoices (HWND control, const std::vector<std::string> &choices)
{
  SendMessage (control, CB_RESETCONTENT, 0, 0) ;
  for (const std::string &choice : choices)
    SendMessage (control, CB_ADDSTRING, 0, (LPARAM) choice.c_str ()) ;
}

// The keyboard cannot stay in a control that has become gray or has gone: then it goes to the next one, or to the list.
void KeepFocus (void)
{
  HWND focus = GetFocus () ;

  if (GetActiveWindow () != Window || (focus != NULL && focus != Window && IsWindowEnabled (focus) && IsWindowVisible (focus)))
    return ;
  if (focus != NULL && IsChild (Window, focus))
    SendMessage (Window, WM_NEXTDLGCTL, 0, FALSE) ;
  focus = GetFocus () ;
  if (focus == NULL || focus == Window || !IsWindowEnabled (focus))
    SendMessage (Window, WM_NEXTDLGCTL, (WPARAM) GetDlgItem (Window, IDC_PREFS_PAGES), TRUE) ;
}

// every control of the page set from the value in effect, where it does not show that already
void Fill (void)
{
  if (Window == NULL || Current < 0)
    return ;
  PageWindow            &page = Pages [Current] ;
  bool                  before = Filling ;

  PrefBeforeReading () ;
  Filling = true ;
  for (const PrefPiece &p : page.Pieces)
  {
    const PrefRow &row = PrefRows [p.Row] ;
    HWND control = ControlOf (page, p) ;
    bool on ;
    switch (p.Kind)
    {
      case peCheck :
      case peRadio :
      case pePlace :
           on = p.Kind == peCheck ? PrefValue (row) != 0 : PrefValue (row) == p.Choice ;
           // (of several choices, Tab goes to the one that is made: Windows sees to that when each of them is told)
           if ((SendMessage (control, BM_GETCHECK, 0, 0) == BST_CHECKED) != on ||
               (p.Kind != peCheck && ((GetWindowLong (control, GWL_STYLE) & WS_TABSTOP) != 0) != on))
             SendMessage (control, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0) ;
           break ;

      case peCombo :
           if (!SendMessage (control, CB_GETDROPPEDSTATE, 0, 0) && SendMessage (control, CB_GETCURSEL, 0, 0) != PrefValue (row))
             SendMessage (control, CB_SETCURSEL, PrefValue (row), 0) ;
           break ;

      case peEdit :
           // (what is being typed stays as it is)
           if (Typed != p.Id && !HasText (control, std::to_string (PrefValue (row))))
             SetWindowText (control, std::to_string (PrefValue (row)).c_str ()) ;
           break ;

      case peSlider :
           // (a slider that is being dragged is ahead of the value)
           if (!StrengthDue && SendMessage (control, TBM_GETPOS, 0, 0) != PrefValue (row))
             SendMessage (control, TBM_SETPOS, TRUE, PrefValue (row)) ;
           ShowPercent (page.Dialog, p.Id) ;
           break ;

      case pePath :
      case peText :
           if (!HasText (control, PrefText (row)))
             SetWindowText (control, PrefText (row).c_str ()) ;
           break ;

      case pePart :
           OptionsPartRefresh (control) ;
           continue ;

      case peTitle :
      case peSentence :
           continue ;
    }
    if ((IsWindowEnabled (control) != FALSE) != PrefEnabled (row))
      EnableWindow (control, PrefEnabled (row)) ;
  }
  Filling = before ;
  KeepFocus () ;
}

void Apply (const PrefRow &row, int value)
{
  PrefApply (row, value) ;
  Fill () ;
}

// The number typed into a field is taken, if it is one that the setting can have. If not, it stays there as long as the
// field has the keyboard; when it is left, the field shows the value in effect again.
void TakeTyped (bool left)
{
  int                   id = Typed ;
  int                   value ;
  char                  text [32] ;

  KillTimer (Window, TypedTimer) ;
  if (id == 0 || Current < 0)
    return ;
  const PrefRow &row = PrefRows [PrefRowOf (id)] ;
  GetDlgItemText (Pages [Current].Dialog, id, text, sizeof (text)) ;
  if (PrefNumber (text, row.Low, row.High, &value))
  {
    Typed = 0 ;
    Apply (row, value) ;
  }
  else if (left)
  {
    Typed = 0 ;
    Fill () ;
  }
}

// The strength the slider shows taken over by the picture; and stored, when the slider was let go or has rested.
void TakeStrength (bool store)
{
  int value = (int) SendDlgItemMessage (Pages [ppUnderlay].Dialog, pcStrength, TBM_GETPOS, 0, 0) ;

  KillTimer (Window, StrengthTimer) ;
  KillTimer (Window, StoreTimer) ;
  StrengthDue = false ;
  StoreDue = !store ;
  if (store)
    PrefStrengthDone (value) ;
  else
  {
    PrefStrengthDragged (value) ;
    SetTimer (Window, StoreTimer, StorePause, NULL) ;
  }
}

// before the page goes: what is under way is brought to its end
void FinishPage (void)
{
  TakeTyped (true) ;
  if (StrengthDue || StoreDue)
    TakeStrength (true) ;
}

// ---- the frame around the control that the user was led to -------------------------------------------------------------

void Mark (int row, const RECT &place)
{
  Marked = row ;
  MarkedPlace = place ;
  if (Current >= 0 && Pages [Current].Dialog != NULL)
    InvalidateRect (Pages [Current].Dialog, NULL, TRUE) ;
}

void Unmark (void)
{
  RECT none = { 0, 0, 0, 0 } ;

  if (Marked >= 0)
    Mark (-1, none) ;
}

void DrawBackground (HDC dc, const PageWindow &page)
{
  RECT r ;

  GetClientRect (page.Dialog, &r) ;
  FillRect (dc, &r, GetSysColorBrush (COLOR_3DFACE)) ;
  if (Marked < 0)
    return ;
  r = MarkedPlace ;
  OffsetRect (&r, 0, -page.Top) ;
  InflateRect (&r, ScaleForDpi (4, Dpi ()), ScaleForDpi (3, Dpi ())) ;
  for (int i = 0 ; i < ScaleForDpi (2, Dpi ()) ; i++)
  {
    FrameRect (dc, &r, GetSysColorBrush (COLOR_HIGHLIGHT)) ;
    InflateRect (&r, -1, -1) ;
  }
}

// When the keyboard has gone to another control, that one is brought into view, and the frame around the one that the user was
// led to goes.
void ShowFocus (void)
{
  HWND focus = GetFocus () ;
  RECT r, both ;

  if (focus == LastFocus || focus == NULL || Window == NULL || Current < 0 || !IsChild (Window, focus))
    return ;
  LastFocus = focus ;
  PageWindow &page = Pages [Current] ;
  if (!IsChild (page.Dialog, focus))
  {
    Unmark () ;
    return ;
  }
  r = PlaceOnPage (page, focus) ;
  ScrollTo (page, r) ;
  if (Marked >= 0 && !IntersectRect (&both, &r, &MarkedPlace))
    Unmark () ;
}

// ---- a page ------------------------------------------------------------------------------------------------------------

void Press (const PrefRow &row)
{
  std::string file = PrefPress (row, Window) ;

  if (Window == NULL)
    return ;                                        // (the program ends, while a window waited for an answer)
  Fill () ;
  if (file.empty ())
    return ;
  FileToOpen = file ;
  PostMessage (Window, OpenFileMessage, 0, 0) ;
}

void PageCommand (HWND dialog, int id, int code)
{
  int                   number = PrefRowOf (id) ;
  HWND                  control = GetDlgItem (dialog, id) ;
  int                   choice ;

  if (number < 0 || Filling)
    return ;
  const PrefRow &row = PrefRows [number] ;
  switch (row.Kind)
  {
    case pkCheck :
         if (code == BN_CLICKED)
           Apply (row, SendMessage (control, BM_GETCHECK, 0, 0) == BST_CHECKED) ;
         break ;

    case pkRadio :
    case pkPlaces :
         if (code == BN_CLICKED && SendMessage (control, BM_GETCHECK, 0, 0) == BST_CHECKED)
           Apply (row, id - row.Id) ;
         break ;

    case pkCombo :
         choice = (int) SendMessage (control, CB_GETCURSEL, 0, 0) ;
         if (code == CBN_DROPDOWN && row.Choices == NULL)
         {
           // what there is to choose from may be something else by now
           FillChoices (control, PrefChoices (row, true)) ;
           SendMessage (control, CB_SETCURSEL, PrefValue (row), 0) ;
         }
         // (also when the list closes: Esc may have taken it back to another choice, which it does not report)
         else if ((code == CBN_SELCHANGE || code == CBN_CLOSEUP) && choice >= 0)
           Apply (row, choice) ;
         break ;

    case pkNumber :
         if (code == EN_CHANGE)
         {
           Typed = id ;
           if ((row.Flags & prWhenDone) == 0)
             SetTimer (Window, TypedTimer, TypedPause, NULL) ;
         }
         else if (code == EN_KILLFOCUS && Typed == id)
           TakeTyped (true) ;
         break ;

    case pkButton :
         if (code == BN_CLICKED)
           Press (row) ;
         break ;
  }
}

void PageScroll (PageWindow &page, int code)
{
  SCROLLINFO            info = { sizeof (info), SIF_ALL } ;
  int                   line = Fonts->DownToPixels (14) ;

  GetScrollInfo (page.Dialog, SB_VERT, &info) ;
  switch (code)
  {
    case SB_LINEUP :        ScrollPage (page, page.Top - line) ; break ;
    case SB_LINEDOWN :      ScrollPage (page, page.Top + line) ; break ;
    case SB_PAGEUP :        ScrollPage (page, page.Top - (int) info.nPage + line) ; break ;
    case SB_PAGEDOWN :      ScrollPage (page, page.Top + (int) info.nPage - line) ; break ;
    case SB_TOP :           ScrollPage (page, 0) ; break ;
    case SB_BOTTOM :        ScrollPage (page, info.nMax) ; break ;
    case SB_THUMBTRACK :
    case SB_THUMBPOSITION : ScrollPage (page, info.nTrackPos) ; break ;
  }
}

INT_PTR CALLBACK PageProc (HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  PageWindow            *page = (PageWindow *) GetWindowLongPtr (dlg, GWLP_USERDATA) ;
  const NMCUSTOMDRAW    *draw = (const NMCUSTOMDRAW *) lParam ;
  int                   place ;

  if (page == NULL && message != WM_INITDIALOG)
    return (FALSE) ;
  switch (message)
  {
    case WM_INITDIALOG :
         page = &Pages [lParam] ;
         page->Dialog = dlg ;
         SetWindowLongPtr (dlg, GWLP_USERDATA, (LONG_PTR) page) ;
         return (FALSE) ;                           // (the keyboard stays where it is)

    case WM_COMMAND :
         PageCommand (dlg, LOWORD (wParam), HIWORD (wParam)) ;
         return (TRUE) ;

    case WM_HSCROLL :
         // The percentage follows the slider at once, and the picture from a timer, which takes the place that the slider
         // has by then: so the slider never waits.
         ShowPercent (dlg, pcStrength) ;
         if (LOWORD (wParam) == TB_ENDTRACK)
           TakeStrength (true) ;
         else if (!StrengthDue)
           StrengthDue = SetTimer (Window, StrengthTimer, StrengthPause, NULL) != 0 ;
         return (TRUE) ;

    case WM_VSCROLL :
         if (lParam == 0)
           PageScroll (*page, LOWORD (wParam)) ;
         // the arrows beside a number: each step is a value that is meant, also where one that is typed waits for the end
         else if (Typed != 0)
           SetTimer (Window, TypedTimer, TypedPause, NULL) ;
         return (TRUE) ;

    case WM_NOTIFY :
         place = (int) draw->hdr.idFrom - pcBehindPlace ;
         if (draw->hdr.code != NM_CUSTOMDRAW || place < 0 || place >= UnderlayPositionCount)
           break ;
         if (draw->dwDrawStage == CDDS_PREPAINT)
           UnderlayDrawPosition (draw->hdr.hwndFrom, draw->hdc, place) ;
         SetWindowLongPtr (dlg, DWLP_MSGRESULT, draw->dwDrawStage == CDDS_PREPAINT ? CDRF_SKIPDEFAULT : CDRF_DODEFAULT) ;
         return (TRUE) ;

    case WM_ERASEBKGND :
         DrawBackground ((HDC) wParam, *page) ;
         SetWindowLongPtr (dlg, DWLP_MSGRESULT, TRUE) ;
         return (TRUE) ;
  }
  return (FALSE) ;
}

void MakePage (int number)
{
  PageWindow            &page = Pages [number] ;
  HWND                  after = HWND_TOP ;
  RECT                  area = AreaPlace () ;

  for (int i = PrefFirstRow (number) ; i < PrefFirstRow (number + 1) ; i++)
    if (PrefRows [i].Kind == pkCombo && PrefRows [i].Choices == NULL)
      PrefChoices (PrefRows [i], true) ;
  WorkOut (number, page) ;
  page.Top = 0 ;
  PageTemplate controls (page.Width, 100) ;
  for (const PrefPiece &p : page.Pieces)
    AddControl (controls, p) ;
  Filling = true ;
  CreateDialogIndirectParam (hInstance, controls.Template (), Window, PageProc, number) ;
  for (const PrefPiece &p : page.Pieces)
  {
    if (page.Dialog == NULL)
      break ;                                       // (Windows has no windows left: the page stays empty)
    const PrefRow &row = PrefRows [p.Row] ;
    HWND control = GetDlgItem (page.Dialog, p.Id) ;
    switch (p.Kind)
    {
      case peTitle :
           SendMessage (control, WM_SETFONT, (WPARAM) TitleFont, FALSE) ;
           break ;

      case peCombo :
           FillChoices (control, row.Choices != NULL ? PrefSplit (row.Choices) : PrefChoices (row)) ;
           break ;

      case peEdit :
           SendMessage (control, EM_LIMITTEXT, std::max (std::to_string (row.Low).size (), std::to_string (row.High).size ()), 0) ;
           break ;

      case peArrows :
           SendMessage (control, UDM_SETRANGE32, row.Low, row.High) ;
           if (row.High - row.Low > 10000)
           {
             UDACCEL steps = { 0, 1000 } ;
             SendMessage (control, UDM_SETACCEL, 1, (LPARAM) &steps) ;
           }
           break ;

      case peSlider :
           SendMessage (control, TBM_SETRANGE, FALSE, MAKELPARAM (row.Low, row.High)) ;
           SendMessage (control, TBM_SETPAGESIZE, 0, 10) ;
           break ;

      case pePart :
           // (Tab comes to it where it stands)
           control = PreferencesPart (PrefPartDialog (row.Id), page.Dialog) ;
           SetWindowPos (control, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) ;
           page.Parts [p.Id] = control ;
           break ;
    }
    after = control ;
  }
  Filling = false ;
  if (page.Dialog == NULL)
    return ;
  // behind the list of pages in the order of Tab
  SetWindowPos (page.Dialog, GetDlgItem (Window, IDC_PREFS_PAGES), area.left, area.top, area.right - area.left, area.bottom - area.top,
                SWP_NOACTIVATE) ;
  PlacePieces (page) ;
}

void DropPages (void)
{
  for (PageWindow &page : Pages)
  {
    if (page.Dialog != NULL)
      DestroyWindow (page.Dialog) ;
    page.Dialog = NULL ;
    page.Pieces.clear () ;
    page.Parts.clear () ;
  }
  Current = -1 ;
}

// the hits of a search go, and a page comes (which one is up to the caller)
void LeaveSearch (void)
{
  if (!Searching)
    return ;
  Searching = false ;
  ShowWindow (GetDlgItem (Window, IDC_PREFS_HITS), SW_HIDE) ;
  ShowWindow (GetDlgItem (Window, IDC_PREFS_NOTHING), SW_HIDE) ;
  if (GetWindowTextLength (GetDlgItem (Window, IDC_PREFS_SEARCH)) > 0)
    SetDlgItemText (Window, IDC_PREFS_SEARCH, "") ;
}

void GoToPage (int number)
{
  int before = Current ;

  LeaveSearch () ;
  if (number < 0 || number >= ppCount)
    number = 0 ;
  if (number != Current)
  {
    FinishPage () ;
    Unmark () ;
  }
  PageWindow &page = Pages [number] ;
  if (page.Dialog == NULL)
    MakePage (number) ;
  if (page.Dialog == NULL)
    return ;
  Current = number ;
  if (page.Width != RoomForPage ())
  {
    WorkOut (number, page) ;
    PlacePieces (page) ;
  }
  Fill () ;
  ShowWindow (page.Dialog, SW_SHOWNA) ;
  if (before >= 0 && before != number)
    ShowWindow (Pages [before].Dialog, SW_HIDE) ;
  SendDlgItemMessage (Window, IDC_PREFS_PAGES, LB_SETCURSEL, number, 0) ;
  SetDlgItemText (Window, IDC_PREFS_NAME, PrefPageName (number).c_str ()) ;
  SetWindowText (Window, ("Preferences - " + PrefPageName (number)).c_str ()) ;
  EnableWindow (GetDlgItem (Window, IDC_PREFS_RESTORE), PrefCanRestore (number)) ;
  PutHKCU (IniSection, "Page", (unsigned) number) ;
}

// ---- the search --------------------------------------------------------------------------------------------------------

// The text in the field is another one: what it finds is shown in place of the page, or the page again when it has no word.
void Search (void)
{
  char                  text [256] ;
  std::vector<HitLine>  lines ;

  GetDlgItemText (Window, IDC_PREFS_SEARCH, text, sizeof (text)) ;
  if (FindWords (text).empty ())
  {
    if (!Searching)
      return ;
    // (what is typed stays: a sign that is no word, and the word comes after it)
    Searching = false ;
    ShowWindow (GetDlgItem (Window, IDC_PREFS_HITS), SW_HIDE) ;
    ShowWindow (GetDlgItem (Window, IDC_PREFS_NOTHING), SW_HIDE) ;
    GoToPage (Current) ;
    return ;
  }
  if (!Searching)
  {
    FinishPage () ;
    Unmark () ;
    ShowWindow (Pages [Current].Dialog, SW_HIDE) ;
    SendDlgItemMessage (Window, IDC_PREFS_PAGES, LB_SETCURSEL, (WPARAM) -1, 0) ;
    SetDlgItemText (Window, IDC_PREFS_NAME, "Settings Found") ;
    SetWindowText (Window, "Preferences - Search") ;
    EnableWindow (GetDlgItem (Window, IDC_PREFS_RESTORE), FALSE) ;
    Searching = true ;
  }
  if (Settings.empty ())
    FindAddSettings (Settings) ;
  Found = FindIn (Settings, text, MostHits) ;
  for (int i : Found)
  {
    HitLine line = { Settings [i].Name, Settings [i].Place, "", false } ;
    lines.push_back (line) ;
  }
  Hits.Show (lines) ;
  ShowWindow (GetDlgItem (Window, IDC_PREFS_HITS), Found.empty () ? SW_HIDE : SW_SHOWNA) ;
  ShowWindow (GetDlgItem (Window, IDC_PREFS_NOTHING), Found.empty () ? SW_SHOWNA : SW_HIDE) ;
}

void OpenHit (int hit)
{
  if (!Searching || hit < 0 || hit >= (int) Found.size ())
    return ;
  const FindEntry &entry = Settings [Found [hit]] ;
  if (entry.Kind == fkPage)
    ShowPreferences (entry.Id) ;
  else
    ShowPreferencesAt (entry.Id) ;
}

void FocusOn (int id)
{
  SendMessage (Window, WM_NEXTDLGCTL, (WPARAM) GetDlgItem (Window, id), TRUE) ;
}

// a key that was pressed in the field or in the list of hits: true if it is for the search
bool SearchKey (HWND focus, UINT key)
{
  bool field = focus == GetDlgItem (Window, IDC_PREFS_SEARCH) ;

  if (!field && focus != GetDlgItem (Window, IDC_PREFS_HITS))
    return (false) ;
  if (key == VK_ESCAPE && GetWindowTextLength (GetDlgItem (Window, IDC_PREFS_SEARCH)) > 0)
  {
    SetDlgItemText (Window, IDC_PREFS_SEARCH, "") ;
    FocusOn (IDC_PREFS_SEARCH) ;
    return (true) ;
  }
  if (field && Searching)
    return (Hits.Moves (key)) ;
  if (field && key == VK_DOWN)
  {
    FocusOn (IDC_PREFS_PAGES) ;
    return (true) ;
  }
  return (false) ;
}

// ---- the window --------------------------------------------------------------------------------------------------------

// the pages that begin a group in the list: a little space is above them
bool BeginsGroup (int page)
{
  return (page == ppEditing || page == ppRendering || page == ppTools) ;
}

int LineHeight (int page)
{
  return (Fonts->DownToPixels (ListLine) + (BeginsGroup (page) ? Fonts->DownToPixels (ListGap) : 0)) ;
}

void DrawPageName (const DRAWITEMSTRUCT *draw)
{
  RECT                  r = draw->rcItem ;
  bool                  selected = (draw->itemState & ODS_SELECTED) != 0 ;

  if ((int) draw->itemID < 0)
    return ;
  FillRect (draw->hDC, &r, GetSysColorBrush (COLOR_WINDOW)) ;
  r.top = r.bottom - Fonts->DownToPixels (ListLine) ;
  if (selected)
    FillRect (draw->hDC, &r, GetSysColorBrush (COLOR_HIGHLIGHT)) ;
  SetBkMode (draw->hDC, TRANSPARENT) ;
  SetTextColor (draw->hDC, GetSysColor (selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT)) ;
  RECT text = r ;
  text.left += Fonts->AcrossToPixels (4) ;
  DrawText (draw->hDC, PrefPageName (draw->itemID).c_str (), -1, &text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX) ;
  if ((draw->itemState & ODS_FOCUS) != 0 && (draw->itemState & ODS_NOFOCUSRECT) == 0)
    DrawFocusRect (draw->hDC, &r) ;
}

void PutControl (int id, int left, int top, int right, int bottom)
{
  SetWindowPos (GetDlgItem (Window, id), NULL, left, top, right - left, bottom - top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS) ;
}

// everything in the window put where it belongs for the size the window has
void PlaceControls (void)
{
  RECT                  inside ;
  RECT                  area = AreaPlace () ;
  int                   edge = Fonts->AcrossToPixels (Edge) ;
  int                   top = Fonts->DownToPixels (Edge) ;

  GetClientRect (Window, &inside) ;
  if (inside.right == 0)
    return ;                                        // (minimized)
  int bottom = inside.bottom - Fonts->DownToPixels (Edge) ;
  int buttons = bottom - Fonts->DownToPixels (ButtonHeight) ;
  PutControl (IDC_PREFS_SEARCH, edge, top, edge + Fonts->AcrossToPixels (ListWidth), Fonts->DownToPixels (Edge + SearchHeight)) ;
  PutControl (IDC_PREFS_PAGES, edge, Fonts->DownToPixels (Edge + SearchHeight + SearchSpace), edge + Fonts->AcrossToPixels (ListWidth), area.bottom) ;
  PutControl (IDC_PREFS_HITS, area.left, area.top, area.right, area.bottom) ;
  PutControl (IDC_PREFS_NOTHING, area.left, area.top, area.right, area.bottom) ;
  PutControl (IDC_PREFS_NAME, area.left, top, area.right, Fonts->DownToPixels (Edge + NameHeight)) ;
  PutControl (IDC_PREFS_RESTORE, area.left, buttons, area.left + Fonts->AcrossToPixels (RestoreWidth), bottom) ;
  PutControl (IDC_PREFS_NOTE, area.left + Fonts->AcrossToPixels (RestoreWidth + Edge), buttons + Fonts->DownToPixels (3),
              area.right - Fonts->AcrossToPixels (CloseWidth + Edge), bottom) ;
  PutControl (IDCANCEL, area.right - Fonts->AcrossToPixels (CloseWidth), buttons, area.right, bottom) ;
  for (PageWindow &page : Pages)
    if (page.Dialog != NULL)
      SetWindowPos (page.Dialog, NULL, area.left, area.top, area.right - area.left, area.bottom - area.top, SWP_NOZORDER | SWP_NOACTIVATE) ;
  if (Current < 0)
    return ;
  PageWindow &page = Pages [Current] ;
  int before = page.Top ;
  if (page.Width != RoomForPage ())
  {
    Unmark () ;
    WorkOut (Current, page) ;
    PlacePieces (page) ;
    return ;
  }
  SetScrollBar (page) ;
  if (page.Top != before)
    PlacePieces (page) ;
}

// the size of the window for a size of its inside in dialog units
SIZE WindowSize (int width, int height)
{
  RECT                  frame ;
  SIZE                  size ;

  WindowFrameForDpi (&frame, GetWindowLong (Window, GWL_STYLE), Dpi ()) ;
  size.cx = Fonts->AcrossToPixels (width) + frame.left + frame.right ;
  size.cy = Fonts->DownToPixels (height) + frame.top + frame.bottom ;
  return (size) ;
}

// the least width of its inside: the pages fit in with their scroll bar
int LeastWidth (void)
{
  int unit = Fonts->AcrossToPixels (4) ;

  return (AreaLeft + PrefPageWidth + 2 + (ScrollBarWidth () * 4 + unit - 1) / unit + Edge) ;
}

// where the window stands, for the next time; its size as it is at 100%
void StorePlace (void)
{
  RECT r ;

  if (Window == NULL || IsIconic (Window) || !GetWindowRect (Window, &r))
    return ;
  PutHKCU (IniSection, "Left", std::to_string (r.left)) ;
  PutHKCU (IniSection, "Top", std::to_string (r.top)) ;
  PutHKCU (IniSection, "Width", std::to_string (UnscaleForDpi (r.right - r.left, Dpi ()))) ;
  PutHKCU (IniSection, "Height", std::to_string (UnscaleForDpi (r.bottom - r.top, Dpi ()))) ;
}

// Where it was left, if the middle of its title bar would be on a monitor there (monitors come and go); else over the middle
// of the main window. It is all on the screen then.
void PlaceWindow (void)
{
  const int             nowhere = -100000 ;
  MONITORINFO           monitor = { sizeof (monitor) } ;
  SIZE                  least = WindowSize (LeastWidth (), LeastHeight) ;
  SIZE                  size = WindowSize (LeastWidth (), FirstHeight) ;
  POINT                 at = { ReadNumber ("Left", nowhere), ReadNumber ("Top", nowhere) } ;
  RECT                  r ;

  size.cx = std::max<LONG> (least.cx, ScaleForDpi (ReadNumber ("Width", UnscaleForDpi (size.cx, Dpi ())), Dpi ())) ;
  size.cy = std::max<LONG> (least.cy, ScaleForDpi (ReadNumber ("Height", UnscaleForDpi (size.cy, Dpi ())), Dpi ())) ;
  POINT title = { at.x + size.cx / 2, at.y + GetSystemMetrics (SM_CYCAPTION) / 2 } ;
  if (at.x == nowhere || at.y == nowhere || MonitorFromPoint (title, MONITOR_DEFAULTTONULL) == NULL)
  {
    GetWindowRect (main_window, &r) ;
    at.x = (r.left + r.right - size.cx) / 2 ;
    at.y = (r.top + r.bottom - size.cy) / 2 ;
  }
  SetRect (&r, at.x, at.y, at.x + size.cx, at.y + size.cy) ;
  if (GetMonitorInfo (MonitorFromRect (&r, MONITOR_DEFAULTTONEAREST), &monitor))
  {
    const RECT &work = monitor.rcWork ;
    r.bottom = std::min (r.bottom, r.top + work.bottom - work.top) ;
    OffsetRect (&r, std::max (work.left, std::min (r.left, work.right - (r.right - r.left))) - r.left,
                std::max (work.top, std::min (r.top, work.bottom - (r.bottom - r.top))) - r.top) ;
  }
  SetWindowPos (Window, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE) ;
}

// the window is on a monitor with another scale: everything is made again for it
void Rebuild (void)
{
  int page = Current ;

  LeaveSearch () ;
  FinishPage () ;
  Unmark () ;
  DropPages () ;
  MakeFonts () ;
  for (int i = 0 ; i < ppCount ; i++)
    SendDlgItemMessage (Window, IDC_PREFS_PAGES, LB_SETITEMHEIGHT, i, LineHeight (i)) ;
  PlaceControls () ;
  GoToPage (page) ;
}

// what the question of Restore Defaults says besides: what stays, and what somebody may have put work into
const char *RestoreNote (int Page)
{
  switch (Page)
  {
    case ppKeyboard :    return (" The key set stays, and the keys that you have assigned or removed yourself are as in the set again.") ;
    case ppColors :      return (" The font, colors and styles that you have chosen yourself are lost.") ;
    case ppMessages :    return (" The font, colors and weights that you have chosen yourself are lost.") ;
    case ppRenderEnd :   return (" The sound files that you have chosen yourself are forgotten.") ;
    case ppInclude :
    case ppPermissions : return (" The list of folders stays as it is.") ;
  }
  return ("") ;
}

void RestorePage (void)
{
  std::string name = PrefPageName (Current) ;

  FinishPage () ;
  if (!PreferencesQuestion ("Put every setting on the page " + name + " back to its default?" + RestoreNote (Current) + "\n\nThis cannot be undone.", "Preferences"))
    return ;
  PrefRestore (Current) ;
  Fill () ;
  status_printf (StatusMessage, "Defaults restored: %s", name.c_str ()) ;
}

INT_PTR CALLBACK WindowProc (HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         Window = dlg ;
         MakeFonts () ;
         for (int i = 0 ; i < ppCount ; i++)
           SendDlgItemMessage (dlg, IDC_PREFS_PAGES, LB_ADDSTRING, 0, (LPARAM) PrefPageName (i).c_str ()) ;
         SendDlgItemMessage (dlg, IDC_PREFS_SEARCH, EM_SETCUEBANNER, TRUE, (LPARAM) L"Find a setting") ;
         SendDlgItemMessage (dlg, IDC_PREFS_SEARCH, EM_LIMITTEXT, 200, 0) ;
         PlaceWindow () ;
         PlaceControls () ;
         SetTimer (dlg, FollowTimer, FollowPause, NULL) ;
         return (FALSE) ;

    case WM_GETMINMAXINFO :
         if (!Fonts)
           break ;
         ((MINMAXINFO *) lParam)->ptMinTrackSize.x = WindowSize (LeastWidth (), LeastHeight).cx ;
         ((MINMAXINFO *) lParam)->ptMinTrackSize.y = WindowSize (LeastWidth (), LeastHeight).cy ;
         return (TRUE) ;

    case WM_SIZE :
         if (Fonts)
           PlaceControls () ;
         return (TRUE) ;

    case WM_EXITSIZEMOVE :
         StorePlace () ;
         return (TRUE) ;

    case WM_DPICHANGED :
         // (once the dialog manager has done its own part)
         PostMessage (dlg, RebuildMessage, 0, 0) ;
         break ;

    case RebuildMessage :
         Rebuild () ;
         return (TRUE) ;

    case WM_ACTIVATE :
         if (LOWORD (wParam) != WA_INACTIVE)
           PostMessage (dlg, FocusMessage, 0, 0) ;
         break ;

    case FocusMessage :
         KeepFocus () ;
         return (TRUE) ;

    case WM_MEASUREITEM :
         if (wParam != IDC_PREFS_PAGES || !Fonts)
           break ;
         ((MEASUREITEMSTRUCT *) lParam)->itemHeight = LineHeight (((MEASUREITEMSTRUCT *) lParam)->itemID) ;
         return (TRUE) ;

    case WM_DRAWITEM :
         if ((wParam != IDC_PREFS_PAGES && wParam != IDC_PREFS_HITS) || !Fonts)
           break ;
         if (wParam == IDC_PREFS_HITS)
           Hits.Draw ((const DRAWITEMSTRUCT *) lParam) ;
         else
           DrawPageName ((const DRAWITEMSTRUCT *) lParam) ;
         return (TRUE) ;

    case WM_TIMER :
         if (wParam == TypedTimer)
           TakeTyped (false) ;
         else if (wParam == StrengthTimer || wParam == StoreTimer)
           TakeStrength (wParam == StoreTimer) ;
         else if (IsWindowVisible (dlg))
         {
           Fill () ;
           ShowFocus () ;
         }
         return (TRUE) ;

    case WM_HELP :
         hh_aklink.pszKeywords = PrefPageHelp (Current) ;
         HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
         return (TRUE) ;

    case OpenHitMessage :
         OpenHit ((int) wParam) ;
         return (TRUE) ;

    case OpenFileMessage :
    {
         std::string file = FileToOpen ;
         DestroyWindow (dlg) ;
         EditOpenFile (&file [0]) ;
         return (TRUE) ;
    }

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_PREFS_PAGES :
                if (HIWORD (wParam) == LBN_SELCHANGE)
                  GoToPage ((int) SendDlgItemMessage (dlg, IDC_PREFS_PAGES, LB_GETCURSEL, 0, 0)) ;
                break ;

           case IDC_PREFS_SEARCH :
                if (HIWORD (wParam) == EN_CHANGE && Current >= 0)
                  Search () ;
                break ;

           case IDC_PREFS_RESTORE :
                RestorePage () ;
                break ;

           case IDOK :
                // (Enter: there is nothing to confirm, but the hit that is chosen opens, and a number that was typed is taken)
                if (Searching)
                  OpenHit (Hits.Chosen ()) ;
                else
                  TakeTyped (true) ;
                break ;

           case IDCANCEL :
                FinishPage () ;
                DestroyWindow (dlg) ;
                break ;
         }
         return (TRUE) ;

    case WM_ENDSESSION :
         // Windows shuts down, and ends the program without closing its windows
         if (wParam)
         {
           StorePlace () ;
           FinishPage () ;
         }
         break ;

    case WM_DESTROY :
         if (Window == NULL)
           break ;                                  // (it could not be made)
         StorePlace () ;
         FinishPage () ;
         Searching = false ;
         DropPages () ;
         DropFonts () ;
         Marked = -1 ;
         LastFocus = NULL ;
         Window = NULL ;
         break ;
  }
  return (FALSE) ;
}

// The wheel scrolls the page, whatever has the keyboard: a closed list would change its setting with it, and a field its
// number. Only a list that stands open, or a list of several lines under the pointer, has it for itself.
bool WheelScrolls (const MSG *message)
{
  POINT                 at = { GET_X_LPARAM (message->lParam), GET_Y_LPARAM (message->lParam) } ;
  HWND                  under = WindowFromPoint (at) ;
  char                  name [32] = "" ;
  UINT                  lines = 3 ;

  if (Current < 0 || SendMessage (message->hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0)
    return (false) ;
  if (under != NULL)
    GetClassName (under, name, sizeof (name)) ;
  if (_stricmp (name, "ListBox") == 0 || _stricmp (name, "ComboLBox") == 0 || _stricmp (name, WC_LISTVIEW) == 0)
  {
    SendMessage (under, WM_MOUSEWHEEL, message->wParam, message->lParam) ;
    return (true) ;
  }
  if (Searching)
  {
    SendDlgItemMessage (Window, IDC_PREFS_HITS, WM_MOUSEWHEEL, message->wParam, message->lParam) ;
    return (true) ;
  }
  SystemParametersInfo (SPI_GETWHEELSCROLLLINES, 0, &lines, 0) ;
  if (lines == WHEEL_PAGESCROLL)
    lines = 20 ;
  PageWindow &page = Pages [Current] ;
  ScrollPage (page, page.Top - MulDiv (GET_WHEEL_DELTA_WPARAM (message->wParam), lines * Fonts->DownToPixels (10), WHEEL_DELTA)) ;
  return (true) ;
}

// whether a key is this window's own, though it is one of the program's too: F1 is its help, and in the list of all commands
// F2 is the way to a new key
bool OwnKey (HWND focus, UINT key)
{
  char                  name [32] = "" ;

  if (key == VK_F1)
    return (true) ;
  if (key != VK_F2 || GetClassName (focus, name, sizeof (name)) == 0)
    return (false) ;
  return (_stricmp (name, WC_LISTVIEW) == 0) ;
}

bool OpenWindow (void)
{
  if (Window == NULL)
    CreateDialogParam (hInstance, MAKEINTRESOURCE (IDD_PREFERENCES), main_window, WindowProc, 0) ;
  return (Window != NULL) ;
}

void BringForward (void)
{
  ShowWindow (Window, SW_SHOW) ;
  // (from whichever of the program's windows has the keyboard: they all belong to this thread)
  SetActiveWindow (Window) ;
}

}
// end of the anonymous namespace

void ShowPreferences (int Page)
{
  bool open = Window != NULL ;

  if (!OpenWindow ())
    return ;
  if (Page >= 0 || !open)
    GoToPage (Page >= 0 ? Page : ReadNumber ("Page", 0)) ;
  BringForward () ;
  // who has asked for no page in particular is looking for something, or goes down into the list of pages with one key
  if (Page >= 0 || !open)
    FocusOn (Page >= 0 ? IDC_PREFS_PAGES : IDC_PREFS_SEARCH) ;
  ShowFocus () ;
}

void ShowPreferencesAt (int Control)
{
  int                   number = PrefRowOf (Control) ;
  HWND                  control = NULL ;
  RECT                  place = { 0, 0, 0, 0 } ;

  if (number < 0)
  {
    ShowPreferences (ppLast) ;
    return ;
  }
  if (!OpenWindow ())
    return ;
  const PrefRow &row = PrefRows [number] ;
  GoToPage (row.Page) ;
  BringForward () ;
  PageWindow &page = Pages [row.Page] ;
  // a control in a part of the page
  for (const auto &part : page.Parts)
    if (row.Kind == pkInner && control == NULL && (control = GetDlgItem (part.second, Control)) != NULL)
      place = PlaceOnPage (page, control) ;
  // or all that belongs to the row; the keyboard goes to the first of its controls, of several choices to the one that is made
  for (const PrefPiece &p : page.Pieces)
  {
    if (p.Row != number || p.Kind == peSentence)
      continue ;
    HWND window = ControlOf (page, p) ;
    RECT r = PlaceOnPage (page, window) ;
    UnionRect (&place, &place, &r) ;
    if (p.Kind == pePart)
      control = GetNextDlgTabItem (window, NULL, FALSE) ;
    else if (p.Kind != peLabel && (control == NULL || SendMessage (window, BM_GETCHECK, 0, 0) == BST_CHECKED))
      control = window ;
  }
  if (control == NULL)
    return ;
  ScrollTo (page, place) ;
  if (IsWindowEnabled (control) && (SendMessage (control, WM_GETDLGCODE, 0, 0) & DLGC_STATIC) == 0)
    SendMessage (Window, WM_NEXTDLGCTL, (WPARAM) control, TRUE) ;
  // (the line around what has the keyboard is seen too, as after a key)
  SendMessage (Window, WM_CHANGEUISTATE, MAKEWPARAM (UIS_CLEAR, UISF_HIDEFOCUS), 0) ;
  LastFocus = GetFocus () ;
  Mark (number, place) ;
}

int PreferencesAsk (const std::function<int (void)> &Ask)
{
  // (the Preferences wait because the window that is opened belongs to them; the main window has to wait for the answer too)
  bool waited = EnableWindow (main_window, FALSE) != FALSE ;
  int answer = Ask () ;

  if (!waited)
    EnableWindow (main_window, TRUE) ;
  return (Window != NULL ? answer : 0) ;
}

bool PreferencesQuestion (const std::string &Text, const char *Title)
{
  return (PreferencesAsk ([&] { return (MessageBox (Window, Text.c_str (), Title, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2)) ; }) == IDYES) ;
}

bool PreferencesMessage (MSG *Message)
{
  bool                  key = Message->message == WM_KEYDOWN || Message->message == WM_SYSKEYDOWN ;
  UINT                  vk = (UINT) Message->wParam ;

  if (Window == NULL || (Message->hwnd != Window && !IsChild (Window, Message->hwnd)))
    return (false) ;
  if (TypedAstray (Message))
    return (true) ;
  if (Message->message == WM_MOUSEWHEEL && WheelScrolls (Message))
    return (true) ;
  if (Message->message == WM_LBUTTONUP && Searching && Message->hwnd == GetDlgItem (Window, IDC_PREFS_HITS) && Hits.At (Message->lParam) >= 0)
    PostMessage (Window, OpenHitMessage, Hits.At (Message->lParam), 0) ;    // (once the list has done its own part)
  if (Message->message == WM_KEYDOWN && SearchKey (Message->hwnd, vk))
    return (true) ;
  // (a control that wants every key is the field that takes the new key of a command)
  if (key && (SendMessage (Message->hwnd, WM_GETDLGCODE, vk, (LPARAM) Message) & DLGC_WANTALLKEYS) == 0)
  {
    int place = GetParent (Message->hwnd) == Pages [ppUnderlay].Dialog ? GetDlgCtrlID (Message->hwnd) - pcBehindPlace : -1 ;
    // Find means the search here
    if (vk == 'F' && GetKeyState (VK_CONTROL) < 0 && GetKeyState (VK_SHIFT) >= 0 && GetKeyState (VK_MENU) >= 0)
    {
      FocusOn (IDC_PREFS_SEARCH) ;
      return (true) ;
    }
    // The accelerators of the main window are applied by the caller, the keys of the editor's commands here. A number that has just been
    // typed counts for the command: F5 renders with it.
    if (!OwnKey (Message->hwnd, vk) && UnderlayKeyOfProgram (vk, GetKeyState (VK_CONTROL) < 0))
    {
      TakeTyped (false) ;
      return (EditBesideKey (vk)) ;
    }
    // The arrow keys move among the nine buttons as they stand. (The dialog manager would take them for one row.)
    if (Message->message == WM_KEYDOWN && place >= 0 && place < UnderlayPositionCount && vk >= VK_LEFT && vk <= VK_DOWN)
    {
      place = UnderlayPositionMoved (place, vk) ;
      Apply (PrefRows [PrefRowOf (pcBehindPlace)], place) ;
      SendMessage (Window, WM_CHANGEUISTATE, MAKEWPARAM (UIS_CLEAR, UISF_HIDEFOCUS), 0) ;
      SetFocus (GetDlgItem (Pages [ppUnderlay].Dialog, pcBehindPlace + place)) ;
      return (true) ;
    }
  }
  bool taken = IsDialogMessage (Window, Message) != FALSE ;
  if (key)
    ShowFocus () ;
  return (taken) ;
}

}
