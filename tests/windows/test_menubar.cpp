//******************************************************************************
///
/// @file tests/windows/test_menubar.cpp
///
/// Tests of the editor's entries in the menu bar (cmedit/menusupport.cpp, macros.cpp): what
/// can be chosen and what is ticked without a file, with one and in the message pane, the
/// keys behind the entries, and the lists of files, tabs and macros.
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

#include "cmedit/cmedit.h"
#include "cmedit/cscintilla.h"
#include "cmedit/cscintilla_res.h"
#include "cmedit/editorinterface.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/keymap.h"
#include "cmedit/menusupport.h"
#include "cmedit/msgpane.h"
#include "cmedit/settings.h"
#include "resource.h"
#include "pvcommands.h"
#include "pvfolder.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "check.h"

// editorinterface.cpp, menusupport.cpp
extern HMENU            hMainMenu ;
extern HWND             hTabWindow ;
extern CCodeMax         *Editor ;
extern CCodeMax         *Editors [] ;
extern int              EditorCount ;
extern const char       *WindowList [] ;
extern char             MessageWinTitle [] ;
extern bool             MessagePaneVisible ;
extern EditConfigStruct EditConfig ;
extern CStdStringList   RecentFiles ;
extern CStdStringList   OlderFiles ;
void MakeRecentMenus (void) ;
void MakeOlderMenus (void) ;
void UpdateWindowMenu (void) ;
HMENU TabClickMenu (int Tab) ;

namespace
{

// The menu bar for the editor. What a test finds is what the editor has set: it begins with an entry gray and with a tick,
// or the other way round.
class Bar
{
public:
  Bar ()
  {
    hMainMenu = povwin::MakeMenuBar () ;
  }

  ~Bar ()
  {
    DestroyMenu (hMainMenu) ;
    hMainMenu = NULL ;
  }

  void Start (bool Enabled)
  {
    for (int id : povwin::CommandsInBar ())
    {
      ::EnableMenuItem (hMainMenu, id, Enabled ? MF_ENABLED : MF_GRAYED) ;
      ::CheckMenuItem (hMainMenu, id, Enabled ? MF_UNCHECKED : MF_CHECKED) ;
    }
  }
} ;

bool Enabled (int Id)
{
  return ((GetMenuState (hMainMenu, Id, MF_BYCOMMAND) & (MF_GRAYED | MF_DISABLED)) == 0) ;
}

bool Ticked (int Id)
{
  return ((GetMenuState (hMainMenu, Id, MF_BYCOMMAND) & MF_CHECKED) != 0) ;
}

// what the menu shows, for an entry of a list too
std::string Text (int Id)
{
  char        str [1024] = "" ;

  GetMenuString (hMainMenu, Id, str, sizeof (str), MF_BYCOMMAND) ;
  return (str) ;
}

// one editor window with its own text, in front, in a container that is never shown
class FileInFront
{
public:
  FileInFront ()
  {
    WNDCLASSEXW wc = {} ;

    wc.cbSize = sizeof (wc) ;
    if (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc) == FALSE)
      Scintilla_RegisterClasses (GetModuleHandleW (NULL)) ;
    Container = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 500, 300, NULL, NULL, GetModuleHandle (NULL), NULL) ;
    Editor = Editors [0] = new CCodeMax (Container) ;
    EditorCount = 1 ;
  }

  ~FileInFront ()
  {
    delete Editor ;
    Editor = Editors [0] = NULL ;
    EditorCount = 0 ;
    DestroyWindow (Container) ;
  }

private:
  HWND        Container ;
} ;

// each of these entries is as said, from whatever it was before
void CheckEntries (const char *When, const std::vector<int>& Ids, bool State)
{
  for (int id : Ids)
  {
    CHECK_CONTEXT ("%s: %s", When, povwin::CommandPath (id).c_str ()) ;
    CHECK_EQ (Enabled (id), State) ;
  }
}

// ---- what the entries need -------------------------------------------------------------------------------------------

