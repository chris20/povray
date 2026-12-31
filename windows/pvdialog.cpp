//******************************************************************************
///
/// @file windows/pvdialog.cpp
///
/// This module implements dialog-box routines for the Windows build of POV.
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

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <htmlhelp.h>
#include <shellapi.h>
#include <setjmp.h>
#include <string.h>
#include "pvengine.h"
#include "resource.h"
#include "pvedit.h"
#include "pvguiext.h"
#include "pvcommands.h"
#include "pvdisplay.h"
#include "pvdialog.h"
#include "pvbeside.h"
#include "pvfilename.h"
#include "pvnotices.h"
#include "pvqueue.h"
#include "renderpos.h"
#include "base/builtinfiles.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

bool                    otaChecked ;
std::string             otaTitle ;
std::string             otaText ;
std::string             otaHelpString ;             // (F1 asks for it again, see WM_HELP of the main window)


extern int              listbox_ychar ;
extern char             engineHelpPath [_MAX_PATH] ;
extern char             lastRenderName [_MAX_PATH] ;
extern char             lastRenderPath [_MAX_PATH] ;
extern char             lastQueuePath [_MAX_PATH] ;
extern char             RegionStr [128] ;
extern char             command_line [_MAX_PATH * 3] ;
extern char             source_file_name [_MAX_PATH] ;
extern bool             IsW95UserInterface ;
extern HWND             render_window ;
extern HWND             toolbar_window ;
extern HWND             aux_toolbar_window ;
extern HWND             window_list [MAX_WINDOWS] ;
extern HWND             rebar_window ;
extern HWND             StatusWindow ;
extern HWND             toolbar_cmdline ;
extern HWND             tab_window ;
extern HWND             main_window ;
extern unsigned         screen_width ;
extern unsigned         screen_height ;
extern unsigned         renderwin_8bits ;
extern unsigned         auto_render ;
extern HH_AKLINK        hh_aklink ;

// include prototype here to avoid the need to include commdlg.h in all files
extern void init_ofn (OPENFILENAME *ofn, HWND hWnd, char *title, char *name, int maxlen, char *lastPath, char *defaultExt);

static void AddQueue (HWND hWnd)
{
  char          name [32768] ;   // the most an ANSI file dialog can return
  char          *s ;
  char          str [_MAX_PATH] ;
  OPENFILENAME  ofnTemp ;

  if (TheFileQueue.Count () >= FileQueue::MaxFiles)
  {
    PovMessageBox ("File queue is full", "Cannot add any more files!") ;
    return ;
  }
  strcpy (name, lastRenderName) ;
  name [strlen (name) + 1] = '\0' ;
  validatePath (lastQueuePath) ;
  init_ofn (&ofnTemp, hWnd, "Add to Queue", name, sizeof (name), lastQueuePath, "pov") ;
  ofnTemp.lpstrFilter = "POV source and INI (*.pov;*.ini)\0*.pov;*.ini\0POV files (*.pov)\0*.pov\0INI files (*.ini)\0*.ini\0All Files (*.*)\0*.*\0" ;
  ofnTemp.Flags |= OFN_ALLOWMULTISELECT ;
  if (ChooseOpenName (&ofnTemp))
  {
    // convert spaces into NULL's if we're not using the new interface so it works with the below code
    if (!IsW95UserInterface)
      for (s = name ; *s ; s++)
        if (*s == ' ')
          *s = '\0' ;
    if (ofnTemp.nFileOffset < strlen (name))
    {
      strcpy (lastQueuePath, name) ;
      lastQueuePath [ofnTemp.nFileOffset - 1] = '\0' ;
      TheFileQueue.Add (name, false) ;
    }
    else
    {
      s = name ;
      strcpy (lastQueuePath, name) ;
      for (s += strlen (s) + 1 ; *s ; s += strlen (s) + 1)
      {
        joinPath (str, lastQueuePath, s) ;
        if (!TheFileQueue.Add (str, false))
        {
          PovMessageBox ("File queue is full", "Cannot add any more files!") ;
          break ;
        }
      }
    }
    update_queue_status (true) ;
  }
}

