//******************************************************************************
///
/// @file windows/cmedit/builtin.cpp
///
/// The files that are built into the program, in the editor.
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
#include "cscintilla_res.h"
#include "editorinterface.h"
#include "..\pvdpi.h"

extern HWND                   hMainWindow ;
extern HINSTANCE              hInstance ;

static const char             Prefix [] = "<builtin>/" ;
static const size_t           PrefixLength = sizeof (Prefix) - 1 ;
static const BuiltinFiles     *Files ;

void SetBuiltinFiles (const BuiltinFiles *files)
{
  Files = files ;
}

bool IsBuiltinName (LPCSTR FileName)
{
  return (strncmp (FileName, Prefix, PrefixLength) == 0) ;
}

std::string BuiltinName (LPCSTR FileName)
{
  return (std::string (Prefix) + FileName) ;
}

bool ReadBuiltinFile (std::string &Name, std::string &Text)
{
  // a tab's name has room for _MAX_PATH characters
  return (Files != NULL && IsBuiltinName (Name.c_str ()) && Files->Read (Name, Text) && Name.size () < _MAX_PATH) ;
}

bool IsBuiltinInclude (LPCSTR FileName)
{
  if (Files == NULL || !IsBuiltinName (FileName))
    return (false) ;
  std::vector<std::string> names = Files->List () ;
  for (size_t i = 0 ; i < names.size () ; i++)
    if (_stricmp (names [i].c_str (), FileName + PrefixLength) == 0)
      return (true) ;
  return (false) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the dialog of File > Open Built-in Include File: a field, and the list of the names that what is typed there leaves

std::vector<std::string> NamesWithWords (const std::vector<std::string> &Names, const char *Words)
{
  std::vector<std::string>  result ;

  for (size_t i = 0 ; i < Names.size () ; i++)
    if (ContainsWords (Names [i].c_str (), Words))
      result.push_back (Names [i]) ;
  return (result) ;
}

// the controls that follow the edges of the dialog: the first two the right one, the list and the buttons the lower one too
static const int              FollowingControls [] = { IDC_BUILTIN_WORDS, IDC_BUILTIN_COUNT, IDC_BUILTIN_LIST, IDOK, IDCANCEL } ;
enum { FollowingCount = sizeof (FollowingControls) / sizeof (FollowingControls [0]), FirstLower = 2, FirstButton = 3 } ;

typedef struct
{
  std::vector<std::string>  Names ;
  std::string               Chosen ;
  int                       Dpi ;                      // when the dialog opened: the scale,
  SIZE                      Window ;                   // its size, which is the smallest it can have,
  RECT                      Client ;                   // the size without the frame,
  RECT                      Places [FollowingCount] ;  // and where the controls were
} BuiltinDialogData ;

static WNDPROC                OldWordsProc ;

// the field: the keys that move in the list do so from here too
static LRESULT CALLBACK WordsProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  if (message == WM_KEYDOWN && (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_PRIOR || wParam == VK_NEXT))
    return (SendDlgItemMessage (GetParent (hWnd), IDC_BUILTIN_LIST, message, wParam, lParam)) ;
  return (CallWindowProc (OldWordsProc, hWnd, message, wParam, lParam)) ;
}

static std::string ChosenName (HWND hDlg)
{
  char        str [_MAX_PATH] = "" ;
  LRESULT     item = SendDlgItemMessage (hDlg, IDC_BUILTIN_LIST, LB_GETCURSEL, 0, 0) ;

  if (item >= 0 && SendDlgItemMessage (hDlg, IDC_BUILTIN_LIST, LB_GETTEXTLEN, item, 0) < sizeof (str))
    SendDlgItemMessage (hDlg, IDC_BUILTIN_LIST, LB_GETTEXT, item, (LPARAM) str) ;
  return (str) ;
}

// the list for what is in the field. A file that is chosen stays so while it is on the list; else the first one is chosen
static void FillNames (HWND hDlg)
{
  BuiltinDialogData         *data = (BuiltinDialogData *) GetWindowLongPtr (hDlg, DWLP_USER) ;
  HWND                      list = GetDlgItem (hDlg, IDC_BUILTIN_LIST) ;
  std::string               chosen = ChosenName (hDlg) ;
  std::vector<std::string>  names ;
  char                      words [256] ;
  int                       item = 0 ;

  GetDlgItemText (hDlg, IDC_BUILTIN_WORDS, words, sizeof (words)) ;
  names = NamesWithWords (data->Names, words) ;
  SendMessage (list, WM_SETREDRAW, FALSE, 0) ;
  SendMessage (list, LB_RESETCONTENT, 0, 0) ;
  for (size_t i = 0 ; i < names.size () ; i++)
  {
    SendMessage (list, LB_ADDSTRING, 0, (LPARAM) names [i].c_str ()) ;
    if (names [i] == chosen)
      item = (int) i ;
  }
  if (!names.empty ())
    SendMessage (list, LB_SETCURSEL, item, 0) ;
  SendMessage (list, WM_SETREDRAW, TRUE, 0) ;
  InvalidateRect (list, NULL, TRUE) ;
  // the line above the list is its name for a screen reader too
  SetDlgItemText (hDlg, IDC_BUILTIN_COUNT, ("Built-in &files (" + std::to_string (names.size ()) + " of " + std::to_string (data->Names.size ()) + " shown):").c_str ()) ;
  EnableWindow (GetDlgItem (hDlg, IDOK), !names.empty ()) ;
}

