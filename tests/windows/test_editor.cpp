//******************************************************************************
///
/// @file tests/windows/test_editor.cpp
///
/// Tests of what the editor decides about its files and texts, without a window, in windows/cmedit.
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
#include "cmedit/editcmds.h"
#include "cmedit/editorinterface.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/keymap.h"
#include "cmedit/menusupport.h"
#include "cmedit/settings.h"
#include "pvcommands.h"
#include "pvedit.h"

#include <psapi.h>
#include <winioctl.h>

#include <stdio.h>
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "check.h"

// editorinterface.cpp
extern CCodeMax         *Editor ;                   // the editor in front
extern int              ExpansionAnchorCol ;        // where the keyword expansion stands, -1 none
extern int              ExpansionIndex ;
extern CStdString       ExpansionWord ;
extern int              KeywordCount ;
extern char             *Keywords [] ;
extern HMENU            hMainMenu ;
extern CStdString       InsertPath ;                // the folder that the Insert menu shows
extern CStdStringList   InsertMenuItems ;
extern CCodeMax         *Editors [] ;
extern int              EditorCount ;
extern HWND             hTabWindow ;
extern HWND             hStatusWindow ;
extern WNDPROC          OldTabWndProc ;
extern CStdString       InitialDir ;                // the folder of the file dialogs
extern bool             CreateBackups ;
extern int              AutoReload ;
extern CStdString       POVRayIniPath ;
extern CStdString       DocumentsPath ;
extern CStdStringList   RecentFiles ;
extern CStdStringList   OlderFiles ;
extern EditConfigStruct EditConfig ;
extern HWND             hMainWindow ;
extern bool             MessagePaneVisible ;       // the pane under the text
extern bool             ShowParseMessages ;        // "Show the message pane when a render starts"
void CheckReload (void) ;
void InsertTab (LPCSTR title) ;
void RemoveFromWindowList (LPCSTR FileName) ;
bool KeywordExpansion (CCodeMax *e, bool Reverse, bool OverlayCommand) ;
void BuildInsertMenu (void) ;
DWORD InsertThread (LPDWORD lpdwParam) ;
LRESULT CALLBACK TabWndProc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) ;

namespace
{

// how it is when the program starts: this is read before anything here runs
const int               FirstAnchorCol = ExpansionAnchorCol ;

// one editor window with its own file, in a container that is never shown
class HiddenEditor
{
public:
  HiddenEditor ()
  {
    char        folder [MAX_PATH] ;

    Scintilla_RegisterClasses (GetModuleHandle (NULL)) ;
    Container = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 500, 300, NULL, NULL, GetModuleHandle (NULL), NULL) ;
    Edit = new CCodeMax (Container) ;
    CHECK (GetTempPath (sizeof (folder), folder) != 0 && GetTempFileName (folder, "pov", 0, Edit->m_Tag.LongName) != 0) ;
  }

  ~HiddenEditor ()
  {
    remove (Edit->m_Tag.LongName) ;
    delete Edit ;
    DestroyWindow (Container) ;
  }

  // the file on the disk, as another program would write it
  void Write (const std::string &Text)
  {
    FILE        *f = fopen (Edit->m_Tag.LongName, "wb") ;

    CHECK (f != NULL) ;
    if (f != NULL)
    {
      CHECK_EQ (fwrite (Text.data (), 1, Text.size (), f), Text.size ()) ;
      fclose (f) ;
    }
  }

  // the window goes with the one it is in, as at the end of the program: the editor is not told by its owner
  void WindowGoes (void)
  {
    CHECK (DestroyWindow (Container)) ;
    CHECK (!IsWindow (Edit->m_hWnd)) ;
  }

  // the caret's line and column and the first line shown, all from 1
  std::string Place (void) const
  {
    return (std::to_string (Edit->GetLineNo ()) + "," + std::to_string (Edit->GetColNo ()) + " top " + std::to_string (Edit->GetTopLine ())) ;
  }

  CCodeMax    *Edit ;

private:
  HWND        Container ;
} ;

// the strip of tabs and the status line, in a window that is never shown. The files that are opened there are closed again
class HiddenTabs
{
public:
  HiddenTabs ()
  {
    Config = EditConfig ;
    InitCommonControls () ;
    Scintilla_RegisterClasses (GetModuleHandle (NULL)) ;
    Container = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 500, 300, NULL, NULL, GetModuleHandle (NULL), NULL) ;
    hTabWindow = CreateWindowEx (0, WC_TABCONTROL, "", WS_CHILD, 0, 0, 500, 280, Container, NULL, GetModuleHandle (NULL), NULL) ;
    hStatusWindow = CreateWindowEx (0, STATUSCLASSNAME, "", WS_CHILD, 0, 280, 500, 20, Container, NULL, GetModuleHandle (NULL), NULL) ;
    CHECK (hTabWindow != NULL && hStatusWindow != NULL) ;
    InsertTab ("Messages") ;
  }

  ~HiddenTabs ()
  {
    for (int i = 0 ; i < EditorCount ; i++)
    {
      RemoveFromWindowList (Editors [i]->m_Tag.LongName) ;
      delete Editors [i] ;
    }
    EditorCount = 0 ;
    hTabWindow = hStatusWindow = NULL ;
    DestroyWindow (Container) ;
    EditConfig = Config ;
  }

  // messages to the strip of tabs go through the editor, as in the program
  void Subclass (void)
  {
    OldTabWndProc = (WNDPROC) SetWindowLongPtr (hTabWindow, GWLP_WNDPROC, (LONG_PTR) TabWndProc) ;
  }

  // the windows go, as at the end of the program: nobody tells the editors
  void WindowsGo (void)
  {
    CHECK (DestroyWindow (Container)) ;
  }

  // the names on the tabs
  std::string Names (void) const
  {
    std::string s ;
    char        str [_MAX_PATH] ;
    TCITEM      item ;

    for (int i = 0 ; i < TabCtrl_GetItemCount (hTabWindow) ; i++)
    {
      item.mask = TCIF_TEXT ;
      item.pszText = str ;
      item.cchTextMax = sizeof (str) ;
      CHECK (TabCtrl_GetItem (hTabWindow, i, &item)) ;
      s += (i > 0 ? " | " : "") + std::string (str) ;
    }
    return (s) ;
  }

  // what the status line says
  std::string Status (void) const
  {
    char        str [512] = "" ;

    SendMessage (hStatusWindow, SB_GETTEXT, 0, (LPARAM) str) ;
    return (str) ;
  }

private:
  EditConfigStruct Config ;
  HWND             Container ;
} ;

// Message boxes (and other dialogs) of this thread do not come up; they are counted, and what the program gets is no answer.
class NoBoxes
{
public:
  NoBoxes () : Hook (SetWindowsHookEx (WH_CBT, Refuse, NULL, GetCurrentThreadId ())) { CHECK (Hook != NULL) ; Refused = 0 ; }
  ~NoBoxes () { UnhookWindowsHookEx (Hook) ; }

  // how many there would have been since the last call
  int Count (void) const
  {
    int n = Refused ;
    Refused = 0 ;
    return (n) ;
  }

private:
  static LRESULT CALLBACK Refuse (int Code, WPARAM wParam, LPARAM lParam)
  {
    char        name [16] = "" ;

    if (Code != HCBT_CREATEWND)
      return (CallNextHookEx (NULL, Code, wParam, lParam)) ;
    GetClassName ((HWND) wParam, name, sizeof (name)) ;
    if (strcmp (name, "#32770") != 0)
      return (CallNextHookEx (NULL, Code, wParam, lParam)) ;
    Refused++ ;
    return (1) ;
  }

  HHOOK         Hook ;
  static int    Refused ;
} ;

int NoBoxes::Refused ;

std::string TextOf (CCodeMax *e)
{
  std::string s ((size_t) e->Send (SCI_GETLENGTH), '\0') ;

  for (size_t i = 0 ; i < s.size () ; i++)
    s [i] = (char) e->Send (SCI_GETCHARAT, i) ;
  return (s) ;
}

std::string Lines (const char *Word, int Count)
{
  std::string s ;

  for (int i = 1 ; i <= Count ; i++)
    s += std::string (Word) + " " + std::to_string (i) + "\r\n" ;
  return (s) ;
}

} // namespace

// The program is told to end while a message box is open. The box's own message loop passes that on, the windows go, the box
// with them, and what comes after the box still asks the editor: it answers then as an empty text would.

TEST_GROUP (EditorWithoutItsWindow)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;
  CodemaxRange  range ;

  window.Write (Lines ("line", 20)) ;
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  e->SetCaretPos (12, 3) ;
  e->Send (SCI_REPLACESEL, 0, (sptr_t) "changed") ;
  e->Send (SCI_SETOVERTYPE, 1) ;
  CHECK (e->IsModified () && e->CanUndo () && e->IsOvertypeMode ()) ;
  CHECK_EQ (window.Place (), std::string ("12,10 top 1")) ;

  window.WindowGoes () ;
  CHECK (!e->IsModified ()) ;
  CHECK (!e->CanUndo ()) ;
  CHECK (!e->IsOvertypeMode ()) ;
  CHECK (!e->IsReadOnly ()) ;
  range.End.Line = range.End.Col = 99 ;
  e->GetSel (&range, false) ;                       // (the status line shows it)
  CHECK_EQ (range.End.Line, 0) ;
  CHECK_EQ (range.End.Col, 0) ;
  CHECK_EQ (TextOf (e), std::string ()) ;
  // a loop over all bookmarks, over all places with a word or over the blocks around a line ends
  CHECK_EQ (e->Send (SCI_MARKERNEXT, 0, 1 << 1), -1) ;
  CHECK_EQ (e->Send (SCI_MARKERPREVIOUS, 19, 1 << 1), -1) ;
  CHECK_EQ (e->Send (SCI_SEARCHINTARGET, 4, (sptr_t) "line"), -1) ;
  CHECK_EQ (e->Send (SCI_FINDTEXTFULL, 0, 0), -1) ;
  CHECK_EQ (e->Send (SCI_GETFOLDPARENT, 0), -1) ;
}

// ReloadStep (editorinterface.h) says what is done about a file when the program comes to the front: it compares the time
// the file had when it was read or saved with the one it has on the disk. A time of zero is a file that cannot be opened.

TEST_GROUP (EditorReloadStep)
{
  static const FILETIME none = { 0, 0 } ;
  static const FILETIME earlier = { 0x80000000, 31000000 } ;
  static const FILETIME later = { 0x00000001, 31000001 } ;
  enum { Never, Ask, Always } ;
  static const struct
  {
    const char  *What ;
    FILETIME    Known ;
    FILETIME    OnDisk ;
    bool        Modified ;
    TReloadStep Expected [3] ;                      // for Never, Ask and Always
  } cases [] =
  {
    { "the file is as it was",                                earlier, earlier, false, { rlNothing, rlNothing, rlNothing } },
    { "the file is as it was, the text has changes",          earlier, earlier, true,  { rlNothing, rlNothing, rlNothing } },
    { "another program has written it",                       earlier, later,   false, { rlNothing, rlAsk,     rlReload } },
    { "an older copy was put in its place",                   later,   earlier, false, { rlNothing, rlAsk,     rlReload } },
    { "written by another program, the text has changes",     earlier, later,   true,  { rlNothing, rlAsk,     rlAsk } },
    { "removed, or locked",                                   earlier, none,    false, { rlNothing, rlMissing, rlMissing } },
    { "removed, or locked, the text has changes",             earlier, none,    true,  { rlNothing, rlMissing, rlMissing } },
    { "never on the disk",                                    none,    none,    true,  { rlNothing, rlNothing, rlNothing } },
    { "was never on the disk, another program has made it",   none,    later,   false, { rlNothing, rlAsk,     rlReload } },
    { "the same, and the text has changes",                   none,    later,   true,  { rlNothing, rlAsk,     rlAsk } },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    for (int setting = Never ; setting <= Always ; setting++)
    {
      CHECK_CONTEXT ("%s, setting %d", cases [i].What, setting) ;
      CHECK_EQ ((int) ReloadStep (setting, cases [i].Known, cases [i].OnDisk, cases [i].Modified), (int) cases [i].Expected [setting]) ;
    }
  }
}

// CScintilla::GoToPlace: what was out of sight comes to the middle of the window, with the text around it; for what can be seen already the
// window does not move.

TEST_GROUP (EditorGoToPlace)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;
  std::string   text = Lines ("line", 200) ;

  window.Write (text) ;
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  const int     shown = (int) e->Send (SCI_LINESONSCREEN) ;
  if (!CHECK (shown >= 6 && shown <= 60))
    return ;
  const std::string top = " top " + std::to_string (100 - shown / 2) ;

  e->GoToPlace (100, 3) ;
  CHECK_EQ (window.Place (), "100,3" + top) ;
  e->GoToPlace (102, 1) ;
  CHECK_EQ (window.Place (), "102,1" + top) ;
  e->GoToPlace (98, 1) ;
  CHECK_EQ (window.Place (), "98,1" + top) ;
  e->GoToPlace (40, 1) ;
  CHECK_EQ (window.Place (), "40,1 top " + std::to_string (40 - shown / 2)) ;

  CHECK_CONTEXT ("near the ends of the text there is no middle") ;
  e->GoToPlace (2, 1) ;
  CHECK_EQ (window.Place (), std::string ("2,1 top 1")) ;
  e->GoToPlace (199, 1) ;
  CHECK (e->GetLineNo () == 199 && e->GetTopLine () > 199 - shown && e->GetTopLine () <= 199) ;

  CHECK_CONTEXT ("numbers that no line has: the nearest, as the editor always does it") ;
  e->GoToPlace (0, 0) ;
  CHECK_EQ (window.Place (), std::string ("1,1 top 1")) ;
  e->GoToPlace (5000, 1) ;
  CHECK_EQ (e->GetLineNo (), 201) ;

  CHECK_CONTEXT ("Go to Line") ;
  e->GoToLine (100) ;
  CHECK_EQ (window.Place (), "100,1" + top) ;
}

// CScintilla::SetErrorLine: with a message that reaches beyond the window the bar for scrolling to the side is there at once, so that the line can be
// brought into the room that is left.

TEST_GROUP (EditorErrorLineBar)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;
  EditDisplay   display ;
  auto          bar = [e] { return ((GetWindowLong (e->m_hWnd, GWL_STYLE) & WS_HSCROLL) != 0) ; } ;

  SetDefaultDisplay (&display) ;
  e->SetDisplay (display) ;
  e->SetScrollBars (tssBoth) ;
  ShowWindow (e->m_hWnd, SW_SHOWNA) ;               // (the window that it is in stays hidden, so nothing is seen)
  window.Write (Lines ("line", 200)) ;
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  CHECK (!bar ()) ;
  e->SetErrorLine (100, "No.") ;
  CHECK (!bar ()) ;
  const int     rows = (int) e->Send (SCI_LINESONSCREEN) ;
  e->SetErrorLine (100, std::string (500, 'x').c_str ()) ;
  CHECK (bar ()) ;
  CHECK (e->Send (SCI_GETSCROLLWIDTH) >= e->Send (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) std::string (500, '.').c_str ())) ;
  CHECK (e->Send (SCI_LINESONSCREEN) < rows) ;
}

// CScintilla::ReloadFile: the place in the text stays, as far as the text that was read reaches.