char *SelectSound (HWND hWnd, char *currentSound)
{
  int           result ;
  char          path [_MAX_PATH] ;
  static char   name [_MAX_PATH] ;
  OPENFILENAME  ofnTemp ;

  splitpath (currentSound, path, name) ;
  validatePath (path) ;
  init_ofn (&ofnTemp, hWnd, "Select Sound File", name, sizeof (name), path, "wav") ;
  ofnTemp.Flags &= ~OFN_HIDEREADONLY ;
  ofnTemp.lpstrFilter = "Sound Files (*.wav)\0*.wav\0All Files (*.*)\0*.*\0" ;
  if ((result = ChooseOpenName (&ofnTemp)) != 0)
    return (name) ;
  return (NULL) ;
}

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
  result = GetTextExtentPoint32 (hDC, text, (int) strlen(text), &extent) ;
  SelectObject (hDC, hOldFont) ;
  ReleaseDC (hWnd, hDC) ;
  if (!result)
    return (0) ;
  return (&extent) ;
}

int GetTextWidth (HWND hWnd, LPCSTR text)
{
  int         width = 0;
  int         result = 0;
  SIZE        extent;
  HDC         hDC ;
  HFONT       hFont = (HFONT) SendMessage (hWnd, WM_GETFONT, 0, 0) ;
  const char  *s;

  if (hFont == NULL)
    return (0) ;
  hDC = GetDC (hWnd) ;
  HFONT hOldFont = (HFONT) SelectObject (hDC, hFont);
  while (strlen(text) > 0)
  {
    if ((s = strchr(text, '\n')) == NULL)
      s = text + strlen(text) - 1;
    if ((result = GetTextExtentPoint32 (hDC, text, (int) (s - text), &extent)) == 0)
      return -1;
    text = s + 1;
    if (extent.cx > width)
      width = extent.cx;
  }
  SelectObject (hDC, hOldFont) ;
  ReleaseDC (hWnd, hDC) ;
  return width;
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

INT_PTR CALLBACK PovShortCommandLineDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  static bool had_region = false ;

  switch (message)
  {
    case WM_INITDIALOG :
         had_region = false ;
         hh_aklink.pszKeywords = "command-line options" ;
         CenterWindowRelative ((HWND) lParam, hDlg, true, true) ;
         FitWindowInWindow (NULL, hDlg) ;
         SetDlgItemText (hDlg, IDC_COMMANDLINE, command_line) ;
         if (RegionStr [0])
           if (strstr (command_line, RegionStr + 1) != NULL)
             had_region = true ;
         return (true) ;

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
         return (DefWindowProc (hDlg, message, wParam, lParam));

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_RENDER :
                GetDlgItemText (hDlg, IDC_COMMANDLINE, command_line, sizeof (command_line) - 1) ;
                SendMessage (toolbar_cmdline, WM_SETTEXT, 0, (LPARAM) command_line) ;

                // was there a region string on the command line before it was edited ?
                if (had_region)
                {
                  // if so, is it still there now, in an unchanged form ?
                  // (we look at RegionStr + 1 since they always start with a space).
                  if (strstr (command_line, RegionStr + 1) == NULL)
                  {
                    // it's not, so we remove the region string.
                    RegionStr [0] = '\0' ;
                  }
                }

                if (EditSaveModified (NULL) != 0)
                  EndDialog (hDlg, true) ;
                return (true) ;

           case IDCANCEL :
                EndDialog (hDlg, false) ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

// The window File Queue stands beside the main window while the program goes on, and shows the queue as it is: files that
// come or start to render meanwhile appear and leave, and what the user does here counts at once. (A window that has to be
// closed first would hold the queue up: as long as one is open, nobody notices that a render has ended.)

static HWND             FileQueueWindow ;       // while it is open

static std::string ListedFile (HWND List, int Index)
{
  std::string           file (SendMessage (List, LB_GETTEXTLEN, Index, 0) + 1, '\0') ;

  SendMessage (List, LB_GETTEXT, Index, (LPARAM) &file [0]) ;
  return (file.c_str ()) ;
}

void FileQueueChanged (void)
{
  int                   count = TheFileQueue.Count () ;
  int                   i ;
  bool                  same ;
  char                  str [64] = "The queue is empty" ;
  HWND                  list ;
  HWND                  focus = GetFocus () ;

  if (FileQueueWindow == NULL)
    return ;
  list = GetDlgItem (FileQueueWindow, IDC_FILEQUEUE) ;
  same = SendMessage (list, LB_GETCOUNT, 0, 0) == count ;
  for (i = 0 ; i < count && same ; i++)
    same = ListedFile (list, i) == TheFileQueue.File (i) ;
  if (!same)
  {
    std::string selected = ListedFile (list, (int) SendMessage (list, LB_GETCURSEL, 0, 0)) ;
    LRESULT top = SendMessage (list, LB_GETTOPINDEX, 0, 0) ;
    SendMessage (list, WM_SETREDRAW, false, 0) ;
    SendMessage (list, LB_RESETCONTENT, 0, 0) ;
    for (i = 0 ; i < count ; i++)
      SendMessage (list, LB_ADDSTRING, 0, (LPARAM) TheFileQueue.File (i).c_str ()) ;
    SendMessage (list, LB_SETTOPINDEX, top, 0) ;
    // the selected file stays selected wherever it stands now; if it has left, none is
    if (!selected.empty ())
      SendMessage (list, LB_SETCURSEL, SendMessage (list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) selected.c_str ()), 0) ;
    SendMessage (list, WM_SETREDRAW, true, 0) ;
    InvalidateRect (list, NULL, true) ;
  }

  if (count > 0)
    sprintf (str, "%d file%s in the queue", count, count != 1 ? "s" : "") ;
  SetDlgItemText (FileQueueWindow, IDC_QUEUEENTRIES, str) ;
  CheckDlgButton (FileQueueWindow, IDC_AUTORENDER, auto_render ? BST_CHECKED : BST_UNCHECKED) ;
  EnableWindow (GetDlgItem (FileQueueWindow, IDC_DELETEFILE), SendMessage (list, LB_GETCURSEL, 0, 0) != LB_ERR) ;
  EnableWindow (GetDlgItem (FileQueueWindow, IDC_CLEARQUEUE), count > 0) ;
  EnableWindow (GetDlgItem (FileQueueWindow, IDC_STARTQUEUE), TheFileQueue.AtOnce () < count) ;
  // a button that has nothing to do any more does not keep the keyboard
  if (focus != NULL && GetParent (focus) == FileQueueWindow && !IsWindowEnabled (focus))
    SendMessage (FileQueueWindow, WM_NEXTDLGCTL, (WPARAM) GetDlgItem (FileQueueWindow, IDCANCEL), true) ;
}

// Files dropped on this window go into the queue, whatever is set for those dropped on the main window.
static void DropOnQueue (HDROP Files)
{
  std::string           file ;
  std::vector<std::wstring> not_usable ;
  UINT                  count = DragQueryFile (Files, (UINT) -1, NULL, 0) ;

  for (UINT i = 0 ; i < count ; i++)
  {
    if (!NameInCodePage (DroppedName (Files, i), file))
    {
      not_usable.push_back (DroppedName (Files, i)) ;
      continue ;
    }
    const char          *name = file.c_str () ;
    if (is_non_primary_file (name))
      wrapped_printf ("File '%s' was not put into the queue: only scenes (.pov) and INI files can be rendered.", name) ;
    else if (!TheFileQueue.Add (name, false))
      wrapped_printf ("The file queue is full: file '%s' was not added.", name) ;
  }
  DragFinish (Files) ;
  update_queue_status (true) ;
  SayNotUsable (FileQueueWindow, not_usable) ;
}

static INT_PTR CALLBACK FileQueueProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   i ;
  HWND                  list ;

  switch (message)
  {
    case WM_INITDIALOG :
         CenterWindowRelative ((HWND) lParam, hDlg, true, true) ;
         FitWindowInWindow (NULL, hDlg) ;
         FileQueueWindow = hDlg ;
         CheckDlgButton (hDlg, IDC_RELOADQUEUE, GetHKCU("FileQueue", "ReloadOnStartup", 0)) ;
         DragAcceptFiles (hDlg, true) ;
         FileQueueChanged () ;
         return (true) ;

    case WM_DESTROY :
         FileQueueWindow = NULL ;
         return (true) ;

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
         return(DefWindowProc(hDlg, message, wParam, lParam));

    case WM_DROPFILES :
         DropOnQueue ((HDROP) wParam) ;
         return (true) ;

    case WM_HELP :
         SendMessage (hDlg, WM_COMMAND, IDC_CONTEXTHELP, 0) ;
         return (true) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDCANCEL :
                DestroyWindow (hDlg) ;
                return (true) ;

           case IDC_FILEQUEUE :
                if (HIWORD (wParam) == LBN_SELCHANGE)
                  FileQueueChanged () ;
                return (true) ;

           case IDC_DELETEFILE :
                list = GetDlgItem (hDlg, IDC_FILEQUEUE) ;
                i = (int) SendMessage (list, LB_GETCURSEL, 0, 0) ;
                if (TheFileQueue.Remove (i))
                {
                  // the file behind it is the selected one now, so that several can go one after the other
                  SendMessage (list, LB_DELETESTRING, i, 0) ;
                  SendMessage (list, LB_SETCURSEL, i < TheFileQueue.Count () ? i : i - 1, 0) ;
                  update_queue_status (true) ;
                }
                return (true) ;

           case IDC_CLEARQUEUE :
                SendMessage (main_window, WM_COMMAND, CM_CLEARQUEUE, 0) ;
                return (true) ;

           case IDC_STARTQUEUE :
                TheFileQueue.Start () ;
                FileQueueChanged () ;
                return (true) ;

           case IDC_ADDFILE :
                AddQueue (hDlg) ;
                return (true) ;

           case IDC_AUTORENDER :
                SendMessage (main_window, WM_COMMAND, CM_AUTORENDER, 0) ;
                return (true) ;

           case IDC_RELOADQUEUE :
                PutHKCU ("FileQueue", "ReloadOnStartup", IsDlgButtonChecked (hDlg, IDC_RELOADQUEUE)) ;
                return (true) ;

           case IDC_CONTEXTHELP :
                hh_aklink.pszKeywords = "File Queue" ;
                HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
                return (true) ;
         }
         break ;

    case WM_MEASUREITEM :
         if (wParam != IDC_FILEQUEUE)
           return (false) ;
         ((MEASUREITEMSTRUCT *) lParam)->itemHeight = listbox_ychar ;
         return (true) ;

    case WM_DRAWITEM :
         if (wParam != IDC_FILEQUEUE)
           return (false) ;
         draw_ordinary_listbox ((DRAWITEMSTRUCT *) lParam, true) ;
         return (true) ;
  }
  return (false) ;
}