const std::vector<int> NeedText =
{
  CM_SAVE, CM_SAVEAS, CM_CLOSECURRENTFILE, CM_PRINT, CM_SELECTALL, CM_SELECTWORD, CM_SELECTLINE, CM_SELECTTOBRACE, CM_SELECTBLOCK,
  CM_LINEDUPLICATE, CM_LINEDELETE, CM_LINEMOVEUP, CM_LINEMOVEDOWN, CM_LINETRANSPOSE, CM_LINEJOIN, CM_LINEBLANKABOVE,
  CM_LINEBLANKBELOW, CM_LINESORTASC, CM_LINESORTDESC, CM_LINEDEDUP, CM_LINEREMOVEBLANK, CM_LINETRIMTRAILING, CM_INDENTSTYLENONE,
  CM_INDENTSTYLELANGUAGE, CM_INDENTSTYLECOPY, CM_SETTABSIZE, CM_FIND, CM_REPLACE, CM_FINDNEXT, CM_FINDPREVIOUS, CM_FINDWORDNEXT,
  CM_FINDWORDPREV, CM_MARKALL, CM_GOTOLINE, CM_MATCHBRACE, CM_TOGGLEBOOKMARK, CM_SHOWMESSAGES, CM_ZOOMIN, CM_ZOOMOUT,
  CM_ZOOMRESET, CM_UNFOLDALL, CM_INSERTDATETIME, CM_RECORDMACRO, CM_SETREPEATCOUNT, CM_UNIXLINEENDS, CM_CONTEXTHELP,
  21001
} ;

const std::vector<int> NeedSelection =
{
  CM_CUT, CM_COPY, CM_DELETE, CM_INDENTSELECTION, CM_UNDENTSELECTION, CM_INDENTSELECTIONPREVIOUS, CM_TABSTOSPACES, CM_SPACESTOTABS,
  CM_UPPERCASESELECTION, CM_LOWERCASESELECTION
} ;

const std::vector<int> NeedBookmarks = { CM_NEXTBOOKMARK, CM_PREVIOUSBOOKMARK, CM_FIRSTBOOKMARK, CM_LASTBOOKMARK, CM_CLEARALLBOOKMARKS } ;

const std::vector<int> NeedFolding = { CM_FOLDALL, CM_TOGGLEFOLD, CM_FOLDLEVEL1, CM_FOLDLEVEL2, CM_FOLDLEVEL3 } ;

// settings, and what brings a file: these never go gray, so the editor leaves them alone, or sets them so
const std::vector<int> NeedNothing =
{
  CM_NEWFILE, CM_OPENFILE, CM_PAGESETUP, CM_WORDWRAP, CM_LINENUMBERS, CM_SHOWWHITESPACE, CM_SHOWLINEENDS, CM_INDENTGUIDES,
  CM_FOLDMARGIN, CM_BLACKONWHITE, CM_WHITEONBLACK, CM_CUSTOMCOLOURS, CM_EDITINSERTMENU, CM_MULTILINETABS
} ;

// a list of its own for the Insert menu, which the folder with the pieces fills in the program
void FillInsertMenu (void)
{
  povwin::SetMenuList (hMainMenu, CM_LISTINSERT, { { "Sphere", 21001, NULL, 0, 0 } }) ;
}

void Set (const char *Text)
{
  Editor->LoadText (Text) ;
}

}

TEST_GROUP (MenuBarWithoutFile)
{
  Bar bar ;

  if (!CHECK (Editor == NULL) || !CHECK_EQ (EditorCount, 0))
    return ;
  FillInsertMenu () ;
  for (bool start : { true, false })
  {
    bar.Start (start) ;
    SetMenuState () ;
    CheckEntries ("no file", NeedText, false) ;
    CheckEntries ("no file", NeedSelection, false) ;
    CheckEntries ("no file", NeedBookmarks, false) ;
    CheckEntries ("no file", NeedFolding, false) ;
    CheckEntries ("no file", { CM_UNDO, CM_REDO, CM_PASTE, CM_SAVEALL, CM_CLOSEALLFILES, CM_OPENFILEUNDERCURSOR, CM_CLEARMARKS, CM_INSERTFILENAME,
                               CM_INSERTFILEPATH, CM_SHIFTLEFT, CM_SHIFTRIGHT, CM_CLOSEALLBUTTHIS, CM_NEXTWINDOW, CM_PREVWINDOW, CM_PLAYLASTMACRO,
                               CM_SHOWFILEINFOLDER, CM_COPYFILEPATH },
                  false) ;
    CheckEntries ("no file", { CM_NEWFILE, CM_OPENFILE }, true) ;
    CHECK_CONTEXT ("no file") ;
    // the pane is all there is, so its entry is ticked and can not be chosen
    CHECK (Ticked (CM_SHOWMESSAGES)) ;
    CHECK (!Ticked (CM_UNIXLINEENDS) && !Ticked (CM_RECORDMACRO)) ;
    CHECK (!Ticked (CM_INDENTSTYLENONE) && !Ticked (CM_INDENTSTYLELANGUAGE) && !Ticked (CM_INDENTSTYLECOPY)) ;
  }
  // the settings can be changed without a file: the editor does not touch these
  bar.Start (true) ;
  SetMenuState () ;
  CheckEntries ("no file", NeedNothing, true) ;
}