TEST_GROUP (EditorReloadPlace)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;

  window.Write (Lines ("line", 200)) ;
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  CHECK_EQ (window.Place (), std::string ("1,1 top 1")) ;
  e->SetCaretPos (120, 5) ;
  e->SetTopLine (110) ;
  CHECK_EQ (window.Place (), std::string ("120,5 top 110")) ;

  CHECK_CONTEXT ("another text with as many lines") ;
  window.Write (Lines ("other line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (TextOf (e), Lines ("other line", 200)) ;
  CHECK_EQ (window.Place (), std::string ("120,5 top 110")) ;
  CHECK (!e->IsModified () && !e->CanUndo ()) ;

  CHECK_CONTEXT ("the caret is not in the part that is shown") ;
  e->SetTopLine (20) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("120,5 top 20")) ;

  CHECK_CONTEXT ("the line is shorter: its end") ;
  window.Write (Lines ("x", 200)) ;
  e->SetCaretPos (120, 12) ;
  e->SetTopLine (110) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("120,6 top 110")) ;

  CHECK_CONTEXT ("the line is shorter, and the caret may stand beyond its end") ;
  e->Send (SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE) ;
  e->SetCaretPos (120, 12) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("120,12 top 110")) ;
  e->Send (SCI_SETVIRTUALSPACEOPTIONS, SCVS_NONE) ;

  CHECK_CONTEXT ("the text is shorter: its last line") ;
  window.Write (Lines ("line", 3)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("4,1 top 1")) ;

  // the second byte of a character is no place for the caret: what is typed there would break the character
  CHECK_CONTEXT ("a character of two bytes where the caret was") ;
  window.Write ("\xEF\xBB\xBF" "abcd\r\n") ;
  CHECK (e->ReloadFile ()) ;
  e->SetCaretPos (1, 6) ;
  window.Write ("\xEF\xBB\xBF" "a\xC3\xA4" "cd\r\n") ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("1,7 top 1")) ;

  // another program has changed the text around it: the place stays at its text, not at the number of its line
  CHECK_CONTEXT ("new lines in front of it") ;
  window.Write (Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  e->SetCaretPos (120, 5) ;
  e->SetTopLine (110) ;
  window.Write (Lines ("new", 7) + Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("127,5 top 117")) ;

  CHECK_CONTEXT ("new lines between the first line that is shown and the caret: that stays where it is in the window") ;
  {
    std::string text = Lines ("line", 200) ;

    window.Write (text) ;
    CHECK (e->ReloadFile ()) ;
    e->SetCaretPos (120, 5) ;
    e->SetTopLine (110) ;
    text.insert (text.find ("line 115\r\n"), Lines ("new", 40)) ;
    window.Write (text) ;
    CHECK (e->ReloadFile ()) ;
    CHECK_EQ (window.Place (), std::string ("160,5 top 150")) ;
  }

  CHECK_CONTEXT ("the caret is not in the part that is shown: that stays at its text as well") ;
  window.Write (Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  e->SetCaretPos (120, 5) ;
  e->SetTopLine (20) ;
  window.Write (Lines ("new", 7) + Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (window.Place (), std::string ("127,5 top 27")) ;

  CHECK_CONTEXT ("the file is gone: the text and the place stay") ;
  window.Write (Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  e->SetCaretPos (120, 5) ;
  e->SetTopLine (110) ;
  remove (e->m_Tag.LongName) ;
  CHECK (!e->ReloadFile ()) ;
  CHECK_EQ (TextOf (e), Lines ("line", 200)) ;
  CHECK_EQ (window.Place (), std::string ("120,5 top 110")) ;
}

// The bookmarks stay too, at their text; one whose line is gone goes with it.

TEST_GROUP (EditorReloadBookmarks)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;
  // the lines that have a bookmark, from 1
  auto          bookmarks = [e] ()
  {
    std::string s ;

    for (sptr_t line = -1 ; (line = e->Send (SCI_MARKERNEXT, line + 1, 1 << 1)) >= 0 ; )
      s += (s.empty () ? "" : " ") + std::to_string (line + 1) ;
    return (s) ;
  } ;

  window.Write (Lines ("line", 200)) ;
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  for (int line : { 1, 5, 100, 150 })
  {
    e->SetCaretPos (line, 1) ;
    e->ExecuteCommand (CODEMAX_CMD_BOOKMARKTOGGLE, 0) ;
  }
  CHECK_EQ (bookmarks (), std::string ("1 5 100 150")) ;

  CHECK_CONTEXT ("another text with as many lines") ;
  window.Write (Lines ("other line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (bookmarks (), std::string ("1 5 100 150")) ;

  CHECK_CONTEXT ("a shorter text: those behind its end are gone") ;
  window.Write (Lines ("line", 120)) ;
  CHECK (e->ReloadFile ()) ;
  CHECK_EQ (bookmarks (), std::string ("1 5 100")) ;

  CHECK_CONTEXT ("new lines in front of them, and one between them") ;
  {
    std::string text = Lines ("new", 7) + Lines ("line", 120) ;

    text.insert (text.find ("line 50\r\n"), "another\r\n") ;
    window.Write (text) ;
    CHECK (e->ReloadFile ()) ;
    CHECK_EQ (bookmarks (), std::string ("8 12 108")) ;
  }

  CHECK_CONTEXT ("one of their lines is gone, and one has another text") ;
  {
    std::string text = Lines ("line", 120) ;

    text.erase (text.find ("line 5\r\n"), 8) ;
    text.replace (text.find ("line 100\r\n"), 8, "changed") ;
    window.Write (text) ;
    CHECK (e->ReloadFile ()) ;
    CHECK_EQ (bookmarks (), std::string ("1 99")) ;
  }

  CHECK_CONTEXT ("the file is gone: all stay") ;
  remove (e->m_Tag.LongName) ;
  CHECK (!e->ReloadFile ()) ;
  CHECK_EQ (bookmarks (), std::string ("1 99")) ;
}

// KeywordAt (cscintilla.h) is the word that help is asked for: the one at the column or ending just before it, else the
// next one in the line. WordStartBefore is where the word starts that ends at the column, for the expansion of keywords;
// -1 inside a word and where there is none. Columns count from 0. Beyond the end of the line, where the caret can stand
// with "Click Beyond EOL", there is no word.

TEST_GROUP (EditorKeywordAt)
{
  static const struct { const char *Line ; int Col ; const char *Expected ; } cases [] =
  {
    { "sphere { 0, r }",    0,   "sphere" },
    { "sphere { 0, r }",    3,   "sphere" },
    { "sphere { 0, r }",    6,   "sphere" },        // just after it
    { "sphere { 0, r }",    7,   "0" },             // the next one
    { "sphere { 0, r }",    13,  "r" },
    { "sphere { 0, r }",    14,  "" },              // none is left
    { "sphere { 0, r }",    15,  "" },
    { "  #declare Foo_2=3", 0,   "#declare" },
    { "  #declare Foo_2=3", 2,   "#declare" },
    { "  #declare Foo_2=3", 10,  "#declare" },
    { "  #declare Foo_2=3", 15,  "Foo_2" },
    { "sphere",             6,   "sphere" },        // at the end of the line
    { "sphere",             7,   "" },              // beyond it
    { "sphere",             500, "" },
    { "sphere  ",           8,   "" },
    { "\xE4" "bc",          0,   "bc" },            // a character above 127 is no part of a keyword
    { "",                   0,   "" },
    { "",                   3,   "" },
    { "sphere",             -1,  "" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("\"%s\" at %d", cases [i].Line, cases [i].Col) ;
    CHECK_EQ (KeywordAt (cases [i].Line, cases [i].Col), std::string (cases [i].Expected)) ;
  }
}

TEST_GROUP (EditorWordStartBefore)
{
  static const struct { const char *Line ; int Col ; int Expected ; } cases [] =
  {
    { "spher",      5,   0 },
    { "  spher",    7,   2 },
    { "a.b_c2",     6,   2 },
    { "#decl",      5,   1 },                       // the sign is no part of the word
    { "spher {",    5,   0 },
    { "sphere",     3,   -1 },                      // inside the word
    { "sphere",     0,   -1 },                      // at its start
    { "a  b",       2,   -1 },                      // no word ends here
    { "spher",      6,   -1 },                      // beyond the end of the line
    { "spher",      500, -1 },
    { "",           0,   -1 },
    { "",           3,   -1 },
    { "spher",      -1,  -1 },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("\"%s\" at %d", cases [i].Line, cases [i].Col) ;
    CHECK_EQ (WordStartBefore (cases [i].Line, cases [i].Col), cases [i].Expected) ;
  }
}

// the same with a caret: GetCurrentKeyword and the expansion with Tab leave a caret beyond the end of the line alone

TEST_GROUP (EditorCaretBeyondLine)
{
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;

  e->LoadText ("spher\r\nx\r\n") ;
  e->Send (SCI_SETVIRTUALSPACEOPTIONS, SCVS_USERACCESSIBLE) ;
  e->SetCaretPos (1, 6) ;
  CHECK_EQ (std::string (e->GetCurrentKeyword ()), std::string ("spher")) ;
  e->SetCaretPos (1, 300) ;
  CHECK_EQ (window.Place (), std::string ("1,300 top 1")) ;
  CHECK_EQ (std::string (e->GetCurrentKeyword ()), std::string ("")) ;
  ExpansionAnchorCol = -1 ;
  CHECK (!KeywordExpansion (e, false, true)) ;
  CHECK_EQ (ExpansionAnchorCol, -1) ;
  CHECK_EQ (TextOf (e), std::string ("spher\r\nx\r\n")) ;
}

// Tab as the first key of all after the start, in an empty file: there is no word to complete.

TEST_GROUP (EditorFirstTab)
{
  static char   box [] = "box", sphere [] = "sphere" ;
  HiddenEditor  window ;
  const int     count = KeywordCount ;
  char          *words [] = { Keywords [0], Keywords [1] } ;

  KeywordCount = 2 ;
  Keywords [0] = box ;
  Keywords [1] = sphere ;
  window.Edit->LoadText ("") ;
  ExpansionAnchorCol = FirstAnchorCol ;
  ExpansionIndex = 0 ;
  ExpansionWord = "" ;
  CHECK (!KeywordExpansion (window.Edit, false, true)) ;
  CHECK_EQ (TextOf (window.Edit), std::string ("")) ;
  ExpansionAnchorCol = -1 ;
  Keywords [0] = words [0] ;
  Keywords [1] = words [1] ;
  KeywordCount = count ;
}

// The Insert menu shows the files of a folder. The thread that watches the folder may only note that it has changed: the
// menu, and the list of files that its entries stand for, are built again by RefreshInsertMenu, which the program calls on
// its own thread. (The thread has no end of its own: it stops with this program.)

namespace
{

// the entries of a menu but for the last ones, each with its text; a submenu with its entries in brackets
std::string MenuTexts (HMENU Menu, int Last)
{
  std::string s ;
  char        text [100] ;

  for (int i = 0 ; i < GetMenuItemCount (Menu) - Last ; i++)
  {
    GetMenuString (Menu, i, text, sizeof (text), MF_BYPOSITION) ;
    s += (i > 0 ? "," : "") + std::string (text) ;
    if (GetSubMenu (Menu, i) != NULL)
      s += "(" + MenuTexts (GetSubMenu (Menu, i), 0) + ")" ;
  }
  return (s) ;
}

void Touch (const std::string &Name)
{
  FILE        *f = fopen (Name.c_str (), "wb") ;

  if (f != NULL)
    fclose (f) ;
}

} // namespace

TEST_GROUP (EditorInsertMenu)
{
  char        folder [MAX_PATH] ;
  const char  *names [] = { "\\10 - Shapes\\10 - Sphere.txt", "\\20 - Camera.txt", "\\30 - Torus.txt" } ;
  int         waited ;

  hMainMenu = povwin::MakeMenuBar () ;
  HMENU       menu = povwin::FindMenu (hMainMenu, CM_MENUINSERT) ;
  const int   others = GetMenuItemCount (menu) - 1 ;    // the entries below the list, which is one gray line so far
  const std::string last = MenuTexts (menu, 0).substr (MenuTexts (menu, others).size ()) ;

  CHECK (GetTempPath (sizeof (folder), folder) != 0) ;
  sprintf (folder + strlen (folder), "povwintests-insert-%lu", (unsigned long) GetCurrentProcessId ()) ;
  CHECK (CreateDirectory (folder, NULL) && CreateDirectory ((std::string (folder) + "\\10 - Shapes").c_str (), NULL)) ;
  Touch (std::string (folder) + names [0]) ;
  Touch (std::string (folder) + names [1]) ;

  InsertPath = folder ;
  BuildInsertMenu () ;
  CHECK_EQ (MenuTexts (menu, others), std::string ("Shapes(Sphere),Camera")) ;
  CHECK (!RefreshInsertMenu ()) ;

  // the thread needs a moment until it watches the folder: the file is made again until it is noticed
  CloseHandle (CreateThread (NULL, 0, (LPTHREAD_START_ROUTINE) InsertThread, NULL, 0, NULL)) ;
  for (waited = 0 ; InsertMenuStale == 0 && waited < 500 ; waited++)
  {
    remove ((std::string (folder) + names [2]).c_str ()) ;
    Touch (std::string (folder) + names [2]) ;
    Sleep (10) ;
  }
  CHECK (InsertMenuStale != 0) ;
  Sleep (100) ;
  CHECK_CONTEXT ("noticed by the thread, not built again yet") ;
  CHECK_EQ (MenuTexts (menu, others), std::string ("Shapes(Sphere),Camera")) ;
  CHECK_EQ (InsertMenuItems.ItemCount (), 2) ;

  CHECK_CONTEXT ("built again") ;
  CHECK (RefreshInsertMenu ()) ;
  CHECK_EQ (MenuTexts (menu, 0), "Shapes(Sphere),Camera,Torus" + last) ;
  CHECK_EQ (InsertMenuItems.ItemCount (), 3) ;
  // an entry's number is its place in the list, which has the file's name without ".txt"
  CHECK_EQ ((int) GetMenuItemID (menu, 2), CM_FIRSTINSERTMENUITEM + 2) ;
  CHECK_EQ (std::string (InsertMenuItems [2]) + ".txt", std::string (folder) + names [2]) ;
  CHECK (!RefreshInsertMenu ()) ;

  InsertMenuItems.Clear () ;
  DestroyMenu (hMainMenu) ;
  hMainMenu = NULL ;
  for (int i = 0 ; i < 3 ; i++)
    remove ((std::string (folder) + names [i]).c_str ()) ;
  CHECK (RemoveDirectory ((std::string (folder) + "\\10 - Shapes").c_str ()) && RemoveDirectory (folder)) ;
}

// The margins of a printed page are kept in hundredths of a millimeter where Windows measures in metric units, and are
// printed in thousandths of an inch (25.4 mm).

// The font that was chosen for the text can itself be bold or italic, or light: every kind of text is like that then, as the
// Options dialog shows it, and the kinds that are to be bold, italic or underlined are that besides.
TEST_GROUP (EditorChosenFont)
{
  static const struct { int Style ; BYTE CodemaxFontStyles::*Kind ; } kinds [] =
  {
    { SCE_POV_DEFAULT, &CodemaxFontStyles::Text },        { SCE_POV_IDENTIFIER, &CodemaxFontStyles::Text },
    { SCE_POV_COMMENT, &CodemaxFontStyles::Comment },     { SCE_POV_NUMBER, &CodemaxFontStyles::Number },
    { SCE_POV_OPERATOR, &CodemaxFontStyles::Operator },   { SCE_POV_STRING, &CodemaxFontStyles::String },
    { SCE_POV_WORD2, &CodemaxFontStyles::Keyword },
  } ;
  HiddenEditor          h ;
  CodemaxFontStyles     styles ;

  h.Edit->SetLanguage (tlPOVRay) ;
  for (int weight : { FW_LIGHT, FW_NORMAL, FW_SEMIBOLD, FW_BOLD })
  {
    for (int italic = 0 ; italic < 2 ; italic++)
    {
      h.Edit->SetFontSpec ("Courier New", 1000, weight, italic != 0) ;
      for (BYTE style : { CODEMAX_FONT_NORMAL, CODEMAX_FONT_BOLD, CODEMAX_FONT_ITALIC, CODEMAX_FONT_BOLDITALIC, CODEMAX_FONT_UNDERLINE })
      {
        const bool      bold = style == CODEMAX_FONT_BOLD || style == CODEMAX_FONT_BOLDITALIC ;
        const bool      slanted = italic != 0 || style == CODEMAX_FONT_ITALIC || style == CODEMAX_FONT_BOLDITALIC ;
        memset (&styles, style, sizeof (styles)) ;
        h.Edit->SetFontStyles (&styles) ;
        CHECK_EQ ((int) h.Edit->Send (SCI_STYLEGETWEIGHT, STYLE_DEFAULT), weight) ;
        for (const auto &kind : kinds)
        {
          CHECK_CONTEXT ("weight %d, italic %d, style %d, kind %d", weight, italic, style, kind.Style) ;
          CHECK_EQ (styles.*kind.Kind, style) ;
          CHECK_EQ ((int) h.Edit->Send (SCI_STYLEGETWEIGHT, kind.Style), bold ? FW_BOLD : weight) ;
          CHECK_EQ ((int) h.Edit->Send (SCI_STYLEGETITALIC, kind.Style), (int) slanted) ;
          CHECK_EQ ((int) h.Edit->Send (SCI_STYLEGETUNDERLINE, kind.Style), (int) (style == CODEMAX_FONT_UNDERLINE)) ;
        }
      }
    }
  }
  CHECK_CONTEXT ("") ;
}

TEST_GROUP (EditorPrintMargins)
{
  CHECK_EQ (MetricToInchThousandths (0), 0) ;
  CHECK_EQ (MetricToInchThousandths (2540), 1000) ;
  CHECK_EQ (MetricToInchThousandths (1000), 394) ;  // 10 mm are 0.3937 inch
  CHECK_EQ (MetricToInchThousandths (29700), 11693) ;
}

// GetFlags tells the rest of the program about the editor in front. Its text can be written to its file if it has one and
// may be changed.

TEST_GROUP (EditorCanWriteFlag)
{
  HiddenEditor  window ;
  std::string   name = window.Edit->m_Tag.LongName ;

  Editor = window.Edit ;
  CHECK (window.Edit->m_Tag.LongName [0] != '\0' && (GetFlags () & EDIT_CAN_WRITE) != 0) ;
  Editor->SetReadOnly (true) ;
  CHECK_EQ (GetFlags () & EDIT_CAN_WRITE, 0u) ;
  Editor->SetReadOnly (false) ;
  CHECK_CONTEXT ("a text without a name") ;
  window.Edit->m_Tag.LongName [0] = '\0' ;
  CHECK_EQ (GetFlags () & EDIT_CAN_WRITE, 0u) ;
  strcpy (window.Edit->m_Tag.LongName, name.c_str ()) ;
  Editor = NULL ;
}

// The files that are built into the program (builtin.h), here a few that the test gives. Their names are matched in
// any letter case after <builtin>/, and the name comes back as the program writes it.

namespace
{

bool TestBuiltinRead (std::string &Name, std::string &Text)
{
  if (_stricmp (Name.c_str (), "<builtin>/colors.inc") == 0)
  {
    Name = "<builtin>/colors.inc" ;
    Text = "#declare Red = rgb 1;\r\n" ;
    return (true) ;
  }
  if (Name == "<builtin>/ash.map")
  {
    Text = "#declare M_Ash = color_map { [0 rgb 0] [1 rgb 1] }\r\n" ;
    return (true) ;
  }
  if (Name == "<builtin>/changes.txt")
  {
    Text = "changes\r\n" ;
    return (true) ;
  }
  return (false) ;
}

std::vector<std::string> TestBuiltinList (void)
{
  static const char * const names [] = { "ash.map", "colors.inc" } ;
  return (std::vector<std::string> (names, names + 2)) ;
}

const BuiltinFiles TestBuiltin = { TestBuiltinRead, TestBuiltinList } ;

} // namespace

TEST_GROUP (EditorBuiltinNames)
{
  std::string   name ;
  std::string   text ;

  CHECK (IsBuiltinName ("<builtin>/colors.inc")) ;
  CHECK (IsBuiltinName ("<builtin>/no such file")) ;
  CHECK (!IsBuiltinName ("<BUILTIN>/colors.inc")) ;
  CHECK (!IsBuiltinName ("C:\\<builtin>/colors.inc")) ;
  CHECK (!IsBuiltinName ("colors.inc")) ;
  CHECK (!IsBuiltinName ("")) ;
  CHECK_EQ (BuiltinName ("colors.inc"), std::string ("<builtin>/colors.inc")) ;
  // the name is not relative to the current folder
  CHECK_EQ (std::string (GetFullPath ("<builtin>/colors.inc")), std::string ("<builtin>/colors.inc")) ;

  CHECK_CONTEXT ("before the program has said how to read them") ;
  CHECK (!ReadBuiltinFile (name = "<builtin>/colors.inc", text)) ;
  CHECK (!FileExists ("<builtin>/colors.inc")) ;

  CHECK_CONTEXT ("with some files") ;
  SetBuiltinFiles (&TestBuiltin) ;
  CHECK (ReadBuiltinFile (name = "<builtin>/COLORS.INC", text)) ;
  CHECK_EQ (name, std::string ("<builtin>/colors.inc")) ;
  CHECK_EQ (text, std::string ("#declare Red = rgb 1;\r\n")) ;
  CHECK (FileExists ("<builtin>/colors.inc") && FileExists ("<builtin>/Colors.inc") && FileExists ("<builtin>/changes.txt")) ;
  CHECK (!FileExists ("<builtin>/shapes.inc") && !FileExists ("<builtin>/")) ;
  CHECK (!ReadBuiltinFile (name = "colors.inc", text)) ;
  // the list of changes is no include file
  CHECK (IsBuiltinInclude ("<builtin>/colors.inc") && IsBuiltinInclude ("<builtin>/Colors.inc")) ;
  CHECK (!IsBuiltinInclude ("<builtin>/changes.txt") && !IsBuiltinInclude ("<builtin>/shapes.inc") && !IsBuiltinInclude ("colors.inc")) ;

  // a file without a place on the disk has no time there
  FILETIME      time = { 1, 1 } ;
  GetFileTimeFromDisk ("<builtin>/colors.inc", time) ;
  CHECK (time.dwLowDateTime == 0 && time.dwHighDateTime == 0) ;
  SetBuiltinFiles (NULL) ;
}

TEST_GROUP (EditorBuiltinTabs)
{
  HiddenTabs    tabs ;
  CCodeMax      *e ;

  SetBuiltinFiles (&TestBuiltin) ;
  CHECK_CONTEXT ("a scene language file") ;
  e = CreateNewEditor ("<builtin>/Colors.inc", false, false, false) ;
  CHECK (e != NULL) ;
  if (e == NULL)
    return ;
  CHECK_EQ (std::string (e->m_Tag.LongName), std::string ("<builtin>/colors.inc")) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | colors.inc")) ;
  CHECK_EQ (TextOf (e), std::string ("#declare Red = rgb 1;\r\n")) ;
  CHECK (e->IsReadOnly () && !e->IsModified () && !e->CanUndo ()) ;
  CHECK_EQ ((int) e->GetLanguage (), (int) tlPOVRay) ;
  CHECK (e->m_Tag.TimeSaved.dwLowDateTime == 0 && e->m_Tag.TimeSaved.dwHighDateTime == 0) ;
  CHECK (FindEditor ("<builtin>/COLORS.inc") == e) ;

  CHECK_CONTEXT ("a color map, which is in the scene language too") ;
  e = CreateNewEditor ("<builtin>/ash.map", false, false, true) ;
  CHECK (e != NULL && e->IsReadOnly () && e->GetLanguage () == tlPOVRay) ;

  CHECK_CONTEXT ("a plain text") ;
  e = CreateNewEditor ("<builtin>/changes.txt", false, false, false) ;
  CHECK (e != NULL && e->IsReadOnly () && e->GetLanguage () == tlNone) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | colors.inc | ash.map | changes.txt")) ;

  CHECK_CONTEXT ("no such file") ;
  CHECK (CreateNewEditor ("<builtin>/shapes.inc", false, false, false) == NULL) ;
  CHECK_EQ (tabs.Status (), std::string ("")) ;
  EditQuietOpenErrors (true) ;                      // the message goes to the status line then
  CHECK (CreateNewEditor ("<builtin>/shapes.inc", false, false, true) == NULL) ;
  EditQuietOpenErrors (false) ;
  CHECK_EQ (tabs.Status (), std::string ("This version of POV-Ray has no built-in text file 'shapes.inc'.")) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | colors.inc | ash.map | changes.txt")) ;
  EditNoticeKeyPressed () ;
  SetBuiltinFiles (NULL) ;
}

// What is typed into a filter: every word of it must occur, in any order and in any letter case. The Keyboard page of the
// Preferences and the dialog of the built-in files narrow their lists with it.

TEST_GROUP (EditorFilterWords)
{
  static const struct
  {
    const char  *Words ;
    bool        Expected ;                          // for "stones2.inc"
  } cases [] =
  {
    { "",                   true },
    { " ",                  true },
    { "stones2.inc",        true },
    { "ston",               true },
    { "STONE",              true },
    { "ones2",              true },
    { "inc sto",            true },
    { "  2   s ",           true },
    { "stones2.inc.",       false },
    { "stones 3",           false },
    { "stone map",          false },
    { "s o x",              false },
    { "*",                  false },                // no wild cards
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("'%s'", cases [i].Words) ;
    CHECK_EQ (ContainsWords ("stones2.inc", cases [i].Words), cases [i].Expected) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK (ContainsWords ("Stones2.INC", "stones INC") && ContainsWords ("", "") && !ContainsWords ("", "a")) ;

  // the names keep their order
  static const char * const all [] = { "colors.inc", "colors_ral.inc", "stones.inc", "stones1.inc", "teak.map" } ;
  std::vector<std::string> names (all, all + 5) ;
  CHECK (NamesWithWords (names, "") == names) ;
  CHECK (NamesWithWords (names, "INC s1") == std::vector<std::string> (1, "stones1.inc")) ;
  CHECK (NamesWithWords (names, "co") == std::vector<std::string> (all, all + 2)) ;
  CHECK (NamesWithWords (names, "marble").empty ()) ;
  CHECK (NamesWithWords (std::vector<std::string> (), "").empty ()) ;
}

namespace
{

// a folder among the user's temporary files, with the folders and files that a test puts there. All of it is removed again
class TempTree
{
public:
  TempTree ()
  {
    char        base [MAX_PATH] ;

    CHECK (GetTempPath (sizeof (base), base) != 0) ;
    Root = std::string (base) + "povwintests-editor-" + std::to_string (GetCurrentProcessId ()) + "-" + std::to_string (GetTickCount ()) ;
    CHECK (CreateDirectory (Root.c_str (), NULL)) ;
  }

  ~TempTree ()
  {
    for (size_t i = Made.size () ; i-- > 0 ; )
      CHECK (DeleteFile (Made [i].c_str ()) || RemoveDirectory (Made [i].c_str ())) ;
    CHECK (RemoveDirectory (Root.c_str ())) ;
  }

  std::string Name (const std::string &Path) const { return (Root + "\\" + Path) ; }

  // a file that the program has written here
  void Wrote (const std::string &Path)
  {
    if (std::find (Made.begin (), Made.end (), Name (Path)) == Made.end ())
      Made.push_back (Name (Path)) ;
  }

  std::string Read (const std::string &Path) const
  {
    std::ifstream f (Name (Path), std::ios::binary) ;
    return (std::string (std::istreambuf_iterator<char> (f), std::istreambuf_iterator<char> ())) ;
  }

  // a file of so many zeros. it is a sparse one, which takes no room on the disk
  std::string Large (const std::string &Path, long long Size)
  {
    std::string   name = File (Path, "") ;
    HANDLE        h = CreateFile (name.c_str (), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL) ;
    LARGE_INTEGER end ;
    DWORD         n ;

    end.QuadPart = Size ;
    DeviceIoControl (h, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &n, NULL) ;
    CHECK (SetFilePointerEx (h, end, NULL, FILE_BEGIN) && SetEndOfFile (h)) ;
    CloseHandle (h) ;
    return (name) ;
  }

  // a file written by another program, so many seconds from now
  void Theirs (const std::string &Path, const std::string &Text, int Seconds)
  {
    FILETIME    time ;
    HANDLE      h = CreateFile (File (Path, Text).c_str (), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL) ;

    GetSystemTimeAsFileTime (&time) ;
    unsigned long long t = ((unsigned long long) time.dwHighDateTime << 32 | time.dwLowDateTime) + Seconds * 10000000ull ;
    time.dwLowDateTime = (DWORD) t ;
    time.dwHighDateTime = (DWORD) (t >> 32) ;
    CHECK (h != INVALID_HANDLE_VALUE && SetFileTime (h, NULL, NULL, &time)) ;
    CloseHandle (h) ;
  }

  std::string Folder (const std::string &Path)
  {
    CHECK (CreateDirectory (Name (Path).c_str (), NULL)) ;
    Made.push_back (Name (Path)) ;
    return (Name (Path)) ;
  }

  std::string File (const std::string &Path, const std::string &Text = "x\r\n")
  {
    FILE        *f = fopen (Name (Path).c_str (), "wb") ;

    CHECK (f != NULL) ;
    if (f != NULL)
    {
      fwrite (Text.data (), 1, Text.size (), f) ;
      fclose (f) ;
      Wrote (Path) ;
    }
    return (Name (Path)) ;
  }

private:
  std::string              Root ;
  std::vector<std::string> Made ;
} ;

} // namespace

// A question about a file is open, and the user comes back from another program that has changed a file. The question about
// that has to wait: its own end would say that no question is open any more, and the first one would lose its protection.

TEST_GROUP (EditorReloadWaits)
{
  HiddenTabs    tabs ;
  TempTree      tree ;
  CCodeMax      *e = CreateNewEditor (tree.File ("changed.pov", "ours\r\n").c_str (), false, false, false) ;
  const int     reload = AutoReload ;
  DWORD         result ;

  CHECK (e != NULL) ;
  if (e == NULL)
    return ;
  AutoReload = 2 ;                                  // the file is read without a question
  tree.Theirs ("changed.pov", "theirs\r\n", 60) ;
  CCodeMax::SaveDialogActive = true ;
  CheckReload () ;
  PassOnMessage (NULL, WM_TIMER, 0, 0, &result) ;
  CHECK_EQ (TextOf (e), std::string ("ours\r\n")) ;
  CCodeMax::SaveDialogActive = false ;
  PassOnMessage (NULL, WM_TIMER, 0, 0, &result) ;
  CHECK_EQ (TextOf (e), std::string ("theirs\r\n")) ;

  CHECK_CONTEXT ("without a question it is looked at once, and the timer does not look by itself") ;
  tree.Theirs ("changed.pov", "theirs again\r\n", 120) ;
  PassOnMessage (NULL, WM_TIMER, 0, 0, &result) ;
  CHECK_EQ (TextOf (e), std::string ("theirs\r\n")) ;
  CheckReload () ;
  CHECK_EQ (TextOf (e), std::string ("theirs again\r\n")) ;
  AutoReload = reload ;
}

// Files are also saved when nobody asks for it: when another program comes to the front, and by the timer. A file that
// another program has changed since it was read is left alone then: the question about it comes when the editor is in front
// the next time.

TEST_GROUP (EditorSavesUnasked)
{
  HiddenTabs    tabs ;
  TempTree      tree ;
  const std::string text = Lines ("line", 3) ;
  const std::string theirs = Lines ("by another program", 3) ;
  CCodeMax      *plain = CreateNewEditor (tree.File ("plain.pov", text).c_str (), false, false, false) ;
  CCodeMax      *changed = CreateNewEditor (tree.File ("changed.pov", text).c_str (), false, false, false) ;
  CCodeMax      *gone = CreateNewEditor (tree.File ("gone.pov", text).c_str (), false, false, false) ;
  CCodeMax      *same = CreateNewEditor (tree.File ("same.pov", text).c_str (), false, false, false) ;
  const bool    backups = CreateBackups ;

  CHECK (plain != NULL && changed != NULL && gone != NULL && same != NULL) ;
  if (plain == NULL || changed == NULL || gone == NULL || same == NULL)
    return ;
  CreateBackups = false ;
  for (CCodeMax *e : { plain, changed, gone })
    e->Send (SCI_INSERTTEXT, 0, (sptr_t) "mine ") ;
  tree.Theirs ("changed.pov", theirs, 60) ;
  tree.Theirs ("same.pov", theirs, 60) ;            // (nothing was typed in this one)
  CHECK (DeleteFile (tree.Name ("gone.pov").c_str ())) ;

  CHECK_CONTEXT ("when another program comes to the front") ;
  CHECK (SaveAllFiles (false)) ;
  CHECK_EQ (tree.Read ("plain.pov"), "mine " + text) ;
  CHECK (!plain->IsModified ()) ;
  CHECK_EQ (tree.Read ("changed.pov"), theirs) ;
  CHECK (changed->IsModified ()) ;
  CHECK_EQ (TextOf (changed), "mine " + text) ;
  CHECK_EQ (tree.Read ("gone.pov"), "mine " + text) ;       // the text is nowhere else
  CHECK_EQ (tree.Read ("same.pov"), theirs) ;
  CHECK_EQ (tabs.Status (), std::string ("File 'changed.pov' was not saved: another program has changed it. The editor keeps your text.")) ;

  CHECK_CONTEXT ("with nothing else to save: that is said once for each change") ;
  SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK_EQ (tree.Read ("changed.pov"), theirs) ;
  CHECK_EQ (tabs.Status (), std::string ("")) ;
  tree.Theirs ("changed.pov", theirs, 120) ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK (!tabs.Status ().empty ()) ;

  CHECK_CONTEXT ("Save All is asked for, so it saves all") ;
  CHECK (SaveAllFiles (true)) ;
  CHECK_EQ (tree.Read ("changed.pov"), "mine " + text) ;
  CHECK (!changed->IsModified ()) ;
  CreateBackups = backups ;
}

// A file that is open here and was removed (or cannot be read any more): the editor says that it keeps the text. So the text
// counts as one that is not saved: it can be saved, and closing it is asked about, although nothing was typed. It is not
// saved unasked: a file that the user removed does not come back by itself.

TEST_GROUP (EditorFileRemoved)
{
  HiddenTabs    tabs ;
  TempTree      tree ;
  const std::string text = Lines ("line", 3) ;
  CCodeMax      *e = CreateNewEditor (tree.File ("gone.pov", text).c_str (), false, false, false) ;
  const DWORD   unsaved = EDIT_CURRENT_MODIFIED | EDIT_ANY_MODIFIED ;
  const int     reload = AutoReload ;
  const bool    backups = CreateBackups ;

  CHECK (e != NULL) ;
  if (e == NULL)
    return ;
  Editor = e ;
  AutoReload = 1 ;
  CreateBackups = false ;
  CheckReload () ;
  CHECK_EQ (GetFlags () & unsaved, 0u) ;
  CHECK (!e->HasUnsavedText ()) ;

  CHECK_CONTEXT ("removed") ;
  CHECK (DeleteFile (tree.Name ("gone.pov").c_str ())) ;
  CheckReload () ;
  CHECK_EQ (tabs.Status (), std::string ("File 'gone.pov' was removed or cannot be read. The editor keeps its text.")) ;
  CHECK (e->HasUnsavedText () && !e->IsModified ()) ;
  CHECK_EQ (GetFlags () & unsaved, unsaved) ;

  CHECK_CONTEXT ("another program comes to the front") ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK (!FileExists (tree.Name ("gone.pov").c_str ())) ;

  CHECK_CONTEXT ("Save") ;
  CHECK (SaveFile (NULL)) ;
  CHECK_EQ (tree.Read ("gone.pov"), text) ;
  CHECK (!e->HasUnsavedText ()) ;
  CHECK_EQ (GetFlags () & unsaved, 0u) ;

  CHECK_CONTEXT ("removed again, and Save All") ;
  CHECK (DeleteFile (tree.Name ("gone.pov").c_str ())) ;
  CheckReload () ;
  CHECK (e->HasUnsavedText ()) ;
  CHECK (SaveAllFiles (true)) ;
  CHECK_EQ (tree.Read ("gone.pov"), text) ;
  CHECK (!e->HasUnsavedText ()) ;

  CHECK_CONTEXT ("removed once more, and another program writes it") ;
  CHECK (DeleteFile (tree.Name ("gone.pov").c_str ())) ;
  CheckReload () ;
  CHECK (e->HasUnsavedText ()) ;
  tree.Theirs ("gone.pov", "theirs\r\n", 60) ;
  AutoReload = 2 ;
  CheckReload () ;                                  // without a question: nothing was typed here
  CHECK_EQ (TextOf (e), std::string ("theirs\r\n")) ;
  CHECK (!e->HasUnsavedText ()) ;

  EditNoticeKeyPressed () ;
  Editor = NULL ;
  AutoReload = reload ;
  CreateBackups = backups ;
}

// Another program is just writing a file that is open here, so it cannot be read. It has not been removed for that: it is looked at again until it can be
// read. And Save All does not write a text without changes over a file that is there.

TEST_GROUP (EditorFileBeingWritten)
{
  const std::string text = Lines ("line", 3) ;
  const int     reload = AutoReload ;
  const bool    backups = CreateBackups ;

  for (DWORD share : { (DWORD) (FILE_SHARE_READ | FILE_SHARE_WRITE), (DWORD) 0 })
  {
    HiddenTabs  tabs ;
    TempTree    tree ;
    DWORD       wrote ;
    DWORD       answer ;
    CHECK_CONTEXT ("share mode %lu", (unsigned long) share) ;
    tree.Theirs ("mesh.inc", text, -100) ;
    CCodeMax *e = CreateNewEditor (tree.Name ("mesh.inc").c_str (), false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    Editor = e ;
    AutoReload = 2 ;
    CreateBackups = false ;

    HANDLE h = CreateFile (tree.Name ("mesh.inc").c_str (), GENERIC_WRITE, share, NULL, CREATE_ALWAYS, 0, NULL) ;
    CHECK (h != INVALID_HANDLE_VALUE && WriteFile (h, "first\r\n", 7, &wrote, NULL)) ;
    CheckReload () ;
    CHECK_EQ (tabs.Status (), std::string ("")) ;
    CHECK (!e->HasUnsavedText ()) ;
    CHECK_EQ (TextOf (e), text) ;
    CHECK (WriteFile (h, "last\r\n", 6, &wrote, NULL)) ;
    for (int tick = 0 ; tick < 4 ; tick++)          // (a second)
      PassOnMessage (NULL, WM_TIMER, 0, 0, &answer) ;
    CHECK_EQ (TextOf (e), text) ;
    CloseHandle (h) ;
    for (int tick = 0 ; tick < 4 ; tick++)
      PassOnMessage (NULL, WM_TIMER, 0, 0, &answer) ;
    CHECK_EQ (TextOf (e), std::string ("first\r\nlast\r\n")) ;
    CHECK (!e->HasUnsavedText ()) ;

    CHECK_CONTEXT ("removed, and another program has written it again: Save All does not write over it") ;
    CHECK (DeleteFile (tree.Name ("mesh.inc").c_str ())) ;
    CheckReload () ;
    CHECK (e->HasUnsavedText ()) ;
    tree.Theirs ("mesh.inc", "theirs\r\n", 60) ;
    SaveAllFiles (true) ;
    CHECK_EQ (tree.Read ("mesh.inc"), std::string ("theirs\r\n")) ;

    EditNoticeKeyPressed () ;
    Editor = NULL ;
    RecentFiles.Clear () ;
  }
  AutoReload = reload ;
  CreateBackups = backups ;
}

// The file that a name in an #include leads to, as a render finds it: beside the file it is in, then in the folders that the
// settings folder's povray.ini names and in those of a povray.ini beside the file, then in the documents' include folder, and
// last among the built-in files. What the two files name is said by a function of the program (windows/pvlibfolders.cpp, which
// has tests of its own).

namespace
{

std::map<std::string, std::vector<std::string> > TestFolders ;      // of an INI file

std::vector<std::string> TestLibraryFolders (const std::string &IniFile)
{
  const std::map<std::string, std::vector<std::string> >::const_iterator i = TestFolders.find (IniFile) ;
  return (i == TestFolders.end () ? std::vector<std::string> () : i->second) ;
}

} // namespace

TEST_GROUP (EditorIncludeFile)
{
  TempTree      tree ;
  CStdString    savedIni = POVRayIniPath ;
  CStdString    savedDocuments = DocumentsPath ;

  tree.Folder ("scene") ;
  tree.Folder ("scene\\parts") ;
  tree.Folder ("library") ;
  tree.Folder ("a library") ;
  tree.Folder ("documents") ;
  tree.Folder ("documents\\include") ;
  std::string scene = tree.File ("scene\\scene.pov") ;
  tree.File ("scene\\local.inc") ;
  tree.File ("scene\\everywhere.inc") ;
  tree.File ("scene\\parts\\wheel.inc") ;
  tree.File ("scene\\parts\\bolt.inc") ;
  tree.File ("library\\everywhere.inc") ;
  tree.File ("library\\twice.inc") ;
  tree.File ("library\\ash.map") ;
  tree.File ("a library\\twice.inc") ;
  tree.File ("a library\\quoted.inc") ;
  tree.File ("documents\\include\\everywhere.inc") ;
  tree.File ("documents\\include\\own.inc") ;
  tree.Folder ("$HOME %TEMP%") ;
  tree.File ("$HOME %TEMP%\\signs.inc") ;
  tree.Folder ("beside") ;
  tree.File ("beside\\beside.inc") ;
  tree.File ("beside\\twice.inc") ;
  tree.File ("beside\\own.inc") ;
  tree.File ("scene\\parts\\nut.inc") ;
  tree.Folder ("scene\\more") ;
  tree.File ("scene\\more\\nail.inc") ;
  POVRayIniPath = tree.Name ("povray.ini").c_str () ;
  TestFolders [tree.Name ("povray.ini")] = { tree.Name ("library"), tree.Name ("a library"), "parts", tree.Name ("$HOME %TEMP%") } ;
  TestFolders [tree.Name ("scene\\povray.ini")] = { tree.Name ("beside"), "more" } ;
  TestFolders [""] = { tree.Name ("documents\\include") } ;                          // the program's own, asked for without a file
  SetLibraryFolders (&TestLibraryFolders) ;
  DocumentsPath = (tree.Name ("documents") + "\\").c_str () ;
  SetBuiltinFiles (&TestBuiltin) ;

  const struct
  {
    std::string Name ;
    std::string Current ;                           // the file in front
    std::string Expected ;
  } cases [] =
  {
    { "local.inc",               scene, tree.Name ("scene\\local.inc") },
    { "everywhere.inc",          scene, tree.Name ("scene\\everywhere.inc") },
    { "parts\\wheel.inc",        scene, tree.Name ("scene\\parts\\wheel.inc") },
    { "twice.inc",               scene, tree.Name ("library\\twice.inc") },
    { "quoted.inc",              scene, tree.Name ("a library\\quoted.inc") },
    { "bolt.inc",                scene, tree.Name ("scene\\parts\\bolt.inc") },    // a relative library path
    { "signs.inc",               scene, tree.Name ("$HOME %TEMP%\\signs.inc") },   // a folder is taken as it is given
    { "beside.inc",              scene, tree.Name ("beside\\beside.inc") },
    { "nail.inc",                scene, tree.Name ("scene\\more\\nail.inc") },
    { "own.inc",                 scene, tree.Name ("beside\\own.inc") },          // before the program's own include folder
    { "own.inc",                 tree.Name ("library\\twice.inc"), tree.Name ("documents\\include\\own.inc") },
    { "beside.inc",              tree.Name ("library\\twice.inc"), "" },
    { "ash.map",                 scene, tree.Name ("library\\ash.map") },          // a copy on the disk comes first
    { "colors.inc",              scene, "<builtin>/colors.inc" },
    { "Colors.INC",              scene, "<builtin>/Colors.INC" },
    { "parts/colors.inc",        scene, "" },
    { "gone.inc",                scene, "" },
    { "changes.txt",             scene, "" },                                      // built in, but no include file
    { "<builtin>/ash.map",       scene, "<builtin>/ash.map" },
    { "<builtin>/gone.inc",      scene, "" },
    { tree.Name ("library\\everywhere.inc"), scene, tree.Name ("library\\everywhere.inc") },
    { tree.Name ("library\\gone.inc"),       scene, "" },
    { tree.Name ("library\\colors.inc"),     scene, "" },
    // a built-in file goes with the other built-in ones, and has no folder of its own
    { "ash.map",                 "<builtin>/colors.inc", "<builtin>/ash.map" },
    { "twice.inc",               "<builtin>/colors.inc", tree.Name ("library\\twice.inc") },
    { "bolt.inc",                "<builtin>/colors.inc", "" },
    // a new file has no folder either
    { "local.inc",               "", "" },
    { "colors.inc",              "", "<builtin>/colors.inc" },
    { "own.inc",                 "", tree.Name ("documents\\include\\own.inc") },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("'%s' in '%s'", cases [i].Name.c_str (), cases [i].Current.c_str ()) ;
    CHECK_EQ (std::string (FindIncludeFile (cases [i].Name.c_str (), cases [i].Current.c_str ())), cases [i].Expected) ;
  }

  CHECK_CONTEXT ("a copy of a standard file beside the scene") ;
  tree.File ("scene\\colors.inc") ;
  CHECK_EQ (std::string (FindIncludeFile ("colors.inc", scene.c_str ())), tree.Name ("scene\\colors.inc")) ;
  CHECK_EQ (std::string (FindIncludeFile ("<builtin>/colors.inc", scene.c_str ())), std::string ("<builtin>/colors.inc")) ;

  CHECK_CONTEXT ("the program's own include folder is not searched ([General] AutoAppendPaths)") ;
  tree.File ("documents\\include\\ash.map") ;
  CHECK_EQ (std::string (FindIncludeFile ("ash.map", "")), tree.Name ("library\\ash.map")) ;
  TestFolders [tree.Name ("povray.ini")].clear () ;
  CHECK_EQ (std::string (FindIncludeFile ("ash.map", "")), tree.Name ("documents\\include\\ash.map")) ;
  TestFolders.erase ("") ;
  CHECK_EQ (std::string (FindIncludeFile ("ash.map", "")), std::string ("<builtin>/ash.map")) ;
  CHECK_EQ (std::string (FindIncludeFile ("own.inc", "")), std::string ("")) ;

  CHECK_CONTEXT ("without the program's function: the built-in files") ;
  SetLibraryFolders (NULL) ;
  CHECK_EQ (std::string (FindIncludeFile ("twice.inc", scene.c_str ())), std::string ("")) ;
  CHECK_EQ (std::string (FindIncludeFile ("own.inc", scene.c_str ())), std::string ("")) ;
  CHECK_EQ (std::string (FindIncludeFile ("ash.map", scene.c_str ())), std::string ("<builtin>/ash.map")) ;
  TestFolders.clear () ;

  POVRayIniPath = savedIni ;
  DocumentsPath = savedDocuments ;
  SetBuiltinFiles (NULL) ;
}

// The Insert menu: a file named "-" is a line between two others. None stands at the beginning or at the end of a menu, and no two in a row.

TEST_GROUP (EditorInsertSeparators)
{
  TempTree    tree ;

  hMainMenu = povwin::MakeMenuBar () ;
  HMENU       menu = povwin::FindMenu (hMainMenu, CM_MENUINSERT) ;
  const int   others = GetMenuItemCount (menu) - 1 ;    // the entries below the list, which is one gray line so far

  tree.Folder ("10 - First") ;
  for (const char *name : { "05 - -", "10 - A", "15 - -", "16 - ----------", "20 - B", "95 - -" })
    tree.File (std::string ("10 - First\\") + name + ".txt") ;
  tree.Folder ("20 - Lines") ;
  tree.File ("20 - Lines\\10 - -.txt") ;
  for (const char *name : { "05 - -.txt", "10 - One.txt", "95 - -.txt" })
    tree.File (name) ;
  InsertPath = tree.Name ("").substr (0, tree.Name ("").size () - 1).c_str () ;
  BuildInsertMenu () ;
  CHECK_EQ (MenuTexts (menu, others), std::string ("First(A,,B),Lines(),,One")) ;
  CHECK_EQ (InsertMenuItems.ItemCount (), 3) ;
  CHECK_EQ ((int) GetMenuItemID (menu, 3), CM_FIRSTINSERTMENUITEM + 2) ;
  CHECK ((GetMenuState (menu, 0, MF_BYPOSITION) & MF_GRAYED) == 0) ;
  CHECK ((GetMenuState (menu, 1, MF_BYPOSITION) & MF_GRAYED) != 0) ;     // nothing is in it

  InsertMenuItems.Clear () ;
  DestroyMenu (hMainMenu) ;
  hMainMenu = NULL ;
}

// The files that are open at the end, and what the next start makes of the list.

TEST_GROUP (EditorOpenFilesList)
{
  TempTree      tree ;
  std::string   first = tree.File ("first.pov", Lines ("first", 100)) ;
  std::string   second = tree.File ("second.pov", Lines ("second", 100)) ;
  std::string   ini ;

  SetBuiltinFiles (&TestBuiltin) ;
  std::vector<std::string> lines ;
  {
    HiddenTabs  tabs ;
    CHECK_CONTEXT ("written") ;
    CHECK (CreateNewEditor (first.c_str (), false, false, false) != NULL) ;
    CHECK (CreateNewEditor ("<builtin>/changes.txt", false, false, false) != NULL) ;
    CHECK (CreateNewEditor (NULL, false, false, false) != NULL) ;
    CCodeMax *colors = CreateNewEditor ("<builtin>/colors.inc", false, false, false) ;
    CHECK (colors != NULL) ;
    CHECK (CreateNewEditor (second.c_str (), false, false, false) != NULL) ;
    CHECK_EQ (tabs.Names (), std::string ("Messages | first.pov | changes.txt | Untitled | colors.inc | second.pov")) ;
    Editors [0]->SetCaretPos (70, 3) ;
    Editors [0]->SetTopLine (65) ;
    if (colors != NULL)
      colors->SetCaretPos (1, 10) ;

    // a file that will not be there again counts for nothing: the list of changes, a new file
    static const int current [] = { 1, 1, 1, 2, 3 } ;
    for (int i = 0 ; i < 5 ; i++)
    {
      Editor = Editors [i] ;
      lines = OpenFileLines () ;
      CHECK_EQ (lines [0], "CurrentTab=" + std::to_string (current [i])) ;
    }
    Editor = NULL ;
    lines = OpenFileLines () ;
    CHECK_EQ (lines.size (), (size_t) 4) ;
    CHECK_EQ (lines [0], std::string ("CurrentTab=0")) ;
    CHECK_EQ (lines [1].substr (0, first.size () + 15), "File0=" + first + ",70,3,65,") ;
    CHECK_EQ (lines [2].substr (0, 35), std::string ("File1=<builtin>/colors.inc,1,10,1,6")) ;
    CHECK_EQ (lines [3].substr (0, second.size () + 13), "File2=" + second + ",1,1,1,") ;
  }

  // The entries of the list, with the tab that was in front, and what is there at the next start. Files that are gone are
  // passed over; if one of them was in front, the tab before it is
  static const struct
  {
    const char  *Entries ;                          // f, s: the two files; b: a built-in one; -: gone; n: no longer built in
    int         Current ;
    const char  *Names ;
    int         Front ;
  } cases [] =
  {
    { "fbs",    0, "Messages | first.pov | colors.inc | second.pov", 0 },
    { "fbs",    2, "Messages | first.pov | colors.inc | second.pov", 2 },
    { "fbs",    3, "Messages | first.pov | colors.inc | second.pov", 3 },
    { "f-bns",  3, "Messages | first.pov | colors.inc | second.pov", 2 },
    { "f-bns",  5, "Messages | first.pov | colors.inc | second.pov", 3 },
    { "f-bns",  4, "Messages | first.pov | colors.inc | second.pov", 2 },
    { "f-bns",  2, "Messages | first.pov | colors.inc | second.pov", 1 },
    { "n-",     1, "Messages",                                       0 },
    { "",       1, "Messages",                                       0 },
  } ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    HiddenTabs  tabs ;
    CHECK_CONTEXT ("%s, %d in front", cases [i].Entries, cases [i].Current) ;
    ini = "[Open Files]\r\nCurrentTab=" + std::to_string (cases [i].Current) + "\r\n" ;
    for (const char *c = cases [i].Entries ; *c != '\0' ; c++)
      ini += "File" + std::to_string (c - cases [i].Entries) + "=" +
             (*c == 'f' ? first + ",70,3,65,6,4,2" : *c == 's' ? second + ",1,1,1,6,4,2" : *c == 'b' ? "<builtin>/colors.inc,1,10,1,6,4,2" :
              *c == 'n' ? "<builtin>/gone.inc,1,1,1,6,4,2" : tree.Name ("gone.pov") + ",1,1,1,6,4,2") + "\r\n" ;
    CEditIni    t (tree.File ("pvedit.ini", ini).c_str (), "Editor") ;
    RestoreOpenFiles (&t) ;
    CHECK_EQ (tabs.Names (), std::string (cases [i].Names)) ;
    CHECK_EQ ((int) TabCtrl_GetCurSel (hTabWindow), cases [i].Front) ;
    CHECK_EQ (tabs.Status (), std::string ("")) ;     // nothing is said about them
    CCodeMax *e = FindEditor ("<builtin>/colors.inc") ;
    if (e != NULL)
      CHECK (e->IsReadOnly () && e->GetLineNo () == 1 && e->GetColNo () == 10 && e->GetLanguage () == tlPOVRay) ;
    if ((e = FindEditor (first.c_str ())) != NULL)
      CHECK (!e->IsReadOnly () && e->GetLineNo () == 70 && e->GetColNo () == 3 && e->GetTopLine () == 65) ;
  }
  SetBuiltinFiles (NULL) ;
}

// The bookmarks are kept with a file's place, as the numbers of their lines.

TEST_GROUP (EditorBookmarksText)
{
  static const struct
  {
    const char  *Given ;
    const char  *Set ;
  } cases [] =
  {
    { "",                         "" },
    { "1",                        "1" },
    { "3:50:100",                 "3:50:100" },
    { "100:3:50:3",               "3:50:100" },
    { "3:101:50:99999999999999",  "3:50" },         // the text has become shorter
    { "0:-4:a::7:8x",             "7:8" },          // somebody has changed the file by hand
    { "2",                        "2" },            // those of before are gone
  } ;
  HiddenEditor  window ;
  CCodeMax      *e = window.Edit ;

  window.Write (Lines ("line", 99)) ;               // and the empty line at the end
  CHECK_EQ (e->OpenFile (e->m_Tag.LongName), CODEMAX_SUCCESS) ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("\"%s\"", cases [i].Given) ;
    e->SetBookmarks (cases [i].Given) ;
    CHECK_EQ (e->Bookmarks (), std::string (cases [i].Set)) ;
  }
  CHECK (!e->IsModified ()) ;
  e->SetCaretPos (60, 1) ;
  e->ExecuteCommand (CODEMAX_CMD_BOOKMARKTOGGLE, 0) ;
  CHECK_EQ (e->Bookmarks (), std::string ("2:60")) ;
}

// Limits the memory that this process can have.
class MemoryLimit
{
public:
  MemoryLimit () : Job (CreateJobObject (NULL, NULL))
  {
    CHECK (Job != NULL && AssignProcessToJobObject (Job, GetCurrentProcess ())) ;
  }

  ~MemoryLimit ()
  {
    Set (0) ;
    CloseHandle (Job) ;
  }

  // so many bytes more than it has now
  void More (size_t Bytes)
  {
    PROCESS_MEMORY_COUNTERS_EX counters ;

    CHECK (GetProcessMemoryInfo (GetCurrentProcess (), (PROCESS_MEMORY_COUNTERS *) &counters, sizeof (counters))) ;
    Set (counters.PrivateUsage + Bytes) ;
  }

  void None (void) { Set (0) ; }

private:
  void Set (size_t Bytes)
  {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info ;

    memset (&info, 0, sizeof (info)) ;
    if (Bytes != 0)
    {
      info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY ;
      info.ProcessMemoryLimit = Bytes ;
    }
    CHECK (SetInformationJobObject (Job, JobObjectExtendedLimitInformation, &info, sizeof (info))) ;
  }

  HANDLE      Job ;
} ;

TEST_GROUP (EditorFileTooLarge)
{
  TempTree    tree ;
  HiddenTabs  tabs ;
  NoBoxes     boxes ;

  CHECK (CreateNewEditor (tree.File ("small.pov").c_str (), false, true, true) != NULL) ;
  EditQuietOpenErrors (true) ;                      // the message goes to the status line then
  for (long long size : { 0x7fffffffLL, 0x80000000LL, 5000000000LL })
  {
    CHECK_CONTEXT ("%.0f bytes", (double) size) ;
    EditNoticeKeyPressed () ;
    SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
    CHECK (CreateNewEditor (tree.Large ("large.pov", size).c_str (), false, true, true) == NULL) ;
    CHECK (FileExists (tree.Name ("large.pov").c_str ())) ;
    CHECK (GetFileLength (tree.Name ("large.pov").c_str ()) == size) ;
    CHECK_EQ (tabs.Status (), std::string ("File 'large.pov' is too large for the editor, which opens files of up to 2 GB. To render it without opening it use Render > Render Another File.")) ;
    CHECK_EQ (tabs.Names (), std::string ("Messages | small.pov")) ;
    CHECK_EQ (EditorCount, 1) ;
  }
  EditQuietOpenErrors (false) ;
  EditNoticeKeyPressed () ;
  CHECK_EQ (boxes.Count (), 0) ;
}

// Where there is not enough memory for a file, it is not opened, and the text that is in the window stays: an empty one would
// look like the text of the file, and would be saved over it.

TEST_GROUP (EditorNotEnoughMemory)
{
  TempTree      tree ;
  HiddenEditor  window ;
  MemoryLimit   limit ;
  std::string   name = tree.Large ("large.pov", 90000000) ;

  window.Edit->LoadText ("the text of before") ;
  for (int more : { 200, 120, 30 })                 // too little for the styles of its text, for the text in the window, for reading it
  {
    CHECK_CONTEXT ("%d MB more than now", more) ;
    limit.More ((size_t) more * 1000000) ;
    SetLastError (0) ;
    LRESULT     done = window.Edit->OpenFile (name.c_str ()) ;
    DWORD       error = GetLastError () ;
    limit.None () ;
    CHECK (done != CODEMAX_SUCCESS) ;
    CHECK_EQ (error, (DWORD) ERROR_NOT_ENOUGH_MEMORY) ;
    CHECK_EQ (TextOf (window.Edit), std::string ("the text of before")) ;
  }

  CHECK_CONTEXT ("enough") ;
  CHECK (window.Edit->OpenFile (name.c_str ()) == CODEMAX_SUCCESS) ;
  CHECK_EQ (window.Edit->Send (SCI_GETLENGTH), (LRESULT) 90000000) ;
}

TEST_GROUP (EditorBookmarksKept)
{
  TempTree      tree ;
  std::string   first = tree.File ("first.pov", Lines ("first", 100)) ;
  std::string   second = tree.File ("second, with a comma.pov", Lines ("second", 100)) ;
  std::string   end (1, '\0') ;
  std::string   chosen = second + end + end ;         // as the "Open" dialog returns it
  const int     root = (int) tree.Name ("").size () ;
  std::vector<std::string> lines ;

  RecentFiles.Clear () ;
  OlderFiles.Clear () ;
  {
    HiddenTabs  tabs ;
    CHECK_CONTEXT ("the list of the open files") ;
    CHECK (CreateNewEditor (first.c_str (), false, false, false) != NULL && CreateNewEditor (second.c_str (), false, false, false) != NULL) ;
    Editors [1]->SetBookmarks ("10:20") ;
    Editors [1]->SetCaretPos (70, 3) ;
    lines = OpenFileLines () ;
    CHECK_EQ (lines.size (), (size_t) 3) ;
    CHECK_EQ ((int) std::count (lines [1].begin (), lines [1].end (), ','), 6) ;       // without bookmarks it is as it always was
    CHECK_EQ (lines [2].substr (lines [2].rfind (',')), std::string (",10:20")) ;
  }
  {
    HiddenTabs  tabs ;
    CHECK_CONTEXT ("the next start") ;
    std::string ini = "[Open Files]\r\n" ;
    for (const std::string &line : lines)
      ini += line + "\r\n" ;
    CEditIni    t (tree.File ("pvedit.ini", ini).c_str (), "Editor") ;
    RestoreOpenFiles (&t) ;
    CHECK_EQ (EditorCount, 2) ;
    CHECK_EQ (Editors [0]->Bookmarks (), std::string ("")) ;
    CHECK_EQ (Editors [1]->Bookmarks (), std::string ("10:20")) ;
    CHECK_EQ (Editors [1]->GetLineNo (), 70) ;
  }

  // a file that was closed gets them back when it is opened again, however that is done
  for (const char *marks : { "7:8", "", "9" })
  {
    for (int again = 0 ; again < 2 ; again++)
    {
      HiddenTabs  tabs ;
      CHECK_CONTEXT ("\"%s\", %s", marks, again ? "opened again" : "opened and closed") ;
      CHECK_EQ (OpenChosenFiles (chosen.data (), root), 1) ;
      if (EditorCount != 1)
        continue ;
      if (again)
        CHECK_EQ (Editors [0]->Bookmarks (), std::string (marks)) ;
      Editors [0]->SetBookmarks (marks) ;
      UpdateRecent () ;                             // (as when it is closed)
    }
  }
  CHECK_EQ (RecentFiles.ItemCount (), 1) ;
  RecentFiles.Clear () ;
}

// Save As with a built-in file: the tab shows the copy from then on, and the copy can be changed.

TEST_GROUP (EditorSaveBuiltinAs)
{
  static const struct
  {
    const char  *Builtin ;
    const char  *Copy ;
    const char  *Text ;
  } cases [] =
  {
    { "<builtin>/colors.inc", "my colors.inc", "#declare Red = rgb 1;\r\n" },
    { "<builtin>/ash.map",    "ash.map",       "#declare M_Ash = color_map { [0 rgb 0] [1 rgb 1] }\r\n" },
  } ;

  SetBuiltinFiles (&TestBuiltin) ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    TempTree      tree ;
    HiddenTabs    tabs ;
    EditTagStruct tag ;
    CHECK_CONTEXT ("%s", cases [i].Builtin) ;
    CCodeMax *e = CreateNewEditor (cases [i].Builtin, false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    std::string copy = tree.File (cases [i].Copy, "an older file\r\n") ;
    MakeFileNames (&tag, copy.c_str ()) ;
    RecentFiles.Clear () ;
    Editor = e ;
    SaveFileAs (e, tag) ;
    Editor = NULL ;
    CHECK_EQ (std::string (e->m_Tag.LongName), copy) ;
    CHECK_EQ (tabs.Names (), std::string ("Messages | ") + cases [i].Copy) ;
    CHECK (!e->IsReadOnly () && !e->IsModified () && e->GetLanguage () == tlPOVRay) ;
    CHECK (e->m_Tag.TimeSaved.dwLowDateTime != 0) ;
    CHECK_EQ (RecentFiles.ItemCount (), 1) ;
    CHECK_EQ (std::string (RecentFiles [0]).substr (0, copy.size ()), copy) ;
    e->ReplaceText ("// mine\r\n") ;
    CHECK (e->IsModified ()) ;
    CHECK_EQ (TextOf (e), "// mine\r\n" + std::string (cases [i].Text)) ;

    // what is on the disk
    std::string text ;
    FILE        *f = fopen (copy.c_str (), "rb") ;
    CHECK (f != NULL) ;
    for (int c ; f != NULL && (c = fgetc (f)) != EOF ; )
      text += (char) c ;
    if (f != NULL)
      fclose (f) ;
    CHECK_EQ (text, std::string (cases [i].Text)) ;
  }
  RecentFiles.Clear () ;
  SetBuiltinFiles (NULL) ;
}

// What the program would ask about before it ends: for the reason that Windows shows while it waits for the answer.

TEST_GROUP (EditorUnsavedFiles)
{
  HiddenTabs    tabs ;
  TempTree      tree ;
  std::vector<std::string> names (1, "as it was") ;
  const int     reload = AutoReload ;

  CHECK (!UnsavedFiles (&names)) ;
  CHECK (names.empty ()) ;
  CCodeMax *plain = CreateNewEditor (tree.File ("plain.pov").c_str (), false, false, false) ;
  CCodeMax *changed = CreateNewEditor (tree.File ("changed.pov").c_str (), false, false, false) ;
  CCodeMax *gone = CreateNewEditor (tree.File ("gone.pov").c_str (), false, false, false) ;
  CHECK (plain != NULL && changed != NULL && gone != NULL) ;
  if (plain == NULL || changed == NULL || gone == NULL)
    return ;
  Editor = plain ;
  AutoReload = 1 ;
  CHECK (!UnsavedFiles (&names)) ;
  CHECK (names.empty ()) ;
  changed->Send (SCI_INSERTTEXT, 0, (sptr_t) "mine ") ;
  CHECK (DeleteFile (tree.Name ("gone.pov").c_str ())) ;
  CheckReload () ;
  CHECK (!UnsavedFiles (&names)) ;
  CHECK (names == std::vector<std::string> ({ "changed.pov", "gone.pov" })) ;
  CCodeMax::SaveDialogActive = true ;
  CHECK (UnsavedFiles (&names)) ;
  CCodeMax::SaveDialogActive = false ;
  tree.File ("gone.pov") ;                          // (for the end of the test)
  EditNoticeKeyPressed () ;
  Editor = NULL ;
  AutoReload = reload ;
}

// "Make a backup copy (.bak) the first time a file is saved": so also when Save As replaces a file that is there, and for the
// first save under the new name.

TEST_GROUP (EditorSaveAsBackup)
{
  // a digit: this is the text now; s Save; o Save As with the name of a file that is there; n with a new name; m with the name that
  // it had at first, c with that name in capital letters
  static const struct
  {
    bool        Backups ;
    const char  *Events ;
    const char  *Files ;
  } cases [] =
  {
    { true,  "1s",       "scene.pov 1, scene.pov.bak 0, other.pov o" },
    { true,  "1s2s",     "scene.pov 2, scene.pov.bak 0, other.pov o" },
    { true,  "1o",       "scene.pov 0, other.pov 1, other.pov.bak o" },
    { true,  "1o2s",     "scene.pov 0, other.pov 2, other.pov.bak o" },
    { true,  "1s2o",     "scene.pov 1, scene.pov.bak 0, other.pov 2, other.pov.bak o" },
    { true,  "1s2o3s",   "scene.pov 1, scene.pov.bak 0, other.pov 3, other.pov.bak o" },
    { true,  "1n",       "scene.pov 0, other.pov o, new.pov 1" },
    { true,  "1n2s",     "scene.pov 0, other.pov o, new.pov 2, new.pov.bak 1" },
    { true,  "1s2n3s4s", "scene.pov 1, scene.pov.bak 0, other.pov o, new.pov 4, new.pov.bak 2" },
    { true,  "1m",       "scene.pov 1, scene.pov.bak 0, other.pov o" },
    { true,  "1m2m",     "scene.pov 2, scene.pov.bak 0, other.pov o" },
    { true,  "1s2c",     "scene.pov 2, scene.pov.bak 0, other.pov o" },
    { true,  "1o2n3o",   "scene.pov 0, other.pov 3, other.pov.bak 1, new.pov 2" },
    { false, "1s",       "scene.pov 1, other.pov o" },
    { false, "1o2s",     "scene.pov 0, other.pov 2" },
    { false, "1n2s",     "scene.pov 0, other.pov o, new.pov 2" },
  } ;
  static const char * const names [] = { "scene.pov", "scene.pov.bak", "other.pov", "other.pov.bak", "new.pov", "new.pov.bak" } ;
  const bool    backups = CreateBackups ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    TempTree      tree ;
    HiddenTabs    tabs ;
    CHECK_CONTEXT ("%s, %s backups", cases [i].Events, cases [i].Backups ? "with" : "without") ;
    CCodeMax *e = CreateNewEditor (tree.File ("scene.pov", "0").c_str (), false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    tree.File ("other.pov", "o") ;
    CreateBackups = cases [i].Backups ;
    Editor = e ;
    for (const char *s = cases [i].Events ; *s != '\0' ; s++)
    {
      EditTagStruct tag ;
      char          digit [2] = { *s, '\0' } ;

      if (*s >= '1' && *s <= '9')
        e->Send (SCI_SETTEXT, 0, (sptr_t) digit) ;
      else if (*s == 's')
        CHECK (SaveFile (NULL)) ;
      else
      {
        MakeFileNames (&tag, tree.Name (*s == 'o' ? "other.pov" : *s == 'n' ? "new.pov" : *s == 'm' ? "scene.pov" : "SCENE.POV").c_str ()) ;
        SaveFileAs (e, tag) ;
      }
    }
    Editor = NULL ;
    std::string files ;
    for (const char *name : names)
      if (FileExists (tree.Name (name).c_str ()))
      {
        tree.Wrote (name) ;
        files += (files.empty () ? "" : ", ") + std::string (name) + " " + tree.Read (name) ;
      }
    CHECK_EQ (files, std::string (cases [i].Files)) ;
    RecentFiles.Clear () ;                             // (more than nine would go on into the older ones)
  }
  CreateBackups = backups ;
}

TEST_GROUP (EditorNotSavedText)
{
  CHECK_EQ (NotSavedText ("scene.pov", "The disk is full."), std::string ("'scene.pov' has not been saved.\n\nThe disk is full.")) ;
  CHECK_EQ (NotSavedText ("scene.pov", "The disk is full.", true),
            std::string ("'scene.pov' has not been saved.\n\nThe disk is full.\n\n\"Continue\" goes on without saving it, \"Cancel\" stops here.")) ;
}

// A file is saved while somebody has it open: a render that is just being parsed, or another program. What can be done is done
// without a word. If it cannot, that is said once, in one box with the reason, and the text stays unsaved.

TEST_GROUP (EditorSavesFileInUse)
{
  static const DWORD render = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE ;
  static const DWORD fopens = FILE_SHARE_READ | FILE_SHARE_WRITE ;
  static const struct
  {
    DWORD       Share ;
    bool        Backups ;
    int         Boxes ;                 // for two attempts to save
    const char  *Files ;
  } cases [] =
  {
    { render, true,  0, "scene.pov 2, scene.pov.bak 0" },
    { render, false, 0, "scene.pov 2" },
    { fopens, true,  0, "scene.pov 2, scene.pov.bak 0" },
    { fopens, false, 0, "scene.pov 2" },
    { 0,      true,  2, "scene.pov 0" },
    { 0,      false, 2, "scene.pov 0" },
  } ;
  const bool    backups = CreateBackups ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    TempTree    tree ;
    HiddenTabs  tabs ;
    NoBoxes     boxes ;
    CHECK_CONTEXT ("share mode %lu, %s backups", (unsigned long) cases [i].Share, cases [i].Backups ? "with" : "without") ;
    CCodeMax *e = CreateNewEditor (tree.File ("scene.pov", "0").c_str (), false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    CreateBackups = cases [i].Backups ;
    Editor = e ;
    HANDLE h = CreateFile (tree.Name ("scene.pov").c_str (), GENERIC_READ, cases [i].Share, NULL, OPEN_EXISTING, 0, NULL) ;
    CHECK (h != INVALID_HANDLE_VALUE) ;
    for (const char *text : { "1", "2" })
    {
      e->Send (SCI_SETTEXT, 0, (sptr_t) text) ;
      SaveFile (NULL) ;
      CHECK_EQ (e->IsModified () != 0, cases [i].Boxes != 0) ;
    }
    CHECK_EQ (boxes.Count (), cases [i].Boxes) ;
    CloseHandle (h) ;
    Editor = NULL ;
    std::string files ;
    for (const char *name : { "scene.pov", "scene.pov.bak" })
      if (FileExists (tree.Name (name).c_str ()))
      {
        tree.Wrote (name) ;
        files += (files.empty () ? "" : ", ") + std::string (name) + " " + tree.Read (name) ;
      }
    CHECK_EQ (files, std::string (cases [i].Files)) ;
    RecentFiles.Clear () ;
  }
  CreateBackups = backups ;
}

// A text cannot be written, and the attempt has given the file another time. That is not the change of another program: the editor would ask whether the
// file is to be loaded again, and would not save it by itself any more.

TEST_GROUP (EditorSaveFails)
{
  const DWORD   mb = 1 << 20 ;
  const bool    backups = CreateBackups ;
  std::string   old ;

  while (old.size () < 3 * mb)
    old += "// a line of the scene\r\n" ;
  const std::string text = "// one more\r\n" + old ;

  for (bool with : { false, true })
  {
    TempTree    tree ;
    HiddenTabs  tabs ;
    NoBoxes     boxes ;
    FILETIME    now ;
    OVERLAPPED  from = { 0 } ;
    CHECK_CONTEXT ("%s backups", with ? "with" : "without") ;
    tree.Theirs ("scene.pov", old, -100) ;
    CCodeMax *e = CreateNewEditor (tree.Name ("scene.pov").c_str (), false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    CreateBackups = with ;
    HANDLE h = CreateFile (tree.Name ("scene.pov").c_str (), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL) ;
    from.Offset = 2 * mb + 100 ;                    // (nobody can write to these bytes, so the text cannot be written to its end)
    CHECK (h != INVALID_HANDLE_VALUE && LockFileEx (h, LOCKFILE_FAIL_IMMEDIATELY, 0, 10, 0, &from)) ;
    e->Send (SCI_SETTEXT, 0, (sptr_t) text.c_str ()) ;

    CHECK (!SaveAllFiles (false)) ;
    CHECK (e->IsModified ()) ;
    CHECK (tree.Read ("scene.pov") == old) ;
    GetFileTimeFromDisk (e->m_Tag.LongName, now) ;
    CHECK (ReloadStep (2, e->m_Tag.TimeSaved, now, true) == rlNothing) ;
    CHECK_EQ (tabs.Status (), std::string ("File 'scene.pov' was not saved: it cannot be written now. The editor keeps your text.")) ;

    CloseHandle (h) ;
    CHECK (SaveAllFiles (false)) ;
    CHECK (!e->IsModified ()) ;
    CHECK (tree.Read ("scene.pov") == text) ;
    if (with)
    {
      tree.Wrote ("scene.pov.bak") ;
      CHECK (tree.Read ("scene.pov.bak") == old) ;
    }
    CHECK_EQ (boxes.Count (), 0) ;
    EditNoticeKeyPressed () ;
    RecentFiles.Clear () ;
  }
  CreateBackups = backups ;
}

// Files that are saved without being asked for (when another program comes to the front, and by the timer) bring no box if that
// fails: it is said once, on the status line, and tried again the next time.

TEST_GROUP (EditorSavesUnaskedInUse)
{
  TempTree      tree ;
  HiddenTabs    tabs ;
  NoBoxes       boxes ;
  const bool    backups = CreateBackups ;
  CCodeMax      *held = CreateNewEditor (tree.File ("held.pov", "0").c_str (), false, false, false) ;
  CCodeMax      *plain = CreateNewEditor (tree.File ("plain.pov", "0").c_str (), false, false, false) ;

  CHECK (held != NULL && plain != NULL) ;
  if (held == NULL || plain == NULL)
    return ;
  CreateBackups = false ;
  HANDLE h = CreateFile (tree.Name ("held.pov").c_str (), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) ;
  CHECK (h != INVALID_HANDLE_VALUE) ;
  for (CCodeMax *e : { held, plain })
    e->Send (SCI_SETTEXT, 0, (sptr_t) "1") ;

  CHECK_CONTEXT ("one can be saved and one cannot") ;
  CHECK (SaveAllFiles (false)) ;
  CHECK_EQ (boxes.Count (), 0) ;
  CHECK (held->IsModified () && !plain->IsModified ()) ;
  CHECK_EQ (tree.Read ("plain.pov"), std::string ("1")) ;
  CHECK_EQ (tabs.Status (), std::string ("File 'held.pov' was not saved: it cannot be written now. The editor keeps your text.")) ;

  CHECK_CONTEXT ("it is said once") ;
  SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK_EQ (boxes.Count (), 0) ;
  CHECK_EQ (tabs.Status (), std::string ("")) ;

  CHECK_CONTEXT ("the user saves: that brings the box") ;
  Editor = held ;
  CHECK (!SaveFile (NULL)) ;
  CHECK_EQ (boxes.Count (), 1) ;

  CHECK_CONTEXT ("it is free again") ;
  CloseHandle (h) ;
  CHECK (SaveAllFiles (false)) ;
  CHECK (!held->IsModified ()) ;
  CHECK_EQ (tree.Read ("held.pov"), std::string ("1")) ;

  CHECK_CONTEXT ("and in use once more: that is said again") ;
  h = CreateFile (tree.Name ("held.pov").c_str (), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) ;
  held->Send (SCI_SETTEXT, 0, (sptr_t) "2") ;
  SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK_EQ (boxes.Count (), 0) ;
  CHECK (!tabs.Status ().empty ()) ;

  CHECK_CONTEXT ("saved under another name, and that file is in use as well: that is said too") ;
  EditTagStruct other ;
  MakeFileNames (&other, tree.File ("other.pov", "0").c_str ()) ;
  SaveFileAs (held, other) ;
  CHECK_EQ (tree.Read ("other.pov"), std::string ("2")) ;
  HANDLE second = CreateFile (tree.Name ("other.pov").c_str (), GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) ;
  CHECK (second != INVALID_HANDLE_VALUE) ;
  held->Send (SCI_SETTEXT, 0, (sptr_t) "3") ;
  SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
  CHECK (!SaveAllFiles (false)) ;
  CHECK_EQ (boxes.Count (), 0) ;
  CHECK_EQ (tabs.Status (), std::string ("File 'other.pov' was not saved: it cannot be written now. The editor keeps your text.")) ;
  CloseHandle (second) ;
  CloseHandle (h) ;

  EditNoticeKeyPressed () ;
  Editor = NULL ;
  CreateBackups = backups ;
  RecentFiles.Clear () ;
}

// A settings file is edited in the editor. Before its first change on a day a copy of it goes into the folder "backups", with the
// date in its name; so also when saving gives the file as it was the name .bak.

TEST_GROUP (EditorSavesSettingsFile)
{
  static const struct
  {
    const char  *Name ;
    const char  *Copies ;
    bool        Backups ;
  } cases [] =
  {
    { "povray.ini",   "povray-*.ini",   false },
    { "quickres.ini", "quickres-*.ini", true },
  } ;
  const bool        backups = CreateBackups ;
  const CStdString  folder = EditSettingsFolder ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    TempTree        tree ;
    HiddenTabs      tabs ;
    WIN32_FIND_DATA found ;
    CHECK_CONTEXT ("%s, %s .bak", cases [i].Name, cases [i].Backups ? "with" : "without") ;
    CCodeMax *e = CreateNewEditor (tree.File (cases [i].Name, "Quality=9\r\n").c_str (), false, false, false) ;
    CHECK (e != NULL) ;
    if (e == NULL)
      continue ;
    CreateBackups = cases [i].Backups ;
    EditSettingsFolder = tree.Name ("").c_str () ;
    Editor = e ;
    e->Send (SCI_SETTEXT, 0, (sptr_t) "Quality=1\r\n") ;
    CHECK (SaveFile (NULL)) ;
    Editor = NULL ;
    CHECK_EQ (tree.Read (cases [i].Name), std::string ("Quality=1\r\n")) ;
    if (cases [i].Backups)
    {
      tree.Wrote (std::string (cases [i].Name) + ".bak") ;
      CHECK_EQ (tree.Read (std::string (cases [i].Name) + ".bak"), std::string ("Quality=9\r\n")) ;
    }
    HANDLE h = FindFirstFile (tree.Name (std::string ("backups\\") + cases [i].Copies).c_str (), &found) ;
    CHECK (h != INVALID_HANDLE_VALUE) ;
    if (h != INVALID_HANDLE_VALUE)
    {
      FindClose (h) ;
      tree.Wrote ("backups") ;
      tree.Wrote (std::string ("backups\\") + found.cFileName) ;
      CHECK_EQ (tree.Read (std::string ("backups\\") + found.cFileName), std::string ("Quality=9\r\n")) ;
    }
  }
  CreateBackups = backups ;
  EditSettingsFolder = folder ;
}

// The message pane under the text. A render opens it, and closes it again when it went well; but a pane that the user has opened
// stays, and after an error every one does: that is when the messages are read.

TEST_GROUP (EditorMessagePane)
{
  // r a render starts, d it is done and went well, e it ends with an error that has a place in a file; u the user gives the command
  // Message Pane, x presses Esc in the text. Pane: whether the pane is there after each
  static const struct
  {
    bool        Setting ;
    const char  *Events ;
    const char  *Pane ;
  } cases [] =
  {
    { true,  "rd",     "10" },
    { true,  "rdrd",   "1010" },
    { true,  "urd",    "111" },                     // the user's
    { true,  "urdrd",  "11111" },
    { true,  "re",     "11" },
    { true,  "rerd",   "1110" },                    // until the next render that goes well
    { true,  "urerd",  "11111" },
    { true,  "rex",    "110" },
    { true,  "rexrd",  "11010" },
    { true,  "rud",    "100" },                     // closed while it renders
    { true,  "rxd",    "100" },
    { true,  "ruud",   "1011" },                    // closed and opened again: the user's now
    { true,  "reuurd", "110111" },
    { true,  "udrd",   "1111" },
    { false, "rd",     "00" },
    { false, "re",     "00" },
    { false, "urd",    "111" },
    { false, "ure",    "111" },
  } ;
  TempTree      tree ;
  HiddenTabs    tabs ;
  const bool    shows = ShowParseMessages ;
  const bool    visible = MessagePaneVisible ;
  const HWND    window = hMainWindow ;
  char          message [] = "Expected 'object'" ;
  std::string   file = tree.File ("scene.pov", "sphere { 0, 1 }\r\nbox { 0, 1 }\r\nspere\r\n") ;

  CCodeMax *e = CreateNewEditor (file.c_str (), false, false, false) ;
  CHECK (e != NULL) ;
  if (e == NULL)
    return ;
  hMainWindow = GetParent (hTabWindow) ;
  Editor = e ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    std::string pane ;

    ShowParseMessages = true ;
    ShowMessages (true) ;                           // (whatever the case before has left: closed)
    ShowMessages (false) ;
    if (MessagePaneVisible)
      HandleCommand (CM_SHOWMESSAGES, 0) ;
    ShowParseMessages = cases [i].Setting ;
    for (const char *s = cases [i].Events ; *s != '\0' ; s++)
    {
      switch (*s)
      {
        case 'r' :  ShowMessages (true) ; break ;
        case 'd' :  ShowMessages (false) ; break ;
        case 'e' :  CHECK (ShowParseError (&file [0], message, 3, 1)) ; break ;
        case 'u' :  HandleCommand (CM_SHOWMESSAGES, 0) ; break ;
        case 'x' :  SendMessage (e->m_hWnd, WM_CHAR, 0x1b, 0) ; break ;
      }
      pane += MessagePaneVisible ? "1" : "0" ;
    }
    CHECK_CONTEXT ("%s, with the setting %s", cases [i].Events, cases [i].Setting ? "on" : "off") ;
    CHECK_EQ (pane, std::string (cases [i].Pane)) ;
  }
  CHECK_EQ (e->GetLineNo (), 3) ;                   // and an error's place is found as ever
  Editor = NULL ;
  hMainWindow = window ;
  MessagePaneVisible = visible ;
  ShowParseMessages = shows ;
}

// The program is told to end while a box is open, and what comes after the box still runs (see EditorWithoutItsWindow). No
// file is opened then, and the settings stay as they were written while the windows were there.

TEST_GROUP (EditorWithoutItsTabs)
{
  static char   message [] = "an error" ;
  TempTree      tree ;
  HiddenTabs    tabs ;
  CStdString    folder = EditIniDir ;
  CStdString    settingsFolder = EditSettingsFolder ;
  const int     reload = AutoReload ;
  std::string   one = tree.File ("one.pov", Lines ("line", 20)) ;

  tree.Folder ("settings") ;
  EditIniDir = tree.Name ("settings\\").c_str () ;
  EditSettingsFolder = tree.Name ("").c_str () ;    // another one: so no copy of the file is made
  tabs.Subclass () ;
  EditConfig.TabSize = 3 ;
  Editor = CreateNewEditor (one.c_str (), false, false, false) ;
  CHECK (Editor != NULL) ;
  if (Editor == NULL)
    return ;
  AutoReload = 1 ;
  Editor->SetCaretPos (12, 3) ;
  SaveState () ;
  tree.Wrote ("settings\\pvedit.ini") ;
  std::string settings = tree.Read ("settings\\pvedit.ini") ;
  CHECK (settings.find ("\r\nTabSize=3\r\n") != std::string::npos) ;

  tabs.WindowsGo () ;
  CHECK (hTabWindow == NULL) ;
  CHECK (CreateNewEditor (tree.File ("two.pov").c_str (), false, true, true) == NULL) ;
  CHECK (CreateNewEditor (NULL, false, true, true) == NULL) ;
  CHECK (!ShowParseError (&one [0], message, 5, 1)) ;
  CHECK_EQ (EditorCount, 1) ;
  SaveState () ;
  CHECK_EQ (tree.Read ("settings\\pvedit.ini"), settings) ;
  CHECK (HandleCommand (CM_AUTORELOADNEVER, 0)) ;
  CHECK_EQ (tree.Read ("settings\\pvedit.ini"), settings) ;

  Editor = NULL ;
  AutoReload = reload ;
  EditIniDir = folder ;
  EditSettingsFolder = settingsFolder ;
  RecentFiles.Clear () ;
}

// There are only so many tabs. One more file is not opened, and it is said which one and why; one that is open already comes to the front as ever.

TEST_GROUP (EditorNoFreeTab)
{
  TempTree      tree ;
  HiddenTabs    tabs ;
  NoBoxes       boxes ;
  const HWND    window = hMainWindow ;
  std::string   first = tree.File ("first.pov") ;

  CHECK (CreateNewEditor (first.c_str (), false, false, false) != NULL) ;
  while (EditorCount < MAX_EDITORS)
    if (CreateNewEditor (tree.File ("more" + std::to_string (EditorCount) + ".inc").c_str (), false, false, false) == NULL)
      break ;
  CHECK_EQ (EditorCount, MAX_EDITORS) ;
  const std::string names = tabs.Names () ;

  for (bool named : { true, false })
  {
    const std::string one = named ? tree.Name ("one more.pov") : "" ;
    const std::string text = named ? "'one more.pov' has not been opened: there are 32 files open, which is as many as there can be. Please close one first."
                                   : "There is no new file: there are 32 files open, which is as many as there can be. Please close one first." ;
    CHECK_CONTEXT ("%s", named ? "a file" : "a new one") ;
    if (named)
      tree.File ("one more.pov") ;
    CHECK (CreateNewEditor (named ? one.c_str () : NULL, false, true, true) == NULL) ;
    CHECK_EQ (boxes.Count (), 1) ;
    EditNoticeKeyPressed () ;
    SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
    EditQuietOpenErrors (true) ;                    // the message goes to the status line then
    CHECK (CreateNewEditor (named ? one.c_str () : NULL, false, true, true) == NULL) ;
    EditQuietOpenErrors (false) ;
    CHECK_EQ (boxes.Count (), 0) ;
    CHECK_EQ (tabs.Status (), text) ;
  }

  Editor = FindEditor (tree.Name ("more5.inc").c_str ()) ;
  CHECK (Editor != NULL) ;
  hMainWindow = GetParent (hTabWindow) ;            // (without one no tab comes to the front)
  LoadFile (&first [0]) ;
  hMainWindow = window ;
  CHECK_EQ (boxes.Count (), 0) ;
  CHECK (Editor == FindEditor (first.c_str ())) ;
  CHECK_EQ (tabs.Names (), names) ;

  EditNoticeKeyPressed () ;
  Editor = NULL ;
  RecentFiles.Clear () ;
}

// While the "Save As" dialog is open another file can come to the front: a second start of the program hands it over. What is
// saved is still the text that the dialog was opened for.

TEST_GROUP (EditorSaveAsNotTheFront)
{
  TempTree      tree ;
  HiddenTabs    tabs ;
  EditTagStruct tag ;
  CCodeMax      *asked = CreateNewEditor (tree.File ("asked.pov", "asked\r\n").c_str (), false, false, false) ;
  CCodeMax      *front = CreateNewEditor (tree.File ("front.pov", "front\r\n").c_str (), false, false, false) ;
  std::string   copy = tree.File ("copy.inc", "an older file\r\n") ;

  CHECK (asked != NULL && front != NULL) ;
  if (asked == NULL || front == NULL)
    return ;
  MakeFileNames (&tag, copy.c_str ()) ;
  Editor = front ;
  SaveFileAs (asked, tag) ;
  Editor = NULL ;
  CHECK_EQ (tree.Read ("copy.inc"), std::string ("asked\r\n")) ;
  CHECK_EQ (tree.Read ("front.pov"), std::string ("front\r\n")) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | copy.inc | front.pov")) ;
  CHECK_EQ (std::string (asked->m_Tag.LongName), copy) ;
  CHECK_EQ (std::string (front->m_Tag.LongName), tree.Name ("front.pov")) ;
  RecentFiles.Clear () ;
}

// A text that cannot be changed, as that of a built-in file: a command that would change it is gray, and its key does
// nothing but say why. EditRowChanges knows which commands those are. Here every command of the table is asked. Those
// that can be run without a window or the clipboard are run, and what happens to the text decides whether the answer is
// right; the others are named, with what they do. So a new command is not forgotten.

namespace
{

// not run here: they show a window or a list, use the clipboard, change settings, or belong to the main window or its
// files. (The macros are empty here.)
const char LeaveTheText [] =
  " SaveAs SaveAll Exit ShowMessages NewFile OpenFile CloseFile Print Find FindNext FindPrevious FindWordNext"
  " FindWordPrevious GoToLine GoToMatchingBrace ShowWhiteSpace ToggleBookmark NextBookmark PreviousBookmark Options"
  " Preferences RecordMacro SetRepeatCount Copy ZoomIn ZoomOut ZoomReset FirstBookmark LastBookmark ClearBookmarks"
  " OpenBuiltinFile CloseAllFiles CloseAllButThis PageSetup MoveTabLeft MoveTabRight ToggleMultiLineTabs KeyBindings"
  " PlayMacro1 PlayMacro2 PlayMacro3 PlayMacro4 PlayMacro5 PlayMacro6 PlayMacro7 PlayMacro8 PlayMacro9 PlayMacro10"
  " PlayLastMacro LineCopy CopyAllowLine ToggleBraceHighlight ToggleErrorText ToggleLineNumbers ToggleFoldMargin"
  " ToggleChangeHistory ToggleCurrentLine ToggleOccurrences ToggleIndentGuides ToggleWordWrap ToggleLineEnds"
  " ToggleDeclaredNames FoldAll UnfoldAll SelectToBrace ToggleFold FoldLevel1 FoldLevel2 FoldLevel3 Render"
  " StartRendering StopRendering SelectFileAndRender FileQueue CommandLine SystemTray About Help NextWindow"
  " PreviousWindow NextTab PreviousTab PeekAtRender TabSize AutoIndentNone AutoIndentBlocks AutoIndentCopy EditInsertMenu"
  " OpenIncludeFile ShowFileInFolder CopyFilePath ColorsBlackOnWhite ColorsWhiteOnBlack ColorsOwn ManageMacros OpenPicture"
  " OpenSampleScene ShowLastPicture ClearMessages CopyAllMessages Toolbar PictureBehindText HdrDisplay PauseRendering"
  " ContinueRender SmoothEdges MoreSizes PictureSettings SelectArea Animation RenderEndNothing RenderEndMessage RenderEndExit"
  " RenderEndCloseWindow RenderEndSounds PriorityLowest PriorityLow PriorityNormal PriorityHigh ThreadCount KeepAwake"
  " PreferencesGeneral PreferencesFiles PreferencesEditing PreferencesDisplay PreferencesColors PreferencesSaving"
  " PreferencesMacros PreferencesPrinting PreferencesRendering PreferencesRenderEnd PreferencesRenderWindow PreferencesPicture"
  " PreferencesMessages PreferencesInclude PreferencesPermissions PreferencesTools Benchmark BenchmarkOneProcessor ReloadTools"
  " RebuildInsertPictures RenderWindow RenderWindowInFront RenderWindowSettings ProgramHelp SceneLanguageHelp WhatsNew"
  " CheckForUpdates Demo WebSite ReportBug License FindCommand " ;
const char ChangeTheText [] = " Save Replace CodeList SentenceCut Cut Paste LineCut CutAllowLine " ;
// run by the editor itself, not by Scintilla or in editcmds.cpp
const char RunHere [] =
  " SpacesToTabs TabsToSpaces IndentToPrevious IndentLines UnindentLines LineOpenAbove SelectLine ScrollLeft ScrollRight KeywordExpand"
  " KeywordExpandBack UnixLineEnds " ;

bool Named (const char *Names, const char *Name)
{
  return (std::string (Names).find (" " + std::string (Name) + " ") != std::string::npos) ;
}

// The text that the commands are run on, and the places they are run at: from and to, each with line and column. The
// first place is a caret at the end of a word, in a block, on a commented line that another one follows.
const char CommandText [] =
  "sphere { 0, 1\r\n"
  "    //pigment{ rgb 1 }   \r\n"
  "\ttexture {  T_Wood1 }\r\n"
  "        scale 2\r\n"
  "        scale 2\n"
  "\r\n"
  "\r\n"
  "}\r\n" ;
const int CommandPlaces [] [4] = { { 2, 14, 2, 14 }, { 3, 2, 3, 9 }, { 2, 1, 5, 4 }, { 1, 1, 9, 1 } } ;
const int CommandPlaceCount = sizeof (CommandPlaces) / sizeof (CommandPlaces [0]) ;

// the number of a command that editcmds.cpp runs, 0 if it runs elsewhere
WORD EditCmdOf (const EditCommand &c)
{
  WORD        id = c.Post != 0 && c.Post < ID_FIRSTLOCAL ? c.Post : c.MenuCmd ;

  return (id >= CM_FIRSTEDITCMD && id <= CM_LASTEDITCMD ? id : 0) ;
}

// Runs a command of the table on the text, at the first place that it can be used at and, if it does nothing there, at
// the others; whether it has changed the text. Known: false if it is of a kind that is not run here.
bool CommandChanges (CCodeMax *e, const EditCommand &c, bool &Known)
{
  WORD        id = EditCmdOf (c) ;

  Known = Named (RunHere, c.Name) || id != 0 || c.Post == 0 ;
  for (int i = 0 ; Known && i < CommandPlaceCount ; i++)
  {
    const int *p = CommandPlaces [i] ;
    e->LoadText (CommandText) ;
    e->Send (SCI_INSERTTEXT, 0, (sptr_t) "a") ;     // can be undone
    e->Send (SCI_BEGINUNDOACTION) ;
    e->Send (SCI_INSERTTEXT, 0, (sptr_t) "b") ;     // can be redone
    e->Send (SCI_ENDUNDOACTION) ;
    e->Send (SCI_UNDO) ;
    e->Send (SCI_SETSAVEPOINT) ;
    e->Send (SCI_SETSEL, e->Send (SCI_POSITIONFROMLINE, p [0] - 1) + p [1] - 1, e->Send (SCI_POSITIONFROMLINE, p [2] - 1) + p [3] - 1) ;
    if (id != 0 && !EditCmdEnabled (e, id))
      continue ;
    if (id != 0)
      EditCmdRun (e, id) ;
    else if (c.Post >= ID_FIRSTLOCAL)
      e->LocalKeyAction (c.Post) ;
    else if (c.Post != 0)
      HandleCommand (c.Post, 0) ;
    else
      e->Send (c.Sci) ;
    if (e->IsModified ())
      return (true) ;
    if (id != 0)
      break ;                                       // at the other places it may have nothing to do, and would beep
  }
  return (false) ;
}

} // namespace

TEST_GROUP (EditorCommandsThatChange)
{
  HiddenEditor  window ;
  std::string   unknown ;                           // a command that must be named above, or be run
  std::string   missed ;                            // changes the text, and EditRowChanges says that it does not
  std::string   harmless ;                          // the other way round

  Editor = window.Edit ;
  Editor->SetLanguage (tlPOVRay) ;
  for (int row = 0 ; row < EditCommandCount ; row++)
  {
    const EditCommand &c = EditCommands [row] ;
    bool        known = true ;
    bool        changes = Named (ChangeTheText, c.Name) ;
    if (!changes && !Named (LeaveTheText, c.Name))
      changes = CommandChanges (Editor, c, known) ;
    if (!known)
      unknown += std::string (c.Name) + " " ;
    else if (changes && !EditRowChanges (row))
      missed += std::string (c.Name) + " " ;
    else if (!changes && EditRowChanges (row))
      harmless += std::string (c.Name) + " " ;
  }
  Editor = NULL ;
  CHECK_EQ (unknown, std::string ("")) ;
  CHECK_EQ (missed, std::string ("")) ;
  CHECK_EQ (harmless, std::string ("")) ;

  // the main window's controls send their numbers the same way as commands: they are no commands
  std::string control ;
  for (WORD id = 0 ; id < 2000 ; id++)
    if (EditCmdChanges (id))
      control += std::to_string (id) + " " ;
  CHECK_EQ (control, std::string ("")) ;
}

// What is chosen from a menu while a macro is recorded becomes a step of it, as its key does. A step that is missing would be
// noticed only when the macro is played.

namespace
{

// They change the text or its file and are not recorded: the status line says so of Undo and Redo, the window of Replace
// records each replacement itself, saving is no step, a macro does not play another one, and HandleCommand makes one of the
// two commands for line ends out of the entry with the tick.
const char NotRecorded [] =
  " Undo Redo Replace Save PlayLastMacro PlayMacro1 PlayMacro2 PlayMacro3 PlayMacro4 PlayMacro5 PlayMacro6 PlayMacro7 PlayMacro8"
  " PlayMacro9 PlayMacro10 UnixLineEnds " ;

// The last recording is written to a file, here to one of this test's own, without a copy in backups\. Both are put back
class LastMacro
{
public:
  LastMacro () : Kept (Macros [MACRO_LAST]), IniDir (EditIniDir), Settings (EditSettingsFolder)
  {
    EditIniDir = Tree.Name ("").c_str () ;
    EditSettingsFolder = Tree.Name ("none\\").c_str () ;
    Tree.Wrote ("pvedit-macros.ini") ;
  }

  ~LastMacro ()
  {
    Macros [MACRO_LAST] = Kept ;
    EditIniDir = IniDir ;
    EditSettingsFolder = Settings ;
  }

private:
  TempTree    Tree ;
  Macro       Kept ;
  CStdString  IniDir ;
  CStdString  Settings ;
} ;

} // namespace

TEST_GROUP (EditorMacroFromMenus)
{
  HiddenTabs    tabs ;
  HiddenEditor  window ;
  LastMacro     last ;
  std::vector<int> rows ;
  std::string   missing ;
  size_t        at = 0 ;

  // every entry that changes the text or that has a key that is recorded, one after the other in one recording. Only the
  // way in is used: the commands themselves are not run, because some use the clipboard and others open a window
  Editor = window.Edit ;
  MacroStartRecording (Editor) ;
  for (int row = 0 ; row < EditCommandCount ; row++)
  {
    WORD        id = EditCommands [row].MenuCmd ;
    int         step = id != 0 ? EditCmdRow (id) : -1 ;
    if (step < 0 || Named (NotRecorded, EditCommands [step].Name) || std::find (rows.begin (), rows.end (), step) != rows.end ())
      continue ;
    if (!EditRowChanges (step) && EditCommands [step].Sci == 0 && !EditCommands [step].Macro)
      continue ;
    rows.push_back (step) ;
    MacroCommandScope scope (id) ;
  }
  MacroStopRecording (false) ;
  const Macro m = Macros [MACRO_LAST] ;
  for (int row : rows)
    if (at < m.size () && m [at].Command == row)
      at++ ;
    else
      missing += std::string (EditCommands [row].Name) + " " ;
  CHECK_EQ (missing, std::string ("")) ;
  CHECK_EQ (at, m.size ()) ;
  CHECK (rows.size () > 30) ;

  // what is not recorded is said
  static const struct { WORD Id ; const char *Said ; } Notes [] =
  {
    { CM_UNDO,                "Undo and Redo are not recorded in a macro" },
    { CM_REDO,                "Undo and Redo are not recorded in a macro" },
    { CM_FIRSTINSERTMENUITEM, "What the Insert menu puts into the text is not recorded in a macro" },
    { CM_LASTINSERTMENUITEM,  "What the Insert menu puts into the text is not recorded in a macro" },
  } ;
  Macros [MACRO_LAST].clear () ;
  MacroStartRecording (Editor) ;
  for (const auto& n : Notes)
  {
    CHECK_CONTEXT ("command %d", n.Id) ;
    SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
    MacroCommandScope scope (n.Id) ;
    CHECK_EQ (tabs.Status (), std::string (n.Said)) ;
  }
  MacroStopRecording (false) ;
  CHECK (Macros [MACRO_LAST].empty ()) ;
  Editor = NULL ;
}

// The same with the commands run and the macro played: what was done once is done again.
TEST_GROUP (EditorMacroPlaysMenus)
{
  static const struct { WORD Id ; const char *Before ; int From ; int To ; const char *Once ; const char *Twice ; } Cases [] =
  {
    // whole lines, also with a selection inside a line: the Tab key would type a tab there
    { CM_INDENTSELECTION,    "sphere { 0, 1 }\r\nbox",                     9, 10, "    sphere { 0, 1 }\r\nbox",     "        sphere { 0, 1 }\r\nbox" },
    { CM_INDENTSELECTION,    "sphere\r\nbox\r\n",                          0, 10, "    sphere\r\n    box\r\n",      "        sphere\r\n        box\r\n" },
    { CM_UNDENTSELECTION,    "        sphere { 0, 1 }\r\nbox",             17, 18, "    sphere { 0, 1 }\r\nbox",     "sphere { 0, 1 }\r\nbox" },
    { CM_UPPERCASESELECTION, "one two\r\n",                                0,  3, "ONE two\r\n",                   "ONE two\r\n" },
    { CM_LOWERCASESELECTION, "ONE TWO\r\n",                                0,  3, "one TWO\r\n",                   "one TWO\r\n" },
    { CM_DELETE,             "one two\r\n",                                0,  0, "ne two\r\n",                    "e two\r\n" },
    { CM_LINEDUPLICATE,      "one\r\n",                                    0,  0, "one\r\none\r\n",                "one\r\none\r\none\r\n" },
  } ;
  HiddenTabs    tabs ;
  HiddenEditor  window ;
  LastMacro     last ;

  Editor = window.Edit ;
  Editor->Send (SCI_SETUSETABS, 0) ;
  Editor->Send (SCI_SETTABWIDTH, 4) ;
  Editor->Send (SCI_SETINDENT, 0) ;
  for (const auto& c : Cases)
  {
    CHECK_CONTEXT ("command %d, \"%s\"", c.Id, c.Before) ;
    Editor->LoadText (c.Before) ;
    Editor->Send (SCI_SETSEL, c.From, c.To) ;
    MacroStartRecording (Editor) ;
    HandleCommand (c.Id, 0) ;
    MacroStopRecording (false) ;
    CHECK_EQ (TextOf (Editor), std::string (c.Once)) ;
    CHECK_EQ (Macros [MACRO_LAST].size (), (size_t) 1) ;
    CHECK (MacroPlay (Editor, Macros [MACRO_LAST], 1)) ;
    CHECK_EQ (TextOf (Editor), std::string (c.Twice)) ;
    Macros [MACRO_LAST].clear () ;
  }
  Editor->Send (SCI_SETSAVEPOINT) ;
  Editor = NULL ;
}

// The same commands by their keys, and typing, in the text of a built-in file: nothing happens to it, and the status line
// says why. The keys that move the caret and select work as ever.

namespace
{

// a key goes down in an editor. The keys held with it are set for this thread only
void PressKey (CCodeMax *e, const KeyBinding &Key)
{
  BYTE        held [256] = { 0 } ;
  static BYTE none [256] ;

  held [VK_CONTROL] = (Key.Mods & HOTKEYF_CONTROL) != 0 ? 0x80 : 0 ;
  held [VK_SHIFT] = (Key.Mods & HOTKEYF_SHIFT) != 0 ? 0x80 : 0 ;
  held [VK_MENU] = (Key.Mods & HOTKEYF_ALT) != 0 ? 0x80 : 0 ;
  SetKeyboardState (held) ;
  SendMessage (e->m_hWnd, held [VK_MENU] != 0 ? WM_SYSKEYDOWN : WM_KEYDOWN, Key.Vk, 1) ;
  SetKeyboardState (none) ;
}

} // namespace

TEST_GROUP (EditorReadOnlyKeys)
{
  static const std::string why = "This file is read-only." ;
  HiddenTabs    tabs ;
  KeyMapVector  keys = ActiveKeys ;
  std::string   wrong ;
  int           refused = 0 ;
  MSG           msg ;

  SetBuiltinFiles (&TestBuiltin) ;
  KeymapSetDefaultsFor (ksClassic, ActiveKeys) ;
  tabs.Subclass () ;
  Editor = CreateNewEditor ("<builtin>/colors.inc", false, false, false) ;
  CHECK (Editor != NULL) ;
  if (Editor == NULL)
    return ;
  EditConfig.TabKeywordExpansion = true ;
  std::string text = TextOf (Editor) ;
  for (size_t i = 0 ; i < ActiveKeys.size () ; i++)
  {
    const EditCommand &c = EditCommands [ActiveKeys [i].Command] ;
    bool        changes = EditRowChanges (ActiveKeys [i].Command) ;
    if (!changes && (c.Post != 0 || Named (LeaveTheText, c.Name)))
      continue ;                                    // may be used here, but would show a window or need one
    Editor->SetCaretPos (1, 9) ;
    PutStatusMessage ("") ;
    PressKey (Editor, ActiveKeys [i]) ;
    refused += changes ;
    if (tabs.Status () != (changes ? why : "") || (changes && Editor->GetColNo () != 9))
      wrong += KeyToString (ActiveKeys [i].Mods, ActiveKeys [i].Vk) + " (" + c.Name + ") " ;
  }
  CHECK_EQ (wrong, std::string ("")) ;
  CHECK (refused > 20) ;
  CHECK (!PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE)) ;    // no command went on to the main window

  CHECK_CONTEXT ("typing") ;
  KeyBinding x = { 0, 'X', 0 } ;
  PressKey (Editor, x) ;
  PutStatusMessage ("") ;
  SendMessage (Editor->m_hWnd, WM_CHAR, 'x', 1) ;
  CHECK_EQ (tabs.Status (), why) ;
  CHECK_EQ (TextOf (Editor), text) ;

  Editor = NULL ;
  ActiveKeys = keys ;
  SetBuiltinFiles (NULL) ;
}

// A key that types a character with AltGr does that in the text, though its set has a command for Ctrl+Alt and this key: one that the editor
// carries out itself, or one that Scintilla does.

namespace
{

bool TypesWithBAndY (UINT Vk)
{
  return (Vk == 'B' || Vk == 'Y') ;
}

void PressWithAlt (CCodeMax *e, UINT Vk, BYTE Alt, char Character)
{
  BYTE        held [256] = { 0 } ;
  static BYTE none [256] ;

  held [VK_CONTROL] = held [VK_LCONTROL] = held [VK_MENU] = held [Alt] = 0x80 ;
  SetKeyboardState (held) ;
  SendMessage (e->m_hWnd, WM_KEYDOWN, Vk, 1) ;
  SendMessage (e->m_hWnd, WM_CHAR, (BYTE) Character, 1) ;         // (Windows sends it for Ctrl and the left Alt key too)
  SetKeyboardState (none) ;
}

} // namespace

TEST_GROUP (EditorAltGr)
{
  HiddenTabs    tabs ;
  KeyMapVector  keys = ActiveKeys ;
  bool          (*types) (UINT) = AltGrTypes ;
  MSG           msg ;

  AltGrTypes = TypesWithBAndY ;
  KeymapSetDefaultsFor (ksNotepadPlusPlus, ActiveKeys) ;
  KeyBinding right = { HOTKEYF_CONTROL | HOTKEYF_ALT, 'Y', FindCommandByName ("WordRight") } ;
  ActiveKeys.push_back (right) ;
  tabs.Subclass () ;
  Editor = CreateNewEditor (NULL, false, false, false) ;
  CHECK (Editor != NULL) ;
  if (Editor == NULL)
    return ;
  while (PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE))
    ;

  CHECK_CONTEXT ("a command of the program") ;
  CHECK (FindKey (ActiveKeys, HOTKEYF_CONTROL | HOTKEYF_ALT, 'B') >= 0) ;
  PressWithAlt (Editor, 'B', VK_RMENU, '{') ;
  CHECK_EQ (TextOf (Editor), std::string ("{")) ;
  CHECK (!PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE)) ;
  PressWithAlt (Editor, 'B', VK_LMENU, '{') ;
  CHECK_EQ (TextOf (Editor), std::string ("{")) ;
  CHECK (PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE) && LOWORD (msg.wParam) == CM_SELECTTOBRACE) ;

  CHECK_CONTEXT ("a command of Scintilla") ;
  SendMessage (Editor->m_hWnd, SCI_SETTEXT, 0, (LPARAM) "one two") ;
  SendMessage (Editor->m_hWnd, SCI_GOTOPOS, 0, 0) ;
  PressWithAlt (Editor, 'Y', VK_RMENU, '>') ;
  CHECK_EQ (TextOf (Editor), std::string (">one two")) ;
  CHECK_EQ ((int) SendMessage (Editor->m_hWnd, SCI_GETCURRENTPOS, 0, 0), 1) ;
  SendMessage (Editor->m_hWnd, SCI_GOTOPOS, 1, 0) ;
  PressWithAlt (Editor, 'Y', VK_LMENU, '\0') ;
  CHECK_EQ ((int) SendMessage (Editor->m_hWnd, SCI_GETCURRENTPOS, 0, 0), 5) ;

  Editor = NULL ;
  ActiveKeys = keys ;
  AltGrTypes = types ;
}

