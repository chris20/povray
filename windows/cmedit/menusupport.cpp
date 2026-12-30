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
#include "..\pvedit.h"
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
extern bool             MessagePaneVisible ;
extern HWND             hMainWindow ;
extern HMENU            hMainMenu ;
extern HMENU            hPopupMenu ;
extern HMENU            hFileMenu ;
extern HMENU            hEditMenu ;
extern HMENU            hSearchMenu ;
extern HMENU            hTextMenu ;
extern HMENU            hEditorMenu ;
extern HMENU            hInsertMenu ;
extern HMENU            hOlderFilesMenu ;
extern HMENU            hWindowMenu ;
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

HMENU SubMenuWith (HMENU Menu, UINT Id)
{
  for (int i = GetMenuItemCount (Menu) - 1 ; i >= 0 ; i--)
  {
    HMENU sub = GetSubMenu (Menu, i) ;
    if (sub != NULL && GetMenuState (sub, Id, MF_BYCOMMAND) != (UINT) -1)
      return (sub) ;
  }
  return (NULL) ;
}

void MakeRecentMenus (void)
{
  int                count = RecentFiles.ItemCount () ;
  int                index ;
  CStdString         str ;

  while ((index = GetMenuItemCount (hFileMenu) - 1) > 0 && GetSubMenu (hFileMenu, index) != hOlderFilesMenu)
    if (!DeleteMenu (hFileMenu, index, MF_BYPOSITION))
      break ;
  if (GetSubMenu (hFileMenu, index) == hOlderFilesMenu)
    EnableMenuItem (hFileMenu, index, MF_BYPOSITION | (OlderFiles.ItemCount () ? MF_ENABLED : MF_GRAYED)) ;
  if (count > 0)
  {
    AppendMenu (hFileMenu, MF_SEPARATOR, 0, 0) ;
    for (int i = 0 ; i < count ; i++)
    {
      str.Format ("&%d. %s", i + 1, (LPCSTR) MenuFileName (GetBaseName (DecodeFilename (GetField (RecentFiles [i], 0))))) ;
      AppendMenu (hFileMenu, MF_STRING, CM_FIRSTRECENTFILE + i, str) ;
    }
  }
}

void MakeOlderMenus (void)
{
  int                count = OlderFiles.ItemCount () ;
  CStdString         str ;

  while (GetMenuItemCount (hOlderFilesMenu) > 0)
    if (!DeleteMenu (hOlderFilesMenu, 0, MF_BYPOSITION))
      break ;
  for (int i = 0 ; i < count ; i++)
  {
    str = MenuFileName (GetBaseName (DecodeFilename (GetField (OlderFiles [i], 0)))) ;
    AppendMenu (hOlderFilesMenu, MF_STRING, CM_FIRSTOLDERFILE + i, str) ;
  }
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
  EnableMenuItem (hWindowMenu, id, state ? MF_ENABLED : MF_GRAYED) ;
}

void CheckMenuItem (DWORD id, bool state)
{
  CheckMenuItem (hMainMenu, id, state ? MF_CHECKED : MF_UNCHECKED) ;
  CheckMenuItem (hPopupMenu, id, state ? MF_CHECKED : MF_UNCHECKED) ;
}

bool IsMenuItemChecked (DWORD id)
{
  int val = GetMenuState (hMainMenu, id, MF_BYCOMMAND) ;
  if (val != -1)
    return ((val & MF_CHECKED) != 0) ;
  val = GetMenuState (hPopupMenu, id, MF_BYCOMMAND) ;
  if (val != -1)
    return ((val & MF_CHECKED) != 0) ;
  return (false) ;
}

bool ToggleMenuItem (DWORD id)
{
  bool state = !IsMenuItemChecked (id) ;
  CheckMenuItem (hMainMenu, id, state ? MF_CHECKED : MF_UNCHECKED) ;
  CheckMenuItem (hPopupMenu, id, state ? MF_CHECKED : MF_UNCHECKED) ;
  return (state) ;
}

