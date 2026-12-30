//******************************************************************************
///
/// @file windows/pvunderlaydlg.cpp
///
/// The render shown under the text of a pane: its sub-menu (Options > Render
/// Window > Render Underlay, and the render window's menus) and its settings
/// dialog.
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

// Every command here takes effect at once: it changes one setting through UnderlayApply, which writes the key that
// changed and nothing else, and the panes follow. The dialog has no OK and no Cancel for that reason: a list's choice,
// a check box and a number (as soon as its field holds a valid one) are applied as they change, and Close only closes.
// The dialog's code is all here, so that it can become a page of the preferences later.

#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#include "pvengine.h"
#include "resource.h"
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

// the rows of the dialog's lists and the values they stand for
const char              *PaneRows [] = { "Off", "Editor", "Messages", "Both" } ;
const int               PaneValues [] = { upOff, upEditor, upMessages, upBoth } ;
const char              *PlacementRows [] = { "Fit", "Fit Right", "Fill", "Actual Size" } ;
const int               PlacementSizes [] = { (int) UnderlaySize::Fit, (int) UnderlaySize::Fit, (int) UnderlaySize::Fill,
                                              (int) UnderlaySize::Actual } ;
const int               PlacementPositions [] = { upoMiddle, upoRight, upoMiddle, upoMiddle } ;
const int               PaneCount = sizeof (PaneValues) / sizeof (PaneValues [0]) ;
const int               PlacementCount = sizeof (PlacementSizes) / sizeof (PlacementSizes [0]) ;

// the dialog's controls are being set from the settings: what they report meanwhile changes nothing
bool                    Filling ;
// the dialog has been filled: before that (while it is made, a spin control sets its field to 0 and the field reports
// the change) nothing it reports is applied
bool                    Ready ;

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

int RowOf (const int *values, int count, int value)
{
  for (int i = 0 ; i < count ; i++)
    if (values [i] == value)
      return (i) ;
  return (0) ;
}

// the placement's row for a size and a position; -1 (no row) for one that none of the rows stands for
int PlacementRow (const UnderlaySettings &s)
{
  for (int i = 0 ; i < PlacementCount ; i++)
    if (PlacementSizes [i] == s.Size && PlacementPositions [i] == s.Position)
      return (i) ;
  return (-1) ;
}

// the line under the strength: what is in effect
void ShowEffect (HWND dlg)
{
  char                  text [160] = "" ;
  UnderlaySettings      s = UnderlayCurrent () ;

  if (UnderlayHighContrast ())
    strcpy (text, "Not shown while Windows high contrast is on.") ;
  else if (s.Panes != upOff)
  {
    int limit = UnderlayStrengthLimit () ;
    if (limit >= 0)
      sprintf (text, "Limited to %d%% for these colors by Protect text contrast.", limit) ;
  }
  SetDlgItemText (dlg, IDC_UNDERLAYEFFECT, text) ;
}

// While high contrast is on every control but Close is disabled; while Show behind is Off, every one but Show behind,
// Restore Defaults and Close
void EnableControls (HWND dlg)
{
  static const int      others [] = { IDC_UNDERLAYPLACEMENT, IDC_UNDERLAYSTRENGTH, IDC_UNDERLAYSTRENGTHSPIN,
                                      IDC_UNDERLAYLINE, IDC_UNDERLAYLINESPIN, IDC_UNDERLAYFADE, IDC_UNDERLAYFADESPIN,
                                      IDC_UNDERLAYCONTRAST, IDC_UNDERLAYHIDE } ;
  bool                  hc = UnderlayHighContrast () ;
  bool                  off = UnderlayCurrent ().Panes == upOff ;

  EnableWindow (GetDlgItem (dlg, IDC_UNDERLAYPANES), !hc) ;
  EnableWindow (GetDlgItem (dlg, IDC_UNDERLAYDEFAULTS), !hc) ;
  for (size_t i = 0 ; i < sizeof (others) / sizeof (others [0]) ; i++)
    EnableWindow (GetDlgItem (dlg, others [i]), !hc && !off) ;
  // the labels of the disabled fields with them, so that their access keys lead nowhere (a label is the text just
  // before its field)
  for (HWND c = GetWindow (dlg, GW_CHILD) ; c != NULL ; c = GetWindow (c, GW_HWNDNEXT))
  {
    char cls [16] = "" ;
    GetClassName (c, cls, sizeof (cls)) ;
    if (_stricmp (cls, "Static") != 0)
      continue ;
    HWND next = GetWindow (c, GW_HWNDNEXT) ;
    int id = next != NULL ? GetDlgCtrlID (next) : 0 ;
    if (id == IDC_UNDERLAYPANES)
      EnableWindow (c, !hc) ;
    else if (id == IDC_UNDERLAYPLACEMENT || id == IDC_UNDERLAYSTRENGTH || id == IDC_UNDERLAYLINE || id == IDC_UNDERLAYFADE)
      EnableWindow (c, !hc && !off) ;
  }
}

