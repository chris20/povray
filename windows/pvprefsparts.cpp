//******************************************************************************
///
/// @file windows/pvprefsparts.cpp
///
/// The lists with their buttons on the pages of the Preferences.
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
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvedit.h"
#include "pvfilename.h"
#include "pvfolder.h"
#include "pvguiext.h"
#include "pvlibfolders.h"
#include "pvpermitted.h"
#include "pvprefs.h"
#include "pvprefsparts.h"
#include "cmedit/options.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern char             DefaultRenderIniFileName [_MAX_PATH] ;

namespace
{

// ---- lists with columns ------------------------------------------------------------------------------------------------

struct Column
{
  const char            *Title ;
  int                   Percent ;                   // of the width of the list
} ;

typedef std::vector<std::wstring> Row ;             // the texts of a line, one for each column

void AddColumns (HWND list, const Column *columns, int count)
{
  RECT                  r ;

  // (what is cut off at the end of a column appears under the mouse)
  ListView_SetExtendedListViewStyle (list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP | LVS_EX_INFOTIP) ;
  GetClientRect (list, &r) ;
  for (int c = 0 ; c < count ; c++)
  {
    LVCOLUMN column ;
    memset (&column, 0, sizeof (column)) ;
    column.mask = LVCF_TEXT | LVCF_WIDTH ;
    column.pszText = (LPSTR) columns [c].Title ;
    column.cx = r.right * columns [c].Percent / 100 ;
    ListView_InsertColumn (list, c, &column) ;
  }
}

void AddRow (HWND list, const Row& row)
{
  LVITEMW               item ;

  memset (&item, 0, sizeof (item)) ;
  item.mask = LVIF_TEXT ;
  item.iItem = ListView_GetItemCount (list) ;
  item.pszText = (LPWSTR) row [0].c_str () ;
  const LRESULT line = SendMessage (list, LVM_INSERTITEMW, 0, (LPARAM) &item) ;
  for (int c = 1 ; c < (int) row.size () ; c++)
  {
    item.iSubItem = c ;
    item.pszText = (LPWSTR) row [c].c_str () ;
    SendMessage (list, LVM_SETITEMTEXTW, line, (LPARAM) &item) ;
  }
}

int ChosenRow (HWND part)
{
  return (ListView_GetNextItem (GetDlgItem (part, IDC_PART_LIST), -1, LVNI_SELECTED)) ;
}

// The list shows these lines, and one of them is chosen; if none is given, the one that was, as far as there still is one.
void ShowRows (HWND part, const std::vector<Row>& rows, int choice)
{
  HWND                  list = GetDlgItem (part, IDC_PART_LIST) ;
  const int             columns = Header_GetItemCount (ListView_GetHeader (list)) ;

  if (choice < 0)
    choice = ChosenRow (part) ;
  choice = std::min (choice, (int) rows.size () - 1) ;
  SendMessage (list, WM_SETREDRAW, FALSE, 0) ;
  ListView_DeleteAllItems (list) ;
  for (const Row& row : rows)
    AddRow (list, row) ;
  // (the last column fills the list, beside a scroll bar too)
  ListView_SetColumnWidth (list, columns - 1, LVSCW_AUTOSIZE_USEHEADER) ;
  if (choice >= 0)
  {
    ListView_SetItemState (list, choice, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED) ;
    ListView_EnsureVisible (list, choice, FALSE) ;
  }
  SendMessage (list, WM_SETREDRAW, TRUE, 0) ;
}

void Enable (HWND part, int id, bool on)
{
  EnableWindow (GetDlgItem (part, id), on) ;
}

void Tell (HWND part, const std::string& text)
{
  PreferencesAsk ([&] { return (MessageBox (GetAncestor (part, GA_ROOT), text.c_str (), "Preferences", MB_OK | MB_ICONINFORMATION)) ; }) ;
}

// ---- folders in a list -------------------------------------------------------------------------------------------------

// Whether there is such a folder, asked for as a file in it is looked for. A name on another computer is not asked for: a computer
// that does not answer would hold up the program for half a minute.
bool FolderIsMissing (const std::string& folder)
{
  WIN32_FIND_DATA       data ;
  DWORD                 before = 0 ;

  if (FolderIsElsewhere (folder))
    return (false) ;
  SetThreadErrorMode (SEM_FAILCRITICALERRORS, &before) ;        // (no question for the disk of an empty drive)
  HANDLE find = FindFirstFile ((folder + "\\*").c_str (), &data) ;
  const DWORD error = find == INVALID_HANDLE_VALUE ? GetLastError () : ERROR_SUCCESS ;
  SetThreadErrorMode (before, NULL) ;
  if (find != INVALID_HANDLE_VALUE)
    FindClose (find) ;
  return (error != ERROR_SUCCESS && error != ERROR_FILE_NOT_FOUND && error != ERROR_ACCESS_DENIED) ;
}

// a name that is looked for from the folder of the scene
bool IsBesideScene (const std::string& folder)
{
  return (folder.empty () || (strchr ("\\/", folder [0]) == NULL && (folder.size () < 2 || folder [1] != ':'))) ;
}

// Text from an INI file, or a message about it. What can be read as UTF-8 is taken as that, as POV-Ray does.
std::wstring WideIniText (const std::string& text)
{
  std::wstring          wide (text.size () + 1, L'\0') ;
  const int             length = MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str (), -1, &wide [0], (int) wide.size ()) ;