TEST_GROUP (MenuBarWithFile)
{
  Bar         bar ;
  FileInFront file ;
  EditConfigStruct config = EditConfig ;
  CodemaxRange range ;

  FillInsertMenu () ;
  for (bool start : { true, false })
  {
    // a text without a name, a selection or a change
    Set ("#include \"colors.inc\"\r\nsphere { 0, 1 }\r\n") ;
    bar.Start (start) ;
    SetMenuState () ;
    CheckEntries ("a text", NeedText, true) ;
    CheckEntries ("a text", NeedSelection, false) ;
    CheckEntries ("a text", NeedBookmarks, false) ;
    CheckEntries ("a text", { CM_SAVEALL, CM_CLOSEALLFILES, CM_NEXTWINDOW, CM_PREVWINDOW }, true) ;
    CheckEntries ("a text", { CM_UNDO, CM_REDO, CM_SHIFTLEFT, CM_SHIFTRIGHT, CM_CLOSEALLBUTTHIS, CM_CLEARMARKS, CM_INSERTFILENAME, CM_INSERTFILEPATH,
                              CM_SHOWFILEINFOLDER, CM_COPYFILEPATH }, false) ;
    CHECK_CONTEXT ("a text") ;
    CHECK (!Ticked (CM_UNIXLINEENDS)) ;
    CHECK_EQ (Ticked (CM_SHOWMESSAGES), MessagePaneVisible) ;
    MessagePaneVisible = !MessagePaneVisible ;
    SetMenuState () ;
    CHECK_EQ (Ticked (CM_SHOWMESSAGES), MessagePaneVisible) ;

    // a name of an include file stands in the caret's line, or not
    Editor->SetCaretPos (1, 3) ;
    SetMenuState () ;
    CHECK (Enabled (CM_OPENFILEUNDERCURSOR)) ;
    Editor->SetCaretPos (2, 3) ;
    SetMenuState () ;
    CHECK (!Enabled (CM_OPENFILEUNDERCURSOR)) ;

    // a selection
    range.Start.Line = range.End.Line = 1 ;
    range.Start.Col = 0 ;
    range.End.Col = 6 ;
    range.ColumnSel = FALSE ;
    Editor->SetSel (&range) ;
    SetMenuState () ;
    CheckEntries ("a selection", NeedText, true) ;
    CheckEntries ("a selection", NeedSelection, true) ;

    // a file that can only be read: what would change it is gray
    Editor->SetReadOnly (true) ;
    SetMenuState () ;
    CheckEntries ("a file to read only", { CM_CUT, CM_DELETE, CM_INDENTSELECTION, CM_UPPERCASESELECTION, CM_LINEDELETE, CM_UNIXLINEENDS }, false) ;
    CheckEntries ("a file to read only", { CM_COPY, CM_FIND, CM_SAVEAS, CM_MARKALL }, true) ;
    Editor->SetReadOnly (false) ;

    // a change, and the change taken back
    Editor->Send (SCI_REPLACESEL, 0, (LPARAM) "torus") ;
    SetMenuState () ;
    CheckEntries ("a change", { CM_UNDO }, true) ;
    CheckEntries ("a change", { CM_REDO }, false) ;
    Editor->Undo () ;
    SetMenuState () ;
    CheckEntries ("a change taken back", { CM_UNDO }, false) ;
    CheckEntries ("a change taken back", { CM_REDO }, true) ;

    // a bookmark
    HandleCommand (CM_TOGGLEBOOKMARK, 0) ;
    SetMenuState () ;
    CheckEntries ("a bookmark", NeedBookmarks, true) ;
    HandleCommand (CM_CLEARALLBOOKMARKS, 0) ;
    SetMenuState () ;
    CheckEntries ("no bookmark", NeedBookmarks, false) ;
  }

  // a text with a name
  strcpy (Editor->m_Tag.LongName, "K:\\none\\scene.pov") ;
  SetMenuState () ;
  CheckEntries ("a text with a name", { CM_INSERTFILENAME, CM_INSERTFILEPATH, CM_SHOWFILEINFOLDER, CM_COPYFILEPATH }, true) ;
  // one that is built into the program has no place on the disk
  strcpy (Editor->m_Tag.LongName, "<builtin>/colors.inc") ;
  SetMenuState () ;
  CheckEntries ("a built-in text", { CM_SHOWFILEINFOLDER, CM_COPYFILEPATH }, false) ;

  // folding needs its margin, but for showing everything again
  EditConfig.Display.FoldMargin = false ;
  Editor->SetDisplay (EditConfig.Display) ;
  SetMenuState () ;
  CheckEntries ("without fold margin", NeedFolding, false) ;
  CheckEntries ("without fold margin", { CM_UNFOLDALL }, true) ;
  CHECK_CONTEXT ("without fold margin") ;
  CHECK (!Ticked (CM_FOLDMARGIN)) ;
  EditConfig.Display.FoldMargin = true ;
  Editor->SetDisplay (EditConfig.Display) ;
  SetMenuState () ;
  CheckEntries ("with fold margin", NeedFolding, true) ;
  CHECK_CONTEXT ("with fold margin") ;
  CHECK (Ticked (CM_FOLDMARGIN)) ;
  EditConfig = config ;
}

