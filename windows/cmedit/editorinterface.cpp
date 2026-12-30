//******************************************************************************
///
/// @file windows/cmedit/editorinterface.cpp
///
/// This file is part of the CodeMax editor support code.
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
#include "menusupport.h"
#include "eventhandlers.h"
#include "editorinterface.h"
#include "dialogs.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"
#include "..\pvfolder.h"
#include "..\pvunderlaygui.h"
#include "msgpane.h"
#include "cscintilla_res.h"
#include "keymap.h"
#include "editcmds.h"
#include "tabdrag.h"
// povlangdef.h retired: LexPOV word lists are built by CScintilla::SetKeywordLists

#include <windowsx.h>
#include <cderr.h>
#include <gdiplus.h>
#include "sys/stat.h"

using namespace povwin;
using namespace Gdiplus;

typedef struct
{
  HMENU       hChild ;
  HMENU       hParent ;
  DWORD       index ;
} MenuParentInfo ;

LRESULT CALLBACK TabWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) ;
LRESULT CALLBACK DragPaneWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) ;
LRESULT CALLBACK HintWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) ;

int                     EditorCount ;
int                     TabIndex ;
int                     NotifyBase ;
int                     KeywordCount ;
int                     ExpansionAnchorCol = -1 ;   // where the word begins that a keyword is offered for; -1: none
int                     ExpansionAnchorLine ;
int                     ExpansionIndex ;
int                     ExpansionLastCol ;
int                     AutoSaveDelay ;
int                     AutoSaveCountdown ;
int                     EditDragOffset ;
int                     EditStartDragOffset ;
int                     EditStartDragY ;
bool                    MessagePaneVisible ;
bool                    IgnoreNext ;
bool                    ExpansionHasCompleteMatch ;
bool                    AutoRenderSave ;
bool                    EditPaneDragActive ;
bool                    PaneShutWhileDragged ;      // the splitter is held below half the pane's least height
bool                    PaneGivesWay ;              // no room for the pane and the editor both: hidden, still on
bool                    HadSaveModified;
bool                    WarnSaveModified = true;
char                    *Keywords [MAX_KEYWORDS] ;
char                    MessageWinTitle[] = "Messages";
HWND                    hMessageWindow ;
HWND                    hNotifyWindow ;
HWND                    hMainWindow ;
HWND                    hStatusWindow ;
HWND                    hTabWindow ;
HWND                    hTabWindowTooltip;
HWND                    hDividerWindow ;
HWND                    hCurrentHintWindow ;
HWND                    hCodeListWindow ;
HMENU                   hMainMenu ;
HMENU                   hPopupMenu ;
HMENU                   hFileMenu ;
HMENU                   hEditMenu ;
HMENU                   hSearchMenu ;
HMENU                   hTextMenu ;
HMENU                   hEditorMenu ;
HMENU                   hInsertMenu ;
HMENU                   hOlderFilesMenu ;
HMENU                   hWindowMenu ;
HMENU                   hTabMenu;
DWORD                   InsertThreadID ;
HANDLE                  hInsertThread ;
Bitmap                  *pCurrentHintBitmap;
CCodeMax                *Editors [MAX_EDITORS] ;
CCodeMax                *Editor ;
const char              *WindowList[MAX_EDITORS + 1];
CStdString              BinariesPath ;
CStdString              DocumentsPath;
CStdString              InitialDir ;
CStdString              ExpansionWord ;
CStdString              InsertPath ;
CStdString              POVRayIniPath ;
CStdString              IncludeFilename ;
CStdString              CommandLine ;
CStdString              EditIniDir ;            // the folder of the editor's own files (pvedit-keys.ini, ...)
static int              EditDpi = 96 ;          // DPI of the tab window: the pixel constants below are 96-DPI sizes
static HFONT            hTabFont ;

static int Px (int Pixels)
{
  return (ScaleForDpi (Pixels, EditDpi)) ;
}

int EditCurrentDpi (void)
{
  return (EditDpi) ;
}
CStdStringList          RecentFiles ;
CStdStringList          OlderFiles ;
CStdStringList          InsertMenuItems ;

WNDPROC                 OldTabWndProc ;

extern int              AutoReload ;
extern bool             CreateBackups ;
extern bool             LastOverwrite ;
extern bool             UndoAfterSave ;
extern HINSTANCE        hInstance ;
extern EditConfigStruct EditConfig ;

enum
{
  cmOpenContainingFolder = 1,
  cmCopyFilenameToClipboard,
  cmSaveThisFile,
  cmCloseThisFile,
  cmCloseOtherFiles,
  cmShiftTabLeft,
  cmShiftTabRight
};

//------------------------------------------------------------------------------------------------------------------------

void debug (char *format, ...)
{
#ifdef DEVELOPMENT
  char                  str [2048] ;
  va_list               arg_ptr ;

  va_start (arg_ptr, format) ;
  vsprintf (str, format, arg_ptr) ;
  va_end (arg_ptr) ;

  OutputDebugString (str) ;
#endif
}

//------------------------------------------------------------------------------------------------------------------------

bool CanFocus (HWND hWnd)
{
  while (hWnd)
  {
    if (!IsWindowVisible (hWnd) || !IsWindowEnabled (hWnd))
      return (false) ;
    hWnd = GetParent (hWnd) ;
  }
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------

void ShowMessage (const char *str, int type)
{
  MessageBox (hMainWindow, str, "POV-Ray for Windows", MB_OK | type) ;
}

//------------------------------------------------------------------------------------------------------------------------

void PutStatusMessage (const char *Message)
{
  SendMessage (hStatusWindow, SB_SETTEXT, StatusMessage, (LPARAM) Message) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Notices without a message box. Problems found in the editor's own files at start-up used to go to the status bar
// only, where the rest of start-up overwrote them before anyone saw them.

static std::string              NoticeStatus ;      // shown again while the status text is empty, until a key press
static std::vector<std::string> NoticeLines ;       // for the message window, sent on the first timer tick
static bool                     NoticeTimerRunning ;
static std::vector<std::string> WriteFailures ;     // files already reported this run (full path, lower case)

void EditMessageLine (const char *Text)
{
  if (hNotifyWindow != NULL && Text != NULL)
    SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyEditorMessage, (LPARAM) Text) ;
}

static void FlushNoticeLines (void)
{
  for (size_t i = 0 ; i < NoticeLines.size () ; i++)
    EditMessageLine (NoticeLines [i].c_str ()) ;
  NoticeLines.clear () ;
}

// the key map changed: the host sets the keys in its own menus again
void EditKeysChanged (void)
{
  if (hNotifyWindow != NULL)
    SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyKeysChanged, 0) ;
}

// a line for the message window: now if start-up is over, else with the first timer tick (when the pane is there)
void EditMessageLineLater (const char *Text)
{
  NoticeLines.push_back (Text) ;
  if (NoticeTimerRunning)
    FlushNoticeLines () ;
}

void EditNotice (const char *Status, const std::vector<std::string> &Details)
{
  NoticeStatus = Status ;
  PutStatusMessage (Status) ;
  NoticeLines.push_back (std::string ("Editor: ") + Status) ;
  for (size_t i = 0 ; i < Details.size () && i < 50 ; i++)
    NoticeLines.push_back ("  " + Details [i]) ;
  if (Details.size () > 50)
    NoticeLines.push_back ("  (and " + std::to_string (Details.size () - 50) + " more)") ;
  if (NoticeTimerRunning)
    FlushNoticeLines () ;                           // start-up is over: no need to wait for the banner
}

// Set by the host while an unattended start (/EXIT, /DEMO, /BENCHMARK) opens its files at start-up (the files of the
// last session and those of /EDIT): a file that cannot be opened is a notice then, not a message box that would hold
// the start until someone answers it. Files the user opens later are reported as usual.
static bool                     QuietOpenErrors ;

void EditQuietOpenErrors (bool Quiet)
{
  QuietOpenErrors = Quiet ;
}

void EditNoticeKeyPressed (void)
{
  NoticeStatus.clear () ;
}

void EditNoticeTimer (void)
{
  NoticeTimerRunning = true ;
  FlushNoticeLines () ;
  if (NoticeStatus.empty () || hStatusWindow == NULL)
    return ;
  if (LOWORD (SendMessage (hStatusWindow, SB_GETTEXTLENGTH, StatusMessage, 0)) == 0)
    PutStatusMessage (NoticeStatus.c_str ()) ;      // something cleared it: the notice has not been read yet
}

static CStdString WhatIsNotSaved (const char *File)
{
  CStdString name = GetBaseName (File) ;
  if (name.CompareNoCase ("pvedit-keys.ini") == 0)
    return ("key bindings") ;
  if (name.CompareNoCase ("pvedit-macros.ini") == 0)
    return ("macros") ;
  if (name.CompareNoCase ("pvengine.ini") == 0)
    return ("settings") ;
  return ("editor settings") ;
}

bool EditReportWriteFailure (const char *File)
{
  CStdString full = GetFullPath (File) ;
  full.ToLower () ;
  for (size_t i = 0 ; i < WriteFailures.size () ; i++)
    if (WriteFailures [i] == (LPCSTR) full)
      return (false) ;                              // once per file per run
  WriteFailures.push_back ((LPCSTR) full) ;
  CStdString status = GetBaseName (File) + " cannot be written (read-only?): " + WhatIsNotSaved (File) + " are not being saved" ;
  std::vector<std::string> details ;
  details.push_back (std::string ("File: ") + (LPCSTR) GetFullPath (File)) ;
  details.push_back ("Changes made in this session are kept until POV-Ray closes. Make the file writable to keep them.") ;
  EditNotice (status, details) ;
  return (true) ;
}

void EditResetWriteFailures (void)
{
  WriteFailures.clear () ;
  NoticeStatus.clear () ;
  NoticeLines.clear () ;
}

bool EditFileWritable (const char *File)
{
  DWORD attributes = GetFileAttributes (File) ;
  if (attributes == INVALID_FILE_ATTRIBUTES)
    return (true) ;                                 // not there yet: made when first needed
  if ((attributes & FILE_ATTRIBUTE_READONLY) != 0)
    return (false) ;
  // opening for writing and closing again changes neither the contents nor the time stamp
  HANDLE h = CreateFile (File, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) ;
  if (h == INVALID_HANDLE_VALUE)
    return (GetLastError () != ERROR_ACCESS_DENIED) ;
  CloseHandle (h) ;
  return (true) ;
}

void EditCheckSettingsFilesWritable (void)
{
  const char *files [] = { EDIT_INI_NAME, "pvedit-keys.ini", "pvedit-macros.ini" } ;

  for (int i = 0 ; i < 3 ; i++)
  {
    CStdString file = EditIniFile (files [i]) ;
    if (!EditFileWritable (file))
      EditReportWriteFailure (file) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void SetStatusLine (void)
{
  char                  str [256] ;
  CodemaxRange          range ;

  if (Editor != NULL)
  {
    SendMessage (hStatusWindow, SB_SETTEXT, StatusIns, (LPARAM) (Editor->IsOvertypeMode () ? "\tOvr" : "\tIns")) ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusModified, (LPARAM) (Editor->HasUnsavedText () ? "\tMod" : "")) ;
    Editor->GetSel (&range, false) ;
    sprintf (str, "\tL: %d", range.End.Line + 1) ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusLine, (LPARAM) str) ;
    sprintf (str, "\tC: %d", range.End.Col + 1) ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusCol, (LPARAM) (LPCSTR) str) ;
  }
  else
  {
    SendMessage (hStatusWindow, SB_SETTEXT, StatusIns, (LPARAM) "") ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusModified, (LPARAM) "") ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusLine, (LPARAM) "") ;
    SendMessage (hStatusWindow, SB_SETTEXT, StatusCol, (LPARAM) "") ;
  }
}

// the text in front has to be saved now, or no longer: the status line, and the title and "Save" of the main window
static void ShowModified (void)
{
  bool                  unsaved = Editor->HasUnsavedText () ;

  SendMessage (hStatusWindow, SB_SETTEXT, StatusModified, (LPARAM) (unsaved ? "\tMod" : "")) ;
  SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyModifiedChange, unsaved) ;
}

//------------------------------------------------------------------------------------------------------------------------

void ShowErrorMessage (CStdString Title, const char *Msg, int ErrorCode)
{
  char                  *buffer = NULL;
  CStdString            str (Msg) ;

  if (ErrorCode == 0)
    ErrorCode = GetLastError () ;
  PutStatusMessage (Msg) ;
  Title = Title == "" ? CStdString ("POV-Ray Editor") : CStdString ("File '") + Title + "'" ;
  if (ErrorCode != 0)
  {
    FormatMessage (FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
           NULL,
           ErrorCode,
           MAKELANGID (LANG_ENGLISH, SUBLANG_ENGLISH_US),
           (char *) &buffer,
           0,
           NULL) ;
    if (buffer != NULL)
    {
      str += strlen (buffer) > 45 ? ":\n\n" : ": " ;
      str += buffer ;
      LocalFree (buffer) ;
    }
  }
  MessageBox (hMainWindow, str, Title, MB_OK | MB_ICONEXCLAMATION) ;
}


//------------------------------------------------------------------------------------------------------------------------

