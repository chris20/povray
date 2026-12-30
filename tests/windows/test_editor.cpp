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
#include "cmedit/editorinterface.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/menusupport.h"
#include "pvedit.h"

#include <stdio.h>
#include <string>

#include "check.h"

// editorinterface.cpp
extern CCodeMax         *Editor ;                   // the editor in front
extern int              ExpansionAnchorCol ;        // where the keyword expansion stands, -1 none
extern HMENU            hInsertMenu ;
extern CStdString       InsertPath ;                // the folder that the Insert menu shows
extern CStdStringList   InsertMenuItems ;
bool KeywordExpansion (CCodeMax *e, bool Reverse, bool OverlayCommand) ;
void BuildDirList (HMENU hMenu, CStdString Path) ;
DWORD InsertThread (LPDWORD lpdwParam) ;

namespace
{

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

  std::string Text (void) const
  {
    std::string s ((size_t) Edit->Send (SCI_GETLENGTH), '\0') ;
    for (size_t i = 0 ; i < s.size () ; i++)
      s [i] = (char) Edit->Send (SCI_GETCHARAT, i) ;
    return (s) ;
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

std::string Lines (const char *Word, int Count)
{
  std::string s ;

  for (int i = 1 ; i <= Count ; i++)
    s += std::string (Word) + " " + std::to_string (i) + "\r\n" ;
  return (s) ;
}

} // namespace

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
  CHECK_EQ (window.Text (), Lines ("other line", 200)) ;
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

  CHECK_CONTEXT ("the file is gone: the text and the place stay") ;
  window.Write (Lines ("line", 200)) ;
  CHECK (e->ReloadFile ()) ;
  e->SetCaretPos (120, 5) ;
  e->SetTopLine (110) ;
  remove (e->m_Tag.LongName) ;
  CHECK (!e->ReloadFile ()) ;
  CHECK_EQ (window.Text (), Lines ("line", 200)) ;
  CHECK_EQ (window.Place (), std::string ("120,5 top 110")) ;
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
  CHECK_EQ (window.Text (), std::string ("spher\r\nx\r\n")) ;
}

// The Insert menu shows the files of a folder. The thread that watches the folder may only note that it has changed: the
// menu, and the list of files that its entries stand for, are built again by RefreshInsertMenu, which the program calls on
// its own thread. (The thread has no end of its own: it stops with this program.)

namespace
{

// the entries of a menu from the third on (the first two stay), each with its text; a submenu with its entries in brackets
std::string MenuTexts (HMENU Menu, int First)
{
  std::string s ;
  char        text [100] ;

  for (int i = First ; i < GetMenuItemCount (Menu) ; i++)
  {
    GetMenuString (Menu, i, text, sizeof (text), MF_BYPOSITION) ;
    s += (i > First ? "," : "") + std::string (text) ;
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
  HMENU       menu = CreatePopupMenu () ;
  int         waited ;

  CHECK (GetTempPath (sizeof (folder), folder) != 0) ;
  sprintf (folder + strlen (folder), "povwintests-insert-%lu", (unsigned long) GetCurrentProcessId ()) ;
  CHECK (CreateDirectory (folder, NULL) && CreateDirectory ((std::string (folder) + "\\10 - Shapes").c_str (), NULL)) ;
  Touch (std::string (folder) + names [0]) ;
  Touch (std::string (folder) + names [1]) ;

  AppendMenu (menu, MF_STRING, 1, "one") ;
  AppendMenu (menu, MF_STRING, 2, "two") ;
  hInsertMenu = menu ;
  InsertPath = folder ;
  InsertMenuItems.Clear () ;
  BuildDirList (menu, InsertPath) ;
  CHECK_EQ (MenuTexts (menu, 2), std::string ("Shapes(Sphere),Camera")) ;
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
  CHECK_EQ (MenuTexts (menu, 2), std::string ("Shapes(Sphere),Camera")) ;
  CHECK_EQ (InsertMenuItems.ItemCount (), 2) ;

  CHECK_CONTEXT ("built again") ;
  CHECK (RefreshInsertMenu ()) ;
  CHECK_EQ (MenuTexts (menu, 0), std::string ("one,two,Shapes(Sphere),Camera,Torus")) ;
  CHECK_EQ (InsertMenuItems.ItemCount (), 3) ;
  // an entry's number is its place in the list, which has the file's name without ".txt"
  CHECK_EQ ((int) GetMenuItemID (menu, 4), CM_FIRSTINSERTMENUITEM + 2) ;
  CHECK_EQ (std::string (InsertMenuItems [2]) + ".txt", std::string (folder) + names [2]) ;
  CHECK (!RefreshInsertMenu ()) ;

  hInsertMenu = NULL ;
  InsertMenuItems.Clear () ;
  DestroyMenu (menu) ;
  for (int i = 0 ; i < 3 ; i++)
    remove ((std::string (folder) + names [i]).c_str ()) ;
  CHECK (RemoveDirectory ((std::string (folder) + "\\10 - Shapes").c_str ()) && RemoveDirectory (folder)) ;
}

// The menu of a tab returns the entry that was chosen, on whichever side of the pointer it opens.

TEST_GROUP (EditorTabMenuFlags)
{
  CHECK_EQ (TabMenuFlags (false), (UINT) (TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD)) ;
  CHECK_EQ (TabMenuFlags (true), (UINT) (TPM_RIGHTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD)) ;
}

// The margins of a printed page are kept in hundredths of a millimeter where Windows measures in metric units, and are
// printed in thousandths of an inch (25.4 mm).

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

// SubMenuWith finds a submenu by a command that is in it, so that entries can come and go above it.

TEST_GROUP (EditorSubMenuWith)
{
  HMENU       menu = CreatePopupMenu () ;
  HMENU       first = CreatePopupMenu () ;
  HMENU       second = CreatePopupMenu () ;
  HMENU       inner = CreatePopupMenu () ;

  AppendMenu (first, MF_STRING, 101, "a") ;
  AppendMenu (inner, MF_STRING, 104, "d") ;
  AppendMenu (second, MF_STRING, 102, "b") ;
  AppendMenu (second, MF_POPUP, (UINT_PTR) inner, "Inner") ;
  AppendMenu (menu, MF_STRING, 103, "c") ;
  AppendMenu (menu, MF_POPUP, (UINT_PTR) first, "First") ;
  AppendMenu (menu, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (menu, MF_POPUP, (UINT_PTR) second, "Second") ;

  CHECK (SubMenuWith (menu, 101) == first) ;
  CHECK (SubMenuWith (menu, 102) == second) ;
  CHECK (SubMenuWith (menu, 104) == second) ;       // the submenu of this menu that leads to it
  CHECK (SubMenuWith (second, 104) == inner) ;
  CHECK (SubMenuWith (menu, 103) == NULL) ;         // in the menu itself
  CHECK (SubMenuWith (menu, 999) == NULL) ;
  InsertMenu (menu, 0, MF_BYPOSITION | MF_STRING, 105, "e") ;
  CHECK (SubMenuWith (menu, 102) == second) ;
  DestroyMenu (menu) ;
}