// Their entries in the menu bar and in the right-click menu of the text: gray while the text in front cannot be changed, and as
// they were when it can. Every entry must have a row in the command table or belong to a list, so that a new one is not forgotten.

namespace
{

typedef struct
{
  std::string   Name ;                              // with the menus that lead to it
  WORD          Id ;
  bool          Enabled ;
} MenuEntry ;

// Open: the menu can be opened, and so what is in it can be chosen
void ListMenu (HMENU Menu, const std::string &Name, bool Open, std::vector<MenuEntry> &Entries)
{
  char          text [200] ;

  for (int i = 0 ; i < GetMenuItemCount (Menu) ; i++)
  {
    GetMenuString (Menu, i, text, sizeof (text), MF_BYPOSITION) ;
    std::string name = Name + " > " + std::string (text).substr (0, std::string (text).find ('\t')) ;
    const bool  enabled = Open && (GetMenuState (Menu, i, MF_BYPOSITION) & (MF_GRAYED | MF_DISABLED)) == 0 ;
    if (GetSubMenu (Menu, i) != NULL)
      ListMenu (GetSubMenu (Menu, i), name, enabled, Entries) ;
    else if (GetMenuItemID (Menu, i) != 0)
    {
      MenuEntry entry = { name, (WORD) GetMenuItemID (Menu, i), enabled } ;
      Entries.push_back (entry) ;
    }
  }
}

// both menus as they are when one is opened now
std::vector<MenuEntry> EditorMenus (void)
{
  std::vector<MenuEntry> entries ;
  HMENU         click = Editor->ClickMenu (-1, -1) ;    // (sets the states of the bar's entries first)

  ListMenu (hMainMenu, "", true, entries) ;
  ListMenu (click, "right", true, entries) ;
  povwin::DestroyClickMenu (click) ;
  return (entries) ;
}

} // namespace