void ShowFileQueue (void)
{
  if (FileQueueWindow != NULL)
    SetForegroundWindow (FileQueueWindow) ;
  else
    CreateDialogParam (hInstance, MAKEINTRESOURCE (IDD_FILEQUEUE), main_window, FileQueueProc, (LPARAM) main_window) ;
}

// The dialog manager handles the window's own keys: Tab, Enter, Esc, F1, Alt with the letters of its labels. Those of the
// program (F5 to render, Ctrl+S to save ...) work here too.
bool FileQueueMessage (MSG *Message)
{
  if (FileQueueWindow == NULL || (Message->hwnd != FileQueueWindow && !IsChild (FileQueueWindow, Message->hwnd)))
    return (false) ;
  if (TypedAstray (Message))
    return (true) ;
  if (Message->message == WM_KEYDOWN || Message->message == WM_SYSKEYDOWN)
    if (GetKeyState (VK_CONTROL) < 0 || (Message->wParam > VK_F1 && Message->wParam <= VK_F24))
      return (EditBesideKey ((UINT) Message->wParam)) ;
  return (IsDialogMessage (FileQueueWindow, Message) != FALSE) ;
}

INT_PTR CALLBACK PovFeatureAdviceDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  const UINT            FitMessage = WM_APP + 1 ;

  switch (message)
  {
    case WM_INITDIALOG :
         hh_aklink.pszKeywords = otaHelpString.c_str () ;
         SetWindowText (hDlg, otaTitle.c_str ()) ;
         SetDlgItemText (hDlg, IDC_ADVICETEXT, otaText.c_str ()) ;
         FitToText (hDlg, IDC_ADVICETEXT) ;
         CheckDlgButton (hDlg, IDC_DONTTELLMEAGAIN, otaChecked ? BST_CHECKED : BST_UNCHECKED) ;
         if (lParam == 0)
           lParam = (LPARAM) GetDesktopWindow () ;
         CenterWindowRelative ((HWND) lParam, hDlg, true, true) ;
         return (true) ;

    case WM_DPICHANGED :
         // (once the dialog manager has done its own part: the lines may be broken elsewhere at another scale)
         PostMessage (hDlg, FitMessage, 0, 0) ;
         break ;

    case FitMessage :
         FitToText (hDlg, IDC_ADVICETEXT) ;
         return (true) ;

    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSCROLLBAR:
    case WM_CTLCOLORSTATIC:
         return (DefWindowProc (hDlg, message, wParam, lParam));

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           // (Esc and the close box too: there is nothing here that could be canceled, and the tick is there for the user to see)
           case IDOK :
           case IDCANCEL :
                otaChecked = IsDlgButtonChecked (hDlg, IDC_DONTTELLMEAGAIN) == BST_CHECKED ;
                EndDialog (hDlg, true) ;
                return (true) ;

           case IDC_CONTEXTHELP :
                hh_aklink.pszKeywords = otaHelpString.c_str () ;
                HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
                return (true) ;
         }
         break ;

  }
  return (false) ;
}