  return (length > 0 ? wide.substr (0, length - 1) : WideText (text.c_str ())) ;
}

// When the user comes back to a list, from another page or another program, its folders are looked at again: one that was missing
// could have been made meanwhile.
class ComingBack
{
  public:
    ComingBack (void) : m_Last (0), m_Active (false) {}

    // asked several times a second as long as the list can be seen
    bool Now (HWND part)
    {
      const DWORD       now = GetTickCount () ;
      const bool        active = GetActiveWindow () == GetAncestor (part, GA_ROOT) ;
      const bool        back = now - m_Last > 1500 || (active && !m_Active) ;

      m_Last = now ;
      m_Active = active ;
      return (back) ;
    }

  private:
    DWORD               m_Last ;
    bool                m_Active ;
} ;

// ---- the extensions ----------------------------------------------------------------------------------------------------

// They are loaded once, when the program starts.
INT_PTR CALLBACK ExtensionsProc (HWND hDlg, UINT message, WPARAM, LPARAM)
{
  static const Column columns [] = { { "Extension", 36 }, { "Author", 24 }, { "File", 40 } } ;
  HWND list ;

  if (message != WM_INITDIALOG)
    return (FALSE) ;
  list = GetDlgItem (hDlg, IDC_PART_LIST) ;
  AddColumns (list, columns, 3) ;
  for (const LoadedExtension& extension : LoadedExtensions ())
    AddRow (list, { WideText (extension.Name.c_str ()), WideText (extension.Author.c_str ()), WideText (extension.File.c_str ()) }) ;
  if (ListView_GetItemCount (list) == 0)
    AddRow (list, { L"(none)" }) ;
  return (FALSE) ;
}

// ---- the folders for include files -------------------------------------------------------------------------------------

// They are the lines of povray.ini that POV-Ray takes as such (pvlibfolders.h). The file is the user's own and can be changed at any
// time, in the editor for one: the list follows it.
struct IncludeFolders
{
  LibraryList           List ;
  std::vector<Row>      Rows ;                      // as they are shown
  std::string           Stamp ;                     // of the file as it was read
  std::string           Said ;                      // about the last thing that was done, in place of the note
  ComingBack            Return ;
  bool                  Filling ;
} ;

std::unique_ptr<IncludeFolders> Include ;           // as long as there is the part of the page

// tells one state of the file from the next one
std::string StampOfFile (const char *file)
{
  WIN32_FILE_ATTRIBUTE_DATA data ;

  if (!GetFileAttributesEx (file, GetFileExInfoStandard, &data))
    return ("none") ;
  return (std::to_string (data.ftLastWriteTime.dwHighDateTime) + "." + std::to_string (data.ftLastWriteTime.dwLowDateTime) + "." +
          std::to_string (data.nFileSizeLow)) ;
}

// False: it is there, but cannot be read. A file that is not there is an empty one.
bool ReadSettings (const char *file, std::string& content)
{
  std::ifstream         stream (file, std::ios::binary) ;

  content.clear () ;
  if (!stream)
    return (GetFileAttributes (file) == INVALID_FILE_ATTRIBUTES) ;
  content.assign (std::istreambuf_iterator<char> (stream), std::istreambuf_iterator<char> ()) ;
  return (!stream.bad ()) ;
}

bool WriteSettings (const char *file, const std::string& content)
{
  HANDLE                f = CreateFile (file, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) ;
  DWORD                 written = 0 ;

  if (f == INVALID_HANDLE_VALUE)
    return (false) ;
  bool done = WriteFile (f, content.data (), (DWORD) content.size (), &written, NULL) && written == content.size () && SetEndOfFile (f) ;
  return (CloseHandle (f) && done) ;
}