TEST_GROUP (EditorReadOnlyMenus)
{
  HiddenTabs    tabs ;
  TempTree      tree ;
  Macro         macros [2] = { Macros [0], Macros [1] } ;
  std::string   problem ;
  MacroStep     step ;

  hMainMenu = povwin::MakeMenuBar () ;
  HMENU folder = CreatePopupMenu () ;
  AppendMenu (folder, MF_STRING, CM_FIRSTINSERTMENUITEM, "Sphere") ;
  povwin::SetMenuList (hMainMenu, CM_LISTINSERT, { { "Shapes", 0, folder, 0, 0 }, { "Camera", CM_FIRSTINSERTMENUITEM + 1, NULL, 0, 0 } }) ;
  Macros [0].clear () ;
  Macros [1].clear () ;
  CHECK (MacroStepFromString ("Sci LineDown", &step, &problem)) ;
  Macros [0].push_back (step) ;
  Macros [1].push_back (step) ;
  CHECK (MacroStepFromString ("Text \"x\"", &step, &problem)) ;
  Macros [1].push_back (step) ;                     // the second macro changes the text, the first does not

  // the same text twice, once from the disk and once built in, all of it selected; each has a tab on both sides
  SetBuiltinFiles (&TestBuiltin) ;
  CreateNewEditor (NULL, false, false, false) ;
  CCodeMax *own = CreateNewEditor (tree.File ("own.inc", "#declare Red = rgb 1;\r\n").c_str (), false, false, false) ;
  CCodeMax *builtin = CreateNewEditor ("<builtin>/colors.inc", false, false, false) ;
  CreateNewEditor (NULL, false, false, false) ;
  CHECK (own != NULL && builtin != NULL) ;
  if (own == NULL || builtin == NULL)
    return ;
  own->ExecuteCommand (CODEMAX_CMD_SELECTALL, 0) ;
  builtin->ExecuteCommand (CODEMAX_CMD_SELECTALL, 0) ;
  own->SetTabSize (builtin->GetTabSize ()) ;

  Editor = own ;
  std::vector<MenuEntry> before = EditorMenus () ;
  Editor = builtin ;
  std::vector<MenuEntry> readOnly = EditorMenus () ;
  Editor = own ;
  std::vector<MenuEntry> after = EditorMenus () ;
  CHECK (before.size () > 150 && readOnly.size () == before.size () && after.size () == before.size ()) ;

  std::string unknown, notGray, gray, notBack, off ;
  int         changing = 0 ;
  for (size_t i = 0 ; i < before.size () && i < readOnly.size () && i < after.size () ; i++)
  {
    const MenuEntry &m = readOnly [i] ;
    bool changes = EditCmdChanges (m.Id) ;
    // (the gray line in the place of an empty list, a file with a tab, or one of the pieces of scene text)
    if (EditCmdRow (m.Id) < 0 && !(m.Id >= CM_LISTRECENT && m.Id <= CM_LISTTABS) && !(m.Id >= CM_FIRSTWINDOW && m.Id <= CM_LASTWINDOW) && !changes)
      unknown += m.Name + "\n" ;
    if (changes && m.Enabled)
      notGray += m.Name + "\n" ;
    // (a built-in file has no place on the disk to be shown)
    if (!changes && m.Enabled != before [i].Enabled && m.Id != CM_SHOWFILEINFOLDER && m.Id != CM_COPYFILEPATH)
      gray += m.Name + "\n" ;
    if (after [i].Enabled != before [i].Enabled)
      notBack += m.Name + "\n" ;
    // with everything selected in a text of its own, only these have nothing to do
    if (changes && !before [i].Enabled && m.Id != CM_UNDO && m.Id != CM_REDO && m.Id != CM_PASTE && !(m.Id >= CM_PLAYMACRO3 && m.Id <= CM_PLAYMACRO10))
      off += m.Name + "\n" ;
    changing += changes ;
  }
  CHECK_EQ (unknown, std::string ("")) ;
  CHECK_EQ (notGray, std::string ("")) ;
  CHECK_EQ (gray, std::string ("")) ;
  CHECK_EQ (notBack, std::string ("")) ;
  CHECK_EQ (off, std::string ("")) ;
  CHECK (changing >= 48) ;

  // chosen all the same, as a macro or another program could: nothing happens, and the status line says why. (Not Save,
  // Replace and the files of the Insert menu: they would show a window or need a file if they went on.)
  std::string text = TextOf (builtin) ;
  std::string silent ;
  Editor = builtin ;
  for (size_t i = 0 ; i < readOnly.size () ; i++)
  {
    WORD id = readOnly [i].Id ;
    if (!EditCmdChanges (id) || id == CM_SAVE || id == CM_REPLACE || id >= CM_FIRSTINSERTMENUITEM)
      continue ;
    PutStatusMessage ("") ;
    HandleCommand (id, 0) ;
    if (tabs.Status () != "This file is read-only.")
      silent += readOnly [i].Name + "\n" ;
  }
  CHECK_EQ (silent, std::string ("")) ;
  CHECK_EQ (TextOf (builtin), text) ;
  CHECK_CONTEXT ("a macro that only moves the caret") ;
  builtin->SetCaretPos (1, 1) ;
  HandleCommand (CM_PLAYMACRO1, 0) ;
  CHECK_EQ (builtin->GetLineNo (), 2) ;

  Editor = NULL ;
  Macros [0] = macros [0] ;
  Macros [1] = macros [1] ;
  DestroyMenu (hMainMenu) ;
  hMainMenu = NULL ;
  SetBuiltinFiles (NULL) ;
}