namespace
{

HANDLE       Shown ;
std::wstring ShownFile ;

bool ShowIt (const wchar_t *File)
{
  ShownFile = File ;
  SetEvent (Shown) ;
  return (true) ;
}

}

// the command is about the file in front, and does nothing for one without a place on the disk
TEST_GROUP (MenuBarShowsFileInFolder)
{
  FileInFront         file ;
  povwin::FolderShell kept = povwin::TheFolderShell ;

  Shown = CreateEvent (NULL, FALSE, FALSE, NULL) ;
  povwin::TheFolderShell.Select = ShowIt ;
  strcpy (Editor->m_Tag.LongName, "K:\\scenes\\one.pov") ;
  CHECK (HandleCommand (CM_SHOWFILEINFOLDER, 0)) ;
  CHECK_EQ (WaitForSingleObject (Shown, 10000), (DWORD) WAIT_OBJECT_0) ;
  CHECK (ShownFile == L"K:\\scenes\\one.pov") ;
  for (const char *name : { "", "<builtin>/colors.inc" })
  {
    CHECK_CONTEXT ("\"%s\"", name) ;
    strcpy (Editor->m_Tag.LongName, name) ;
    CHECK (HandleCommand (CM_SHOWFILEINFOLDER, 0)) ;
    CHECK_EQ (WaitForSingleObject (Shown, 200), (DWORD) WAIT_TIMEOUT) ;
  }
  povwin::TheFolderShell = kept ;
  CloseHandle (Shown) ;
}

// the entries for this file only: they change nothing for the others, and nothing of the settings
TEST_GROUP (MenuBarThisFileOnly)
{
  Bar              bar ;
  FileInFront      file ;
  EditConfigStruct config = EditConfig ;

  Set ("a\r\nb\r\n") ;
  Editor->SetAutoIndent (EditConfig.AutoIndent = taiPrevLine) ;
  SetMenuState () ;
  CHECK (Ticked (CM_INDENTSTYLECOPY) && !Ticked (CM_INDENTSTYLENONE) && !Ticked (CM_INDENTSTYLELANGUAGE)) ;
  HandleCommand (CM_INDENTSTYLENONE, 0) ;
  SetMenuState () ;
  CHECK (!Ticked (CM_INDENTSTYLECOPY) && Ticked (CM_INDENTSTYLENONE) && !Ticked (CM_INDENTSTYLELANGUAGE)) ;
  CHECK_EQ ((int) Editor->GetAutoIndent (), (int) taiNone) ;
  CHECK_EQ ((int) EditConfig.AutoIndent, (int) taiPrevLine) ;
  // the settings that are read back from the editor in front leave out what is this file's own
  Editor->SetTabSize (EditConfig.TabSize + 3) ;
  Editor->GetConfigFromInstance (&EditConfig) ;
  CHECK_EQ ((int) EditConfig.AutoIndent, (int) taiPrevLine) ;
  CHECK_EQ (EditConfig.TabSize, config.TabSize) ;

  // one entry for the line ends: it goes to the other kind and back
  CHECK (!Ticked (CM_UNIXLINEENDS)) ;
  HandleCommand (CM_UNIXLINEENDS, 0) ;
  SetMenuState () ;
  CHECK (Ticked (CM_UNIXLINEENDS)) ;
  CHECK_EQ ((int) Editor->Send (SCI_GETEOLMODE), SC_EOL_LF) ;
  CHECK_EQ ((int) Editor->Send (SCI_GETLENGTH), 4) ;
  HandleCommand (CM_UNIXLINEENDS, 0) ;
  SetMenuState () ;
  CHECK (!Ticked (CM_UNIXLINEENDS)) ;
  CHECK_EQ ((int) Editor->Send (SCI_GETEOLMODE), SC_EOL_CRLF) ;
  CHECK_EQ ((int) Editor->Send (SCI_GETLENGTH), 6) ;
  // the two commands are still there for a key or a macro, and each does only its own
  HandleCommand (CM_EOLLF, 0) ;
  HandleCommand (CM_EOLLF, 0) ;
  CHECK_EQ ((int) Editor->Send (SCI_GETEOLMODE), SC_EOL_LF) ;
  EditConfig = config ;
}