void CheckMenuRadioItem (DWORD idItem, DWORD idFirst, DWORD idLast)
{
  CheckMenuRadioItem (hMainMenu, idFirst, idLast, idItem, MF_BYCOMMAND) ;
  CheckMenuRadioItem (hPopupMenu, idFirst, idLast, idItem, MF_BYCOMMAND) ;
}

void SetMenuItemText (DWORD idItem, LPCSTR str)
{
  ModifyMenu (hMainMenu, idItem, MF_STRING, idItem, str) ;
  ModifyMenu (hPopupMenu, idItem, MF_STRING, idItem, str) ;
  ModifyMenu (hWindowMenu, idItem, MF_STRING, idItem, str) ;
}

CStdString GetMenuItemText (DWORD idItem)
{
  char                  str [256] ;
  MENUITEMINFO          info ;

  info.cbSize = sizeof (MENUITEMINFO) ;
  info.fMask = MIIM_TYPE ;
  info.dwTypeData = str ;
  info.cch = sizeof (str) ;

  if (GetMenuItemInfo (hMainMenu, idItem, false, &info))
    return (str) ;
  if (GetMenuItemInfo (hPopupMenu, idItem, false, &info))
    return (str) ;
  return ("") ;
}

//------------------------------------------------------------------------------------------------------------------------

CStdString HotKeyString (WORD Command)
{
  int                   count ;
  CodemaxHotkey         *hotkeys ;
  CodemaxHotkey         key ;
  CStdString            str ;

  if ((count = CCodeMax::GetHotKeysForCmd (Command, NULL)) == 0)
    return (str) ;
  hotkeys = new CodemaxHotkey [count] ;
  CCodeMax::GetHotKeysForCmd (Command, hotkeys) ;
  // the menu shows the command's first key, so the user chooses it (key dialog, pvedit-keys.ini). CodeMax
  // preferred the lowest letter key; with the default keys both rules give the same text for every menu item
  key = hotkeys [0] ;
  str = CCodeMax::GetHotKeyString (key) ;
  delete [] hotkeys ;
  return (str) ;
}

//------------------------------------------------------------------------------------------------------------------------

void SetMenuShortcut (DWORD idItem, WORD Command)
{
  int         pos ;
  CStdString  text = GetMenuItemText (idItem) ;
  CStdString  hks = HotKeyString (Command) ;

  if ((pos = text.Find ("\t")) >= 0)
    text = text.Left (pos) ;
  if (hks != "")
    text += "\t" + hks ;
  SetMenuItemText (idItem, text) ;
}