// every control set from the settings in effect
void Fill (HWND dlg)
{
  UnderlaySettings      s = UnderlayCurrent () ;

  Filling = true ;
  SendDlgItemMessage (dlg, IDC_UNDERLAYPANES, CB_SETCURSEL, RowOf (PaneValues, PaneCount, s.Panes), 0) ;
  SendDlgItemMessage (dlg, IDC_UNDERLAYPLACEMENT, CB_SETCURSEL, (WPARAM) PlacementRow (s), 0) ;
  SendDlgItemMessage (dlg, IDC_UNDERLAYSTRENGTHSPIN, UDM_SETPOS32, 0, s.Strength) ;
  SendDlgItemMessage (dlg, IDC_UNDERLAYLINESPIN, UDM_SETPOS32, 0, s.Line) ;
  SendDlgItemMessage (dlg, IDC_UNDERLAYFADESPIN, UDM_SETPOS32, 0, s.LineFade) ;
  SetDlgItemInt (dlg, IDC_UNDERLAYSTRENGTH, s.Strength, FALSE) ;
  SetDlgItemInt (dlg, IDC_UNDERLAYLINE, s.Line, FALSE) ;
  SetDlgItemInt (dlg, IDC_UNDERLAYFADE, s.LineFade, FALSE) ;
  CheckDlgButton (dlg, IDC_UNDERLAYCONTRAST, s.MinContrast > 10 ? BST_CHECKED : BST_UNCHECKED) ;
  CheckDlgButton (dlg, IDC_UNDERLAYHIDE, s.HideRenderWindow ? BST_CHECKED : BST_UNCHECKED) ;
  Filling = false ;
  EnableControls (dlg) ;
  ShowEffect (dlg) ;
}

// one change applied and written at once; the menus and the dialog follow
void Change (HWND dlg, const UnderlaySettings &s)
{
  UnderlayApply (s) ;
  UnderlayMenus () ;
  EnableControls (dlg) ;
  ShowEffect (dlg) ;
}

// a number field's value, when it holds a valid one (0 to most)
bool FieldValue (HWND dlg, int id, int *value, UINT most = 100)
{
  BOOL                  ok ;
  UINT                  v = GetDlgItemInt (dlg, id, &ok, FALSE) ;

  if (!ok || v > most)
    return (false) ;
  *value = (int) v ;
  return (true) ;
}