TEST_GROUP (MenuBarKeys)
{
  Bar          bar ;
  KeyMapVector before = ActiveKeys ;

  KeymapSetDefaultsFor (ksStandard, ActiveKeys) ;
  SetMenuShortcuts () ;
  CHECK_EQ (Text (CM_SAVE), std::string ("&Save\tCtrl+S")) ;
  CHECK_EQ (Text (CM_STARTRENDER), std::string ("&Start Rendering\tF5")) ;
  CHECK_EQ (Text (CM_STOPRENDER), std::string ("S&top Rendering\tShift+F5")) ;
  CHECK_EQ (Text (CM_RENDERPEEK), std::string ("&Picture in Place of the Text\tF9")) ;
  CHECK_EQ (Text (CM_CONTEXTHELP), std::string ("&Help on This Word\tF1")) ;
  CHECK_EQ (Text (CM_PREFERENCES), std::string ("&Preferences ...\tCtrl+Comma")) ;
  CHECK_EQ (Text (CM_HELPPOVWIN), std::string ("&Program Help")) ;
  CHECK_EQ (Text (CM_MENUFILE), std::string ("&File")) ;

  // the macros' keys stand behind their names, which can change
  std::string name = MacroNames [0] ;
  Macro       macro = Macros [0] ;
  Macros [0].assign (1, MacroStep ()) ;
  MacroNames [0] = "Fold & go" ;
  ActiveKeys.push_back ({ HOTKEYF_CONTROL, VK_F12, FindCommandByName ("PlayMacro1") }) ;
  MacroUpdateMenu () ;
  CHECK_EQ (Text (CM_PLAYMACRO1), std::string ("&1 Fold && go\tCtrl+F12")) ;
  MacroNames [0] = name ;
  Macros [0] = macro ;
  ActiveKeys = before ;
}

TEST_GROUP (MenuBarMacros)
{
  Bar         bar ;
  FileInFront file ;
  Macro       first = Macros [0] ;
  Macro       second = Macros [1] ;
  Macro       last = Macros [MACRO_LAST] ;
  MacroStep   step = MacroStep () ;

  step.Kind = msText ;
  step.Text = "x" ;
  Macros [0].assign (1, step) ;
  Macros [1].clear () ;
  Macros [MACRO_LAST].clear () ;
  SetMenuState () ;
  CheckEntries ("one macro", { CM_PLAYMACRO1, CM_RECORDMACRO }, true) ;
  CheckEntries ("one macro", { CM_PLAYMACRO2, CM_PLAYLASTMACRO }, false) ;
  Macros [MACRO_LAST].assign (1, step) ;
  SetMenuState () ;
  CheckEntries ("a recording", { CM_PLAYLASTMACRO }, true) ;

  // while it records nothing is played, and the entry has a tick
  MacroStartRecording (Editor) ;
  SetMenuState () ;
  CHECK (Ticked (CM_RECORDMACRO) && Enabled (CM_RECORDMACRO)) ;
  CheckEntries ("recording", { CM_PLAYMACRO1, CM_PLAYLASTMACRO }, false) ;
  MacroStopRecording (false) ;
  SetMenuState () ;
  CHECK_CONTEXT ("after the recording") ;
  CHECK (!Ticked (CM_RECORDMACRO)) ;
  CHECK (Enabled (CM_PLAYMACRO1)) ;
  Macros [0] = first ;
  Macros [1] = second ;
  Macros [MACRO_LAST] = last ;
}