// what the list says beside a line
std::string IncludeRemark (const LibraryEntry& entry)
{
  const int             count = (int) entry.Folders.size () ;
  int                   missing = 0 ;
  int                   relative = 0 ;
  std::string           remark ;

  if (!entry.Error.empty ())
    return ("stops every render") ;
  if (entry.State == lsOtherFile)
    remark = "from " + entry.Other.substr (entry.Other.find_last_of ("\\/") + 1) ;
  else if (entry.State != lsPlain)
    remark = "line " + std::to_string (entry.Line) + " of the file" ;
  for (const std::string& folder : entry.Folders)
    if (IsBesideScene (folder))
      relative++ ;
    else if (entry.State != lsOpenQuote && FolderIsMissing (folder))
      missing++ ;
  if (missing > 0)
    remark += std::string (remark.empty () ? "" : ", ") + (count == 1 ? "is not there" : std::to_string (missing) + " of " + std::to_string (count) + " not there") ;
  else if (relative > 0)
    remark += std::string (remark.empty () ? "" : ", ") + "beside the scene" ;
  return (remark) ;
}

// the sentence below the list: about the line that is chosen, if there is something to say, or about the whole list
std::string IncludeNote (int choice)
{
  if (!Include->Said.empty ())
    return (Include->Said) ;
  if (choice >= 0 && choice < (int) Include->List.Entries ().size ())
  {
    const LibraryEntry &entry = Include->List.Entries () [choice] ;
    const std::string   line = "line " + std::to_string (entry.Line) + " of povray.ini" ;
    const std::string   change = " It can only be changed there; the page Settings Files opens the file." ;
    if (!entry.Error.empty ())
      return ("No render starts because of " + line + ": " + entry.Error) ;
    if (entry.State == lsMixed)
      return ("This is " + line + ", which sets something else as well." + change) ;
    if (entry.State == lsOpenQuote)
      return ("This is " + line + ". It has a quotation mark without its second one, so the next lines belong to the name." + change) ;
    if (entry.State == lsOtherFile)
      return ("This folder stands in the file " + entry.Other + ", which " + line + " includes. It can only be changed there.") ;
  }
  if (Include->List.ErrorLine () > 0)
    return ("No render starts because of line " + std::to_string (Include->List.ErrorLine ()) + " of povray.ini: " + Include->List.Error ()) ;
  return ("A file is looked for beside the scene first, then in these folders from top to bottom, and at last in the program's own. "
          "The list is in povray.ini and holds for every render.") ;
}

void ShowIncludeChoice (HWND part)
{
  const int             choice = ChosenRow (part) ;

  Enable (part, IDC_PART_REMOVE, choice >= 0 && Include->List.Entries () [choice].State == lsPlain) ;
  Enable (part, IDC_PART_UP, Include->List.PlaceAfter (choice, -1) >= 0) ;
  Enable (part, IDC_PART_DOWN, Include->List.PlaceAfter (choice, 1) >= 0) ;
  SetDlgItemTextW (part, IDC_PART_NOTE, WideIniText (IncludeNote (choice)).c_str ()) ;
}

// the list as the file is now
void ShowIncludeFolders (HWND part, int choice)
{
  std::string           content ;
  std::vector<Row>      rows ;

  Include->Stamp = StampOfFile (DefaultRenderIniFileName) ;
  ReadSettings (DefaultRenderIniFileName, content) ;
  Include->List = LibraryList (content) ;
  for (const LibraryEntry& entry : Include->List.Entries ())
    rows.push_back ({ WideIniText (entry.Text), WideIniText (IncludeRemark (entry)) }) ;
  if (rows != Include->Rows || choice >= 0)
  {
    Include->Said.clear () ;
    Include->Filling = true ;
    ShowRows (part, rows, choice) ;
    Include->Filling = false ;
    Include->Rows = rows ;
  }
  ShowIncludeChoice (part) ;
}

// Changes the list and the file, if the file is what the list shows. Done: for the status line.
void ChangeIncludeFolders (HWND part, const std::function<bool (LibraryList&)>& change, int choice, const std::string& done)
{
  const char            *file = DefaultRenderIniFileName ;
  std::string           content ;

  Include->Said.clear () ;
  if (OptionsFileUnsaved (file))
  {
    Tell (part, "povray.ini is open in the editor, with changes that are not saved. Save it there first.") ;
    return ;
  }
  if (!ReadSettings (file, content))
  {
    Tell (part, "This file cannot be read:\n\n" + std::string (file)) ;
    return ;
  }
  if (content != Include->List.Content ())
  {
    // changed in this moment: the user decides again, with the list as it is now
    ShowIncludeFolders (part, -1) ;
    return ;
  }
  LibraryList now = Include->List ;
  if (!change (now))
  {
    Tell (part, "This cannot be changed here: something else in povray.ini would mean another thing then. Change it in the file itself, which the page "
                "Settings Files opens.") ;
    return ;
  }
  ::SettingsFileBackup (file) ;
  if (!WriteSettings (file, now.Content ()))
    Tell (part, "This file cannot be written:\n\n" + std::string (file)) ;
  else
    status_printf (StatusMessage, "%s", done.c_str ()) ;
  OptionsFileWritten (file) ;
  if (IsWindow (part))
    ShowIncludeFolders (part, choice) ;
}

