//******************************************************************************
///
/// @file windows/cmedit/dialogs.cpp
///
/// This file is part of the editor's code.
///
/// @author Christopher J. Cason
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
#include "settings.h"
#include "eventhandlers.h"
#include "editorinterface.h"
#include "dialogs.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"

extern int              AutoReload ;
extern int              EditorCount ;
extern int              PrintPointSize ;
extern int              PrintUseBorder ;
extern int              PrintTopMargin ;
extern int              PrintLeftMargin ;
extern int              PrintBottomMargin ;
extern int              PrintRightMargin ;
extern bool             MessagePaneVisible ;
extern bool             CreateBackups ;
extern bool             LastOverwrite ;
extern bool             UndoAfterSave ;
extern bool             PrintUseColor ;
extern bool             PrintUseFancyText ;
extern bool             PrintUsePageNumbers ;
extern bool             PrintUseDateTime ;
extern bool             PrintUseFileName ;
extern HWND             hMainWindow ;
extern HWND             hStatusWindow ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern CCodeMax         *Editor ;
extern CodemaxColors    CJCColours ;
extern CodemaxColors    DefaultColours ;
extern HINSTANCE        hInstance ;
extern CStdString       InsertPath ;
extern EditConfigStruct EditConfig ;

typedef struct
{
  LPCSTR                caption ;
  LPCSTR                label ;                     // what the number stands for; the range is added to it
  int                   min ;
  int                   max ;
  int                   initial ;
  bool                  nearest ;                   // a number outside of the range is taken for the nearest one in it
} EnterValueParams ;

SIZE *GetTextExtent (HWND hWnd, LPCSTR text)
{
  int         result ;
  HDC         hDC ;
  HFONT       hFont = (HFONT) SendMessage (hWnd, WM_GETFONT, 0, 0) ;
  static SIZE extent ;

  if (hFont == NULL)
    return (0) ;
  hDC = GetDC (hWnd) ;
  HFONT hOldFont = (HFONT) SelectObject (hDC, hFont);
  result = GetTextExtentPoint32 (hDC, text, (int) strlen (text), &extent) ;
  SelectObject (hDC, hOldFont) ;
  ReleaseDC (hWnd, hDC) ;
  if (!result)
    return (0) ;
  return (&extent) ;
}

int GetTextWidth (HWND hWnd, LPCSTR text)
{
  return (GetTextExtent (hWnd, text)->cx) ;
}

void NudgeChildWindow (HWND hDlg, int idItem, int pixels)
{
  RECT        rect ;
  HWND        hWnd ;

  hWnd = GetDlgItem (hDlg, idItem) ;
  GetWindowRect (hWnd, &rect) ;
  ScreenToClient (hDlg, (LPPOINT) &rect) ;
  SetWindowPos (hWnd, NULL, rect.left + pixels, rect.top, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER) ;
}

void CenterWindowRelative (HWND hRelativeTo, HWND hTarget, bool bRepaint)
{
  int         difference ;
  int         width ;
  int         height ;
  int         x ;
  int         y ;
  RECT        relativeToRect ;
  RECT        targetRect ;

  if (hRelativeTo != NULL && IsWindowVisible (hRelativeTo))
  {
    WINDOWPLACEMENT wp ;
    wp.length = sizeof (WINDOWPLACEMENT) ;
    GetWindowPlacement (hRelativeTo, &wp) ;
    if (wp.showCmd == SW_SHOWMINIMIZED)
      hRelativeTo = GetDesktopWindow () ;
  }
  else
    hRelativeTo = GetDesktopWindow () ;
  GetWindowRect (hRelativeTo, &relativeToRect) ;
  GetWindowRect (hTarget, &targetRect) ;
  width = targetRect.right - targetRect.left ;
  height = targetRect.bottom - targetRect.top ;
  difference = relativeToRect.right - relativeToRect.left - width ;
  x = relativeToRect.left + difference / 2 ;
  difference = relativeToRect.bottom - relativeToRect.top - height ;
  y = relativeToRect.top + difference / 2 ;
  MoveWindow (hTarget, x, y, width, height, bRepaint) ;
}