// The file that a name from the "Save As" dialog stands for. Windows asks before a file is replaced, but it looks for the
// name as it was typed: where the editor adds the ending afterwards, the editor must ask.

TEST_GROUP (EditorSaveName)
{
  static const struct
  {
    const char  *Typed ;
    int         Filter ;                            // the file type chosen in the dialog, from 1
    const char  *Name ;
    TSaveName   Expected ;
  } cases [] =
  {
    { "mirror",       1, "mirror.pov",       snAsk },
    { "mirror",       2, "mirror.pov",       snAsk },
    { "MIRROR",       2, "MIRROR.pov",       snAsk },
    { "mirror",       3, "mirror.inc",       snSave },
    { "mirror",       4, "mirror.ini",       snSave },
    { "mirror",       5, "mirror.txt",       snAsk },
    { "mirror",       6, "mirror",           snSave },    // "All Files": no ending is added, and Windows has asked
    { "mirror.pov",   2, "mirror.pov",       snSave },    // typed in full: the same
    { "mirror.pov",   3, "mirror.pov",       snSave },
    { "mirror.old",   2, "mirror.old",       snSave },
    { "mirror.",      2, "mirror",           snSave },    // the point says that there is no ending
    { "new.",         2, "new",              snSave },
    { "new",          2, "new.pov",          snSave },
    { "v3.8\\mirror", 2, "v3.8\\mirror.pov", snAsk },     // the point in the folder's name is no ending
    { "v3.8\\new",    2, "v3.8\\new.pov",    snSave },
  } ;
  TempTree      tree ;
  std::string   name ;

  tree.File ("mirror") ;
  tree.File ("mirror.pov") ;
  tree.File ("mirror.txt") ;
  tree.Folder ("v3.8") ;
  tree.File ("v3.8\\mirror.pov") ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("'%s' with file type %d", cases [i].Typed, cases [i].Filter) ;
    CHECK_EQ ((int) FinishSaveName (tree.Name (cases [i].Typed), cases [i].Filter, name), (int) cases [i].Expected) ;
    CHECK_EQ (name, tree.Name (cases [i].Name)) ;
  }

  // a name has room for _MAX_PATH - 1 characters, with its folder and the ending
  std::string most = tree.Name (std::string (_MAX_PATH - 1 - 4 - tree.Name ("").size (), 'a')) ;
  CHECK_CONTEXT ("as long as it can be") ;
  CHECK_EQ ((int) FinishSaveName (most, 2, name), (int) snSave) ;
  CHECK_EQ (name, most + ".pov") ;
  CHECK_EQ ((int) FinishSaveName (most + "aaaa", 6, name), (int) snSave) ;
  CHECK_CONTEXT ("too long with the ending") ;
  CHECK_EQ ((int) FinishSaveName (most + "a", 2, name), (int) snTooLong) ;
  CHECK_EQ (name, most + "a.pov") ;
  CHECK_EQ ((int) FinishSaveName (most + "aaaa", 2, name), (int) snTooLong) ;
  CHECK_CONTEXT ("too long as it is") ;
  CHECK_EQ ((int) FinishSaveName (most + "aaaaa", 6, name), (int) snTooLong) ;
}