INT_PTR CALLBACK UnderlayDialogProc (HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  UnderlaySettings      s ;
  int                   value ;

  switch (message)
  {
    case WM_INITDIALOG :
         Ready = false ;
         for (int i = 0 ; i < PaneCount ; i++)
           SendDlgItemMessage (dlg, IDC_UNDERLAYPANES, CB_ADDSTRING, 0, (LPARAM) PaneRows [i]) ;
         for (int i = 0 ; i < PlacementCount ; i++)
           SendDlgItemMessage (dlg, IDC_UNDERLAYPLACEMENT, CB_ADDSTRING, 0, (LPARAM) PlacementRows [i]) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYSTRENGTHSPIN, UDM_SETRANGE32, 0, 100) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYLINESPIN, UDM_SETRANGE32, 0, 100) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYFADESPIN, UDM_SETRANGE32, 0, 10) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYSTRENGTH, EM_LIMITTEXT, 3, 0) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYLINE, EM_LIMITTEXT, 3, 0) ;
         SendDlgItemMessage (dlg, IDC_UNDERLAYFADE, EM_LIMITTEXT, 2, 0) ;
         Fill (dlg) ;
         Ready = true ;
         CenterWindowRelative ((HWND) lParam, dlg, true, true) ;
         FitWindowInWindow (NULL, dlg) ;
         return (TRUE) ;

    case WM_COMMAND :
         if (LOWORD (wParam) == IDOK || LOWORD (wParam) == IDCANCEL)
         {
           Ready = false ;
           EndDialog (dlg, 0) ;
           return (TRUE) ;
         }
         if (Filling || !Ready)
           break ;
         s = UnderlayCurrent () ;
         switch (LOWORD (wParam))
         {
           case IDC_UNDERLAYPANES :
                if (HIWORD (wParam) != CBN_SELCHANGE)
                  break ;
                value = (int) SendDlgItemMessage (dlg, IDC_UNDERLAYPANES, CB_GETCURSEL, 0, 0) ;
                if (value >= 0 && value < PaneCount && PaneValues [value] != s.Panes)
                {
                  s.Panes = PaneValues [value] ;
                  Change (dlg, s) ;
                }
                return (TRUE) ;

           case IDC_UNDERLAYPLACEMENT :
                if (HIWORD (wParam) != CBN_SELCHANGE)
                  break ;
                value = (int) SendDlgItemMessage (dlg, IDC_UNDERLAYPLACEMENT, CB_GETCURSEL, 0, 0) ;
                if (value >= 0 && value < PlacementCount && value != PlacementRow (s))
                {
                  s.Size = PlacementSizes [value] ;
                  s.Position = PlacementPositions [value] ;
                  Change (dlg, s) ;
                }
                return (TRUE) ;

           case IDC_UNDERLAYSTRENGTH :
                if (HIWORD (wParam) == EN_CHANGE && FieldValue (dlg, IDC_UNDERLAYSTRENGTH, &value) && value != s.Strength)
                {
                  s.Strength = value ;
                  Change (dlg, s) ;
                }
                return (TRUE) ;

           case IDC_UNDERLAYLINE :
                if (HIWORD (wParam) == EN_CHANGE && FieldValue (dlg, IDC_UNDERLAYLINE, &value) && value != s.Line)
                {
                  s.Line = value ;
                  Change (dlg, s) ;
                }
                return (TRUE) ;

           case IDC_UNDERLAYFADE :
                if (HIWORD (wParam) == EN_CHANGE && FieldValue (dlg, IDC_UNDERLAYFADE, &value, 10) && value != s.LineFade)
                {
                  s.LineFade = value ;
                  Change (dlg, s) ;
                }
                return (TRUE) ;

           case IDC_UNDERLAYCONTRAST :
                // ticked: protected (above 10); a value of 10 becomes 30, any other stays until the box is unticked
                if (IsDlgButtonChecked (dlg, IDC_UNDERLAYCONTRAST) == BST_CHECKED)
                {
                  if (s.MinContrast <= 10)
                    s.MinContrast = 30 ;
                }
                else
                  s.MinContrast = 10 ;
                Change (dlg, s) ;
                return (TRUE) ;

           case IDC_UNDERLAYHIDE :
                s.HideRenderWindow = IsDlgButtonChecked (dlg, IDC_UNDERLAYHIDE) == BST_CHECKED ? 1 : 0 ;
                Change (dlg, s) ;
                return (TRUE) ;

           case IDC_UNDERLAYDEFAULTS :
                if (MessageBox (dlg, "Set the render underlay's settings back to their defaults?", "Render Underlay",
                                MB_YESNO | MB_ICONQUESTION) != IDYES)
                  return (TRUE) ;
                Change (dlg, UnderlayDefaults ()) ;
                Fill (dlg) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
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
         DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_UNDERLAY), main_window, UnderlayDialogProc, (LPARAM) main_window) ;
         return ;

    default :
         return ;
  }
  UnderlayApply (s) ;
  UnderlayMenus () ;
}

}
// end of namespace povwin