TEST_GROUP (MenuBarFiles)
{
  Bar bar ;

  if (!CHECK_EQ (RecentFiles.ItemCount (), 0) || !CHECK_EQ (OlderFiles.ItemCount (), 0))
    return ;
  MakeRecentMenus () ;
  MakeOlderMenus () ;
  CHECK_EQ (Text (CM_LISTRECENT), std::string ("(no recent files)")) ;
  CHECK (!Enabled (CM_LISTRECENT)) ;
  CHECK (!Enabled (CM_MENUOLDERFILES)) ;

  // nine of them with a number, the rest in the menu of the older ones
  for (int i = 1 ; i <= 11 ; i++)
    AddToRecent (("K:\\scenes\\a & b " + std::to_string (i) + ".pov,1,1,1,1,1,1").c_str ()) ;
  CHECK_EQ (Text (CM_FIRSTRECENTFILE), std::string ("&1. a && b 11.pov")) ;
  CHECK_EQ (Text (CM_FIRSTRECENTFILE + 8), std::string ("&9. a && b 3.pov")) ;
  CHECK_EQ (Text (CM_FIRSTRECENTFILE + 9), std::string ("")) ;
  CHECK_EQ (Text (CM_FIRSTOLDERFILE), std::string ("a && b 2.pov")) ;
  CHECK_EQ (Text (CM_FIRSTOLDERFILE + 1), std::string ("a && b 1.pov")) ;
  CHECK_EQ (Text (CM_LISTRECENT), std::string ("")) ;
  CHECK (Enabled (CM_MENUOLDERFILES)) ;
  CHECK (Enabled (CM_FIRSTRECENTFILE)) ;
  // they stand in front of Older Files
  HMENU menu = povwin::FindMenu (hMainMenu, CM_MENUFILE) ;
  int   first = 0 ;
  while (first < GetMenuItemCount (menu) && GetMenuItemID (menu, first) != CM_FIRSTRECENTFILE)
    first++ ;
  CHECK (GetSubMenu (menu, first + 9) == povwin::FindMenu (hMainMenu, CM_MENUOLDERFILES)) ;
  RecentFiles.Clear () ;
  OlderFiles.Clear () ;
}

TEST_GROUP (MenuBarTabs)
{
  Bar                      bar ;
  std::vector<std::string> names ;

  UpdateWindowMenu () ;
  CHECK_EQ (Text (CM_LISTTABS), std::string ("(no tabs)")) ;
  for (int i = 0 ; i < 11 ; i++)
    names.push_back ("K:\\scenes\\n" + std::to_string (i + 2) + " & more.pov") ;
  WindowList [0] = MessageWinTitle ;
  for (int i = 0 ; i < 11 ; i++)
    WindowList [i + 1] = names [i].c_str () ;
  UpdateWindowMenu () ;
  CHECK_EQ (Text (CM_FIRSTWINDOW), std::string ("&1 Messages")) ;
  CHECK_EQ (Text (CM_FIRSTWINDOW + 1), std::string ("&2 n2 && more.pov")) ;
  CHECK_EQ (Text (CM_FIRSTWINDOW + 9), std::string ("1&0 n10 && more.pov")) ;
  CHECK_EQ (Text (CM_FIRSTWINDOW + 11), std::string ("12 n12 && more.pov")) ;
  CHECK_EQ (Text (CM_LISTTABS), std::string ("")) ;
  for (int i = 0 ; i < 12 ; i++)
    WindowList [i] = NULL ;
}

