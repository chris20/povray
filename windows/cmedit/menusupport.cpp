//******************************************************************************
///
/// @file windows/cmedit/menusupport.cpp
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
#include "..\pvcommands.h"
#include "..\pvedit.h"
#include "..\resource.h"
#include "cscintilla_res.h"
#include "keymap.h"
#include "editcmds.h"
#include "msgpane.h"

extern int              EditorCount ;
extern int              EditDragOffset ;
extern int              EditStartDragOffset ;
extern int              AutoReload ;
extern bool             CreateBackups ;
extern bool             LastOverwrite ;
extern bool             UndoAfterSave ;
extern EditConfigStruct EditConfig ;
extern bool             MessagePaneVisible ;
extern HWND             hMainWindow ;
extern HMENU            hMainMenu ;
extern HMENU            hPopupMenu ;
extern CCodeMax         *Editor ;
extern const char       *WindowList[MAX_EDITORS + 1];
extern char             MessageWinTitle [] ;
extern CStdStringList   RecentFiles ;
extern CStdStringList   OlderFiles ;

//------------------------------------------------------------------------------------------------------------------------

// the most characters of a file name a menu shows; a longer one would make its menu as wide as the screen
const int               MenuNameLimit = 48 ;

// Shortened to at most Limit characters: the beginning and the end (with the extension) around Ellipsis. The text is
// cut between whole characters (UTF-16 here, so never inside a character of the system code page, nor between the
// halves of a surrogate pair).
static std::wstring ShortenName (const std::wstring &Name, const std::wstring &Ellipsis, size_t Limit)
{
  if (Name.size () <= Limit)
    return (Name) ;
  size_t keep = Limit - Ellipsis.size () ;
  size_t head = keep - keep / 2 ;
  size_t from = Name.size () - keep / 2 ;
  if (head > 0 && IS_HIGH_SURROGATE (Name [head - 1]))
    head-- ;
  if (from < Name.size () && IS_LOW_SURROGATE (Name [from]))
    from++ ;
  return (Name.substr (0, head) + Ellipsis + Name.substr (from)) ;
}

// A file name as a menu shows it: one longer than MenuNameLimit characters is shortened in the middle, with an
// ellipsis character where the system code page has one and "..." where it has not; an ampersand is doubled, so that
// it is not taken for a mnemonic. The menus are ANSI: the name is in the system code page.
CStdString MenuFileName (const char *Name)
{
  CStdString  result ;
  BOOL        lost = FALSE ;

  if (Name == NULL || *Name == '\0')
    return (result) ;
  int wn = MultiByteToWideChar (CP_ACP, 0, Name, -1, NULL, 0) ;
  if (wn <= 1)
    return (result) ;
  std::wstring wide (wn - 1, L'\0') ;
  MultiByteToWideChar (CP_ACP, 0, Name, -1, &wide [0], wn) ;
  std::wstring shown = ShortenName (wide, L"\x2026", MenuNameLimit) ;
  if (shown != wide)
  {
    WideCharToMultiByte (CP_ACP, WC_NO_BEST_FIT_CHARS, L"\x2026", 1, NULL, 0, NULL, &lost) ;
    if (lost)
      shown = ShortenName (wide, L"...", MenuNameLimit) ;
  }
  int an = WideCharToMultiByte (CP_ACP, 0, shown.data (), (int) shown.size (), NULL, 0, NULL, NULL) ;
  std::string ansi (an > 0 ? an : 0, '\0') ;
  if (an > 0)
    WideCharToMultiByte (CP_ACP, 0, shown.data (), (int) shown.size (), &ansi [0], an, NULL, NULL) ;
  for (size_t i = 0 ; i < ansi.size () ; i++)
  {
    if (ansi [i] == '&')
      result += '&' ;
    result += ansi [i] ;
  }
  return (result) ;
}