INT_PTR CALLBACK FileChangedDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   width ;
  int                   diff ;
  std::string           str ;
  RECT                  rect ;
  HWND                  hText ;
  const CCodeMax        *e ;

  switch (message)
  {
    case WM_INITDIALOG :
         CCodeMax::SaveDialogActive = true ;
         e = (const CCodeMax *) lParam ;
         if (e->m_FileMissing)
           SetWindowText (hDlg, "File is missing") ;
         str = std::string ("File '") + e->m_Tag.ShortName +
               (e->m_FileMissing ? "' was removed or cannot be read. Save its text?" : "' has been modified. Save the changes?") ;
         SetDlgItemText (hDlg, IDC_MESSAGE, str.c_str ()) ;
         hText = GetDlgItem (hDlg, IDC_MESSAGE) ;
         width = GetTextWidth (hText, str.c_str ()) ;
         if (width == 0)
           return (false) ;
         GetClientRect (hText, &rect) ;
         if (rect.right >= width + 10)
           return (false) ;
         diff = width - rect.right + 10 ;
         SetWindowPos (hText, NULL, 0, 0, rect.right + diff, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         GetWindowRect (hDlg, &rect) ;
         rect.right -= rect.left ;
         rect.bottom -= rect.top ;
         rect.right += diff ;
         SetWindowPos (hDlg, NULL, 0, 0, rect.right + 10, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         diff /= 2 ;
         NudgeChildWindow (hDlg, IDSAVE, diff) ;
         if (GetDlgItem (hDlg, IDSAVEALL) != NULL)
           NudgeChildWindow (hDlg, IDSAVEALL, diff) ;
         NudgeChildWindow (hDlg, IDDISCARD, diff) ;
         NudgeChildWindow (hDlg, IDCANCEL, diff) ;
         return (false) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDSAVE :
                EndDialog (hDlg, IDSAVE) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDSAVEALL :
                EndDialog (hDlg, IDSAVEALL) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDDISCARD :
                EndDialog (hDlg, IDDISCARD) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDCANCEL :
                EndDialog (hDlg, IDCANCEL) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

int ShowFileChangedDialog (const CCodeMax *e, bool HasSaveAll)
{
  int                   idDialog ;

  idDialog = HasSaveAll ? IDD_SAVEALLMODIFIED : IDD_SAVEMODIFIED ;
  return ((int) DialogBoxParam (hInstance,
                                MAKEINTRESOURCE (idDialog),
                                hMainWindow,
                                (DLGPROC) FileChangedDialogProc,
                                (LPARAM) e)) ;
}

struct TReloadQuestion
{
  const char            *FileName ;
  bool                  Modified ;                  // the text in the editor has changes that are not saved
} ;

INT_PTR CALLBACK ReloadFileDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   width = 0 ;
  int                   diff ;
  std::string           lines [4] ;                 // as many as IDC_MESSAGE has room for
  std::string           str ;
  RECT                  rect ;
  HWND                  hText ;
  const TReloadQuestion *question ;

  switch (message)
  {
    case WM_INITDIALOG :
         CCodeMax::SaveDialogActive = true ;
         question = (const TReloadQuestion *) lParam ;
         hText = GetDlgItem (hDlg, IDC_MESSAGE) ;
         lines [0] = std::string ("File '") + question->FileName + "' has changed on disk: another program has written to it." ;
         if (question->Modified)
           lines [1] = "The text in the editor has changes that are not saved. Reloading the file discards them." ;
         lines [2] = "Should the file be reloaded?" ;
         lines [3] = "(Whether POV-Ray asks, reloads such files at once, or never does, is set under " + povwin::CommandPath (CM_PREFSSAVING) + ".)" ;
         for (int i = 0 ; i < 4 ; i++)
         {
           width = max (width, GetTextWidth (hText, lines [i].c_str ())) ;
           str += (i > 0 ? "\n" : "") + lines [i] ;
         }
         SetDlgItemText (hDlg, IDC_MESSAGE, str.c_str ()) ;
         if (question->Modified)
         {
           // Enter must not throw work away
           SendMessage (hDlg, DM_SETDEFID, IDDISCARD, 0) ;
           SetFocus (GetDlgItem (hDlg, IDDISCARD)) ;
         }

         GetClientRect (hText, &rect) ;
         if (width == 0)
           return (false) ;
         if (rect.right >= width + 10)
           return (false) ;
         diff = width - rect.right + 10 ;
         SetWindowPos (hText, NULL, 0, 0, rect.right + diff, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         GetWindowRect (hDlg, &rect) ;
         rect.right -= rect.left ;
         rect.bottom -= rect.top ;
         rect.right += diff ;
         SetWindowPos (hDlg, NULL, 0, 0, rect.right + 10, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         diff /= 2 ;
         NudgeChildWindow (hDlg, IDRELOAD, diff) ;
         NudgeChildWindow (hDlg, IDDISCARD, diff) ;
         NudgeChildWindow (hDlg, IDCANCEL, diff) ;
         NudgeChildWindow (hDlg, IDHELP, diff) ;
         return (false) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDRELOAD :
                EndDialog (hDlg, IDRELOAD) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDDISCARD :
                EndDialog (hDlg, IDDISCARD) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDCANCEL :
                EndDialog (hDlg, IDCANCEL) ;
                CCodeMax::SaveDialogActive = false ;
                return (true) ;

           case IDHELP :
                SendMessage (hMainWindow, KEYWORD_LOOKUP_MESSAGE, 0, (LPARAM) "auto-reload") ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

int ShowReloadDialog (const char *FileName, bool Modified)
{
  TReloadQuestion       question = { FileName, Modified } ;

  return ((int) DialogBoxParam (hInstance,
                                MAKEINTRESOURCE (IDD_RELOADFILE),
                                hMainWindow,
                                (DLGPROC) ReloadFileDialogProc,
                                (LPARAM) &question)) ;
}

INT_PTR CALLBACK SaveBeforeRenderDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   width ;
  int                   diff ;
  int                   retval ;
  int                   checkWidth ;
  char                  tick [128] ;
  std::string           str ;
  RECT                  rect ;
  HWND                  hText ;
  HWND                  hCheck ;

  switch (message)
  {
    case WM_INITDIALOG :
         hCheck = GetDlgItem (hDlg, IDC_CHECKBOX) ;
         GetWindowText (hCheck, tick, sizeof (tick)) ;
         width = GetTextWidth (hCheck, tick) ;
         if (width == 0)
         {
           GetWindowRect (hDlg, &rect) ;
           width = rect.right ;
         }
         GetClientRect (hCheck, &rect) ;
         checkWidth = rect.right + width ;
         SetWindowPos (hCheck, NULL, 0, 0, checkWidth, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         GetClientRect (hDlg, &rect) ;
         NudgeChildWindow (hDlg, IDC_CHECKBOX, (rect.right - checkWidth) / 2) ;

         str = std::string ("File '") + (LPCSTR) lParam + "' has changes that are not saved. Save it before the render?" ;
         SetDlgItemText (hDlg, IDC_MESSAGE, str.c_str ()) ;
         hText = GetDlgItem (hDlg, IDC_MESSAGE) ;
         width = GetTextWidth (hText, str.c_str ()) ;
         if (width == 0)
           return (false) ;
         GetClientRect (hText, &rect) ;
         if (rect.right >= width + 10)
           return (false) ;
         diff = width - rect.right + 10 ;
         SetWindowPos (hText, NULL, 0, 0, rect.right + diff, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         GetWindowRect (hDlg, &rect) ;
         rect.right -= rect.left ;
         rect.bottom -= rect.top ;
         rect.right += diff ;
         SetWindowPos (hDlg, NULL, 0, 0, rect.right + 10, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         diff /= 2 ;
         NudgeChildWindow (hDlg, IDSAVE, diff) ;
         NudgeChildWindow (hDlg, IDSAVEALL, diff) ;
         NudgeChildWindow (hDlg, IDNO, diff) ;
         NudgeChildWindow (hDlg, IDCANCEL, diff) ;
         NudgeChildWindow (hDlg, IDC_CHECKBOX, diff) ;

         return (false) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDSAVE :
           case IDSAVEALL :
           case IDNO :
           case IDCANCEL :
                retval = LOWORD (wParam) ;
                if (IsDlgButtonChecked (hDlg, IDC_CHECKBOX))
                  retval |= DONTASKAGAINFLAG ;
                EndDialog (hDlg, retval) ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

int ShowSaveBeforeRenderDialog (char *FileName)
{
  return ((int) DialogBoxParam (hInstance,
                                MAKEINTRESOURCE (IDD_SAVEBEFORERENDER),
                                hMainWindow,
                                (DLGPROC) SaveBeforeRenderDialogProc,
                                (LPARAM) FileName)) ;
}

static std::string RangeText (const EnterValueParams *p)
{
  return (std::to_string (p->min) + " to " + std::to_string (p->max)) ;
}

INT_PTR CALLBACK EnterValueDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   value ;
  BOOL                  good ;
  const EnterValueParams *p = (const EnterValueParams *) GetWindowLongPtr (hDlg, DWLP_USER) ;

  switch (message)
  {
    case WM_INITDIALOG :
         p = (const EnterValueParams *) lParam ;
         SetWindowLongPtr (hDlg, DWLP_USER, lParam) ;
         SetWindowText (hDlg, p->caption) ;
         SetDlgItemText (hDlg, IDC_MESSAGE, (std::string (p->label) + " (" + RangeText (p) + "):").c_str ()) ;
         // (the messages without a 32 take 16 bits, and a file can have more lines than those count)
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETRANGE32, p->min, p->max) ;
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETPOS32, 0, p->initial) ;
         SendDlgItemMessage (hDlg, IDC_EDIT, EM_LIMITTEXT, 9, 0) ;
         return (true) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
                value = (int) GetDlgItemInt (hDlg, IDC_EDIT, &good, FALSE) ;
                if (good && p->nearest)
                  value = max (p->min, min (value, p->max)) ;
                if (good && value >= p->min && value <= p->max)
                  EndDialog (hDlg, value) ;
                else
                {
                  MessageBox (hDlg, ("Please type a number from " + RangeText (p) + ".").c_str (), p->caption, MB_OK | MB_ICONEXCLAMATION) ;
                  SendMessage (hDlg, WM_NEXTDLGCTL, (WPARAM) GetDlgItem (hDlg, IDC_EDIT), TRUE) ;
                }
                return (true) ;

           case IDCANCEL :
                EndDialog (hDlg, -1) ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

// the number that was entered, -1 for none
int ShowEnterValueDialog (LPCSTR Caption, LPCSTR Label, int Min, int Max, int Initial, bool Nearest)
{
  int                   result ;
  EnterValueParams      params = { Caption, Label, Min, Max, Initial, Nearest } ;

  result = (int) DialogBoxParam (hInstance,
                                 MAKEINTRESOURCE (IDD_ENTERVALUE),
                                 hMainWindow,
                                 (DLGPROC) EnterValueDialogProc,
                                 (LPARAM) &params) ;
  // a dialog that goes with its owner, because the program ends, returns 0
  return (IsWindow (hMainWindow) ? result : -1) ;
}

// the size of the letters on paper, as the Preferences have it: 0 is the size that they have in the editor
static const int    MaxPointSize = 72 ;
static const char   PointSizeRange [] = "The point size can be from 0 to 72. With 0 the letters are as large as in the editor." ;

UINT_PTR CALLBACK PageSetupHook (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int         rc ;
  int         pointsize ;

  switch (message)
  {
    case WM_INITDIALOG :
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETRANGE, 0, (LPARAM) MAKELONG (MaxPointSize, 0)) ;
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETPOS, 0, (LPARAM) PrintPointSize) ;
         SendDlgItemMessage (hDlg, IDC_SPIN2, UDM_SETRANGE, 0, (LPARAM) MAKELONG (999, 0)) ;
         SendDlgItemMessage (hDlg, IDC_SPIN3, UDM_SETRANGE, 0, (LPARAM) MAKELONG (999, 0)) ;
         SendDlgItemMessage (hDlg, IDC_SPIN4, UDM_SETRANGE, 0, (LPARAM) MAKELONG (999, 0)) ;
         SendDlgItemMessage (hDlg, IDC_SPIN5, UDM_SETRANGE, 0, (LPARAM) MAKELONG (999, 0)) ;
         CheckDlgButton (hDlg, IDC_USECOLOR, PrintUseColor ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_USEFANCYTEXT, PrintUseFancyText ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_PAGENUMBERS, PrintUsePageNumbers ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_DATETIME, PrintUseDateTime ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_FILENAME, PrintUseFileName ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_BORDERFIRST + PrintUseBorder, BST_CHECKED) ;
         return (0) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
                pointsize = GetDlgItemInt (hDlg, IDC_POINTSIZE, &rc, FALSE) ;
                if (!rc || pointsize < 0 || pointsize > MaxPointSize)
                {
                  MessageBox (hDlg, PointSizeRange, "Invalid point size", MB_OK | MB_ICONEXCLAMATION) ;
                  SetFocus (GetDlgItem (hDlg, IDC_POINTSIZE)) ;
                  return (1) ;
                }
                PrintPointSize = pointsize ;
                PrintUseColor = IsDlgButtonChecked (hDlg, IDC_USECOLOR) == BST_CHECKED ;
                PrintUseFancyText = IsDlgButtonChecked (hDlg, IDC_USEFANCYTEXT) == BST_CHECKED ;
                PrintUsePageNumbers = IsDlgButtonChecked (hDlg, IDC_PAGENUMBERS) == BST_CHECKED ;
                PrintUseDateTime = IsDlgButtonChecked (hDlg, IDC_DATETIME) == BST_CHECKED ;
                PrintUseFileName = IsDlgButtonChecked (hDlg, IDC_FILENAME) == BST_CHECKED ;
                if (IsDlgButtonChecked (hDlg, IDC_BORDERNONE) == BST_CHECKED)
                  PrintUseBorder = 0 ;
                else if (IsDlgButtonChecked (hDlg, IDC_BORDERTHIN) == BST_CHECKED)
                  PrintUseBorder = 1 ;
                else if (IsDlgButtonChecked (hDlg, IDC_BORDERTHICK) == BST_CHECKED)
                  PrintUseBorder = 2 ;
                return (0) ;

           case IDCANCEL :
                return (0) ;
         }
         break ;
  }
  return (0) ;
}

UINT_PTR CALLBACK PrintHook (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int         rc ;
  int         pointsize ;

  switch (message)
  {
    case WM_INITDIALOG :
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETRANGE, 0, (LPARAM) MAKELONG (MaxPointSize, 0)) ;
         SendDlgItemMessage (hDlg, IDC_SPIN, UDM_SETPOS, 0, (LPARAM) PrintPointSize) ;
         CheckDlgButton (hDlg, IDC_USECOLOR, PrintUseColor ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_USEFANCYTEXT, PrintUseFancyText ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_PAGENUMBERS, PrintUsePageNumbers ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_DATETIME, PrintUseDateTime ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_FILENAME, PrintUseFileName ? BST_CHECKED : BST_UNCHECKED) ;
         CheckDlgButton (hDlg, IDC_BORDERFIRST + PrintUseBorder, BST_CHECKED) ;
         return (0) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
                pointsize = GetDlgItemInt (hDlg, IDC_POINTSIZE, &rc, FALSE) ;
                if (!rc || pointsize < 0 || pointsize > MaxPointSize)
                {
                  MessageBox (hDlg, PointSizeRange, "Invalid point size", MB_OK | MB_ICONEXCLAMATION) ;
                  SetFocus (GetDlgItem (hDlg, IDC_POINTSIZE)) ;
                  return (1) ;
                }
                PrintPointSize = pointsize ;
                PrintUseColor = IsDlgButtonChecked (hDlg, IDC_USECOLOR) == BST_CHECKED ;
                PrintUseFancyText = IsDlgButtonChecked (hDlg, IDC_USEFANCYTEXT) == BST_CHECKED ;
                PrintUsePageNumbers = IsDlgButtonChecked (hDlg, IDC_PAGENUMBERS) == BST_CHECKED ;
                PrintUseDateTime = IsDlgButtonChecked (hDlg, IDC_DATETIME) == BST_CHECKED ;
                PrintUseFileName = IsDlgButtonChecked (hDlg, IDC_FILENAME) == BST_CHECKED ;
                if (IsDlgButtonChecked (hDlg, IDC_BORDERNONE) == BST_CHECKED)
                  PrintUseBorder = 0 ;
                else if (IsDlgButtonChecked (hDlg, IDC_BORDERTHIN) == BST_CHECKED)
                  PrintUseBorder = 1 ;
                else if (IsDlgButtonChecked (hDlg, IDC_BORDERTHICK) == BST_CHECKED)
                  PrintUseBorder = 2 ;
                return (0) ;

           case IDCANCEL :
                return (0) ;
         }
         break ;
  }
  return (0) ;
}