int GetFileLength (LPCSTR FileName)
{
  struct stat st ;

  return (stat (FileName, &st) == 0 ? st.st_size : -1) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString GetBaseName (LPCSTR str)
{
  const char  *s;

  for (s = str + strlen (str) - 1 ; s >= str ; s--)
    if (*s == '\\' || *s == '/' || *s == ':')
      break ;
  if (s < str)
    return (str) ;
  return (CStdString (s + 1)) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString GetFilePath (LPCSTR str)
{
  int         pos ;
  const char  *s;

  for (s = str + strlen (str) - 1 ; s >= str ; s--)
    if (*s == '\\' || *s == '/' || *s == ':')
      break ;
  if (s < str)
    return ("") ;
  pos = (int) (s - str) ;
  return (CStdString (str, pos)) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString GetFileNameNoExt (LPCSTR str)
{
  CStdString  s1 = GetBaseName (str) ;
  const char  *s2 = strrchr (s1, '.') ;

  if (!s2)
    return (s1) ;
  return (s1.Left ((int) (s2 - (LPCSTR) s1))) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString GetFileExt (LPCSTR str)
{
  CStdString  s1 = GetBaseName (str) ;
  const char  *s2 = strrchr (s1, '.') ;

  if (!s2)
    return ("") ;
  return (s2 + 1) ;
}

//------------------------------------------------------------------------------------------------------------------------

bool ContainsWords (CStdString Text, CStdString Words)
{
  Text.MakeLower () ;
  Words.MakeLower () ;
  for (size_t start = 0 ; start < Words.size () ; )
  {
    size_t end = Words.find (' ', start) ;
    if (end == std::string::npos)
      end = Words.size () ;
    if (Text.find (Words.substr (start, end - start)) == std::string::npos)
      return (false) ;
    start = end + 1 ;
  }
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString GetFullPath (LPCSTR str)
{
  char        path [_MAX_PATH] ;
  char        *filename ;

  if (IsBuiltinName (str))
    return (str) ;
  // for a name that does not fit it returns the length that is needed
  DWORD length = GetFullPathName (str, sizeof (path), path, &filename) ;
  if (length > 0 && length < sizeof (path))
    return (path) ;
  return (str) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString EditIniFile (const char *Name)
{
  return (FixPath (EditIniDir + Name)) ;
}

CStdString FixPath (CStdString Name)
{
  bool        isUNC = false ;
  CStdString  result = Name.Trim () ;

  if (result.Left (2) == "\\\\")
  {
    result.Delete (0) ;
    isUNC = true ;
  }
  while (result.Replace ("\\\\", "\\")) ;
  if (isUNC)
    result.Insert (0, "\\") ;
  return (result) ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString UnquotePath (CStdString Name)
{
  CStdString  result = Name.Trim () ;

  result = result.TrimLeft ('"').TrimRight ('"').Trim () ;
  return (result) ;
}

//------------------------------------------------------------------------------------------------------------------------
// simple function to get the FILETIME for the underlying file on disk.
// If there is no file, or if it is built into the program, then this function will set the time to 'zero'.
void GetFileTimeFromDisk (LPCSTR FileName, FILETIME& time)
{
  HANDLE      hFile ;

  time.dwLowDateTime = time.dwHighDateTime = 0 ;
  if (FileName [0] != '\0' && !IsBuiltinName (FileName))
  {
    hFile = CreateFile (FileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) ;
    if (hFile != INVALID_HANDLE_VALUE)
    {
      GetFileTime (hFile, NULL, NULL, &time) ;
      CloseHandle (hFile) ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------

bool FileExists (LPCSTR FileName)
{
  struct stat st ;

  if (IsBuiltinName (FileName))
  {
    std::string name (FileName) ;
    std::string text ;
    return (ReadBuiltinFile (name, text)) ;
  }
  return (stat (FileName, &st) == 0 && (st.st_mode & _S_IFREG) != 0) ;
}

//------------------------------------------------------------------------------------------------------------------------

void UpdateWindowList (LPCSTR FileName)
{
  // it is legit to compare pointers here
  if (WindowList[0] == FileName)
    return;
  for (int i = 1; i < MAX_EDITORS + 1; i++)
  {
    if (WindowList[i] == NULL)
      break;
    if (WindowList[i] != FileName)
      continue;
    memmove(WindowList + 1, WindowList, sizeof(WindowList[0]) * i);
    WindowList[0] = FileName;
    UpdateWindowMenu();
    return;
  }

  memmove(WindowList + 1, WindowList, sizeof(WindowList) - sizeof(WindowList[0]));
  WindowList[0] = FileName;
  UpdateWindowMenu();
}

//------------------------------------------------------------------------------------------------------------------------

void RemoveFromWindowList (LPCSTR FileName)
{
  // it is legit to compare pointers here
  for (int i = 0; i < MAX_EDITORS + 1; i++)
  {
    if (WindowList[i] == FileName)
    {
      memmove(WindowList + i, WindowList + i + 1, sizeof(WindowList) - sizeof(WindowList[0]) * (i + 1));
      WindowList[MAX_EDITORS] = NULL;
      UpdateWindowMenu();
      break;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------

void ResetWindowList (void)
{
  memset(WindowList, 0, sizeof(WindowList));
  WindowList[0] = MessageWinTitle;
  UpdateWindowMenu();
}

//------------------------------------------------------------------------------------------------------------------------

void BuildDirList (HMENU hMenu, CStdString Path)
{
  int                   count ;
  int                   flags ;
  HMENU                 m ;
  HANDLE                handle ;
  CStdString            str ;
  CStdString            name ;
  CStdString            newpath ;
  CStdString            caption ;
  CStdStringList        sl ;
  MenuParentInfo        mp ;
  WIN32_FIND_DATA       data ;

  newpath = Path + "\\*.*" ;
  mp.hParent = hMenu ;
  if ((handle = FindFirstFile (newpath, &data)) != INVALID_HANDLE_VALUE)
  {
    do
    {
      if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
      {
        name = data.cFileName ;
        if (name == "." || name == "..")
          continue ;
        sl.AppendItem (name) ;
      }
    } while (FindNextFile (handle, &data)) ;
  }
  FindClose (handle) ;
  count = sl.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = sl [i] ;
    if (str.length () > 5 && str.Find (" - ") == 2)
      if (isalnum (str [0]) && isalnum (str [1]))
        str.Delete (0, 5) ;
    if (str != "-" && str.Left (10) != "----------")
    {
      m = CreateMenu () ;
      mp.hChild = m ;
      mp.index = GetMenuItemCount (hMenu) ;
      BuildDirList (m, Path + "\\" + sl [i]) ;
      flags = MF_POPUP ;
      if (GetMenuItemCount (hMenu) % 32 == 31)
        flags |= MF_MENUBARBREAK ;
      AppendMenu (hMenu, flags, (UINT_PTR) m, str) ;
      if (GetMenuItemCount (m) == 0)
        EnableMenuItem (hMenu, GetMenuItemCount (hMenu) - 1, MF_BYPOSITION | MF_GRAYED) ;
    }
    else
      AppendMenu (hMenu, MF_SEPARATOR, 0, 0) ;
  }
  newpath = Path + "\\*.txt" ;
  sl.Clear () ;
  if ((handle = FindFirstFile (newpath, &data)) != INVALID_HANDLE_VALUE)
    do
      if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        sl.AppendItem (data.cFileName) ;
    while (FindNextFile (handle, &data)) ;
  FindClose (handle) ;
  count = sl.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = GetFileNameNoExt (sl [i]) ;
    if (str.length () > 5 && str.Find (" - ") == 2)
      if (isalnum (str [0]) && isalnum (str [1]))
        str.Delete (0, 5) ;
    if (str != "-" && str.Left (10) != "----------")
    {
      flags = MF_STRING ;
      if (GetMenuItemCount (hMenu) % 32 == 31)
        flags |= MF_MENUBARBREAK ;
      AppendMenu (hMenu, flags, CM_FIRSTINSERTMENUITEM + InsertMenuItems.ItemCount (), str) ;
      InsertMenuItems.AppendItem (Path + "\\" + GetFileNameNoExt (sl [i])) ;
    }
    else
      AppendMenu (hMenu, MF_SEPARATOR, 0, 0) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

volatile LONG InsertMenuStale ;

static bool MenuIsOpen (void)
{
  GUITHREADINFO         info ;

  info.cbSize = sizeof (info) ;
  return (GetGUIThreadInfo (GetCurrentThreadId (), &info) != 0 &&
          (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) != 0) ;
}

bool RefreshInsertMenu (void)
{
  int         index ;

  // not under the hand of a user who is about to choose an entry: it stays noted until the menu is closed
  if (InsertMenuStale == 0 || MenuIsOpen ())
    return (false) ;
  InterlockedExchange (&InsertMenuStale, 0) ;       // before the folder is read: what changes meanwhile is noted again
  InsertMenuItems.Clear () ;
  index = GetMenuItemID (hInsertMenu, 0) == CM_INSERTMENUHELP ? 3 : 2 ;
  while (DeleteMenu (hInsertMenu, index, MF_BYPOSITION) != 0)
    { /* do nothing */ }
  BuildDirList (hInsertMenu, InsertPath) ;
  return (true) ;
}

DWORD InsertThread (LPDWORD lpdwParam)
{
  HANDLE      handle ;

  // The Windows API documentation -claims- that if this function fails it
  // will return INVALID_HANDLE_VALUE. In actual fact, on rare instances,
  // it will return NULL, thus causing all sorts of problems later in this
  // code (because we didn't test for it - as per the documentation and even
  // Microsoft's own sample code).

  // We handle this situation now by re-acquiring it below rather than exiting.
  handle = FindFirstChangeNotification (InsertPath, true, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME) ;
  while (true)
  {
    if (handle == INVALID_HANDLE_VALUE || handle == NULL)
    {
      Sleep (5000) ;
      handle = FindFirstChangeNotification (InsertPath, true, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME) ;
      if (handle == INVALID_HANDLE_VALUE || handle == NULL)
        Sleep (60000) ;
    }
    if (WaitForSingleObject (handle, INFINITE) != WAIT_OBJECT_0 || FindNextChangeNotification (handle) == 0)
    {
      FindCloseChangeNotification (handle) ;
      handle = INVALID_HANDLE_VALUE ;
      Sleep (10000) ;
      continue ;
    }
    // the menu belongs to the program's own thread, which builds it again
    InterlockedExchange (&InsertMenuStale, 1) ;
    Sleep (5000) ;
  }
  FindCloseChangeNotification (handle) ;
  return (0) ;
}

//------------------------------------------------------------------------------------------------------------------------

bool MakeFileNames (EditTagStruct *t, LPCSTR str)
{
  char        path [_MAX_PATH] ;
  char        *filename ;
  DWORD       length = GetFullPathName (str, sizeof (path), path, &filename) ;

  if (length >= sizeof (path) || (length == 0 && strlen (str) >= sizeof (t->LongName)))
    return (false) ;
  if (length == 0)
  {
    strcpy (t->LongName, str) ;
    strcpy (t->ShortName, GetBaseName (str)) ;
  }
  else if (filename == NULL)
  {
    t->LongName[0] = '\0';
    t->ShortName[0] = '\0';
  }
  else
  {
    strcpy (t->LongName, path) ;
    strcpy (t->ShortName, filename) ;
  }
  return (true) ;
}

std::string NameTooLongText (LPCSTR Name)
{
  std::string name = GetBaseName (Name) ;

  if (name.size () > 60)
    name = name.substr (0, 57) + "..." ;
  return ("The name '" + name + "' is too long: with its folder it can have at most " + std::to_string (_MAX_PATH - 1) + " characters.") ;
}

//------------------------------------------------------------------------------------------------------------------------

TSaveName FinishSaveName (const std::string &Typed, int Filter, std::string &Name)
{
  static const char * const endings [] = { ".pov", ".pov", ".inc", ".ini", ".txt" } ;    // the filters of AskFileName; the last one, all files, has none
  bool        added = false ;

  Name = Typed.substr (0, Typed.find_last_not_of ('.') + 1) ;
  if (Name == Typed && GetFileExt (Typed.c_str ()) == "" && Filter >= 1 && Filter <= (int) (sizeof (endings) / sizeof (endings [0])))
  {
    Name += endings [Filter - 1] ;
    added = true ;
  }
  if (Name.size () >= _MAX_PATH)
    return (snTooLong) ;
  return (added && FileExists (Name.c_str ()) ? snAsk : snSave) ;
}

//------------------------------------------------------------------------------------------------------------------------

int FindEditorIndex (LPCSTR FileName)
{
  CCodeMax    **e = Editors ;

  for (int i = 0 ; i < EditorCount ; i++, e++)
    if (_stricmp ((*e)->m_Tag.LongName, FileName) == 0)
      return (i) ;
  return (-1) ;
}

//------------------------------------------------------------------------------------------------------------------------

CCodeMax *FindEditor (LPCSTR FileName)
{
  CCodeMax    **e = Editors ;

  for (int i = 0 ; i < EditorCount ; i++, e++)
    if (_stricmp ((*e)->m_Tag.LongName, FileName) == 0)
      return (*e) ;
  return (NULL) ;
}

//------------------------------------------------------------------------------------------------------------------------

// why a file is not opened: in the status line while the program starts, otherwise in a box
static void SayNotOpened (const std::string &Text)
{
  if (QuietOpenErrors)
    EditNotice (Text.c_str (), std::vector<std::string> ()) ;
  else
    ShowMessage (Text.c_str (), MB_ICONEXCLAMATION) ;
}

// Opens a file, or a new one without a name (FileName is NULL), in a tab of its own. If it is open, its tab comes to the
// front and NULL is returned. IgnoreMissing: a name on the disk that has no file yet is a new file, and it is said if there
// is no built-in file of this name or if the name is too long; otherwise NULL is returned for all of them.
CCodeMax *CreateNewEditor (const char *FileName, bool ReadOnly, bool Show, bool IgnoreMissing)
{
  int                   lastError ;
  bool                  builtin = FileName != NULL && IsBuiltinName (FileName) ;
  std::string           builtinName ;
  std::string           builtinText ;
  CCodeMax              *c ;
  CStdString            fullname ;
  struct stat           st ;
  EditTagStruct         tag ;

  debug ("CreateNewEditor: '%s', RO=%d, Show=%d, IgnoreMissing=%d\n", FileName, ReadOnly, Show, IgnoreMissing) ;
  if (hTabWindow == NULL)
    return (NULL) ;
  if (FileName != NULL)
  {
    if (strlen(FileName) == 0)
      return (NULL) ;
    if (FileName[strlen(FileName) - 1] == '\\')
      return (NULL) ;
    fullname = GetFullPath (CStdString (FileName)) ;
    debug ("fullname = '%s'\n", (LPCSTR) fullname) ;
    if (FindEditorIndex (fullname) != -1)
    {
      SelectFile (fullname) ;
      return (NULL) ;
    }
    if (builtin)
    {
      builtinName = FileName ;
      if (!ReadBuiltinFile (builtinName, builtinText))
      {
        if (IgnoreMissing)
          SayNotOpened ("This version of POV-Ray has no built-in text file '" + std::string (GetBaseName (FileName)) + "'.") ;
        return (NULL) ;
      }
      strcpy (tag.LongName, builtinName.c_str ()) ;
      strcpy (tag.ShortName, GetBaseName (builtinName.c_str ())) ;
    }
    else
    {
      if (!MakeFileNames (&tag, FileName))
      {
        if (IgnoreMissing)
          SayNotOpened (NameTooLongText (FileName)) ;
        return (NULL) ;
      }
      if (!IgnoreMissing && !FileExists (tag.LongName))
        return (NULL) ;
    }
  }
  if (EditorCount == MAX_EDITORS)
  {
    if (QuietOpenErrors)
      EditNotice ("Maximum number of editing sessions reached", std::vector<std::string> (1, std::string ("File not opened: ") + (FileName != NULL ? FileName : "(new file)"))) ;
    else
      ShowMessage ("Maximum number of editing sessions reached", MB_ICONEXCLAMATION) ;
    return (NULL) ;
  }

  c = new CCodeMax (hTabWindow) ;
  c->SetReadOnly (ReadOnly || builtin) ;
  c->EnableGlobalProps (false) ;

  if (FileName != NULL)
  {
    c->m_Tag = tag ;
    if (builtin)
      c->LoadText (builtinText) ;
    else if (c->OpenFile (c->m_Tag.LongName) != CODEMAX_SUCCESS)
    {
      lastError = GetLastError () ;
      // CodeMax doesn't seem to like opening zero-length files.
      // so we check for ERROR_FILE_INVALID for a file with length 0
      // it's OK if that's the case
      if (lastError != ERROR_FILE_INVALID || stat (c->m_Tag.LongName, &st) != 0 || st.st_size > 0)
      {
        // file not found is OK, too
        if (lastError != ERROR_FILE_NOT_FOUND)
        {
          if (QuietOpenErrors)
          {
            std::vector<std::string> details (1, std::string ("File: ") + c->m_Tag.LongName) ;
            details.push_back ("Windows error " + std::to_string (lastError)) ;
            EditNotice ((std::string ("Failed to open file '") + c->m_Tag.ShortName + "'").c_str (), details) ;
          }
          else
            ShowErrorMessage (c->m_Tag.ShortName, "Failed to open file", lastError) ;
          delete c ;
          return (NULL) ;
        }
        else
          PutStatusMessage (CStdString ("File '") + c->m_Tag.LongName + "' not found ; new file assumed") ;
      }
      else
        PutStatusMessage (CStdString ("File '") + c->m_Tag.LongName + "' has zero length") ;
    }
    UpdateWindowList(c->m_Tag.LongName);
    c->UpdateFileTime () ;
  }
  else
    strcpy (c->m_Tag.ShortName, "Untitled") ;
  c->UnderlayFileNamed () ;
  c->SetLanguageBasedOnFileType () ;
  c->m_Index = EditorCount++ ;
  Editors [c->m_Index] = c ;
  c->SetupEditor (&EditConfig, false, EditorCount == 1) ;
  c->GetConfigFromInstance (&EditConfig) ;

  InsertTab (c->m_Tag.ShortName) ;

  if (Show)
  {
    TabCtrl_SetCurSel (hTabWindow, EditorCount) ;
    TabIndexChanged () ;
  }
  else
    ShowWindow (c->m_hWnd, SW_HIDE) ;

  return (c) ;
}

//------------------------------------------------------------------------------------------------------------------------

void ShowMessagePane (void)
{
  SetWindowPosition () ;
  if (TabCtrl_GetCurSel (hTabWindow) > 0)
  {
    bool shown = MessagePaneVisible && !PaneGivesWay ;
    ShowWindow (hMessageWindow, shown ? SW_SHOWNOACTIVATE : SW_HIDE) ;
    ShowWindow (hDividerWindow, shown ? SW_SHOW : SW_HIDE) ;
  }
  else
  {
    ShowWindow (hMessageWindow, SW_SHOW) ;
    ShowWindow (hDividerWindow, SW_HIDE) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void InsertTab (LPCSTR title)
{
  int         rows ;
  RECT        rect ;
  TCITEM      item ;

  rows = TabCtrl_GetRowCount (hTabWindow) ;
  item.mask = TCIF_TEXT ;
  item.pszText = (LPSTR) title ;
  TabCtrl_InsertItem (hTabWindow, TabCtrl_GetItemCount (hTabWindow), &item) ;
  if (rows != 0 && TabCtrl_GetRowCount (hTabWindow) != rows)
  {
    GetClientRect (hTabWindow, &rect) ;
    TabCtrl_AdjustRect (hTabWindow, FALSE, &rect) ;
    // what about when the small message window is showing ?
    MoveWindow (hMessageWindow, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
    for (int i = 0 ; i < EditorCount ; i++)
      MoveWindow (Editors [i]->m_hWnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
    povwin::UnderlayPanesMoved () ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void DeleteTab (int index)
{
  int         rows ;
  RECT        rect ;

  rows = TabCtrl_GetRowCount (hTabWindow) ;
  TabCtrl_DeleteItem (hTabWindow, index) ;
  if (rows != 1 && TabCtrl_GetRowCount (hTabWindow) != rows)
  {
    GetClientRect (hTabWindow, &rect) ;
    TabCtrl_AdjustRect (hTabWindow, FALSE, &rect) ;
    // what about when the small message window is showing ?
    MoveWindow (hMessageWindow, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
    for (int i = 0 ; i < EditorCount ; i++)
      MoveWindow (Editors [i]->m_hWnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
    povwin::UnderlayPanesMoved () ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void TabIndexChanged (void)
{
  TabIndex = TabCtrl_GetCurSel (hTabWindow) ;
  debug ("TabIndexChanged: %d\n", TabIndex) ;

  if (TabIndex == -1)
  {
    TabIndex = TabCtrl_GetItemCount (hTabWindow) - 1 ;
    TabCtrl_SetCurSel (hTabWindow, TabIndex) ;
  }
  if (TabIndex)
  {
    ShowWindow (hMessageWindow, MessagePaneVisible && !PaneGivesWay ? SW_SHOWNOACTIVATE : SW_HIDE) ;
    Editor = Editors [TabIndex - 1] ;
    ShowWindow (Editor->m_hWnd, SW_SHOW) ;
    BringWindowToTop (Editor->m_hWnd) ;
    SetActiveWindow (Editor->m_hWnd) ;
    if (IsWindowVisible (hMainWindow))
      if (CanFocus (Editor->m_hWnd))
        SetFocus (Editor->m_hWnd) ;
    Editor->GetConfigFromInstance (&EditConfig) ;
    for (int i = 0 ; i < EditorCount ; i++)
      if (Editors [i] != Editor)
        ShowWindow (Editors [i]->m_hWnd, SW_HIDE) ;
    UpdateWindowList(Editor->m_Tag.LongName);
  }
  else
  {
    if (TabIndex < 0)
    {
      MessageBox (hMainWindow, "Internal editor error: unknown tab destination", "POV-Ray for Windows", MB_OK | MB_ICONEXCLAMATION) ;
      TabIndex = 0 ;
      TabCtrl_SetCurSel (hTabWindow, TabIndex) ;
    }
    ShowWindow (hMessageWindow, SW_SHOW) ;
    SetActiveWindow (hMessageWindow) ;
    BringWindowToTop (hMessageWindow) ;
    SetFocus (hMessageWindow) ;
    for (int i = 0 ; i < EditorCount ; i++)
      ShowWindow (Editors [i]->m_hWnd, SW_HIDE) ;
    Editor = NULL ;
    UpdateWindowList(MessageWinTitle);
  }

  MacroEditorChanged (Editor) ;                     // a recording stops when its tab is left
  ShowMessagePane () ;
  SetStatusLine () ;
  SetMenuState () ;
  SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyTabChange, GetFlags ()) ;
  // the host has now put up the menu bar for this tab; while an editor is current, its letters are the
  // Alt + letter keys the Key Bindings dialog warns about
  HMENU bar = hMainWindow != NULL ? GetMenu (hMainWindow) : NULL ;
  if (Editor != NULL && bar != NULL)
    KeymapSetMenuBar (MenuBarMnemonics (bar)) ;
}

//------------------------------------------------------------------------------------------------------------------------

// the folder of pvengine.ini, where the editor's own settings files are too; called before CreateTabWindow.
// NoEarlierInstallation: nothing is taken over from an earlier version's registry settings. MayCreate: false in an
// unattended start, which makes neither the folder nor a settings file in it.
extern "C" void SetSettingsFolder (const char *Folder, bool NoEarlierInstallation, bool MayCreate)
{
  EditSettingsFolder = Folder ;
  EditNoEarlierInstallation = NoEarlierInstallation ;
  EditMayCreate = MayCreate ;
}

HWND CreateTabWindow (HWND MainWindowHandle, HWND StatusWindowHandle, const char *pBinariesPath, const char *pDocumentsPath)
{
  RECT                            rect ;
  WNDCLASSEX                      wc ;
  NONCLIENTMETRICS                ncm ;
  INITCOMMONCONTROLSEX            icex ;

  debug ("CreateTabWindow: %p %p %s %s\n", hMainWindow, hStatusWindow, pBinariesPath, pDocumentsPath) ;

  CScintilla::Initialise (hInstance) ;

  hMainWindow = MainWindowHandle ;
  hStatusWindow = StatusWindowHandle ;
  BinariesPath = pBinariesPath ;
  DocumentsPath = pDocumentsPath ;

  InsertPath = FixPath (DocumentsPath + "Insert Menu") ;
  if (EditSettingsFolder.IsEmpty ())
    EditSettingsFolder = DocumentsPath + "ini\\" ;
  POVRayIniPath = FixPath (EditSettingsFolder + "povray.ini") ;
  EditIniDir = FixPath (EditSettingsFolder) ;     // beside pvengine.ini (SetSettingsFolder)

  icex.dwSize = sizeof (INITCOMMONCONTROLSEX) ;
  icex.dwICC = ICC_WIN95_CLASSES ;
  InitCommonControlsEx (&icex) ;

  GetClientRect (hMainWindow, &rect) ;
  hTabWindow = CreateWindowEx (0L,
                               WC_TABCONTROL,
                               "",
                               WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_VISIBLE | TCS_FOCUSNEVER | TCS_MULTILINE | TCS_TOOLTIPS,
                               0,
                               0,
                               rect.right,
                               rect.bottom,
                               hMainWindow,
                               NULL,
                               hInstance,
                               NULL) ;
  hTabWindowTooltip = (HWND) SendMessage(hTabWindow, TCM_GETTOOLTIPS, 0, 0);
  InsertTab ("Messages") ;
  TabIndex = 0 ;
  ResetWindowList();

  EditDpi = DpiForWindowOrSystem (hTabWindow) ;
  if (NonClientMetricsForDpi (&ncm, EditDpi))
  {
    // set the tab font to the same as that used for the status bar
    if ((hTabFont = CreateFontIndirect (&ncm.lfStatusFont)) != NULL)
      SendMessage (hTabWindow, WM_SETFONT, (WPARAM) hTabFont, FALSE) ;
  }

  OldTabWndProc = (WNDPROC) SetWindowLongPtr (hTabWindow, GWLP_WNDPROC, (LONG_PTR) TabWndProc) ;

  hPopupMenu = GetSubMenu (LoadMenu (hInstance, "POPUPMENU"), 0) ;
  hMainMenu = LoadMenu (hInstance, "MAINMENU") ;
  hFileMenu = GetSubMenu (hMainMenu, 0) ;
  hEditMenu = GetSubMenu (hMainMenu, 1) ;
  hSearchMenu = GetSubMenu (hMainMenu, 2) ;
  hTextMenu = GetSubMenu (hMainMenu, 3) ;
  hEditorMenu = GetSubMenu (hMainMenu, 4) ;
  hInsertMenu = GetSubMenu (hMainMenu, 5) ;
  hWindowMenu = GetSubMenu (hMainMenu, 6) ;
  hOlderFilesMenu = SubMenuWith (hFileMenu, CM_OLDERFILES_DUMMYENTRY) ;

  hTabMenu = CreatePopupMenu();
  AppendMenu(hTabMenu, MF_STRING, cmOpenContainingFolder, "Open Containing &Folder");
  AppendMenu(hTabMenu, MF_STRING, cmCopyFilenameToClipboard, "&Copy Filename to Clipboard");
  AppendMenu(hTabMenu, MF_STRING, cmSaveThisFile, "&Save This File");
  AppendMenu(hTabMenu, MF_STRING, cmCloseThisFile, "Close &This File");
  AppendMenu(hTabMenu, MF_STRING, cmCloseOtherFiles, "Close &All But This");
  AppendMenu(hTabMenu, MF_STRING, cmShiftTabLeft, "Move Tab &Left");
  AppendMenu(hTabMenu, MF_STRING, cmShiftTabRight, "Move Tab &Right");

  // before the first editor is created (its constructor installs the key map), after the menus are loaded
  // (both set menu text)
  KeymapStartup () ;                                // the key set; on a first start, perhaps the old editor's keys
  MacrosLoad () ;

  CCodeMax::RegisterCommand (CM_SAVE, "Save", "Save the current file") ;
  CCodeMax::RegisterCommand (CM_SAVEAS, "SaveAs", "Save the current file under a different file name") ;
  CCodeMax::RegisterCommand (CM_SAVEALL, "SaveAll", "Save all modified files") ;
  CCodeMax::RegisterCommand (CM_EXIT, "Exit", "Exit POV-Ray for Windows") ;
  CCodeMax::RegisterCommand (CM_SHOWMESSAGES, "ShowMessages", "Show the mini message panel") ;
  CCodeMax::RegisterCommand (CM_NEWFILE, "NewFile", "Creates a new, unnamed file in the editor") ;
  CCodeMax::RegisterCommand (CM_OPENFILE, "OpenFile", "Opens an existing file via a file browse dialog") ;
  CCodeMax::RegisterCommand (CM_CLOSECURRENTFILE, "CloseFile", "Closes the current editor window, prompting for save if need be") ;
  CCodeMax::RegisterCommand (CM_CLOSEALLFILES, "CloseAllFiles", "Closes all editor windows, prompting for save as needed") ;
  CCodeMax::RegisterCommand (CM_CLOSEALLBUTTHIS, "CloseAllButThis", "Closes all editor windows other than the current one, prompting for save as needed") ;
  CCodeMax::RegisterCommand (CM_SHIFTLEFT, "MoveTabLeft", "Moves the current tab one place towards the start of the tab list") ;
  CCodeMax::RegisterCommand (CM_SHIFTRIGHT, "MoveTabRight", "Moves the current tab one place towards the end of the tab list") ;
  CCodeMax::RegisterCommand (CM_PRINT, "Print", "Displays the 'Print File' dialog") ;
  CCodeMax::RegisterCommand (CM_PAGESETUP, "PageSetup", "Displays the 'Page Setup' dialog") ;

  BuildDirList (hInsertMenu, InsertPath) ;

  hInsertThread = CreateThread (NULL, 32768, (LPTHREAD_START_ROUTINE) InsertThread, NULL, 0, &InsertThreadID) ;

  wc.cbSize = sizeof (wc) ;
  wc.hIconSm = NULL ;
  wc.cbClsExtra = 0 ;
  wc.cbWndExtra = 0 ;
  wc.hInstance = hInstance ;
  wc.lpszMenuName = NULL ;
  wc.hbrBackground = (HBRUSH) GetClassLongPtr (hTabWindow, GCLP_HBRBACKGROUND) ;
  wc.style = 0 ;
  wc.lpfnWndProc = HintWndProc;
  wc.hIcon = NULL ;
  wc.hCursor = NULL;
  wc.lpszClassName = "CMEDITINSERTMENUHINT" ;
  RegisterClassEx (&wc) ;

  hCurrentHintWindow = CreateWindowEx (WS_EX_TOPMOST | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE,
                                       "CMEDITINSERTMENUHINT",
                                       "",
                                       WS_POPUP | WS_DISABLED,
                                       0,
                                       0,
                                       32,
                                       32,
                                       hMainWindow,
                                       NULL,
                                       hInstance,
                                       NULL) ;

  wc.cbSize = sizeof (wc) ;
  wc.lpfnWndProc = DragPaneWndProc ;
  wc.hCursor = LoadCursor (hInstance, MAKEINTRESOURCE (IDC_VSPLIT)) ;
  wc.lpszClassName = "CMEDITDRAGPANE" ;
  RegisterClassEx (&wc) ;

  hDividerWindow = CreateWindowEx (WS_EX_TOPMOST | WS_EX_WINDOWEDGE,
                                   "CMEDITDRAGPANE",
                                   "",
                                   WS_CHILD,
                                   0,
                                   0,
                                   rect.right,
                                   Px (4),
                                   hTabWindow,
                                   NULL,
                                   hInstance,
                                   NULL) ;

  return (hTabWindow) ;
}

//------------------------------------------------------------------------------------------------------------------------

int CompareKeywords (const void *p1, const void *p2)
{
  return (strcmp (*((char **) p1), *((char **) p2))) ;
}

//------------------------------------------------------------------------------------------------------------------------

// The least room under an editor for the message pane and its splitter: five lines of the pane's text
static int PaneLeast (void)
{
  return (MessagePaneLinesHeight (5) + Px (4)) ;
}

// the editor's least height beside the pane: the pane gives way first
static int EditorLeast (void)
{
  return (Px (64)) ;
}

void SetWindowPosition (void)
{
  RECT        rect ;

  ShowWindow (hTabWindow, SW_SHOW) ;
  GetClientRect (hTabWindow, &rect) ;
  TabCtrl_AdjustRect (hTabWindow, FALSE, &rect) ;
  bool gaveWay = PaneGivesWay ;
  PaneGivesWay = false ;
  if (TabCtrl_GetCurSel (hTabWindow) > 0 && MessagePaneVisible)
  {
    // If shown at all, the pane is at least five lines high (a height stored smaller becomes that). With no room for it
    // and the editor both, it gives way: hidden, but still on, it comes back when there is room again.
    int least = PaneLeast () ;
    if (!PaneShutWhileDragged && EditDragOffset < least)
      EditDragOffset = least ;
    if (EditDragOffset > rect.bottom - EditorLeast ())
      EditDragOffset = rect.bottom - EditorLeast () ;
    if (PaneShutWhileDragged || EditDragOffset < least)
    {
      PaneGivesWay = !PaneShutWhileDragged ;
      ShowWindow (hMessageWindow, SW_HIDE) ;
      if (PaneShutWhileDragged)
      {
        // the splitter at the bottom, still held, the pane shut: let go here and it stays shut
        rect.bottom -= Px (4) ;
        MoveWindow (hDividerWindow, rect.left, rect.bottom, rect.right - rect.left, Px (4), TRUE) ;
      }
      else
        ShowWindow (hDividerWindow, SW_HIDE) ;
    }
    else
    {
      rect.bottom -= EditDragOffset ;
      MoveWindow (hMessageWindow, rect.left, rect.bottom + Px (4), rect.right - rect.left, EditDragOffset - Px (4), TRUE) ;
      MoveWindow (hDividerWindow, rect.left, rect.bottom, rect.right - rect.left, Px (4), TRUE) ;
      if (gaveWay)
      {
        ShowWindow (hMessageWindow, SW_SHOWNOACTIVATE) ;
        ShowWindow (hDividerWindow, SW_SHOW) ;
      }
    }
  }
  else
    MoveWindow (hMessageWindow, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
  for (int i = 0 ; i < EditorCount ; i++)
    MoveWindow (Editors [i]->m_hWnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
  // the render shown under the text stays where it is: its place is the room the text would have with no pane
  povwin::UnderlayPanesMoved () ;
  SetStatusLine () ;
}

// How much taller a file window would be with no message pane under the file windows (editorinterface.h): worked out
// from where the windows are, so that it holds whatever moved them
int EditUnderlayRoom (HWND Window)
{
  RECT        room ;
  RECT        window ;

  if (hTabWindow == NULL || Window == NULL || !GetClientRect (hTabWindow, &room) || !GetWindowRect (Window, &window))
    return (0) ;
  TabCtrl_AdjustRect (hTabWindow, FALSE, &room) ;
  MapWindowPoints (NULL, hTabWindow, (POINT *) &window, 2) ;
  return (room.bottom > window.bottom ? room.bottom - window.bottom : 0) ;
}

void SetWindowPosition (int x, int y, int w, int h)
{
  debug ("SetWindowPosition: %d,%d w=%d h=%d\n", x, y, w, h) ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return ;
  MoveWindow (hTabWindow, x, y, w, h, TRUE) ;
  SetWindowPosition () ;
}

void SetMessageWindow (HWND MsgWindow)
{
  RECT        rect ;

  debug ("SetMessageWindow: %p\n", MsgWindow) ;
  hMessageWindow = MsgWindow ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return ;
  GetClientRect (hTabWindow, &rect) ;
  TabCtrl_AdjustRect (hTabWindow, FALSE, &rect) ;
  MoveWindow (hMessageWindow, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
}

// The window's DPI changed (Per Monitor v2).
// Scintilla rescales its own text (it receives WM_DPICHANGED_AFTERPARENT); only our pixel sizes are redone here.
extern "C" void EditorDpiChanged (int Dpi)
{
  NONCLIENTMETRICS ncm ;

  if (Dpi <= 0 || hTabWindow == NULL)
    return ;
  int old = EditDpi ;
  EditDpi = Dpi ;
  if (NonClientMetricsForDpi (&ncm, Dpi))
  {
    HFONT font = CreateFontIndirect (&ncm.lfStatusFont) ;
    if (font != NULL)
    {
      SendMessage (hTabWindow, WM_SETFONT, (WPARAM) font, TRUE) ;
      if (hTabFont != NULL)
        DeleteObject (hTabFont) ;
      hTabFont = font ;
    }
  }
  // the message pane keeps its height in 96-DPI terms
  EditDragOffset = MulDiv (EditDragOffset, Dpi, old) ;
  EditStartDragOffset = MulDiv (EditStartDragOffset, Dpi, old) ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetMarginDpi (Dpi) ;
  SetWindowPosition () ;
}

extern "C" void ForwardToEditors (UINT message, WPARAM wParam, LPARAM lParam)
{
  // Scintilla asks its container to pass these on (ScintillaDoc, "Notifications" / WM_SETTINGCHANGE)
  for (int i = 0 ; i < EditorCount ; i++)
    SendMessage (Editors [i]->m_hWnd, message, wParam, lParam) ;
}

// The editor's settings live in pvedit.ini beside pvengine.ini. The registry key POV-Edit is only read, once, when
// the file does not exist yet (MigrateEditorSettings), so earlier versions keep their own settings. An unattended
// start (no EditMayCreate) makes no file: without one the editor runs on its defaults, with no file open.
void RestoreState (int RestoreFiles)
{
  debug ("RestoreState: %d\n", RestoreFiles) ;

  CStdString file = EditIniFile (EDIT_INI_NAME) ;
  EditNoRestore = RestoreFiles == 0 ;               // a run that restores no files leaves [Open Files] alone at exit
  if (GetFileAttributes (file) == INVALID_FILE_ATTRIBUTES && EditMayCreate)
  {
    CreateDirectory ((LPCSTR) EditIniDir, NULL) ;
    CStdString from = MigrateEditorSettings (file) ;
    debug ("RestoreState: %s created from %s\n", (LPCSTR) file, from.IsEmpty () ? "the defaults" : (LPCSTR) from) ;
  }
  CEditIni ini (file, "Editor") ;
  GetSettings (&ini, &EditConfig, RestoreFiles != 0) ;

  TabIndexChanged () ;
  MakeRecentMenus () ;
  MakeOlderMenus () ;
  SetMenuShortcuts () ;
  SetStatusLine () ;
  if (EditMayCreate)
    EditCheckSettingsFilesWritable () ;            // say so now if a settings file cannot be written
}

void SaveState (void)
{
  debug ("SaveState\n") ;
  if (hTabWindow == NULL)
    return ;                                        // it was written before the windows went; now every value would be 0

  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Editor") ;
  PutSettings (&ini, &EditConfig) ;
}

// pvedit.ini was saved from the editor: read it again and apply it to every open editor (the open-file list is not
// reopened, and the current tab stays as it is)
void ReloadEditorSettings (void)
{
  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Editor") ;
  GetSettings (&ini, &EditConfig, false) ;
  CCodeMax::SetFindReplaceMRUList (EditConfig.FindMRUList, true) ;
  CCodeMax::SetFindReplaceMRUList (EditConfig.ReplaceMRUList, false) ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetupEditor (&EditConfig, true, false) ;
  MakeRecentMenus () ;
  MakeOlderMenus () ;
  SetMenuShortcuts () ;
  if (hTabWindow != NULL)
    SetWindowPosition () ;
  MessageLookChanged () ;                           // [Messages], the scheme and the font, as saved
}

bool EditIniIsSettingsFile (const char *Path)
{
  return (_stricmp (GetFullPath (Path), GetFullPath (EditIniFile (EDIT_INI_NAME))) == 0) ;
}

bool SelectFile (const char *FileName)
{
  int         index ;

  debug ("SelectFile: %s\n", FileName) ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return (false) ;
  if (FileName == NULL)
    return (false) ;
  if ((index = FindEditorIndex (GetFullPath (FileName))) == -1)
    return (false) ;
  TabCtrl_SetCurSel (hTabWindow, index + 1) ;
  TabIndexChanged () ;
  return (true) ;
}

// shows a file that is built into the program, in a tab of its own. it can be read, searched and saved under another name,
// but not changed. a tab that has this file already comes to the front. false if there is no such file.
bool ShowBuiltinFile (const char *Name)
{
  debug ("ShowBuiltinFile: %s\n", Name) ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return (false) ;
  return (SelectFile (Name) || CreateNewEditor (Name, false, true, false) != NULL) ;
}

TReloadStep ReloadStep (int Setting, const FILETIME &Known, const FILETIME &OnDisk, bool Modified)
{
  if (Setting == 0 || CompareFileTime (&Known, &OnDisk) == 0)
    return (rlNothing) ;
  if (OnDisk.dwLowDateTime == 0 && OnDisk.dwHighDateTime == 0)
    return (rlMissing) ;
  return (Modified || Setting == 1 ? rlAsk : rlReload) ;
}

static bool             ReloadLater ;               // the program came to the front while a question about a file was open

// The program has come to the front: have other programs changed the files that are open here?
void CheckReload (void)
{
  bool                  ask = true ;
  CCodeMax              *e ;
  FILETIME              time ;
  TReloadStep           step ;
  static bool           active = false ;

  // A question about a file has to have its answer first: the end of another one would say that none is open any more
  // (SaveDialogActive), and what may not happen meanwhile could. The timer looks again.
  ReloadLater = AutoReload != 0 && (active || CCodeMax::SaveDialogActive) ;
  if (AutoReload == 0 || ReloadLater)
    return ;
  active = true ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    e = Editors [i] ;
    GetFileTimeFromDisk (e->m_Tag.LongName, time) ;
    step = ReloadStep (AutoReload, e->m_Tag.TimeSaved, time, e->IsModified ()) ;
    if (step == rlAsk)
    {
      // "Ignore All" ends the questions. the files that need none are still loaded
      if (ask)
      {
        switch (ShowReloadDialog (e->m_Tag.ShortName, e->IsModified ()))
        {
          case IDRELOAD :
               step = rlReload ;
               break ;

          case IDDISCARD :
               break ;

          default :
               ask = false ;
               break ;
        }
      }
      if (step == rlAsk)
        e->m_Tag.TimeSaved = time ;                 // not wanted: this state of the file is not asked about again
    }
    if (step == rlReload && !e->ReloadFile ())
      step = rlMissing ;
    if ((step == rlMissing) == e->m_FileMissing)
      continue ;
    e->m_FileMissing = step == rlMissing ;
    if (e->m_FileMissing)
      EditNotice ((std::string ("File '") + e->m_Tag.ShortName + "' was removed or cannot be read. The editor keeps its text.").c_str (),
                  std::vector<std::string> (1, e->m_Tag.LongName)) ;
    if (e == Editor)
      ShowModified () ;
  }
  active = false ;
}

bool ShowParseError (char *FileName, char *Message, int Line, int Col)
{
  bool        isthis = false ;

  debug ("ShowParseError: '%s', '%s', %d, %d\n", FileName, Message, Line, Col) ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return (false) ;
  if (Editor != NULL)
    if (_stricmp (Editor->m_Tag.LongName, FileName) == 0)
      isthis = true ;
  if (!isthis)
  {
    if (!IsMenuItemChecked (CM_AUTOLOADERRORFILE))
      return (false) ;
    if (!SelectFile (FileName))
      if (CreateNewEditor (FileName, false, true, false) == NULL)
        return (false) ;
  }
  Editor->SetLineNo (Line) ;
  Editor->SetColNo (Col) ;
  Editor->SetErrorLine (Line, Message) ;            // the message beside the line as well
  PutStatusMessage (Message) ;
  ShowMessages (false) ;
  return (true) ;
}

// From the message pane (a double-click on a warning, say): open the file if it is not open, whatever Auto-Load Error
// File says, and put the caret at the line and column, with no error marker. The message pane stays: from the
// Messages tab it becomes the small pane under the editor.
bool GotoFilePosition (const char *FileName, int Line, int Col)
{
  debug ("GotoFilePosition: '%s', %d, %d\n", FileName, Line, Col) ;
  if (hMainWindow == NULL || hTabWindow == NULL || FileName == NULL || *FileName == '\0')
    return (false) ;
  bool fromMessages = TabCtrl_GetCurSel (hTabWindow) == 0 ;
  CStdString fullname = GetFullPath (CStdString (FileName)) ;
  if (fromMessages || Editor == NULL || _stricmp (Editor->m_Tag.LongName, fullname) != 0)
  {
    if (!SelectFile (fullname))
    {
      if (!FileExists (fullname))
      {
        PutStatusMessage (CStdString ("File '") + fullname + "' not found") ;
        return (false) ;
      }
      // reports a file it cannot open
      if (CreateNewEditor (fullname, false, true, false) == NULL)
        return (false) ;
    }
  }
  if (Editor == NULL)
    return (false) ;
  if (fromMessages && !MessagePaneVisible)
  {
    MessagePaneVisible = true ;
    ShowMessagePane () ;
  }
  if (Line > 0)
  {
    Editor->SetLineNo (Line) ;
    Editor->SetColNo (Col > 0 ? Col : 1) ;
  }
  if (CanFocus (Editor->m_hWnd))
    SetFocus (Editor->m_hWnd) ;
  return (true) ;
}

// Opens the files that the "Open" dialog returned: one name with its folder, or a folder and names in it, each with a NUL
// at the end (First: where the first name begins). For a name without a file the dialog has asked whether to make it: it
// gets a tab for a new file. Returns how many tabs were opened.
int OpenChosenFiles (const char *Names, int First)
{
  CStdString            fileName ;
  int                   count = 0 ;

  InitialDir = Names ;
  if (First == 0 || Names [First - 1] != '\0')
    InitialDir = GetFilePath (InitialDir) ;
  for (const char *s = Names + First ; *s != '\0' ; s += strlen (s) + 1)
  {
    fileName = InitialDir + "\\" + s ;
    if (FindEditorIndex (fileName) != -1)
      SelectFile (fileName) ;
    else if (CreateNewEditor (fileName, false, false, true) != NULL)
    {
      AddToRecent (EncodeFilename(fileName)) ;
      count++ ;
    }
    else if (EditorCount == MAX_EDITORS)
      break ;                                       // it has been said that there is no room for more
  }
  return (count) ;
}

bool BrowseFile (bool CreateNewWindow)
{
  int                   ok = 0 ;
  OPENFILENAME          ofn ;
  char                  szFile [32768] = "" ;   // the most an ANSI file dialog can return

  debug ("BrowseFile: %d\n", CreateNewWindow) ;
  if (hMainWindow == NULL || hTabWindow == NULL)
    return (false) ;
  ZeroMemory (&ofn, sizeof (ofn)) ;
  ofn.lStructSize = sizeof (ofn) ;
  ofn.hwndOwner = hMainWindow ;
  ofn.lpstrFile = szFile ;
  ofn.nMaxFile = sizeof (szFile) ;
  ofn.lpstrFilter = "POV-Ray Files (*.pov;*.inc;*.ini;*.mac;*.mcr)\0*.pov;*.inc;*.ini;*.mac;*.mcr\0"
                    "POV-Ray Source (*.pov)\0*.pov\0"
                    "Include Files (*.inc;*.mac;*.mcr)\0*.inc;*.mac;*.mcr\0"
                    "INI files (*.ini)\0*.ini\0"
                    "Text Files (*.txt)\0*.txt\0"
                    "All Files (*.*)\0*.*\0" ;
  ofn.nFilterIndex = 1 ;
  ofn.lpstrFileTitle = NULL ;
  ofn.nMaxFileTitle = 0 ;
  ofn.lpstrInitialDir = InitialDir ;
  ofn.lpstrDefExt = "pov" ;
  ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXTENSIONDIFFERENT ;
  ofn.Flags |= OFN_CREATEPROMPT | OFN_ALLOWMULTISELECT | OFN_EXPLORER ;

  if (GetOpenFileName ((struct tagOFNA *) &ofn) != 0)
    ok = OpenChosenFiles (szFile, ofn.nFileOffset) ;
  else if (CommDlgExtendedError () == FNERR_BUFFERTOOSMALL)
    ShowMessage ("Too many files were selected to open in one go.\n\nPlease select fewer files at a time.", MB_ICONEXCLAMATION) ;
  if (ok)
  {
    TabCtrl_SetCurSel (hTabWindow, EditorCount) ;
    TabIndex = EditorCount ;
    TabIndexChanged () ;
  }
  return (ok != 0) ;
}

bool LoadFile (char *FileName)
{
  bool        result ;

  result = CreateNewEditor (FileName, false, true, true) != NULL ;
  if (result && FileName != NULL)
    AddToRecent (EncodeFilename(FileName)) ;
  return (result) ;
}

bool ExternalLoadFile (char *ParamString)
{
  int                   Line ;
  CCodeMax              *e ;
  CStdString            params = ParamString ;
  CStdString            FileName ;

  debug ("ExternalLoadFile: %s\n", ParamString) ;
  if (params == "" || params [1] == ',')
    return (false) ;
  FileName = GetFullPath (DecodeFilename(GetNextField(params))) ;
  e = FindEditor (FileName) ;
  if (e == NULL)
    if ((e = CreateNewEditor (FileName, false, false, true)) == NULL)
      return (false) ;
  SelectFile (FileName) ;
  if (params != "")
    e->SetLineNo (Line = atoi (GetNextField (params))) ;
  if (params != "")
    e->SetColNo (atoi (GetNextField (params))) ;
  if (params != "")
  {
    e->SetTopLine (atoi (GetNextField (params))) ;
    e->SetLineNo (Line) ;
  }
  if (params != "")
    e->SetLanguage ((TLanguage) atoi (GetNextField (params))) ;
  AddToRecent (EncodeFilename(FileName)) ;
  SetStatusLine () ;
  return (true) ;
}

// Takes the editor at index out of the list, and its tab out of the strip. The tab in front keeps its file; if that is
// the file which goes (Editor is NULL then), the caller chooses another.
static void RemoveEditor (int index)
{
  EditorListRemove (Editors, EditorCount, index) ;
  DeleteTab (index + 1) ;
  if (Editor != NULL)
    TabIndex = Editor->m_Index + 1 ;
}

bool CloseAll (CCodeMax *except /* = NULL */)
{
  bool                  saveAll = false ;
  bool                  cancel = false ;
  bool                  soundPlayed = false ;
  bool                  discard ;
  CCodeMax              *e ;
  TSaveType             result ;

  if (CCodeMax::SaveDialogActive)
    return (false) ;

  UpdateRecent () ;
  for (int i = EditorCount - 1 ; i >= 0 && !cancel ; i--)
  {
    e = Editors [i] ;
    if (e == except)
      continue;
    if (e->HasUnsavedText ())
    {
      discard = false ;
      if (!saveAll)
      {
        if (!soundPlayed)
        {
          PlaySound ("SystemQuestion", NULL, SND_ASYNC | SND_ALIAS | SND_NOWAIT) ;
          soundPlayed = true ;
        }
        switch (ShowFileChangedDialog (e, true))
        {
          case IDSAVEALL :
               saveAll = true ;
               break ;

          case IDSAVE :
               break ;

          case IDDISCARD :
               discard = true ;
               break ;

          case IDCANCEL :
               cancel = true ;
               continue ;

          default :
               cancel = true ;
               continue ;
        }
      }
      if (!discard)
      {
        while ((result = e->TrySave (true)) == stRetry) ;
        if (result == stCancel)
        {
          cancel = true;
          continue ;
        }
      }
    }
    RemoveFromWindowList(e->m_Tag.LongName);
    if (e == Editor)
      Editor = NULL ;
    delete e ;
    RemoveEditor (i) ;
  }
  if (Editor == NULL)
  {
    TabCtrl_SetCurSel (hTabWindow, EditorCount > 0 ? 1 : 0) ;
    TabIndexChanged () ;
  }
  return (!cancel) ;
}

// the tab at index moves one place left or right (the tab context menu, Window > Move Tab Left / Right)
void ShiftTab(bool left, int index)
{
  MoveEditorTab (index, left ? index - 1 : index + 1) ;
}

// The one place that reorders the file tabs (dragging, Move Tab Left / Right, the tab menu). Every list keyed by tab
// position moves together:
//   - Editors [] and each editor's m_Index (tab i + 1 shows Editors [i]);
//   - the tab items' text (TCIF_TEXT, the file's short name; the tab control has no images or item data here);
//   - the current tab (TabIndex and the control's selection follow the current editor; the editor shown, its
//     modified flag, read-only state and macro recording belong to the editor and move with it);
//   - the tooltips, which TTN_GETDISPINFO reads from Editors [idFrom - 1] when they are shown;
//   - [Open Files] in pvedit.ini, written from Editors [] in order with CurrentTab at exit (PutSettings).
// Not keyed by position, so untouched: the Window menu (WindowList, most recently used first, by file name), the
// recent and older file lists (by file name), Move Tab Left / Right's greying (from m_Index at each SetMenuState).
bool MoveEditorTab (int FromTab, int ToTab)
{
  int                       count = EditorCount + 1 ;
  std::vector<CCodeMax *>   tabs (count) ;
  TCITEM                    item ;

  if (hTabWindow == NULL || !TabMoveValid (count, 1, FromTab, ToTab))
    return (false) ;
  tabs [0] = NULL ;                                 // the Messages tab: fixed
  for (int i = 0 ; i < EditorCount ; i++)
    tabs [i + 1] = Editors [i] ;
  TabModelMove (&tabs [0], count, 1, FromTab, ToTab) ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    Editors [i] = tabs [i + 1] ;
    Editors [i]->m_Index = i ;
  }
  int rows = TabCtrl_GetRowCount (hTabWindow) ;
  for (int t = FromTab < ToTab ? FromTab : ToTab ; t <= (FromTab < ToTab ? ToTab : FromTab) ; t++)
  {
    item.mask = TCIF_TEXT ;
    item.pszText = Editors [t - 1]->m_Tag.ShortName ;
    TabCtrl_SetItem (hTabWindow, t, &item) ;
  }
  TabIndex = Editor != NULL ? Editor->m_Index + 1 : 0 ;
  TabCtrl_SetCurSel (hTabWindow, TabIndex) ;
  if (TabCtrl_GetRowCount (hTabWindow) != rows)
    SetWindowPosition () ;                          // with tabs in rows, other widths can need another row
  SetMenuState () ;
  return (true) ;
}

// the file tabs in as many rows as they need (TCS_MULTILINE, as before), or in one row that scrolls with the
// control's arrows. Window > Multi-line Tabs; [Editor] MultiLineTabs in pvedit.ini.
static bool MultiLineTabs = true ;

bool GetMultiLineTabs (void)
{
  return (MultiLineTabs) ;
}

void SetMultiLineTabs (bool MultiLine)
{
  MultiLineTabs = MultiLine ;
  if (hTabWindow == NULL)
    return ;
  LONG_PTR style = GetWindowLongPtr (hTabWindow, GWL_STYLE) ;
  LONG_PTR want = MultiLine ? (style | TCS_MULTILINE) : (style & ~(LONG_PTR) TCS_MULTILINE) ;
  if (want == style)
    return ;
  SetWindowLongPtr (hTabWindow, GWL_STYLE, want) ;
  SetWindowPos (hTabWindow, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED) ;
  RECT r ;
  GetClientRect (hTabWindow, &r) ;
  SendMessage (hTabWindow, WM_SIZE, SIZE_RESTORED, MAKELPARAM (r.right, r.bottom)) ;   // the control lays its tabs out again
  SetWindowPosition () ;
  InvalidateRect (hTabWindow, NULL, TRUE) ;
}

bool CloseFile (int index)
{
  int                   result ;
  CCodeMax              *e ;

  debug ("CloseFile: %d\n", index) ;

  if (index-- < 1)
    return (false) ;
  if (CCodeMax::SaveDialogActive)
    return (false) ;

  UpdateRecent () ;
  e = Editors [index] ;
  if (e->HasUnsavedText ())
  {
    PlaySound ("SystemQuestion", NULL, SND_ASYNC | SND_ALIAS | SND_NOWAIT) ;
    switch (ShowFileChangedDialog (e, false))
    {
      case IDSAVE :
      case IDSAVEALL :
           while ((result = e->TrySave (false)) == stRetry) ;
           if (result == stCancel)
             return (false) ;
           break ;

      case IDDISCARD :
           break ;

      case IDCANCEL :
           return (false) ;

      default :
           return (false) ;
    }
  }
  RemoveFromWindowList(e->m_Tag.LongName);
  if (e == Editor)
    Editor = NULL ;
  RemoveEditor (index) ;
  if (Editor == NULL)
  {
    TabCtrl_SetCurSel (hTabWindow, TabIndex = index + 1) ;
    TabIndexChanged () ;
  }
  delete e ;
  return (true) ;
}

bool CloseFile (char *FileName)
{
  int                   index ;
  int                   result ;
  CCodeMax              *e ;

  debug ("CloseFile: %s\n", FileName) ;

  if (CCodeMax::SaveDialogActive)
    return (false) ;

  UpdateRecent () ;
  if (FileName != NULL)
    index = FindEditorIndex (GetFullPath (FileName)) ;
  else
    index = TabCtrl_GetCurSel (hTabWindow) - 1 ;
  if (index == -1)
    return (false) ;
  e = Editors [index] ;
  if (e->HasUnsavedText ())
  {
    PlaySound ("SystemQuestion", NULL, SND_ASYNC | SND_ALIAS | SND_NOWAIT) ;
    switch (ShowFileChangedDialog (e, false))
    {
      case IDSAVE :
      case IDSAVEALL :
           while ((result = e->TrySave (false)) == stRetry) ;
           if (result == stCancel)
             return (false) ;
           break ;

      case IDDISCARD :
           break ;

      case IDCANCEL :
           return (false) ;

      default :
           return (false) ;
    }
  }
  RemoveFromWindowList(e->m_Tag.LongName);
  if (e == Editor)
    Editor = NULL ;
  RemoveEditor (index) ;
  TabCtrl_SetCurSel (hTabWindow, TabIndex = index + 1) ;
  TabIndexChanged () ;
  delete e ;
  return (true) ;
}

bool SaveFile (char *FileName)
{
  CCodeMax              *e = Editor ;
  TSaveType             result = stDiscard ;

  debug ("SaveFile: %s\n", FileName) ;
  if (FileName != NULL)
    e = FindEditor (GetFullPath (FileName)) ;
  if (e != NULL)
    while ((result = e->TrySave (false)) == stRetry) ;
  return (result == stSaved) ;
}

DWORD GetTab (void)
{
  if (hTabWindow == NULL)
    return (0) ;
  return (TabIndex = TabCtrl_GetCurSel (hTabWindow)) ;
}

void NextTab (bool Forward)
{
  debug ("NextTab: %d\n", Forward) ;
  TabIndex = TabCtrl_GetCurSel (hTabWindow) ;
  if (Forward)
    TabCtrl_SetCurSel (hTabWindow, TabIndex < EditorCount ? ++TabIndex : 0) ;
  else
    TabCtrl_SetCurSel (hTabWindow, TabIndex ? --TabIndex : EditorCount) ;
  TabIndexChanged () ;
}

DWORD GetFlags (void)
{
  DWORD                 flags = 0 ;

  if (Editor != NULL)
  {
    if (Editor->HasUnsavedText ())
      flags |= EDIT_CURRENT_MODIFIED ;
    if (Editor->CanUndo ())
      flags |= EDIT_CAN_UNDO ;
    if (Editor->CanRedo ())
      flags |= EDIT_CAN_REDO ;
    if (!Editor->IsReadOnly () && Editor->m_Tag.LongName [0] != '\0')
      flags |= EDIT_CAN_WRITE ;
    if (EditPaneDragActive)
      flags |= EDIT_DRAG_ACTIVE ;
  }
  else
    flags |= EDIT_MSG_SELECTED ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    if (Editors [i]->HasUnsavedText ())
    {
      flags |= EDIT_ANY_MODIFIED ;
      break ;
    }
  }
  if (EditorCount < MAX_EDITORS)
    flags |= EDIT_CAN_OPEN ;
  if (EditorCount > 0)
    flags |= EDIT_CAN_CLOSE ;
  return (flags) ;
}

char *GetFilename (void)
{
  static char           str [_MAX_PATH] ;

  if (Editor == NULL)
    return (NULL) ;
  strcpy (str, Editor->m_Tag.LongName) ;
  if (str [0] == '\0')
    strcpy (str, "Untitled") ;
  return (str) ;
}

// Whether another program has changed the file since it was read or saved here. A file that is gone has not been changed:
// its text is nowhere else, so it may be saved.
static bool ChangedElsewhere (const CCodeMax *e, FILETIME *Time)
{
  GetFileTimeFromDisk (e->m_Tag.LongName, *Time) ;
  return ((Time->dwLowDateTime != 0 || Time->dwHighDateTime != 0) && CompareFileTime (Time, &e->m_Tag.TimeSaved) != 0) ;
}

// Saves the files that have changed; true if there were any. Asked: by the user, who is then asked for the names that are
// missing. Otherwise, when another program comes to the front or by the timer, files without a name are left alone, and so
// are those that another program has changed as well: CheckReload asks about them. A file that was removed, and whose text has
// no changes, comes back only if the user asks.
bool SaveAllFiles (bool Asked)
{
  bool                  callUR = true ;
  bool                  triedSave = false;
  CCodeMax              *e ;
  TSaveType             result ;
  FILETIME              time ;
  std::vector<CCodeMax *> notSaved ;
  static bool           active = false ;

  if (active || CCodeMax::SaveDialogActive)
    return (false) ;
  active = true ;

  for (int i = 0 ; i < EditorCount && !CCodeMax::SaveDialogActive ; i++)
  {
    e = Editors [i] ;
    if (e->m_Tag.LongName [0] == '\0')
      if (!Asked)
        continue ;
    if (Asked ? e->HasUnsavedText () : e->IsModified ())
    {
      if (!Asked && ChangedElsewhere (e, &time))
      {
        if (CompareFileTime (&time, &e->m_TimeNotSaved) != 0)
          notSaved.push_back (e) ;                  // said once for each change
        e->m_TimeNotSaved = time ;
        continue ;
      }
      if (callUR)
      {
        UpdateRecent () ;
        callUR = false ;
      }
      triedSave = true;
      while ((result = e->TrySave (true)) == stRetry) ;
      if (result == stCancel)
        break;
    }
  }
  if (triedSave)
    SetStatusLine () ;
  for (CCodeMax *n : notSaved)
    EditNotice ((std::string ("File '") + n->m_Tag.ShortName + "' was not saved: another program has changed it. The editor keeps your text.").c_str (),
                std::vector<std::string> (1, n->m_Tag.LongName)) ;
  active = false ;
  return (triedSave) ;
}

bool CanClose (bool AllFiles)
{
  bool                  saveAll = false ;
  bool                  soundPlayed = false ;
  CCodeMax              **e = Editors ;
  TSaveType             result ;

  debug ("CanClose: %d\n", AllFiles) ;

  if (CCodeMax::SaveDialogActive)
    return (false) ;

  UpdateRecent () ;
  if (AllFiles)
  {
    for (int i = 0 ; i < EditorCount ; i++, e++)
    {
      if ((*e)->HasUnsavedText ())
      {
        if (!saveAll)
        {
          if (!soundPlayed)
          {
            PlaySound ("SystemQuestion", NULL, SND_ASYNC | SND_ALIAS | SND_NOWAIT) ;
            soundPlayed = true ;
          }
          switch (ShowFileChangedDialog (*e, true))
          {
            case IDSAVE :
                 break ;

            case IDSAVEALL :
                 saveAll = true ;
                 break ;

            case IDDISCARD :
                 continue ;

            case IDCANCEL :
                 return (false) ;

            default :
                 return (false) ;
          }
        }
        while ((result = (*e)->TrySave (true)) == stRetry) ;
        if (result == stCancel)
          return (false) ;
      }
    }
  }
  else
  {
    if (Editor != NULL && Editor->HasUnsavedText ())
    {
      switch (ShowFileChangedDialog (Editor, false))
      {
        case IDSAVE :
        case IDSAVEALL :
             while ((result = Editor->TrySave (false)) == stRetry) ;
             return (result != stCancel) ;

        case IDDISCARD :
             return (true) ;

        case IDCANCEL :
             return (false) ;

        default :
             return (false) ;
      }
    }
  }
  return (true) ;
}

bool SaveModified (char *FileName)
{
  int                   n ;
  bool                  saveAll ;
  CCodeMax              **e = Editors ;
  CCodeMax              *se = NULL ;
  TSaveType             result ;

  debug ("SaveModified: %s\n", FileName) ;

  if (CCodeMax::SaveDialogActive)
    return (false) ;

  UpdateRecent () ;
  saveAll = AutoRenderSave ;
  if (FileName != NULL)
    se = FindEditor (GetFullPath (FileName)) ;
  for (int i = 0 ; i < EditorCount ; i++, e++)
  {
    if ((*e)->IsModified ())
    {
      if (!saveAll)
      {
        if (se != NULL && *e != se)
          continue ;
        n = ShowSaveBeforeRenderDialog ((*e)->m_Tag.ShortName) ;
        if (n == -1)
          return (false) ;
        switch (n & 0xffff)
        {
          case IDSAVE :
               if ((n & DONTASKAGAINFLAG) != 0)
                 saveAll = AutoRenderSave = true ;
               break ;

          case IDSAVEALL :
               if ((n & DONTASKAGAINFLAG) != 0)
                 AutoRenderSave = true ;
               saveAll = true ;
               break ;

          case IDNO :
               if ((n & DONTASKAGAINFLAG) != 0)
                 AutoRenderSave = true ;
               continue ;

          case IDCANCEL :
               return (false) ;

          default :
               return (false) ;
        }
      }
      while ((result = (*e)->TrySave (true)) == stRetry) ;
      if (result == stCancel)
        return (false) ;
    }
  }
  return (true) ;
}

// return true if the caller should show the message window themselves
bool ShowMessages (bool on)
{
  debug ("ShowMessages: %d\n", on) ;
  if (!IsMenuItemChecked (CM_SHOWPARSEMESSAGES))
    return (false) ;
  MessagePaneVisible = on ;
  if (Editor != NULL)
    ShowMessagePane () ;
  return (Editor == NULL) ;
}

// not currently used
void DispatchMenuId (DWORD id)
{
  debug ("DispatchMenuId: %u\n", id) ;
}

HMENU GetMenuHandle (int which)
{
  switch (which)
  {
    case GetFileMenu :
         return (hFileMenu) ;

    case GetEditMenu :
         return (hEditMenu) ;

    case GetSearchMenu :
         return (hSearchMenu) ;

    case GetTextMenu :
         return (hTextMenu) ;

    case GetInsertMenu :
         return (hInsertMenu) ;

    case GetOptionsMenu :
         return (hEditorMenu) ;

    case GetWindowMenu :
         return (hWindowMenu) ;

    default :
         return (NULL) ;
  }
}

void SetNotifyBase (HWND WindowHandle, int MessageBase)
{
  debug ("SetNotifyBase: %p %d\n", WindowHandle, MessageBase) ;

  hNotifyWindow = WindowHandle ;
  NotifyBase = MessageBase ;
}

void UpdateMenus (HMENU MenuHandle)
{
  debug ("UpdateMenus: %p\n", MenuHandle) ;
  SetMenuState () ;
}

void GetContextHelp (void)
{
  static char str [256] ;

  if (Editor != NULL)
  {
    strncpy (str, Editor->GetCurrentKeyword (), 255) ;
    SendMessage (hMainWindow, KEYWORD_LOOKUP_MESSAGE, 0, (LPARAM) str) ;
  }
}

void SetTabFocus (void)
{
  if (hMainWindow == NULL)
    return ;
  if (IsWindowVisible (hMainWindow))
    SetFocus (Editor != NULL ? Editor->m_hWnd : hMessageWindow) ;
}

void AddNewuserHelp (HMENU hMenu, UINT id, bool hasSeparator)
{
  if (GetMenuItemID (hMenu, 0) != id)
  {
    if (hasSeparator)
      InsertMenu (hMenu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, NULL) ;
    InsertMenu (hMenu, 0, MF_BYPOSITION, id, "&Help On This Menu") ;
  }
}

void RemoveNewuserHelp (HMENU hMenu, UINT id, bool hasSeparator)
{
  if (GetMenuItemID (hMenu, 0) == id)
  {
    DeleteMenu (hMenu, 0, MF_BYPOSITION) ;
    if (hasSeparator)
      DeleteMenu (hMenu, 0, MF_BYPOSITION) ;
  }
}

void ShowNewuserHelp (bool Visible)
{
  if (Visible)
  {
    AddNewuserHelp (hFileMenu, CM_FILEMENUHELP, true) ;
    AddNewuserHelp (hEditMenu, CM_EDITMENUHELP, true) ;
    AddNewuserHelp (hSearchMenu, CM_SEARCHMENUHELP, true) ;
    AddNewuserHelp (hTextMenu, CM_TEXTMENUHELP, true) ;
    AddNewuserHelp (hEditorMenu, CM_EDITORMENUHELP, true) ;
    AddNewuserHelp (hInsertMenu, CM_INSERTMENUHELP, false) ;
    AddNewuserHelp (hWindowMenu, CM_WINDOWMENUHELP, true) ;
  }
  else
  {
    RemoveNewuserHelp (hFileMenu, CM_FILEMENUHELP, true) ;
    RemoveNewuserHelp (hEditMenu, CM_EDITMENUHELP, true) ;
    RemoveNewuserHelp (hSearchMenu, CM_SEARCHMENUHELP, true) ;
    RemoveNewuserHelp (hTextMenu, CM_TEXTMENUHELP, true) ;
    RemoveNewuserHelp (hEditorMenu, CM_EDITORMENUHELP, true) ;
    RemoveNewuserHelp (hInsertMenu, CM_INSERTMENUHELP, false) ;
    RemoveNewuserHelp (hWindowMenu, CM_WINDOWMENUHELP, true) ;
  }
}

const char **GetWindowList(void)
{
  return WindowList;
}

//------------------------------------------------------------------------------------------------------------------------

void SelectClosestItem (HWND hWnd, LPCSTR Item)
{
  int         index ;
  int         itemheight ;
  int         lvheight ;
  int         visitems ;
  int         desiredtop ;
  int         delta ;
  int         currenttop ;
  RECT        rect ;
  LVFINDINFO  lvfi ;

  if (Item != NULL)
  {
    lvfi.psz = Item ;
    lvfi.flags = LVFI_STRING | LVFI_PARTIAL ;
    index = ListView_FindItem (hWnd, -1, &lvfi) ;
  }
  else
    index = ListView_GetNextItem (hWnd, -1, LVIS_SELECTED) ;

  if (index != -1)
  {
    ListView_SetItemState (hWnd, index, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED) ;
    ListView_EnsureVisible (hWnd, index, FALSE) ;
    ListView_GetItemRect (hWnd, index, &rect, LVIR_BOUNDS) ;
    itemheight = rect.bottom - rect.top ;
    if (itemheight != 0)
    {
      GetClientRect (hWnd, &rect) ;
      lvheight = rect.bottom ;
      visitems = lvheight / itemheight ;
      desiredtop = index - visitems / 2 ;
      if (desiredtop >= 0)
      {
        currenttop = ListView_GetTopIndex (hWnd) ;
        delta = (desiredtop - currenttop) * itemheight ;
        ListView_Scroll (hWnd, 0, delta) ;
        ListView_EnsureVisible (hWnd, index, FALSE) ;
      }
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------

int KeywordMatches (LPCSTR Text)
{
  int         matches = 0 ;
  int         len = (int) strlen (Text) ;

  for (int i = 0 ; i < KeywordCount ; i++)
    if (strncmp (Keywords [i], Text, len) == 0)
      matches++ ;
  return (matches) ;
}

bool CompleteMatch (LPCSTR Text)
{
  for (int i = 0 ; i < KeywordCount ; i++)
    if (strcmp (Keywords [i], Text) == 0)
      return (true) ;
  return (false) ;
}

bool KeywordExpansion (CCodeMax *e, bool Reverse, bool OverlayCommand)
{
  int           col = e->GetColNo () - 1 ;
  CodemaxRange  range ;
  const char    *keyword = NULL ;

  if (OverlayCommand)
  {
    e->GetSel (&range) ;
    if (memcmp (&range.Start, &range.End, sizeof (range.Start)) != 0)
      return (false) ;
  }

  if (ExpansionAnchorCol == -1)
  {
    CStdString  text = e->GetLine (e->GetLineNo ()) ;
    int         start = WordStartBefore (text, col) ;
    if (start < 0)
    {
      // no word ends at the caret, or we are in the middle of an existing keyword or identifier - bail out.
      if (!OverlayCommand)
      {
        FlashWindow (hMainWindow, TRUE) ;
        FlashWindow (hMainWindow, FALSE) ;
      }
      return (false) ;
    }
    ExpansionAnchorCol = start ;
    ExpansionAnchorLine = e->GetLineNo () - 1 ;
    ExpansionLastCol = col ;
    ExpansionIndex = -1 ;
    ExpansionWord = text.Mid (start, col - start) ;
    ExpansionHasCompleteMatch = CompleteMatch (ExpansionWord) ;
    if (ExpansionHasCompleteMatch)
    {
      if (OverlayCommand)
      {
        ExpansionAnchorCol = -1 ;
        return (false) ;
      }
      ExpansionIndex = 0 ;
    }
  }

  range.Start.Line = range.End.Line = ExpansionAnchorLine ;
  range.Start.Col = ExpansionAnchorCol ;
  range.End.Col = col ;

  const char *line = ExpansionWord ;
  int len = (int) strlen (line) ;
  int total = KeywordMatches (line) ;
  if (total == 0)
  {
    if (!OverlayCommand)
    {
      FlashWindow (hMainWindow, TRUE) ;
      FlashWindow (hMainWindow, FALSE) ;
    }
    return (false) ;
  }
  int matches = 0 ;
  int minindex = ExpansionHasCompleteMatch ? 0 : -1 ;

  if (Reverse)
  {
    if (ExpansionIndex < minindex + 1)
    {
      FlashWindow (hMainWindow, TRUE) ;
      FlashWindow (hMainWindow, FALSE) ;
      return (true) ;
    }
    if (--ExpansionIndex == minindex)
      keyword = line ;
  }
  else
  {
    if (ExpansionIndex >= total - 1)
    {
      FlashWindow (hMainWindow, TRUE) ;
      FlashWindow (hMainWindow, FALSE) ;
      return (true) ;
    }
    ExpansionIndex++ ;
  }

  for (int i = 0 ; keyword == NULL && i < KeywordCount ; i++)
    if (strncmp (Keywords [i], line, len) == 0)
      if (matches++ == ExpansionIndex)
        keyword = Keywords [i] ;

  if (keyword != NULL)
  {
    ExpansionLastCol = range.Start.Col + (int) strlen (keyword) ;
    e->SetCaretPos (ExpansionAnchorLine + 1, ExpansionLastCol + 1) ;
    e->ReplaceText (keyword, &range) ;
  }
  else
  {
    FlashWindow (hMainWindow, TRUE) ;
    FlashWindow (hMainWindow, FALSE) ;
  }

  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------

bool IsHintMessage (UINT msg)
{
  return ((msg >= WM_KEYFIRST)   && (msg <= WM_KEYLAST))   ||
          ((msg > WM_MOUSEMOVE)  && (msg <= WM_MOUSELAST)) ||
          (msg == WM_ACTIVATE)   ||
          (msg == WM_KEYDOWN)    ||
          (msg == WM_SYSCOMMAND) ||
          (msg == WM_COMMAND)    ||
          (msg == WM_NCMOUSEMOVE) ;
}

void ClearBMPHint (void)
{
  if (pCurrentHintBitmap)
  {
    ShowWindow (hCurrentHintWindow, SW_HIDE) ;
    delete pCurrentHintBitmap;
    pCurrentHintBitmap = NULL;
  }
}

void ClearBMPHint (UINT msg, WPARAM wParam, LPARAM lParam)
{
  if (hCurrentHintWindow != NULL)
    if (IsHintMessage (msg))
      ClearBMPHint () ;
}

void ShowHint (HMENU hMenu, DWORD id)
{
  int                   count ;
  int                   index ;
  int                   width ;
  int                   height ;
  char                  str [32] ;
  RECT                  rect ;
  POINT                 point ;
  CStdString            baseFile = InsertMenuItems [id - CM_FIRSTINSERTMENUITEM] ;
  CStdString            filename;

  if (baseFile == "")
    return ;
  if (FileExists (baseFile + ".png"))
    filename = baseFile + ".png";
  else if (FileExists (baseFile + ".jpg"))
    filename = baseFile + ".jpg";
  else if (FileExists (baseFile + ".bmp"))
    filename = baseFile + ".bmp";
  else
    return;

  count = GetMenuItemCount (hMenu) ;
  for (index = 0 ; index < count ; index++)
    if (GetMenuItemID (hMenu, index) == id)
      break ;
  if (index == count)
    return ;

  if (pCurrentHintBitmap != NULL)
    delete pCurrentHintBitmap;

  CStdStringW fn(filename);
  pCurrentHintBitmap = new Bitmap(fn, true);
  if (pCurrentHintBitmap->GetLastStatus() != Gdiplus::Ok)
  {
    delete pCurrentHintBitmap;
    pCurrentHintBitmap = NULL;
    return ;
  }
  width = pCurrentHintBitmap->GetWidth();
  height = pCurrentHintBitmap->GetHeight();
  if (width < 16 || height < 16 || width > 800 || height > 600)
    return ;

  // we -cannot- rely on GetMenuItemRect to return useful co-ordinates
  // if given a window handle (no matter what the Microsoft docs say).
  // therefore this only seems to work on W2K or later
  if (GetMenuItemRect (NULL, hMenu, index, &rect))
  {
    rect.right = rect.left - 4 ;
    rect.left = rect.right - width - 4 ;
    rect.top -= (height + 4 + rect.top - rect.bottom - 1) / 2 ;
    rect.bottom = rect.top + height + 4 ;
  }
  else
  {
    bool ok = false ;
    GetCursorPos (&point) ;
    HWND hwnd = WindowFromPoint (point) ;
    if (hwnd != NULL)
    {
      if (GetClassName (hwnd, str, sizeof (str)) && strcmp (str, "#32768") == 0)
      {
        RECT menuRect ;
        GetWindowRect (hwnd, &menuRect) ;
        int border = GetSystemMetrics (SM_CXEDGE) ;
        if (GetMenuItemRect (hMainWindow, hMenu, 0, &rect))
        {
          int x = rect.left ;
          int y = rect.top ;
          if (GetMenuItemRect (hMainWindow, hMenu, index, &rect))
          {
            x = rect.left - x ;
            OffsetRect (&rect, -rect.left, -y) ;
            OffsetRect (&rect, menuRect.left + x, menuRect.top) ;
            OffsetRect (&rect, border, border) ;
            rect.right = rect.left - 4 ;
            rect.left = rect.right - width - 4 ;
            rect.top -= (height + 4 + rect.top - rect.bottom - 1) / 2 ;
            rect.bottom = rect.top + height + 4 ;
            ok = true ;
          }
        }
      }
    }
    if (!ok)
    {
      // do the best we can here ... assume that the cursor is where the
      // user wants the image to be shown (not necessarily the case if
      // they are navigating with the keyboard, but what can we do ? ...)
      rect.left = point.x - width / 2 ;
      rect.right = rect.left + width + 4 ;
      rect.bottom = point.y - 5 ;
      rect.top = rect.bottom - height - 4 ;
    }
  }
  MoveWindow (hCurrentHintWindow, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, TRUE) ;
  ShowWindow (hCurrentHintWindow, SW_SHOWNA) ;
}

//------------------------------------------------------------------------------------------------------------------------

bool CopyTextToClipboard(CStdString str)
{
  char        *s ;
  HGLOBAL     hText ;

  if (OpenClipboard(NULL) == false)
    return false;
  EmptyClipboard() ;
  if ((hText = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, str.size() + 1)) == NULL)
    return false;
  if ((s = (char *) GlobalLock(hText)) == NULL)
  {
    GlobalFree(hText);
    return false;
  }
  strcpy(s, str.c_str());
  GlobalUnlock(hText) ;
  SetClipboardData(CF_TEXT, hText);
  CloseClipboard();
  return true;
}

//------------------------------------------------------------------------------------------------------------------------

UINT TabMenuFlags (bool RightAligned)
{
  return ((RightAligned ? TPM_RIGHTALIGN : TPM_LEFTALIGN) | TPM_RIGHTBUTTON | TPM_RETURNCMD) ;
}

bool PassOnMessage (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, DWORD *rVal)
{
  char                  str [1024] ;
  NMHDR                 *nmh ;
  TSaveType             result;
  static int            count ;

  switch (message)
  {
    case WM_TIMER :
         EditNoticeTimer () ;                       // a kept notice, and lines for the message window
         RefreshInsertMenu () ;                     // if its folder has changed
         if (ReloadLater && !CCodeMax::SaveDialogActive && (hMainWindow == NULL || IsWindowEnabled (hMainWindow)))
           CheckReload () ;
         if (count++ % 4 != 3)
           break ;
         if (AutoSaveDelay != 0)
         {
           if (AutoSaveCountdown > AutoSaveDelay || AutoSaveCountdown == 0)
             AutoSaveCountdown = AutoSaveDelay ;
           if (--AutoSaveCountdown == 0)
           {
             AutoSaveCountdown = AutoSaveDelay ;
             if (SaveAllFiles (false))
               PutStatusMessage ("File(s) auto-saved") ;
           }
         }
         break ;

    case WM_NOTIFY :
         nmh = (NMHDR *) lParam ;
         if (nmh->hwndFrom == hTabWindow)
         {
           switch (nmh->code)
           {
             case TCN_SELCHANGE :
                  TabIndexChanged () ;
                  return (true) ;

             case NM_RCLICK :
                  {
                    DWORD pos = GetMessagePos();
                    POINT p = {GET_X_LPARAM(pos), GET_Y_LPARAM(pos)};
                    ScreenToClient(hTabWindow, &p);
                    TCHITTESTINFO ht = {p, 0};
                    int tab = (int) SendMessage(hTabWindow, TCM_HITTEST, 0, (LPARAM) &ht);
                    if (tab > 0 && tab < EditorCount + 1)
                    {
                      CCodeMax *e = Editors[tab - 1];
                      // a new file and one that is built into the program have no place on the disk
                      UINT onDisk = e->m_Tag.LongName [0] == '\0' || IsBuiltinName (e->m_Tag.LongName) ? MF_GRAYED : MF_ENABLED ;
                      EnableMenuItem (hTabMenu, cmOpenContainingFolder, MF_BYCOMMAND | onDisk) ;
                      EnableMenuItem (hTabMenu, cmCopyFilenameToClipboard, MF_BYCOMMAND | onDisk) ;
                      EnableMenuItem (hTabMenu, cmSaveThisFile, MF_BYCOMMAND | (e->HasUnsavedText() ? MF_ENABLED : MF_DISABLED)) ;
                      EnableMenuItem (hTabMenu, cmCloseThisFile, MF_BYCOMMAND | (CCodeMax::SaveDialogActive ? MF_DISABLED : MF_ENABLED)) ;
                      EnableMenuItem (hTabMenu, cmCloseOtherFiles, MF_BYCOMMAND | (CCodeMax::SaveDialogActive || EditorCount < 2 ? MF_DISABLED : MF_ENABLED)) ;
                      EnableMenuItem (hTabMenu, cmShiftTabLeft, MF_BYCOMMAND | (tab == 1 ? MF_DISABLED : MF_ENABLED)) ;
                      EnableMenuItem (hTabMenu, cmShiftTabRight, MF_BYCOMMAND | (tab == EditorCount ? MF_DISABLED : MF_ENABLED)) ;
                      int id = TrackPopupMenuEx(hTabMenu,
                                                TabMenuFlags(GetSystemMetrics(SM_MENUDROPALIGNMENT) != 0),
                                                GET_X_LPARAM(pos),
                                                GET_Y_LPARAM(pos),
                                                hTabWindow,
                                                NULL) ;
                      switch(id)
                      {
                        case 0:
                          break;

                        case cmOpenContainingFolder:
                          povwin::ShowFileInFolder (hMainWindow, e->m_Tag.LongName) ;
                          break;

                        case cmCopyFilenameToClipboard:
                          CopyTextToClipboard(e->m_Tag.LongName);
                          break;

                        case cmSaveThisFile:
                          if (!CCodeMax::SaveDialogActive)
                            while ((result = e->TrySave (false)) == stRetry) ;
                          break;

                        case cmCloseThisFile:
                          if (!CCodeMax::SaveDialogActive)
                            CloseFile(tab);
                          break;

                        case cmCloseOtherFiles:
                          if (!CCodeMax::SaveDialogActive)
                            CloseAll(e);
                          break;

                        case cmShiftTabLeft:
                          if (tab > 1)
                            ShiftTab(true, tab);
                          break;

                        case cmShiftTabRight:
                          if (tab < EditorCount)    // was EditorCount - 1, so the next-to-last tab could not move right
                            ShiftTab(false, tab);
                          break;
                      }
                    }
                  }
                  return (true);
           }
         }
         break ;

    case WM_COMMAND :
         if (HandleCommand (wParam, lParam))
         {
           *rVal = 0 ;
           return (true) ;
         }
         break ;

    case WM_ACTIVATEAPP :
         if (IsWindowVisible (hMainWindow) && !IsIconic (hMainWindow))
         {
           if (wParam != 0)
           {
             if (HadSaveModified)
             {
               HadSaveModified = false;
               WarnSaveModified = false;
               SendMessage (hNotifyWindow, WM_COMMAND, NotifyBase + NotifyFocusSaveModified, 0) ;
             }
             CheckReload () ;
           }
           else if (AutoReload)
           {
             if (SaveAllFiles (false))
               if (WarnSaveModified)
                  HadSaveModified = true;
           }
         }
         break ;

    case HIDE_NEWUSER_HELP_MESSAGE :
         ShowNewuserHelp (wParam == 0) ;
         return (true) ;

    case WM_MENUSELECT :
         ClearBMPHint () ;
         if ((HIWORD (wParam) & MF_POPUP) == 0)
           if (LOWORD (wParam) >= CM_FIRSTINSERTMENUITEM && LOWORD (wParam) <= CM_LASTINSERTMENUITEM)
             ShowHint ((HMENU) lParam, LOWORD (wParam)) ;
         // The help of the highlighted command item: its string (the string table entry of its id), or for a recent,
         // older or open file its full path (the menu may show its name shortened). A submenu's title (MF_POPUP: the
         // low word is its position) and the closing of the menu (0xFFFF) have none.
         if ((HIWORD (wParam) & MF_POPUP) == 0)
         {
           CStdString path = MenuFilePath (LOWORD (wParam)) ;
           if (!path.IsEmpty ())
           {
             *rVal = 0 ;
             PutStatusMessage (path) ;
             return (true) ;
           }
           UINT id = LOWORD (wParam) ;
           if (id >= CM_FIRSTWINDOW && id <= CM_LASTWINDOW && id - CM_FIRSTWINDOW < MAX_EDITORS + 1 && WindowList [id - CM_FIRSTWINDOW] == MessageWinTitle)
             id = IDS_WINDOW_MESSAGES ;
           if (LoadString (hInstance, id, str, sizeof (str)) != 0)
           {
             *rVal = 0 ;
             PutStatusMessage (str) ;
             return (true) ;
           }
         }
         // pass on to main application, which will clear the status bar if needed
         break ;

    case WM_INITMENU :
         SetMenuState () ;
         // pass on to main application
         break ;

    case WM_INITMENUPOPUP :
         if ((HMENU) wParam == hPopupMenu ||
             (HMENU) wParam == hFileMenu ||
             (HMENU) wParam == hEditMenu ||
             (HMENU) wParam == hSearchMenu ||
             (HMENU) wParam == hEditorMenu ||
             (HMENU) wParam == hTextMenu ||
             (HMENU) wParam == hInsertMenu)
         {
           // it's one of ours, but for now we don't do anything since
           // WM_INITMENU should have taken care of it.
           *rVal = 0 ;
           return (true) ;
         }
         break ;
  }
  return (false) ;
}

void SetKeywords (LPCSTR SDLKeywordList, LPCSTR INIKeywordList)
{
  CScintilla::SetKeywordLists (SDLKeywordList, INIKeywordList) ;

  char *str = _strdup (SDLKeywordList) ;
  char *s = strtok (str, "\n") ;
  while (s != NULL && KeywordCount < MAX_KEYWORDS)
  {
    if (strlen (s) > 1)
      Keywords [KeywordCount++] = s ;
    s = strtok (NULL, "\n") ;
  }
  // we don't free str - it's still being used.
  qsort (Keywords, KeywordCount, sizeof (char *), CompareKeywords) ;

}

//------------------------------------------------------------------------------------------------------------------------

void EditorPropertiesChanged (void)
{
  // the former CODEMAX_NOTIFY_PROPSCHANGE case, now called by CScintilla::ShowProperties
  Editor->GetConfigFromInstance (&EditConfig) ;
  for (int i = 0 ; i < EditorCount ; i++)
    if (Editors [i] != Editor)
      Editors [i]->SetupEditor (&EditConfig, true, false) ;
  CheckMenuItem (CM_CONSTRAINCARET, EditConfig.SelBoundsEnabled) ;
  if (EditConfig.SelBoundsEnabled)
  {
    CheckMenuItem (CM_CURSORBEYONDEOL, false) ;
    EnableMenuItem (CM_CURSORBEYONDEOL, false) ;
  }
  else
    EnableMenuItem (CM_CURSORBEYONDEOL, true) ;
  SetMenuShortcuts () ;
}

//------------------------------------------------------------------------------------------------------------------------


LRESULT CALLBACK TabWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  int                           lastLine ;
  char                          str [256] ;
  NMHDR                         *nmh ;
  CodemaxRange                  range ;

  // The program ends. A box may be open: it goes with its owner and answers 0, and what comes after it still runs. It finds
  // no tabs then, so that it opens no file and writes no settings.
  if (message == WM_NCDESTROY)
    hTabWindow = NULL ;

  ClearBMPHint (message, wParam, lParam) ;

  // The file tab's context menu is tracked with this window as its owner, so its items are highlighted here: their help
  // in the status bar, as for the main window's menus, and the status bar cleared when the menu closes
  if (message == WM_MENUSELECT)
  {
    UINT id = LOWORD (wParam) ;
    str [0] = '\0' ;
    if ((HIWORD (wParam) & MF_POPUP) == 0 && id >= cmOpenContainingFolder && id <= cmShiftTabRight)
      LoadString (hInstance, IDS_TABMENU_FOLDER + id - cmOpenContainingFolder, str, sizeof (str)) ;
    PutStatusMessage (str) ;
    return (0) ;
  }

  // a file tab can be dragged to a new place (tabdrag.cpp). A press that turns out to be a plain click is handed to
  // the control afterwards, so it selects the tab as before; the Messages tab (tab 0) neither moves nor
  // takes a dropped tab, and a press on it goes to the control at once.
  if (message == WM_LBUTTONDOWN && !TabDragActive ())
  {
    POINT pt = { GET_X_LPARAM (lParam), GET_Y_LPARAM (lParam) } ;
    TCHITTESTINFO ht = { pt, 0 } ;
    int tab = TabCtrl_HitTest (hWnd, &ht) ;
    if (tab >= 1 && tab <= EditorCount)
    {
      TabDragTrack (hWnd, tab, pt, 1, wParam, lParam) ;
      return (0) ;
    }
  }
  if (message == WM_CAPTURECHANGED)
    TabDragCaptureChanged ((HWND) lParam) ;

  if (message == WM_MBUTTONUP && wParam == 0)
  {
    POINT pt = {LOWORD(lParam), HIWORD(lParam)} ;
    TCHITTESTINFO hittestinfo = { pt, 0 } ;
    int tabindex = TabCtrl_HitTest(hWnd, &hittestinfo) ;
    if ((tabindex >= 0) && ((hittestinfo.flags & TCHT_ONITEMLABEL) == TCHT_ONITEMLABEL))
    {
      LRESULT result = CallWindowProc (OldTabWndProc, hWnd, message, wParam, lParam) ;
      if (tabindex > 0)
        CloseFile(tabindex);
      else
        PlaySound ("SystemExclamation", NULL, SND_ASYNC | SND_ALIAS | SND_NOWAIT) ;
      return result;
    }
  }

  // A file's text leaving its saved state (typing, paste, undo, redo, replace; in the current file or another): the
  // render shown under the text marks a picture whose render read the file as earlier (windows\pvunderlaygui.cpp)
  if (message == WM_NOTIFY && ((NMHDR *) lParam)->code == SCN_SAVEPOINTLEFT)
  {
    for (int i = 0 ; i < EditorCount ; i++)
      if (Editors [i]->m_hWnd == ((NMHDR *) lParam)->hwndFrom)
        Editors [i]->UnderlayTextChanged () ;
  }

  if (message == WM_NOTIFY)
  {
    nmh = (NMHDR *) lParam ;
    if (nmh->hwndFrom == hTabWindowTooltip)
    {
      if (nmh->code == TTN_GETDISPINFOA)
      {
        NMTTDISPINFOA *ttdata = (NMTTDISPINFOA *) lParam ;

        if (nmh->idFrom > 0 && nmh->idFrom < (unsigned int) EditorCount + 1)
        {
          CStdString str(Editors[nmh->idFrom - 1]->m_Tag.LongName);
          strcpy(ttdata->szText, str.Right(79).c_str());
          return (true);
        }
      }
      else if (nmh->code == TTN_GETDISPINFOW)
      {
        NMTTDISPINFOW *ttdata = (NMTTDISPINFOW *) lParam ;

        if (nmh->idFrom > 0 && nmh->idFrom < (unsigned int) EditorCount + 1)
        {
          CStdStringW str(Editors[nmh->idFrom - 1]->m_Tag.LongName);
          wcscpy(ttdata->szText, str.Right(79).c_str());
          return (true);
        }
      }
    }
  }

  if (Editor != NULL)
  {
    if (message == WM_SETFOCUS)
    {
      SetFocus (Editor->m_hWnd) ;
      return (0) ;
    }
    if (message == WM_NOTIFY)
    {
      if (nmh->hwndFrom == Editor->m_hWnd)
      {
        const SCNotification *scn = (const SCNotification *) lParam ;
        switch (nmh->code)
        {
          case SCN_SAVEPOINTREACHED :
          case SCN_SAVEPOINTLEFT :
               // was CODEMAX_NOTIFY_MODIFIEDCHANGE
               Editor->ClearErrorLine () ;
               ShowModified () ;
               return (true) ;

          case SCN_UPDATEUI :
               // brace highlight, occurrences and the line-number width see every update, the scroll-only ones too (occurrences are found in the visible lines only), so this is before the return
               Editor->UpdateUI (scn->updated) ;
               // was CODEMAX_NOTIFY_OVERTYPECHANGE and CODEMAX_NOTIFY_SELCHANGE
               SendMessage (hStatusWindow, SB_SETTEXT, StatusIns, (LPARAM) (Editor->IsOvertypeMode () ? "\tOvr" : "\tIns")) ;
               // typing, deleting, undo and paste move the caret but report only SC_UPDATE_CONTENT (Editor::InsertCharacter
               // sets the selection directly); CodeMax's SELCHANGE fired for them too
               if ((scn->updated & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT)) == 0)
                 return (true) ;
               Editor->GetSel (&range, false) ;
               if (ExpansionAnchorCol != -1)
                 if (range.Start.Col != ExpansionLastCol || range.Start.Line != ExpansionAnchorLine)
                   ExpansionAnchorCol = ExpansionAnchorLine = -1 ;
               lastLine = range.End.Line + 1 ;
               wsprintf (str, "\tL:%d", lastLine) ;
               SendMessage (hStatusWindow, SB_SETTEXT, StatusLine, (LPARAM) str) ;
               wsprintf (str, "\tC:%d", ++range.End.Col) ;
               SendMessage (hStatusWindow, SB_SETTEXT, StatusCol, (LPARAM) str) ;
               return (true) ;

          case SCN_MODIFYATTEMPTRO :
               // something was typed or dropped into a text that cannot be changed
               EditSayReadOnly () ;
               return (true) ;

          case SCN_CHARADDED :
               // auto-indent, which CodeMax did inside the control
               Editor->HandleNotify (scn, NULL) ;
               return (true) ;

          case SCN_MACRORECORD :
               MacroRecordNotify (Editor, scn) ;
               return (true) ;

          case SCN_ZOOM :
               // Ctrl + keypad plus / minus / divide, or Ctrl + mouse wheel: one zoom for every file
               DisplayZoomChanged () ;
               return (true) ;
        }
      }
    }
  }
  // any other notification from an editor (focus, painted, ...; and the non-current editors' ones) stops here: the tab
  // control would forward it to the main window, which has no use for it
  if (message == WM_NOTIFY && nmh->hwndFrom != hTabWindowTooltip && GetParent (nmh->hwndFrom) == hWnd)
  {
    char cls [16] ;
    if (GetClassName (nmh->hwndFrom, cls, sizeof (cls)) > 0 && strcmp (cls, "Scintilla") == 0)
      return (0) ;
  }
  return (CallWindowProc (OldTabWndProc, hWnd, message, wParam, lParam)) ;
}

//------------------------------------------------------------------------------------------------------------------------

// the mouse's height on the screen, from a mouse message to the splitter (which moves while it is dragged)
static int DragScreenY (HWND hWnd, LPARAM lParam)
{
  POINT pt = { GET_X_LPARAM (lParam), GET_Y_LPARAM (lParam) } ;
  ClientToScreen (hWnd, &pt) ;
  return (pt.y) ;
}

// the pane's least height changed (its font or zoom did): the layout follows if the pane is under an editor
void MessagePaneLinesChanged (void)
{
  if (hTabWindow != NULL && TabCtrl_GetCurSel (hTabWindow) > 0 && MessagePaneVisible)
    ShowMessagePane () ;
}

LRESULT CALLBACK DragPaneWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_LBUTTONDOWN :
         SetCapture (hWnd) ;
         EditPaneDragActive = true ;
         EditStartDragOffset = EditDragOffset ;
         EditStartDragY = DragScreenY (hWnd, lParam) ;
         return (0) ;

    case WM_LBUTTONUP :
         if (!EditPaneDragActive)
           break ;
         ReleaseCapture () ;
         EditPaneDragActive = false ;
         if (PaneShutWhileDragged)
         {
           // let go below half the least height: the pane shuts, and opens again at the height it had
           PaneShutWhileDragged = false ;
           EditDragOffset = EditStartDragOffset ;
           MessagePaneVisible = false ;
           ShowMessagePane () ;
         }
         else
         {
           SetWindowPosition () ;
           InvalidateRect (hMessageWindow, NULL, FALSE) ;
         }
         return (0) ;

    case WM_MOUSEMOVE :
         if (EditPaneDragActive)
         {
           // Between shut and the least height there is nothing: below half of it the pane is shown shut, above it
           // the pane is at least that high. The height follows the mouse in screen terms, as the splitter does not.
           int least = PaneLeast () ;
           int wanted = EditStartDragOffset + EditStartDragY - DragScreenY (hWnd, lParam) ;
           PaneShutWhileDragged = wanted < least / 2 ;
           EditDragOffset = wanted < least ? least : wanted ;
           SetWindowPosition () ;
         }
         return (0) ;
  }
  return (DefWindowProc (hWnd, message, wParam, lParam)) ;
}

//------------------------------------------------------------------------------------------------------------------------

void HintWindowPaint(HDC hdc)
{
  Gdiplus::Graphics gr(hdc);

  // NB if we don't specify the width and height, DrawImage() will scale the bitmap if its DPI != HDC's DPI
  gr.DrawImage(pCurrentHintBitmap, 0, 0, pCurrentHintBitmap->GetWidth(), pCurrentHintBitmap->GetHeight());
}

LRESULT CALLBACK HintWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  HDC           hdc;
  PAINTSTRUCT   ps;

  if (pCurrentHintBitmap != NULL && message == WM_PAINT)
  {
    hdc = BeginPaint(hWnd, &ps);
    HintWindowPaint(hdc);
    EndPaint(hWnd, &ps);
    return(0);
  }
  return (DefWindowProc (hWnd, message, wParam, lParam));
}

//------------------------------------------------------------------------------------------------------------------------

void CleanUp (void)
{
}