// the full path of a recent, older or open file whose menu item is highlighted, for the status bar; empty if Id is
// none of those
CStdString MenuFilePath (DWORD Id)
{
  if (Id >= CM_FIRSTRECENTFILE && Id <= CM_LASTRECENTFILE && (int) (Id - CM_FIRSTRECENTFILE) < RecentFiles.ItemCount ())
    return (DecodeFilename (GetField (RecentFiles [Id - CM_FIRSTRECENTFILE], 0))) ;
  if (Id >= CM_FIRSTOLDERFILE && Id <= CM_LASTOLDERFILE && (int) (Id - CM_FIRSTOLDERFILE) < OlderFiles.ItemCount ())
    return (DecodeFilename (GetField (OlderFiles [Id - CM_FIRSTOLDERFILE], 0))) ;
  // the Messages entry is not a file
  if (Id >= CM_FIRSTWINDOW && Id <= CM_LASTWINDOW && Id - CM_FIRSTWINDOW < MAX_EDITORS + 1 && WindowList [Id - CM_FIRSTWINDOW] != NULL &&
      WindowList [Id - CM_FIRSTWINDOW] != MessageWinTitle)
    return (WindowList [Id - CM_FIRSTWINDOW]) ;
  return ("") ;
}

void MakeRecentMenus (void)
{
  std::vector<povwin::MenuListEntry> entries ;
  CStdString  str ;

  for (int i = 0 ; i < RecentFiles.ItemCount () ; i++)
  {
    str.Format ("&%d. %s", i + 1, (LPCSTR) MenuFileName (GetBaseName (DecodeFilename (GetField (RecentFiles [i], 0))))) ;
    entries.push_back ({ (LPCSTR) str, CM_FIRSTRECENTFILE + i, NULL, 0, 0 }) ;
  }
  povwin::SetMenuList (hMainMenu, CM_LISTRECENT, entries) ;
}

void MakeOlderMenus (void)
{
  std::vector<povwin::MenuListEntry> entries ;

  for (int i = 0 ; i < OlderFiles.ItemCount () ; i++)
    entries.push_back ({ (LPCSTR) MenuFileName (GetBaseName (DecodeFilename (GetField (OlderFiles [i], 0)))), CM_FIRSTOLDERFILE + i, NULL, 0, 0 }) ;
  povwin::SetMenuList (hMainMenu, CM_LISTOLDER, entries) ;
  EnableMenuItem (CM_MENUOLDERFILES, !entries.empty ()) ;
}

void AddToRecent (LPCTSTR FileName)
{
  int         count ;
  CStdString  str = GetField (FileName, 0) ;

  if (FileName == NULL || FileName [0] == '\0')
    return ;
  count = RecentFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
    if (GetField (RecentFiles [i], 0).CompareNoCase (str) == 0)
      RecentFiles.DeleteItem (i) ;
  count = OlderFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
    if (GetField (OlderFiles [i], 0).CompareNoCase (str) == 0)
      OlderFiles.DeleteItem (i) ;
  RecentFiles.InsertItem (FileName) ;
  if (RecentFiles.ItemCount () > 9)
  {
    OlderFiles.InsertItem (0, RecentFiles [9]) ;
    if (OlderFiles.ItemCount () >= MAX_OLDER_FILES)
      OlderFiles.DeleteItem (MAX_OLDER_FILES - 1) ;
    RecentFiles.DeleteItem (9) ;
  }
  MakeRecentMenus () ;
  MakeOlderMenus () ;
}

void UpdateRecent (void)
{
  int                   count ;
  CCodeMax              *e ;
  CStdString            str ;

  count = RecentFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = GetField (RecentFiles [i], 0) ;
    if ((e = FindEditor (str)) == NULL)
      continue ;
    str.Format ("%s,%d,%d,%d,%d,%d,%d",
                EncodeFilename(e->m_Tag.LongName).c_str(),
                e->GetLineNo (),
                e->GetColNo (),
                e->GetTopLine (),
                (int) e->GetLanguage (),
                e->GetTabSize (),
                (int) e->GetAutoIndent ()) ;
    RecentFiles [i] = str ;
  }
  count = OlderFiles.ItemCount () ;
  for (int i = 0 ; i < count ; i++)
  {
    str = GetField (OlderFiles [i], 0) ;
    if ((e = FindEditor (str)) == NULL)
      continue ;
    str.Format ("%s,%d,%d,%d,%d,%d,%d",
                EncodeFilename(e->m_Tag.LongName).c_str(),
                e->GetLineNo (),
                e->GetColNo (),
                e->GetTopLine (),
                (int) e->GetLanguage (),
                e->GetTabSize (),
                (int) e->GetAutoIndent ()) ;
    OlderFiles [i] = str ;
  }
}

//------------------------------------------------------------------------------------------------------------------------

void EnableMenuItem (DWORD id, bool state)
{
  EnableMenuItem (hMainMenu, id, state ? MF_ENABLED : MF_GRAYED) ;
  EnableMenuItem (hPopupMenu, id, state ? MF_ENABLED : MF_GRAYED) ;
}