// the menu items of the older commands (display.cpp and editcmds.cpp set their own) and the command whose keys each
// shows (a CODEMAX_CMD_* id for the editor commands, the CM_* id itself for the host ones); a table, so that a test
// can check every menu item against the command table
const MenuShortcutPair MenuShortcuts [] =
{
  { CM_UNDO,                     CODEMAX_CMD_UNDO },
  { CM_REDO,                     CODEMAX_CMD_REDO },
  { CM_CUT,                      CODEMAX_CMD_CUT },
  { CM_COPY,                     CODEMAX_CMD_COPY },
  { CM_PASTE,                    CODEMAX_CMD_PASTE },
  { CM_DELETE,                   CODEMAX_CMD_DELETE },
  { CM_SELECTALL,                CODEMAX_CMD_SELECTALL },
  { CM_FIND,                     CODEMAX_CMD_FIND },
  { CM_REPLACE,                  CODEMAX_CMD_FINDREPLACE },
  { CM_FINDNEXT,                 CODEMAX_CMD_FINDNEXT },
  { CM_MATCHBRACE,               CODEMAX_CMD_GOTOMATCHBRACE },
  { CM_GOTOLINE,                 CODEMAX_CMD_GOTOLINE },
  { CM_PROPERTIES,               CODEMAX_CMD_PROPERTIES },
  { CM_INDENTSELECTION,          CODEMAX_CMD_INDENTSELECTION },
  { CM_INDENTSELECTIONPREVIOUS,  CODEMAX_CMD_INDENTTOPREV },
  { CM_UNDENTSELECTION,          CODEMAX_CMD_UNINDENTSELECTION },
  { CM_UPPERCASESELECTION,       CODEMAX_CMD_UPPERCASESELECTION },
  { CM_LOWERCASESELECTION,       CODEMAX_CMD_LOWERCASESELECTION },
  { CM_SPACESTOTABS,             CODEMAX_CMD_TABIFYSELECTION },
  { CM_TABSTOSPACES,             CODEMAX_CMD_UNTABIFYSELECTION },
  { CM_SHOWWHITESPACE,           CODEMAX_CMD_TOGGLEWHITESPACEDISPLAY },
  { CM_SETREPEATCOUNT,           CODEMAX_CMD_SETREPEATCOUNT },
  { CM_RECORDMACRO,              CODEMAX_CMD_RECORDMACRO },
  { CM_PLAYMACRO1,               CODEMAX_CMD_PLAYMACRO1 },
  { CM_PLAYMACRO2,               CODEMAX_CMD_PLAYMACRO2 },
  { CM_PLAYMACRO3,               CODEMAX_CMD_PLAYMACRO3 },
  { CM_PLAYMACRO4,               CODEMAX_CMD_PLAYMACRO4 },
  { CM_PLAYMACRO5,               CODEMAX_CMD_PLAYMACRO5 },
  { CM_PLAYMACRO6,               CODEMAX_CMD_PLAYMACRO6 },
  { CM_PLAYMACRO7,               CODEMAX_CMD_PLAYMACRO7 },
  { CM_PLAYMACRO8,               CODEMAX_CMD_PLAYMACRO8 },
  { CM_PLAYMACRO9,               CODEMAX_CMD_PLAYMACRO9 },
  { CM_PLAYMACRO10,              CODEMAX_CMD_PLAYMACRO10 },
  { CM_CLEARALLBOOKMARKS,        CODEMAX_CMD_BOOKMARKCLEARALL },
  { CM_FIRSTBOOKMARK,            CODEMAX_CMD_BOOKMARKJUMPTOFIRST },
  { CM_LASTBOOKMARK,             CODEMAX_CMD_BOOKMARKJUMPTOLAST },
  { CM_NEXTBOOKMARK,             CODEMAX_CMD_BOOKMARKNEXT },
  { CM_PREVIOUSBOOKMARK,         CODEMAX_CMD_BOOKMARKPREV },
  { CM_TOGGLEBOOKMARK,           CODEMAX_CMD_BOOKMARKTOGGLE },
  { CM_SAVE,                     CM_SAVE },
  { CM_SAVEAS,                   CM_SAVEAS },
  { CM_SAVEALL,                  CM_SAVEALL },
  { CM_EXIT,                     CM_EXIT },
  { CM_SHOWMESSAGES,             CM_SHOWMESSAGES },
  { CM_NEWFILE,                  CM_NEWFILE },
  { CM_OPENFILE,                 CM_OPENFILE },
  { CM_OPENBUILTINFILE,          CM_OPENBUILTINFILE },
  { CM_PRINT,                    CM_PRINT },
  { CM_PAGESETUP,                CM_PAGESETUP },
  { CM_CLOSECURRENTFILE,         CM_CLOSECURRENTFILE },
  { CM_CLOSEALLFILES,            CM_CLOSEALLFILES },
  { CM_CLOSEALLBUTTHIS,          CM_CLOSEALLBUTTHIS },
  { CM_SHIFTLEFT,                CM_SHIFTLEFT },
  { CM_SHIFTRIGHT,               CM_SHIFTRIGHT },
  { CM_MULTILINETABS,            CM_MULTILINETABS },
  { CM_KEYBINDINGS,              CM_KEYBINDINGS },
  { CM_PLAYLASTMACRO,            CM_PLAYLASTMACRO },
} ;

const int MenuShortcutCount = sizeof (MenuShortcuts) / sizeof (MenuShortcuts [0]) ;

void SetMenuShortcuts (void)
{
  for (int i = 0 ; i < MenuShortcutCount ; i++)
    SetMenuShortcut (MenuShortcuts [i].Item, MenuShortcuts [i].Command) ;
  DisplayMenuShortcuts () ;                         // zoom, fold, the Display toggles (display.cpp)
  EditCmdMenuShortcuts () ;                         // the newer edit commands (editcmds.cpp)
}

//------------------------------------------------------------------------------------------------------------------------