static void RememberPlaces (HWND hDlg, BuiltinDialogData *Data)
{
  RECT        window ;

  Data->Dpi = DpiForWindowOrSystem (hDlg) ;
  GetWindowRect (hDlg, &window) ;
  Data->Window.cx = window.right - window.left ;
  Data->Window.cy = window.bottom - window.top ;
  GetClientRect (hDlg, &Data->Client) ;
  for (int i = 0 ; i < FollowingCount ; i++)
  {
    GetWindowRect (GetDlgItem (hDlg, FollowingControls [i]), &Data->Places [i]) ;
    MapWindowPoints (NULL, hDlg, (POINT *) &Data->Places [i], 2) ;
  }
}

// the controls for the size and the scale that the dialog has
static void PlaceControls (HWND hDlg, const BuiltinDialogData *Data)
{
  RECT        client ;
  int         dpi = DpiForWindowOrSystem (hDlg) ;

  GetClientRect (hDlg, &client) ;
  // how much larger the dialog is than when it opened, in the scale it had then
  int wider = MulDiv (client.right, Data->Dpi, dpi) - Data->Client.right ;
  int higher = MulDiv (client.bottom, Data->Dpi, dpi) - Data->Client.bottom ;
  for (int i = 0 ; i < FollowingCount ; i++)
  {
    RECT r = Data->Places [i] ;
    r.right += wider ;
    r.bottom += i >= FirstLower ? higher : 0 ;
    r.left += i >= FirstButton ? wider : 0 ;
    r.top += i >= FirstButton ? higher : 0 ;
    SetWindowPos (GetDlgItem (hDlg, FollowingControls [i]), NULL, MulDiv (r.left, dpi, Data->Dpi), MulDiv (r.top, dpi, Data->Dpi),
                  MulDiv (r.right - r.left, dpi, Data->Dpi), MulDiv (r.bottom - r.top, dpi, Data->Dpi), SWP_NOACTIVATE | SWP_NOZORDER) ;
  }
}

static INT_PTR CALLBACK BuiltinDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  BuiltinDialogData         *data = (BuiltinDialogData *) GetWindowLongPtr (hDlg, DWLP_USER) ;

  switch (message)
  {
    case WM_INITDIALOG :
         RememberPlaces (hDlg, (BuiltinDialogData *) lParam) ;
         SetWindowLongPtr (hDlg, DWLP_USER, lParam) ;
         OldWordsProc = (WNDPROC) SetWindowLongPtr (GetDlgItem (hDlg, IDC_BUILTIN_WORDS), GWLP_WNDPROC, (LONG_PTR) WordsProc) ;
         FillNames (hDlg) ;
         return (TRUE) ;

    case WM_SIZE :
         if (data != NULL && wParam != SIZE_MINIMIZED)
           PlaceControls (hDlg, data) ;
         return (TRUE) ;

    case WM_DPICHANGED :
         // Windows scales the dialog and its controls after this; they are placed once more when it has done so
         PostMessage (hDlg, WM_SIZE, SIZE_RESTORED, 0) ;
         break ;

    case WM_GETMINMAXINFO :
         if (data != NULL)
         {
           ((MINMAXINFO *) lParam)->ptMinTrackSize.x = MulDiv (data->Window.cx, DpiForWindowOrSystem (hDlg), data->Dpi) ;
           ((MINMAXINFO *) lParam)->ptMinTrackSize.y = MulDiv (data->Window.cy, DpiForWindowOrSystem (hDlg), data->Dpi) ;
         }
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_BUILTIN_WORDS :
                if (HIWORD (wParam) == EN_CHANGE)
                  FillNames (hDlg) ;
                return (TRUE) ;

           case IDC_BUILTIN_LIST :
                if (HIWORD (wParam) == LBN_DBLCLK)
                  SendMessage (hDlg, WM_COMMAND, IDOK, 0) ;
                return (TRUE) ;

           case IDOK :
                data->Chosen = ChosenName (hDlg) ;
                EndDialog (hDlg, IDOK) ;
                return (TRUE) ;

           case IDCANCEL :
                EndDialog (hDlg, IDCANCEL) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

void OpenBuiltinFileDialog (void)
{
  BuiltinDialogData         data ;

  if (Files == NULL)
    return ;
  data.Names = Files->List () ;
  if (DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_BUILTINFILES), hMainWindow, BuiltinDialogProc, (LPARAM) &data) == IDOK && !data.Chosen.empty ())
  {
    std::string name = BuiltinName (data.Chosen.c_str ()) ;
    LoadFile (&name [0]) ;
  }
}