void CheckMenuItem (DWORD id, bool state)
{
  CheckMenuItem (hMainMenu, id, state ? MF_CHECKED : MF_UNCHECKED) ;
}

// an entry of the right-click menu
void SetMenuItemText (DWORD idItem, LPCSTR str)
{
  ModifyMenu (hPopupMenu, idItem, MF_STRING, idItem, str) ;
}

// the keys behind the entries of the menu bar, from the key map
void SetMenuShortcuts (void)
{
  povwin::SetMenuKeys (hMainMenu, MenuKeyText) ;
}

//------------------------------------------------------------------------------------------------------------------------

// What can be chosen in the entries of the menu bar that belong to the editor, and what is ticked. This is asked for when
// a menu opens, and also when a key is pressed that stands for an entry of the bar: a gray entry makes its key dead.
void SetMenuState (void)
{
  const bool  text = Editor != NULL ;                           // a file is in front, not the messages
  const bool  canCut = text && Editor->CanCut () ;
  const bool  canOpen = EditorCount < MAX_EDITORS ;
  const bool  bookmarks = text && Editor->Send (SCI_MARKERNEXT, 0, 1 << CScintilla::MarkerBookmark) >= 0 ;
  // Copy, Find, Fold All ... act on the message pane while it has the keyboard, and on the Messages tab
  const bool  pane = MessagePaneIsTarget () ;
  const bool  messages = pane && !MessagePaneIsEmpty () ;

  debug ("SetMenuState\n") ;

  // File
  EnableMenuItem (CM_NEWFILE, canOpen) ;
  EnableMenuItem (CM_OPENFILE, canOpen) ;
  EnableMenuItem (CM_OPENBUILTINFILE, canOpen) ;
  EnableMenuItem (CM_SAVE, text) ;
  EnableMenuItem (CM_SAVEAS, text) ;
  EnableMenuItem (CM_SAVEALL, EditorCount > 0) ;
  EnableMenuItem (CM_CLOSEFILE, text) ;
  EnableMenuItem (CM_CLOSECURRENTFILE, text) ;
  EnableMenuItem (CM_CLOSEALLFILES, EditorCount > 0) ;
  EnableMenuItem (CM_PRINT, text) ;
  EnableMenuItem (CM_SHOWFILEINFOLDER, false) ;
  EnableMenuItem (CM_COPYFILEPATH, false) ;

  // Edit
  EnableMenuItem (CM_UNDO, !pane && text && Editor->CanUndo ()) ;
  EnableMenuItem (CM_REDO, !pane && text && Editor->CanRedo ()) ;
  EnableMenuItem (CM_CUT, !pane && canCut) ;
  EnableMenuItem (CM_COPY, pane ? MessagePaneHasSelection () : text && Editor->CanCopy ()) ;
  EnableMenuItem (CM_PASTE, !pane && text && Editor->CanPaste ()) ;
  EnableMenuItem (CM_DELETE, !pane && canCut) ;
  EnableMenuItem (CM_SELECTALL, pane ? messages : text) ;
  EnableMenuItem (CM_INDENTSELECTION, canCut) ;
  EnableMenuItem (CM_UNDENTSELECTION, canCut) ;
  EnableMenuItem (CM_INDENTSELECTIONPREVIOUS, canCut) ;
  for (int id = CM_INDENTSTYLEFIRST ; id <= CM_INDENTSTYLELAST ; id++)
  {
    EnableMenuItem (id, text) ;
    CheckMenuItem (id, text && id == CM_INDENTSTYLEFIRST + (int) Editor->GetAutoIndent ()) ;
  }
  EnableMenuItem (CM_SETTABSIZE, text) ;
  EnableMenuItem (CM_TABSTOSPACES, canCut) ;
  EnableMenuItem (CM_SPACESTOTABS, canCut) ;
  EnableMenuItem (CM_UPPERCASESELECTION, canCut) ;
  EnableMenuItem (CM_LOWERCASESELECTION, canCut) ;

  // Search
  EnableMenuItem (CM_FIND, pane ? messages : text) ;
  EnableMenuItem (CM_REPLACE, text) ;
  EnableMenuItem (CM_FINDNEXT, pane ? messages : text) ;
  EnableMenuItem (CM_GOTOLINE, text) ;
  EnableMenuItem (CM_MATCHBRACE, text) ;
  EnableMenuItem (CM_TOGGLEBOOKMARK, text) ;
  EnableMenuItem (CM_NEXTBOOKMARK, bookmarks) ;
  EnableMenuItem (CM_PREVIOUSBOOKMARK, bookmarks) ;
  EnableMenuItem (CM_FIRSTBOOKMARK, bookmarks) ;
  EnableMenuItem (CM_LASTBOOKMARK, bookmarks) ;
  EnableMenuItem (CM_CLEARALLBOOKMARKS, bookmarks) ;

  // View: on the Messages tab the pane is all there is, so it can not be hidden there
  EnableMenuItem (CM_SHOWMESSAGES, text) ;
  CheckMenuItem (CM_SHOWMESSAGES, !text || MessagePaneVisible) ;
  EnableMenuItem (CM_ZOOMIN, pane || text) ;
  EnableMenuItem (CM_ZOOMOUT, pane || text) ;
  EnableMenuItem (CM_ZOOMRESET, pane || text) ;
  CheckMenuItem (CM_SHOWWHITESPACE, EditConfig.WhiteSpaceDisplay) ;
  DisplayUpdateMenu () ;                            // the ticks of Word Wrap, Line Numbers ... (display.cpp)

  // Insert
  povwin::EnableMenuList (hMainMenu, CM_LISTINSERT, text && !Editor->IsReadOnly ()) ;

  // Tools and Window
  MacroUpdateMenu () ;                              // the macros, their names and the recording (macros.cpp)
  EnableMenuItem (CM_NEXTWINDOW, EditorCount > 0) ; // (the Messages tab is one too)
  EnableMenuItem (CM_PREVWINDOW, EditorCount > 0) ;
  EnableMenuItem (CM_SHIFTLEFT, text && Editor->m_Index > 0) ;
  EnableMenuItem (CM_SHIFTRIGHT, text && Editor->m_Index < EditorCount - 1) ;
  EnableMenuItem (CM_CLOSEALLBUTTHIS, text && EditorCount > 1) ;
  CheckMenuItem (CM_MULTILINETABS, GetMultiLineTabs ()) ;

  // Help
  EnableMenuItem (CM_CONTEXTHELP, text) ;

  EditCmdUpdateMenu () ;                            // the newer edit commands (editcmds.cpp) ...
  EnableMenuItem (CM_FINDPREVIOUS, pane ? messages : text) ;    // ... of which two act on the pane too
  EnableMenuItem (CM_FOLDALL, pane ? messages : text && EditConfig.Display.FoldMargin) ;
  EnableMenuItem (CM_UNFOLDALL, pane ? messages : text) ;

  // the right-click menu has this entry for the place that was clicked, the bar for the caret
  EnableMenuItem (hMainMenu, CM_OPENFILEUNDERCURSOR,
                  text && Editor->LocateIncludeFilename (Editor->GetLineNo (), Editor->GetColNo ()) != "" ? MF_ENABLED : MF_GRAYED) ;

  // what changes the text is gray while it cannot be changed (the lists have looked for themselves)
  if (text && Editor->IsReadOnly ())
    for (int id : povwin::CommandsInBar ())
      if (EditCmdChanges ((WORD) id))
        EnableMenuItem (id, false) ;
}