// The items of a menu bar or a popup menu (Root) that change the text, each by its place: a command can be in more than
// one of its menus, and EnableMenuItem finds only the first. All are gray while the text cannot be changed. Nothing else
// sets the state of the files of the Insert menu.
static void UpdateChangingItems (HMENU Menu, HMENU Root, bool ReadOnly)
{
  for (int i = GetMenuItemCount (Menu) - 1 ; i >= 0 ; i--)
  {
    HMENU sub = GetSubMenu (Menu, i) ;
    WORD  id = (WORD) GetMenuItemID (Menu, i) ;
    if (sub != NULL)
      UpdateChangingItems (sub, Root, ReadOnly) ;
    else if (EditCmdChanges (id))
    {
      bool file = id >= CM_FIRSTINSERTMENUITEM && id <= CM_LASTINSERTMENUITEM ;
      bool gray = ReadOnly || (!file && (GetMenuState (Root, id, MF_BYCOMMAND) & MF_GRAYED) != 0) ;
      EnableMenuItem (Menu, i, MF_BYPOSITION | (gray ? MF_GRAYED : MF_ENABLED)) ;
    }
  }
}

void SetMenuState (void)
{
  bool        canCut = Editor != NULL && Editor->CanCut () ;

  debug ("SetMenuState\n") ;
  EnableMenuItem (CM_OPENFILE, EditorCount < MAX_EDITORS) ;
  EnableMenuItem (CM_OPENBUILTINFILE, EditorCount < MAX_EDITORS) ;
  EnableMenuItem (CM_UNDO, Editor != NULL && Editor->CanUndo ()) ;
  EnableMenuItem (CM_REDO, Editor != NULL && Editor->CanRedo ()) ;
  EnableMenuItem (CM_CUT, canCut) ;
  EnableMenuItem (CM_COPY, Editor != NULL && Editor->CanCopy ()) ;
  EnableMenuItem (CM_PASTE, Editor != NULL && Editor->CanPaste ()) ;
  EnableMenuItem (CM_NEWFILE, EditorCount < MAX_EDITORS) ;
  EnableMenuItem (CM_OPENFILE, EditorCount < MAX_EDITORS) ;
  EnableMenuItem (CM_CLOSEFILE, Editor != NULL) ;
  EnableMenuItem (CM_CLOSEALLFILES, EditorCount > 0) ;
  EnableMenuItem (CM_CLOSEALLBUTTHIS, EditorCount > 1 && Editor != NULL) ;
  EnableMenuItem (CM_SHIFTLEFT, Editor != NULL && Editor->m_Index > 0) ;
  EnableMenuItem (CM_SHIFTRIGHT, Editor != NULL && Editor->m_Index < EditorCount - 1) ;
  EnableMenuItem (CM_SAVE, Editor != NULL) ;
  EnableMenuItem (CM_SAVEAS, Editor != NULL) ;
  EnableMenuItem (CM_SAVEALL, EditorCount > 0) ;
  EnableMenuItem (CM_PRINT, Editor != NULL) ;
  EnableMenuItem (CM_REPLACE, Editor != NULL) ;
  EnableMenuItem (CM_UNDO, Editor != NULL && Editor->CanUndo ()) ;
  EnableMenuItem (CM_REDO, Editor != NULL && Editor->CanRedo ()) ;
  EnableMenuItem (CM_CUT, canCut) ;
  EnableMenuItem (CM_DELETE, canCut) ;
  EnableMenuItem (CM_COPY, Editor != NULL && Editor->CanCopy ()) ;
  EnableMenuItem (CM_PASTE, Editor != NULL && Editor->CanPaste ()) ;
  MacroUpdateMenu () ;                              // names, greying and "Stop Recording" (macros.cpp)

  EnableMenuItem (CM_SPLITHORIZONTALLY, Editor != NULL && Editor->IsHSplitterEnabled() && Editor->GetHSplitterPos() == 0) ;
  EnableMenuItem (CM_SPLITVERTICALLY, Editor != NULL && Editor->IsVSplitterEnabled() && Editor->GetVSplitterPos() == 0) ;

  EnableMenuItem (CM_INDENTSELECTION, canCut) ;
  EnableMenuItem (CM_INDENTSELECTIONPREVIOUS, canCut) ;
  EnableMenuItem (CM_UNDENTSELECTION, canCut) ;
  EnableMenuItem (CM_UPPERCASESELECTION, canCut) ;
  EnableMenuItem (CM_LOWERCASESELECTION, canCut) ;
  EnableMenuItem (CM_SPACESTOTABS, canCut) ;
  EnableMenuItem (CM_TABSTOSPACES, canCut) ;

  CheckMenuItem (CM_SHOWWHITESPACE, Editor != NULL && Editor->IsWhitespaceDisplayEnabled ()) ;
  CheckMenuItem (CM_UNDOAFTERSAVE, UndoAfterSave) ;
  CheckMenuItem (CM_CREATEBACKUPS, CreateBackups) ;
  CheckMenuItem (CM_MULTILINETABS, GetMultiLineTabs ()) ;
  DisplayUpdateMenu () ;                            // Editor > Display ticks (display.cpp)
  EditCmdUpdateMenu () ;                            // greying of the newer edit commands, their ticks (editcmds.cpp)

  SetMenuItemText (CM_SHOWMESSAGES, MessagePaneVisible ? "Hide Message &Window" : "Show Message &Window") ;
  SetMenuShortcut (CM_SHOWMESSAGES, CM_SHOWMESSAGES) ;

  if (Editor != NULL)
  {
    CheckMenuRadioItem (CM_INDENTSTYLEFIRST + (int) Editor->GetAutoIndent (), CM_INDENTSTYLEFIRST, CM_INDENTSTYLELAST) ;
    CheckMenuRadioItem (CM_SCROLLFIRST + (int) Editor->GetScrollBars (), CM_SCROLLFIRST, CM_SCROLLLAST) ;
  }

  CheckMenuRadioItem (CM_AUTORELOADFIRST + AutoReload, CM_AUTORELOADFIRST, CM_AUTORELOADLAST) ;

  // the commands act on the message pane while it has the focus: their state is the pane's
  if (MessagePaneIsTarget ())
  {
    static const DWORD readOnly [] = { CM_UNDO, CM_REDO, CM_CUT, CM_DELETE, CM_PASTE } ;
    for (size_t i = 0 ; i < sizeof (readOnly) / sizeof (readOnly [0]) ; i++)
      EnableMenuItem (readOnly [i], false) ;
    EnableMenuItem (CM_COPY, MessagePaneHasSelection ()) ;
    EnableMenuItem (CM_SELECTALL, !MessagePaneIsEmpty ()) ;
    EnableMenuItem (CM_FOLDALL, true) ;
    EnableMenuItem (CM_UNFOLDALL, true) ;
  }
  else
    EnableMenuItem (CM_SELECTALL, true) ;

  bool readOnly = Editor != NULL && Editor->IsReadOnly () ;
  UpdateChangingItems (hMainMenu, hMainMenu, readOnly) ;
  UpdateChangingItems (hPopupMenu, hPopupMenu, readOnly) ;
}

void UpdateWindowMenu (void)
{
  int             i;
  char            str[_MAX_PATH];
  const char      *s;
  CStdString      name ;

  for (i = 0; i < MAX_EDITORS + 1; i++)
    DeleteMenu (hWindowMenu, i + CM_FIRSTWINDOW, MF_BYCOMMAND) ;
  for (i = 0; i < MAX_EDITORS + 1; i++)
  {
    if (WindowList[i] == NULL)
      break;
    if ((s = strrchr(WindowList[i], '\\')) == NULL)
      s = WindowList[i];
    else
      s++;
    name = MenuFileName (s) ;
    if (i < 9)
      sprintf(str, "&%d %s", i + 1, (LPCSTR) name);
    else if (i == 9)
      sprintf(str, "1&0 %s", (LPCSTR) name);
    else
      sprintf(str, "%d %s", i + 1, (LPCSTR) name);
    AppendMenu(hWindowMenu, MF_STRING, i + CM_FIRSTWINDOW, str) ;
  }
  DrawMenuBar (hMainWindow) ;
}

//------------------------------------------------------------------------------------------------------------------------