INT_PTR CALLBACK RenderAlternativeFileDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                   width ;
  int                   max = 0;
  int                   diff ;
  char                  str [8192] ;
  char                  *s = str;
  char                  *s2;
  char                  srcname[_MAX_PATH];
  char                  altname[_MAX_PATH];
  RECT                  rect ;
  HWND                  hText ;
  const char            *src = source_file_name;
  const char            *alt = (LPCSTR) lParam;

  switch (message)
  {
    case WM_INITDIALOG :
         splitpath(src, NULL, srcname);
         splitpath(alt, NULL, altname);
         hText = GetDlgItem (hDlg, IDC_ALTERNATEFILETEXT) ;
         s += sprintf(s, "You have requested to render '%s'.\n\n", src);
         max = GetTextExtent(hText, str)->cx;
         s += sprintf(s, "This is an include file that has been used by another render during this session. ");
         s += sprintf(s, "The most recent use of %s was when rendering the below file:\n\n", srcname);
         s += sprintf(s2 = s, "\t%s\n\n", alt);
         if ((width = GetTextExtent(hText, s2)->cx) > max)
           max = width;
         s += sprintf(s, "If you prefer, POV-Ray will render %s instead of %s.\n\n", altname, srcname);
         s += sprintf(s, "If you select \"Yes, For This Session\", POV will render %s and remember your choice for this session. ", altname);
         s += sprintf(s, "If you select \"Yes, This Time\", you will be asked next time you render %s. ", srcname);
         s += sprintf(s, "If you select \"No, Don't Ask Again\", POV will render %s and won't bug you about it for the remainder of this session.\n", srcname);
         SetDlgItemText (hDlg, IDC_ALTERNATEFILETEXT, str) ;
         if (max <= 0)
           return (false) ;
         GetClientRect (hText, &rect) ;
         if (rect.right >= max + 10)
           return (false) ;
         diff = max - rect.right + 10 ;
         SetWindowPos (hText, NULL, 0, 0, rect.right + diff, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         GetWindowRect (hDlg, &rect) ;
         rect.right -= rect.left ;
         rect.bottom -= rect.top ;
         rect.right += diff ;
         SetWindowPos (hDlg, NULL, 0, 0, rect.right + 10, rect.bottom, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER) ;
         diff /= 2 ;
         NudgeChildWindow (hDlg, IDYES, diff) ;
         NudgeChildWindow (hDlg, IDOK, diff) ;
         NudgeChildWindow (hDlg, IDNO, diff) ;
         NudgeChildWindow (hDlg, IDHELP, diff) ;
         return (false) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDYES :
           case IDOK :
           case IDNO :
           case IDCANCEL :
                EndDialog (hDlg, LOWORD(wParam)) ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

// The offer to limit HDR highlights (HdrBrightPrompt): the monitor's headroom, then the limit chosen
static double           hdrHeadroom ;
static int              hdrChosen ;
static const int        hdrLimits [] = { 2, 4, 8 } ;
static const int        hdrLimitCount = 3 ;

INT_PTR CALLBACK PovHdrBrightDialogProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  char                  str [1024] ;
  HWND                  list ;
  int                   i ;

  switch (message)
  {
    case WM_INITDIALOG :
         sprintf (str, "The picture just rendered has highlights brighter than white, which this HDR monitor shows up to "
                       "%.1f times as bright as white.\n\n"
                       "If that is too bright, POV-Ray can limit how bright highlights are shown. Nothing up to white "
                       "changes, and the files written keep every value. You can change this later with %s.",
                  hdrHeadroom, CommandPath (CM_HDRDISPLAY).c_str ()) ;
         SetDlgItemText (hDlg, IDC_ADVICETEXT, str) ;
         // only the limits below what the monitor shows
         list = GetDlgItem (hDlg, IDC_HDRLIMITLIST) ;
         for (i = 0 ; i < hdrLimitCount && hdrLimits [i] < hdrHeadroom ; i++)
         {
           sprintf (str, "%d times white", hdrLimits [i]) ;
           SendMessage (list, CB_ADDSTRING, 0, (LPARAM) str) ;
         }
         SendMessage (list, CB_SETCURSEL, 0, 0) ;
         CheckDlgButton (hDlg, IDC_DONTTELLMEAGAIN, BST_CHECKED) ;
         CenterWindowRelative ((HWND) lParam, hDlg, true, true) ;
         return (true) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDOK :
           case IDC_HDRLIMIT :
                i = (int) SendDlgItemMessage (hDlg, IDC_HDRLIMITLIST, CB_GETCURSEL, 0, 0) ;
                hdrChosen = LOWORD (wParam) == IDC_HDRLIMIT && i >= 0 && i < hdrLimitCount ? hdrLimits [i] : 0 ;
                if (IsDlgButtonChecked (hDlg, IDC_DONTTELLMEAGAIN) == BST_CHECKED)
                  PutDontShowAgain ("HdrBrightHighlights", true) ;
                EndDialog (hDlg, true) ;
                return (true) ;

           case IDCANCEL :
                hdrChosen = 0 ;
                EndDialog (hDlg, false) ;
                return (true) ;

           case IDC_CONTEXTHELP :
                hh_aklink.pszKeywords = "Render Window Menu" ;
                HtmlHelp (NULL, engineHelpPath, HH_KEYWORD_LOOKUP, (DWORD_PTR) &hh_aklink) ;
                return (true) ;
         }
         break ;
  }
  return (false) ;
}