// The names that the "Open" dialog returns: one name with its folder, or a folder and names in it, each with a NUL at the
// end. Where a name has no file the dialog has asked whether to make it, so that name gets a tab for a new file.

TEST_GROUP (EditorOpenChosen)
{
  TempTree      tree ;
  HiddenTabs    tabs ;
  CStdString    folder = InitialDir ;
  std::string   root = tree.Name ("") ;
  std::string   end (1, '\0') ;
  std::string   names ;

  tree.File ("one.pov", "one\r\n") ;
  tree.File ("two.inc", "two\r\n") ;
  tree.File ("three.pov", "three\r\n") ;
  RecentFiles.Clear () ;

  CHECK_CONTEXT ("one name, without a file") ;
  names = tree.Name ("new.pov") + end + end ;
  CHECK_EQ (OpenChosenFiles (names.data (), (int) root.size ()), 1) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | new.pov")) ;
  if (EditorCount == 1)
  {
    CHECK_EQ (std::string (Editors [0]->m_Tag.LongName), tree.Name ("new.pov")) ;
    CHECK (TextOf (Editors [0]) == "" && !Editors [0]->IsModified () && !Editors [0]->IsReadOnly ()) ;
  }
  CHECK (!FileExists (tree.Name ("new.pov").c_str ())) ;       // it is made when it is saved

  CHECK_CONTEXT ("several names, one of them without a file, one of them open already") ;
  root.pop_back () ;
  names = root + end + "one.pov" + end + "missing.pov" + end + "new.pov" + end + "two.inc" + end + end ;
  CHECK_EQ (OpenChosenFiles (names.data (), (int) root.size () + 1), 3) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | new.pov | one.pov | missing.pov | two.inc")) ;
  CHECK_EQ (std::string (InitialDir), root) ;
  CHECK_EQ (RecentFiles.ItemCount (), 4) ;

  CHECK_CONTEXT ("one that cannot be read does not keep the others from opening") ;
  HANDLE locked = CreateFile (tree.File ("locked.pov").c_str (), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) ;
  CHECK (locked != INVALID_HANDLE_VALUE) ;
  names = root + end + "locked.pov" + end + "three.pov" + end + end ;
  EditQuietOpenErrors (true) ;                      // the message goes to the status line then
  CHECK_EQ (OpenChosenFiles (names.data (), (int) root.size () + 1), 1) ;
  EditQuietOpenErrors (false) ;
  CHECK_EQ (tabs.Names (), std::string ("Messages | new.pov | one.pov | missing.pov | two.inc | three.pov")) ;
  CloseHandle (locked) ;

  // a name has room for _MAX_PATH - 1 characters, with its folder. Windows' dialog returns longer ones as well
  EditQuietOpenErrors (true) ;
  for (size_t length : { _MAX_PATH - 1, _MAX_PATH, _MAX_PATH + 7, _MAX_PATH + 8, _MAX_PATH + 40, 20000 })
  {
    CHECK_CONTEXT ("a name of %d characters", (int) length) ;
    std::string name = tree.Name (std::string (length - 4 - tree.Name ("").size (), 'a') + ".pov") ;
    bool        fits = length < _MAX_PATH ;
    int         count = EditorCount ;
    EditNoticeKeyPressed () ;
    SendMessage (hStatusWindow, SB_SETTEXT, 0, (LPARAM) "") ;
    names = name + end + end ;
    CHECK_EQ (name.size (), length) ;
    CHECK_EQ (OpenChosenFiles (names.data (), (int) tree.Name ("").size ()), fits ? 1 : 0) ;
    CHECK_EQ (EditorCount, count + (fits ? 1 : 0)) ;
    CHECK_EQ (tabs.Status ().find ("is too long: with its folder it can have at most 259 characters") != std::string::npos, !fits) ;
    CHECK (fits || tabs.Status ().size () < 200) ;    // a box as wide as such a name would not fit on the screen
  }
  EditQuietOpenErrors (false) ;

  EditNoticeKeyPressed () ;
  RecentFiles.Clear () ;
  InitialDir = folder ;
}