void AddIncludeFolder (HWND part)
{
  const int             choice = ChosenRow (part) ;
  std::string           start ;
  std::string           folder ;

  if (choice >= 0 && !Include->List.Entries () [choice].Folders.empty ())
    start = Include->List.Entries () [choice].Folders [0] ;
  if (FolderIsElsewhere (start))
    start.clear () ;
  PreferencesAsk ([&] { folder = ChooseFolder (GetAncestor (part, GA_ROOT), L"Folder for Include Files, Pictures and Fonts", start) ; return (0) ; }) ;
  if (folder.empty () || !IsWindow (part))
    return ;
  const int known = Include->List.Find (folder) ;
  if (known >= 0)
  {
    ShowIncludeFolders (part, known) ;
    Include->Said = "This folder is in the list already." ;
    ShowIncludeChoice (part) ;
    return ;
  }
  ChangeIncludeFolders (part, [&folder] (LibraryList& list) { return (list.Add (folder)) ; }, (int) Include->List.Entries ().size (), "Folder added: " + folder) ;
}

void IncludeCommand (HWND part, int id)
{
  const int             choice = ChosenRow (part) ;
  const int             step = id == IDC_PART_UP ? -1 : 1 ;

  if (id == IDC_PART_ADD)
    AddIncludeFolder (part) ;
  else if (choice < 0 || !IsWindowEnabled (GetDlgItem (part, id)))
    return ;
  else if (id == IDC_PART_REMOVE)
    ChangeIncludeFolders (part, [choice] (LibraryList& list) { return (list.Remove (choice)) ; }, choice,
                          "Folder removed: " + Include->List.Entries () [choice].Text) ;
  else
    ChangeIncludeFolders (part, [choice, step] (LibraryList& list) { return (list.Move (choice, step)) ; }, Include->List.PlaceAfter (choice, step),
                          "Folder moved: " + Include->List.Entries () [choice].Text) ;
}

INT_PTR CALLBACK IncludeProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  static const Column columns [] = { { "Folder", 76 }, { "Remark", 24 } } ;
  const NMHDR *notice = (const NMHDR *) lParam ;

  switch (message)
  {
    case WM_INITDIALOG :
         AddColumns (GetDlgItem (hDlg, IDC_PART_LIST), columns, 2) ;
         Include.reset (new IncludeFolders ()) ;
         Include->Return.Now (hDlg) ;
         ShowIncludeFolders (hDlg, -1) ;
         return (FALSE) ;

    case WM_DESTROY :
         Include.reset () ;
         break ;

    case WM_PARTREFRESH :
         if (Include->Return.Now (hDlg) || StampOfFile (DefaultRenderIniFileName) != Include->Stamp)
           ShowIncludeFolders (hDlg, -1) ;
         return (TRUE) ;

    case WM_NOTIFY :
         if (Include == NULL || notice->idFrom != IDC_PART_LIST || Include->Filling)
           break ;
         if (notice->code == LVN_ITEMCHANGED && (((const NMLISTVIEW *) lParam)->uChanged & LVIF_STATE) != 0)
         {
           Include->Said.clear () ;
           ShowIncludeChoice (hDlg) ;
         }
         else if (notice->code == LVN_KEYDOWN && ((const NMLVKEYDOWN *) lParam)->wVKey == VK_DELETE)
           IncludeCommand (hDlg, IDC_PART_REMOVE) ;
         return (TRUE) ;

    case WM_COMMAND :
         if (HIWORD (wParam) != BN_CLICKED || LOWORD (wParam) < IDC_PART_ADD || LOWORD (wParam) > IDC_PART_DOWN)
           break ;
         IncludeCommand (hDlg, LOWORD (wParam)) ;
         return (TRUE) ;
  }
  return (FALSE) ;
}

}

HWND PreferencesPart (int Dialog, HWND Parent)
{
  switch (Dialog)
  {
    case IDD_PREFSINCLUDE :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, IncludeProc, 0)) ;

    case IDD_PREFSEXTENSIONS :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, ExtensionsProc, 0)) ;

    default :
         return (OptionsCreatePart (Dialog, Parent)) ;
  }
}

}
