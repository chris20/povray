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
#include "pvfrontend.h"
#include "pvguiext.h"
#include "pvlibfolders.h"
#include "pvpermitted.h"
#include "pvpermittedlist.h"
#include "pvplaces.h"
#include "pvprefs.h"
#include "pvprefsparts.h"
#include "cmedit/options.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

extern char             DefaultRenderIniFileName [_MAX_PATH] ;
extern bool             AutoAppendPaths ;
extern int              io_restrictions ;
extern std::vector<PermittedFolder> WriteFolders ;      // as the session has them (pvmisc.cpp)
extern std::vector<PermittedFolder> ReadFolders ;
extern std::vector<PermittedWord> PermittedWords (void) ;
extern const std::string& FolderOfStart (void) ;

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

// Where the window for a folder begins when this one is chosen in the list. Not on another computer, for the same reason, and not among the
// fonts: Windows shows these in a way of its own, and takes no name on another computer there.
std::string StartFolder (const std::string& folder)
{
  return (FolderIsElsewhere (folder) || InsideFolder (folder, FontPath) ? std::string () : folder) ;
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
  bool                  Own ;                       // the program's own folder is searched too, as the note says it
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

// A longer text gets its room before anything is written over: when the disk is full, the file stays as it was.
bool WriteSettings (const char *file, const std::string& content)
{
  HANDLE                f = CreateFile (file, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL) ;
  DWORD                 written = 0 ;

  if (f == INVALID_HANDLE_VALUE)
    return (false) ;
  const DWORD           before = GetFileSize (f, NULL) ;
  bool done = before != INVALID_FILE_SIZE ;
  if (done && content.size () > before)
    done = SetFilePointer (f, (LONG) content.size (), NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER && SetEndOfFile (f) &&
           SetFilePointer (f, 0, NULL, FILE_BEGIN) == 0 ;
  done = done && WriteFile (f, content.data (), (DWORD) content.size (), &written, NULL) && written == content.size () && SetEndOfFile (f) ;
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
  return (std::string ("A file is looked for beside the scene first, then in these folders from top to bottom") +
          (AutoAppendPaths ? ", and at last in the program's own" : "") + ". The list is in povray.ini and holds for every render.") ;
}

void ShowIncludeChoice (HWND part)
{
  const int             choice = ChosenRow (part) ;

  Enable (part, IDC_PART_REMOVE, choice >= 0 && Include->List.Entries () [choice].State == lsPlain) ;
  Enable (part, IDC_PART_UP, Include->List.PlaceAfter (choice, -1) >= 0) ;
  Enable (part, IDC_PART_DOWN, Include->List.PlaceAfter (choice, 1) >= 0) ;
  Include->Own = AutoAppendPaths ;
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
  const bool            written = WriteSettings (file, now.Content ()) ;
  if (!written)
    Tell (part, "This file cannot be written:\n\n" + std::string (file)) ;
  else
    status_printf (StatusMessage, "%s", done.c_str ()) ;
  OptionsFileWritten (file) ;
  if (IsWindow (part))
    ShowIncludeFolders (part, written ? choice : -1) ;
}

void AddIncludeFolder (HWND part)
{
  const int             choice = ChosenRow (part) ;
  std::string           start ;
  std::string           folder ;

  if (choice >= 0 && !Include->List.Entries () [choice].Folders.empty ())
    start = StartFolder (Include->List.Entries () [choice].Folders [0]) ;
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
         else if (AutoAppendPaths != Include->Own)
           ShowIncludeChoice (hDlg) ;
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

// ---- the folders that scenes may write into or read from ---------------------------------------------------------------

// They are the entries of two sections of pvengine.ini (pvpermittedlist.h). The program itself adds one when somebody allows the folder for
// a picture, and other programs can change the file too: the list follows it.
struct PermittedFolders
{
  PermittedList         List ;
  std::vector<Row>      Rows ;                      // as they are shown
  std::string           Danger ;                    // a folder in it that scenes should not be able to change
  std::string           Stamp ;                     // of the file as it was read
  std::string           Said ;                      // about the last thing that was done, in front of the note
  int                   Level ;                     // what scenes may do at all, as the note has it
  ComingBack            Return ;
  bool                  Filling ;
} ;

std::unique_ptr<PermittedFolders> Permitted ;       // as long as there is the part of the page

const char              *const PermittedSections [] = { "Permitted Input Paths", "Permitted Output Paths" } ;     // by PermittedEntry::Write

PermittedList::Section ReadPermittedSection (const char *section)
{
  PermittedList::Section texts (PermittedMost) ;
  std::vector<char>     text (1024) ;

  for (int i = 0 ; i < PermittedMost ; i++)
  {
    // (a text that does not fit is cut off: it is asked for again with more room)
    while (GetHKCU (section, std::to_string (i).c_str (), "", text.data (), (unsigned) text.size ()) == text.size () - 1 && text.size () < 65536)
      text.resize (text.size () * 2) ;
    texts [i] = text.data () ;
  }
  return (texts) ;
}

PermittedList ReadPermitted (void)
{
  return (PermittedList (ReadPermittedSection (PermittedSections [1]), ReadPermittedSection (PermittedSections [0]), PermittedWords (), FolderOfStart ())) ;
}

// whether the session goes by this entry
bool EntryHolds (const PermittedEntry& entry)
{
  const std::vector<PermittedFolder> &folders = entry.Write ? WriteFolders : ReadFolders ;

  return (std::any_of (folders.begin (), folders.end (), [&entry] (const PermittedFolder& folder)
    { return (folder.WithFolders == entry.WithFolders && InsideFolder (folder.Folder, entry.Folder) && InsideFolder (entry.Folder, folder.Folder)) ; })) ;
}

// Whether scenes could change with it what Windows and other programs keep for themselves.
bool IsDanger (const PermittedEntry& entry)
{
  return (entry.Write && EntryHolds (entry) &&
          (!can_offer_folder (entry.Folder.c_str ()) || (entry.WithFolders && HoldsOneOf (entry.Folder, FoldersOfPrograms ())))) ;
}

// The sentences below the list: about the line that is chosen, if there is something to say, and what else is permitted.
std::string PermittedNote (int choice)
{
  std::string           note = Permitted->Said ;

  if (choice >= 0)
  {
    const PermittedEntry &entry = Permitted->List.Entries () [choice] ;
    if (!EntryHolds (entry))
      note += "POV-Ray can do nothing with this entry of pvengine.ini: it names no folder, or its name is too long.\n" ;
    else if (FolderIsMissing (entry.Folder))
      note += "This folder is not there.\n" ;
    if (io_restrictions == 1 && !entry.Write)
      note += "Scenes may read everywhere at present, so an entry for reading has no effect.\n" ;
  }
  if (io_restrictions == 0)
    return (note + "Scenes may read and write everywhere at present, so this list has no effect.") ;
  if (!Permitted->Danger.empty ())
    note += "Programs keep settings in " + Permitted->Danger + ": scenes from others could change them.\n" ;
  note += "A scene can always write into the folder it is in, into POV-Ray's Insert Menu and its folder for temporary files, and never where "
          "POV-Ray keeps its settings." ;
  if (io_restrictions > 1)
    note += " It can always read in its own folder, in POV-Ray's folder in the documents, the settings and the fonts." ;
  return (note) ;
}

void ShowPermittedChoice (HWND part)
{
  const int             choice = ChosenRow (part) ;
  const PermittedEntry  *entry = choice >= 0 ? &Permitted->List.Entries () [choice] : NULL ;

  Enable (part, IDC_PART_REMOVE, entry != NULL) ;
  Enable (part, IDC_PART_WRITE, entry != NULL && EntryHolds (*entry)) ;
  Enable (part, IDC_PART_FOLDERS, entry != NULL && EntryHolds (*entry)) ;
  CheckDlgButton (part, IDC_PART_WRITE, entry != NULL && entry->Write) ;
  CheckDlgButton (part, IDC_PART_FOLDERS, entry != NULL && entry->WithFolders) ;
  Permitted->Level = io_restrictions ;
  SetDlgItemTextW (part, IDC_PART_NOTE, WideText (PermittedNote (choice).c_str ()).c_str ()) ;
}

// the list as the file is now
void ShowPermitted (HWND part, int choice)
{
  std::vector<Row>      rows ;
  size_t                known = 0 ;                 // to the session

  Permitted->Stamp = StampOfFile (EngineIniFileName) ;
  Permitted->List = ReadPermitted () ;
  const std::vector<PermittedEntry> &entries = Permitted->List.Entries () ;
  for (const PermittedEntry& entry : entries)
    known += EntryHolds (entry) ;
  if (known != WriteFolders.size () + ReadFolders.size () ||
      known != (size_t) std::count_if (entries.begin (), entries.end (), [] (const PermittedEntry& entry) { return (!entry.Folder.empty ()) ; }))
  {
    // somebody else has changed the file: what is shown here has to be what holds
    read_permitted_folders () ;
    pov_frontend::SetupFrontend () ;
  }
  Permitted->Danger.clear () ;
  for (const PermittedEntry& entry : entries)
  {
    if (EntryHolds (entry))
      rows.push_back ({ WideText (entry.Folder.c_str ()), entry.Write ? L"read and write" : L"read", entry.WithFolders ? L"the folders in it too" : L"this folder only" }) ;
    else
      rows.push_back ({ WideText (entry.Text.c_str ()), L"nothing", L"" }) ;
    if (Permitted->Danger.empty () && IsDanger (entry))
      Permitted->Danger = entry.Folder ;
  }
  if (rows != Permitted->Rows || choice >= 0)
  {
    Permitted->Said.clear () ;
    Permitted->Filling = true ;
    ShowRows (part, rows, choice) ;
    Permitted->Filling = false ;
    Permitted->Rows = rows ;
  }
  ShowPermittedChoice (part) ;
}

// Changes the list and the file, if the file is what the list shows. The change gives back which line is the chosen one then, -1 if there is no
// room for it. Done: for the status line.
void ChangePermitted (HWND part, const std::function<int (PermittedList&)>& change, const std::string& done)
{
  PermittedList         now = ReadPermitted () ;
  const std::vector<PermittedEntry> &shown = Permitted->List.Entries () ;
  bool                  written = true ;

  Permitted->Said.clear () ;
  if (now.Entries ().size () != shown.size () || !std::equal (shown.begin (), shown.end (), now.Entries ().begin (), [] (const PermittedEntry& a, const PermittedEntry& b)
      { return (a.Write == b.Write && a.Text == b.Text) ; }))
  {
    // changed in this moment: the user decides again, with the list as it is now
    ShowPermitted (part, -1) ;
    return ;
  }
  const int             choice = change (now) ;
  if (choice < 0)
  {
    Tell (part, "The list is full. It can have " + std::to_string (PermittedMost) + " folders that scenes may write into, and as many that they may only read.") ;
    if (IsWindow (part))
      ShowPermittedChoice (part) ;
    return ;
  }
  for (const PermittedStep& step : now.Steps ())
    written = written && PutHKCU (PermittedSections [step.Write], std::to_string (step.Number).c_str (), step.Text.empty () ? (const char *) NULL : step.Text.c_str ()) ;
  read_permitted_folders () ;
  pov_frontend::SetupFrontend () ;
  if (written)
    status_printf (StatusMessage, "%s", done.c_str ()) ;
  if (IsWindow (part))
    ShowPermitted (part, written ? choice : -1) ;
}

void AddPermitted (HWND part)
{
  const int             choice = ChosenRow (part) ;
  std::string           start ;
  std::string           folder ;

  if (choice >= 0)
    start = StartFolder (Permitted->List.Entries () [choice].Folder) ;
  PreferencesAsk ([&] { folder = ChooseFolder (GetAncestor (part, GA_ROOT), L"Folder Where Scenes May Read and Write", start) ; return (0) ; }) ;
  if (folder.empty () || !IsWindow (part))
    return ;
  // (the engine compares long names; another computer is not asked for one)
  if (!FolderIsElsewhere (folder))
    folder = FolderToPermit (folder) ;
  if (folder.empty ())
  {
    Tell (part, "There is no such folder, or it cannot be opened.") ;
    return ;
  }
  const int known = Permitted->List.Find (folder) ;
  if (known >= 0)
  {
    ShowPermitted (part, known) ;
    Permitted->Said = "This folder is in the list already.\n" ;
    ShowPermittedChoice (part) ;
    return ;
  }
  ChangePermitted (part, [&folder] (PermittedList& list) { return (list.Add (folder)) ; }, "Folder permitted: " + folder) ;
}

void PermittedCommand (HWND part, int id)
{
  const int             choice = ChosenRow (part) ;

  if (id == IDC_PART_ADD)
    AddPermitted (part) ;
  else if (choice < 0 || !IsWindowEnabled (GetDlgItem (part, id)))
    return ;
  else if (id == IDC_PART_REMOVE)
    ChangePermitted (part, [choice] (PermittedList& list) { list.Remove (choice) ; return (choice) ; },
                     "Taken off the list: " + Permitted->List.Entries () [choice].Folder) ;
  else
  {
    const bool write = IsDlgButtonChecked (part, IDC_PART_WRITE) == BST_CHECKED ;
    const bool folders = IsDlgButtonChecked (part, IDC_PART_FOLDERS) == BST_CHECKED ;
    ChangePermitted (part, [choice, write, folders] (PermittedList& list) { return (list.Change (choice, write, folders)) ; },
                     std::string (write ? "Scenes may read and write: " : "Scenes may read: ") + Permitted->List.Entries () [choice].Folder) ;
  }
}

INT_PTR CALLBACK PermittedProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  static const Column columns [] = { { "Folder", 58 }, { "Scenes may", 18 }, { "Applies to", 24 } } ;
  const NMHDR *notice = (const NMHDR *) lParam ;

  switch (message)
  {
    case WM_INITDIALOG :
         AddColumns (GetDlgItem (hDlg, IDC_PART_LIST), columns, 3) ;
         Permitted.reset (new PermittedFolders ()) ;
         Permitted->Return.Now (hDlg) ;
         ShowPermitted (hDlg, -1) ;
         return (FALSE) ;

    case WM_DESTROY :
         Permitted.reset () ;
         break ;

    case WM_PARTREFRESH :
         if (Permitted->Return.Now (hDlg) || StampOfFile (EngineIniFileName) != Permitted->Stamp)
           ShowPermitted (hDlg, -1) ;
         else if (io_restrictions != Permitted->Level)
           ShowPermittedChoice (hDlg) ;
         return (TRUE) ;

    case WM_NOTIFY :
         if (Permitted == NULL || notice->idFrom != IDC_PART_LIST || Permitted->Filling)
           break ;
         if (notice->code == LVN_ITEMCHANGED && (((const NMLISTVIEW *) lParam)->uChanged & LVIF_STATE) != 0)
         {
           Permitted->Said.clear () ;
           ShowPermittedChoice (hDlg) ;
         }
         else if (notice->code == LVN_KEYDOWN && ((const NMLVKEYDOWN *) lParam)->wVKey == VK_DELETE)
           PermittedCommand (hDlg, IDC_PART_REMOVE) ;
         return (TRUE) ;

    case WM_COMMAND :
         if (HIWORD (wParam) != BN_CLICKED)
           break ;
         switch (LOWORD (wParam))
         {
           case IDC_PART_ADD :
           case IDC_PART_REMOVE :
           case IDC_PART_WRITE :
           case IDC_PART_FOLDERS :
                PermittedCommand (hDlg, LOWORD (wParam)) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

}

HWND PreferencesPart (int Dialog, HWND Parent)
{
  switch (Dialog)
  {
    case IDD_PREFSPERMITTED :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, PermittedProc, 0)) ;

    case IDD_PREFSINCLUDE :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, IncludeProc, 0)) ;

    case IDD_PREFSEXTENSIONS :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, ExtensionsProc, 0)) ;

    default :
         return (OptionsCreatePart (Dialog, Parent)) ;
  }
}

}