// Whether the entry of the menu bar for this command can be chosen now. The main window is asked as if the menu opened, so
// this holds for the program's own commands too.
bool MenuCommandEnabled (WORD Id)
{
  SendMessage (hMainWindow, WM_INITMENU, (WPARAM) hMainMenu, 0) ;
  UINT state = GetMenuState (hMainMenu, povwin::CommandInBar (Id), MF_BYCOMMAND) ;
  return (state != (UINT) -1 && (state & (MF_GRAYED | MF_DISABLED)) == 0) ;
}

void UpdateWindowMenu (void)
{
  std::vector<povwin::MenuListEntry> entries ;

  for (int i = 0 ; i < MAX_EDITORS + 1 && WindowList [i] != NULL ; i++)
  {
    const char  *s = strrchr (WindowList [i], '\\') ;
    std::string number = std::to_string (i + 1) ;
    // the first ten have their number as letter, the tenth the 0
    if (i < 10)
      number.insert (number.size () - 1, "&") ;
    entries.push_back ({ number + " " + (LPCSTR) MenuFileName (s == NULL ? WindowList [i] : s + 1), CM_FIRSTWINDOW + i, NULL, 0, 0 }) ;
  }
  povwin::SetMenuList (hMainMenu, CM_LISTTABS, entries) ;
}