// The end of the first render that showed highlights above white in HDR, while nothing limits them: an offer to
// limit them. Returns the limit chosen (2, 4 or 8 times white), or 0 to keep full brightness. "Don't ask me again"
// (ticked at first) is [DontShowAgain] HdrBrightHighlights; closing the box keeps full brightness and asks again.
int HdrBrightPrompt (double headroom)
{
  hdrHeadroom = headroom ;
  hdrChosen = 0 ;
  DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_HDRBRIGHT), main_window, (DLGPROC) PovHdrBrightDialogProc, (LPARAM) main_window) ;
  return (hdrChosen) ;
}

// Shows the window with a text and "Don't tell me again", and says whether that was ticked when the user closed it.
static bool told_enough (const std::string &title, const std::string &text, const std::string &help, bool checked)
{
  otaTitle = title ;
  otaText = text ;
  otaHelpString = help ;
  otaChecked = checked ;
  return (DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_FEATUREADVICE), main_window, (DLGPROC) PovFeatureAdviceDialogProc, (LPARAM) main_window) > 0 && otaChecked) ;
}

void FeatureNotify (const char *labelStr, const char *titleStr, const char *textStr, const char *helpStr, bool checked)
{
  if (!GetDontShowAgain (labelStr) && told_enough (titleStr, textStr, helpStr, checked))
    PutDontShowAgain (labelStr, true) ;
}

// Several notices in one window (pvnotices.h). It is ticked at first, so that it comes once and not after each render.
void ShowNotices (const NoticeWindow &window)
{
  if (window.Keys.empty () || !told_enough (window.Title, window.Text, window.Help, true))
    return ;
  for (const std::string &key : window.Keys)
    PutDontShowAgain (key.c_str (), true) ;
}

}