// with the keyboard in the message pane, or on its tab, some entries of Edit, Search and View act on it
// The right-click menu of the text: that of the bar at this moment, and what stands at the place that was clicked
TEST_GROUP (ClickMenuOfText)
{
  Bar         bar ;
  FileInFront file ;
  const struct { int Line ; int Col ; const char *Entry ; } places [] =
  {
    { 1, 14, "&Open \"colors.inc\"" },
    { 1, 3, "&Open \"colors.inc\"" },                // anywhere before the name
    { 2, 3, NULL },
    { 3, 5, "Cop&y \"+W320 +H240\" to Command-Line" },
    { 4, 14, "&Open \"a && b.inc\"" },               // an "&" of a name is no letter to choose it by
    { 5, 1, NULL },
    { -1, -1, NULL },                                 // beside the text
  } ;
  int         count = 0 ;                             // the entries of the first one

  FillInsertMenu () ;
  Set ("#include \"colors.inc\"\nsphere { 0, 1 }\n// +W320 +H240\n#include \"a & b.inc\"\n\n") ;
  for (const auto& p : places)
  {
    HMENU menu = Editor->ClickMenu (p.Line, p.Col) ;
    char  str [256] = "" ;

    CHECK_CONTEXT ("line %d, column %d", p.Line, p.Col) ;
    if (!CHECK (menu != NULL))
      continue ;
    CHECK_EQ (GetMenuString (menu, CM_OPENFILEUNDERCURSOR, str, sizeof (str), MF_BYCOMMAND) != 0, p.Entry != NULL) ;
    CHECK_EQ (std::string (str), std::string (p.Entry != NULL ? p.Entry : "")) ;
    if (p.Entry != NULL)
      CHECK_EQ (GetMenuState (menu, CM_OPENFILEUNDERCURSOR, MF_BYCOMMAND), (UINT) MF_ENABLED) ;
    // with and without this entry it is the same menu
    if (count == 0)
      count = GetMenuItemCount (menu) ;
    CHECK_EQ (GetMenuItemCount (menu), count - (p.Entry != NULL ? 0 : 1)) ;
    // its first entry is the menu Insert of the bar, and nothing is selected, so nothing can be cut
    CHECK (GetSubMenu (menu, 0) == povwin::FindMenu (hMainMenu, CM_MENUINSERT)) ;
    CHECK_EQ (GetMenuState (menu, CM_CUT, MF_BYCOMMAND) & MF_GRAYED, (UINT) MF_GRAYED) ;
    CHECK_EQ (GetMenuState (menu, CM_LINEDUPLICATE, MF_BYCOMMAND) & MF_GRAYED, (UINT) 0) ;
    povwin::DestroyClickMenu (menu) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK (IsMenu (povwin::FindMenu (hMainMenu, CM_MENUINSERT)) != FALSE) ;

  // with a selection
  Editor->Send (SCI_SETSEL, 0, 5) ;
  HMENU menu = Editor->ClickMenu (2, 3) ;
  CHECK_EQ (GetMenuState (menu, CM_CUT, MF_BYCOMMAND) & MF_GRAYED, (UINT) 0) ;
  // the letter of the entry that copies a command line is not that of another entry of this menu
  for (int i = 0 ; i < GetMenuItemCount (menu) ; i++)
  {
    char str [256] = "" ;
    GetMenuString (menu, i, str, sizeof (str), MF_BYPOSITION) ;
    CHECK_CONTEXT ("%s", str) ;
    CHECK (strstr (str, "&y") == NULL && strstr (str, "&Y") == NULL) ;
  }
  povwin::DestroyClickMenu (menu) ;
}

// The right-click menu of a tab is about the file of that tab
TEST_GROUP (ClickMenuOfTab)
{
  Bar         bar ;
  FileInFront file ;
  auto        gray = [] (int Tab, int Id)
  {
    HMENU menu = TabClickMenu (Tab) ;
    UINT  state = GetMenuState (menu, Id, MF_BYCOMMAND) ;
    povwin::DestroyClickMenu (menu) ;
    return (state == (UINT) -1 ? -1 : (state & MF_GRAYED) != 0 ? 1 : 0) ;
  } ;

  // a new file, as it was made: no place on the disk, nothing to save, no other tab
  CHECK_EQ (gray (1, CM_SAVE), 1) ;
  CHECK_EQ (gray (1, CM_CLOSEFILE), 0) ;
  CHECK_EQ (gray (1, CM_CLOSEALLBUTTHIS), 1) ;
  CHECK_EQ (gray (1, CM_SHOWFILEINFOLDER), 1) ;
  CHECK_EQ (gray (1, CM_COPYFILEPATH), 1) ;
  CHECK_EQ (gray (1, CM_SHIFTLEFT), 1) ;
  CHECK_EQ (gray (1, CM_SHIFTRIGHT), 1) ;
  Editor->Send (SCI_ADDTEXT, 1, (LPARAM) "x") ;
  CHECK_EQ (gray (1, CM_SAVE), 0) ;

  // one with a name, first and second of two
  strcpy (Editor->m_Tag.LongName, "K:\\scenes\\one.pov") ;
  Editors [1] = Editor ;
  EditorCount = 2 ;
  CHECK_EQ (gray (1, CM_SHOWFILEINFOLDER), 0) ;
  CHECK_EQ (gray (1, CM_COPYFILEPATH), 0) ;
  CHECK_EQ (gray (1, CM_CLOSEALLBUTTHIS), 0) ;
  CHECK_EQ (gray (1, CM_SHIFTLEFT), 1) ;
  CHECK_EQ (gray (1, CM_SHIFTRIGHT), 0) ;
  CHECK_EQ (gray (2, CM_SHIFTLEFT), 0) ;
  CHECK_EQ (gray (2, CM_SHIFTRIGHT), 1) ;

  // one that is built into the program
  strcpy (Editor->m_Tag.LongName, "<builtin>/colors.inc") ;
  CHECK_EQ (gray (1, CM_SHOWFILEINFOLDER), 1) ;
  CHECK_EQ (gray (1, CM_COPYFILEPATH), 1) ;

  // while the question about a file that has changed is open
  CCodeMax::SaveDialogActive = true ;
  CHECK_EQ (gray (1, CM_SAVE), 1) ;
  CHECK_EQ (gray (1, CM_CLOSEFILE), 1) ;
  CHECK_EQ (gray (1, CM_CLOSEALLBUTTHIS), 1) ;
  CCodeMax::SaveDialogActive = false ;
  Editor->m_Tag.LongName [0] = '\0' ;
  Editors [1] = NULL ;
  EditorCount = 1 ;
}

TEST_GROUP (MenuBarInPane)
{
  Bar         bar ;
  WNDCLASSEXW wc = {} ;

  wc.cbSize = sizeof (wc) ;
  if (GetClassInfoExW (GetModuleHandleW (NULL), L"Scintilla", &wc) == FALSE)
    Scintilla_RegisterClasses (GetModuleHandleW (NULL)) ;
  InitCommonControls () ;
  HWND container = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 500, 300, NULL, NULL, GetModuleHandle (NULL), NULL) ;
  HWND tabs = hTabWindow ;
  TCITEM tab = { TCIF_TEXT } ;
  char title [] = "Messages" ;
  hTabWindow = CreateWindowEx (0, WC_TABCONTROL, "", WS_CHILD, 0, 0, 500, 280, container, NULL, GetModuleHandle (NULL), NULL) ;
  tab.pszText = title ;
  TabCtrl_InsertItem (hTabWindow, 0, &tab) ;
  if (CHECK (MessagePaneCreate (container)) && CHECK_EQ (TabCtrl_GetCurSel (hTabWindow), 0))
  {
    const std::vector<int> nothingYet = { CM_SELECTALL, CM_FIND, CM_FINDNEXT, CM_FINDPREVIOUS, CM_FOLDALL, CM_UNFOLDALL } ;
    const std::vector<int> never = { CM_CUT, CM_PASTE, CM_DELETE, CM_UNDO, CM_REDO, CM_REPLACE, CM_GOTOLINE, CM_SELECTWORD, CM_FINDWORDNEXT, CM_CONTEXTHELP } ;

    MessagePaneClear () ;
    SetMenuState () ;
    CheckEntries ("an empty pane", nothingYet, false) ;
    CheckEntries ("an empty pane", never, false) ;
    CheckEntries ("an empty pane", { CM_COPY }, false) ;
    CheckEntries ("an empty pane", { CM_ZOOMIN, CM_ZOOMOUT, CM_ZOOMRESET }, true) ;

    MessagePaneLine line ;
    memset (&line, 0, sizeof (line)) ;
    line.Kind = mpkNormal ;
    MessagePaneAddLine (&line, "a message", 9) ;
    MessagePaneFlush () ;
    SetMenuState () ;
    CheckEntries ("messages", nothingYet, true) ;
    CheckEntries ("messages", never, false) ;
    CheckEntries ("messages", { CM_COPY }, false) ;

    MessagePaneSelectAll () ;
    SetMenuState () ;
    CheckEntries ("messages selected", nothingYet, true) ;
    CheckEntries ("messages selected", never, false) ;
    CheckEntries ("messages selected", { CM_COPY }, true) ;
    MessagePaneClear () ;
    MessagePaneDestroyed () ;
  }
  hTabWindow = tabs ;
  DestroyWindow (container) ;
}
