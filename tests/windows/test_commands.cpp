//******************************************************************************
///
/// @file tests/windows/test_commands.cpp
///
/// Tests of windows/pvcommands.cpp: the table of commands keeps to the rules of
/// the menus and has forgotten no command, and the menus made from it.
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
#include "cmedit/cscintilla_res.h"
#include "cmedit/keymap.h"
#include "resource.h"
#include "pvcommands.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

//------------------------------------------------------------------------------------------------------------------------
// helpers

const int Headings [] =
{
  CM_MENUFILE, CM_MENUEDIT, CM_MENUSEARCH, CM_MENUVIEW, CM_MENUINSERT, CM_MENURENDER, CM_MENUOPTIONS, CM_MENUTOOLS, CM_MENUWINDOW, CM_MENUHELP
} ;

const int Clicks [] = { CM_CLICKTEXT, CM_CLICKPANE, CM_CLICKTAB, CM_CLICKRENDER, CM_CLICKPICTURE, CM_CLICKTRAY } ;

const int Lists [] = { CM_LISTRECENT, CM_LISTOLDER, CM_LISTSIZES, CM_LISTINSERT, CM_LISTMACROS, CM_LISTTOOLS, CM_LISTEXTENSIONS, CM_LISTTABS } ;

std::string S (const char *s)
{
  return (s != NULL ? s : "(null)") ;
}

// the letter behind the "&" as a capital, 0 without one, -1 with more than one
int Letter (const std::string& Text)
{
  int found = 0 ;
  for (size_t i = 0 ; i + 1 < Text.size () ; i++)
  {
    if (Text [i] != '&')
      continue ;
    if (found != 0 || Text [i + 1] == '&')
      return (-1) ;
    found = toupper ((unsigned char) Text [i + 1]) ;
  }
  return (found) ;
}

bool IsEntry (const MenuRow& r)
{
  return (r.Kind == mrEntry || r.Kind == mrTick || r.Kind == mrBullet) ;
}

// The rows of one table, menu by menu: every heading, sub-menu and right-click menu with the rows that stand directly in
// it. The bar itself is the menu 0.
typedef std::map<int, std::vector<const MenuRow *>> MenusOfTable ;

MenusOfTable Menus (const std::vector<MenuRow>& Rows)
{
  MenusOfTable     menus ;
  std::vector<int> open (1, 0) ;

  for (const MenuRow& r : Rows)
  {
    if (r.Level < 0 || r.Level >= (int) open.size ())
      break ;
    open.resize (r.Level + 1) ;
    menus [open.back ()].push_back (&r) ;
    if (r.Kind == mrMenu)
      open.push_back (r.Id) ;
  }
  return (menus) ;
}

struct Item
{
  std::string Text ;
  int         Id ;
  HMENU       SubMenu ;
  UINT        Type ;
  UINT        State ;
} ;

Item ItemAt (HMENU Menu, int At, BOOL ByPosition = TRUE)
{
  char         text [512] = "" ;
  MENUITEMINFO info = { sizeof (info) } ;
  Item         item = { "(no such item)", -1, NULL, 0, 0 } ;

  info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_STRING | MIIM_SUBMENU ;
  info.dwTypeData = text ;
  info.cch = sizeof (text) ;
  if (GetMenuItemInfo (Menu, (UINT) At, ByPosition, &info))
    item = { text, (int) info.wID, info.hSubMenu, info.fType, info.fState } ;
  if ((item.State & MFS_GRAYED) != 0)
    item.State |= MFS_GRAYED ;                           // EnableMenuItem sets only one of its two bits
  return (item) ;
}

Item ItemOf (HMENU Menu, int Id)
{
  return (ItemAt (Menu, Id, FALSE)) ;
}

// a menu as text: "Start Rendering(2050) ---", the texts as they stand in it
std::string Listing (HMENU Menu)
{
  std::string s ;
  for (int i = 0 ; i < GetMenuItemCount (Menu) ; i++)
  {
    Item item = ItemAt (Menu, i) ;
    s += (item.Type & MFT_SEPARATOR) != 0 ? "---" : item.Text + "(" + std::to_string (item.Id) + ")" + ((item.State & MFS_GRAYED) != 0 ? " gray" : "") ;
    s += "\n" ;
  }
  return (s) ;
}

std::string NoKey (int)
{
  return ("") ;
}

//------------------------------------------------------------------------------------------------------------------------
// Every command of the menus of 3.8 beta 2 and of the new editor's first menus (the menu bar with an editor and with the
// messages in front, and the five right-click menus), and where it is now: the way through the bar, "list:" for an entry
// that is made while the program runs, "page:" for what is a setting and no entry of a menu.

#define ID(x) x, #x

const struct { int Id ; const char *Name ; const char *Place ; } Former [] =
{
  { ID (CM_COMMANDLINE),                "Render > Picture Settings" },
  { ID (CM_SOURCEFILE),                 "Render > Render Another File" },
  { ID (CM_FILERENDER),                 "Render > Start Rendering" },
  { ID (CM_FILEQUEUE),                  "Render > File Queue" },
  { ID (CM_CLEARQUEUE),                 "page: File Queue" },
  { ID (CM_CLEARMESSAGES),              "View > Clear Messages" },
  { ID (CM_SHOWMAINWINDOW),             "Window > Minimize to System Tray" },
  { ID (CM_RENDERSHOW),                 "Window > Render Window" },
  { ID (CM_RENDERPRIORITY_BACKGROUND),  "Render > Speed and Priority > Lowest" },
  { ID (CM_RENDERPRIORITY_LOW),         "Render > Speed and Priority > Low" },
  { ID (CM_RENDERPRIORITY_NORMAL),      "Render > Speed and Priority > Normal" },
  { ID (CM_RENDERPRIORITY_HIGH),        "Render > Speed and Priority > High" },
  { ID (CM_RENDERTHREADCOUNT),          "Render > Speed and Priority > Number of Threads" },
  { ID (CM_PREVENTSLEEP),               "Render > Speed and Priority > Keep the Computer Awake" },
  { ID (CM_RENDERACTIVE),               "page: Preferences, Render Window" },
  { ID (CM_RENDERABOVEMAIN),            "Window > Keep Render Window in Front" },
  { ID (CM_RENDERHIDE),                 "page: Preferences, Render Window" },
  { ID (CM_PRESERVERENDERBITMAP),       "page: Preferences, Render Window" },
  { ID (CM_RENDERAUTOCLOSE),            "Render > When a Render Ends > Close the Render Window" },
  { ID (CM_RENDERCLOSE),                "Window > Render Window" },
  { ID (CM_RENDERDRAGSELECTS),          "page: Preferences, Render Window" },
  { ID (CM_RENDERPLACEFIRST),           "page: Preferences, Render Window" },
  { ID (CM_RENDERPLACEEVERY),           "page: Preferences, Render Window" },
  { ID (CM_RENDERPLACELAST),            "page: Preferences, Render Window" },
  { ID (CM_RENDERSIDEAUTO),             "page: Preferences, Render Window" },
  { ID (CM_RENDERSIDELEFT),             "page: Preferences, Render Window" },
  { ID (CM_RENDERSIDERIGHT),            "page: Preferences, Render Window" },
  { ID (CM_RENDERPLACEOFFSET),          "page: Preferences, Render Window" },
  { ID (CM_RENDERFOLLOWMOVING),         "page: Preferences, Render Window" },
  { ID (CM_RENDERFOLLOWAFTER),          "page: Preferences, Render Window" },
  { ID (CM_RENDERFOLLOWNEVER),          "page: Preferences, Render Window" },
  { ID (CM_RENDERHDRAUTO),              "page: Preferences, Render Window" },
  { ID (CM_RENDERHDROFF),               "page: Preferences, Render Window" },
  { ID (CM_RENDERHDRMAX),               "page: Preferences, Render Window" },
  { ID (CM_RENDERHDR8),                 "page: Preferences, Render Window" },
  { ID (CM_RENDERHDR4),                 "page: Preferences, Render Window" },
  { ID (CM_RENDERHDR2),                 "page: Preferences, Render Window" },
  { ID (CM_UNDERLAYOFF),                "page: Picture Behind the Text; Preferences, Picture Behind the Text" },
  { ID (CM_UNDERLAYEDITOR),             "page: Picture Behind the Text; Preferences, Picture Behind the Text" },
  { ID (CM_UNDERLAYMESSAGES),           "page: Picture Behind the Text; Preferences, Picture Behind the Text" },
  { ID (CM_UNDERLAYBOTH),               "page: Picture Behind the Text; Preferences, Picture Behind the Text" },
  { ID (CM_UNDERLAYHIDEWINDOW),         "page: Picture Behind the Text; Preferences, Picture Behind the Text" },
  { ID (CM_UNDERLAYSETTINGS),           "View > Picture Behind the Text" },
  { ID (CM_FORCE8BITS),                 "page: Preferences, Render Window" },
  { ID (CM_FILEEXIT),                   "File > Exit" },
  { ID (CM_PANECOPY),                   "Edit > Copy" },
  { ID (CM_DUMPPANE),                   "View > Copy All Messages" },
  { ID (CM_PANESELECTALL),              "Edit > Select All" },
  { ID (CM_PANEFIND),                   "Search > Find" },
  { ID (CM_PANEFINDNEXT),               "Search > Find Next" },
  { ID (CM_PANEFINDPREVIOUS),           "Search > Find Previous" },
  { ID (CM_PANEFOLDALL),                "View > Folding > Fold All" },
  { ID (CM_PANEUNFOLDALL),              "View > Folding > Unfold All" },
  { ID (CM_PREFERENCES),                "Options > Preferences" },
  { ID (CM_RENDERPEEK),                 "View > Picture in Place of the Text" },
  { ID (CM_OPENPICTURE),                "File > Open Picture" },
  { ID (CM_DEMO),                       "Help > Show a Demo" },
  { ID (CM_BENCHMARK),                  "Tools > Benchmark (All Processors)" },
  { ID (CM_BENCHMARKONETHREAD),         "Tools > Benchmark (One Processor)" },
  { ID (CM_AUTORENDER),                 "page: File Queue; Preferences, Rendering" },
  { ID (CM_SYSTEMNOACTIVE),             "page: Preferences, Rendering" },
  { ID (CM_SHELLOUTWAIT),               "page: Preferences, Rendering" },
  { ID (CM_COMPLETION_NOTHING),         "Render > When a Render Ends > Do Nothing" },
  { ID (CM_COMPLETION_MESSAGE),         "Render > When a Render Ends > Show a Message" },
  { ID (CM_COMPLETION_EXIT),            "Render > When a Render Ends > Exit Program" },
  { ID (CM_RENDERSOUNDS),               "Render > When a Render Ends > Sounds" },
  { ID (CM_SINGLEINSTANCE),             "page: Preferences, General" },
  { ID (CM_USETOOLBAR),                 "View > Toolbar" },
  { ID (CM_USEEXTENSIONS),              "page: Preferences, Tools and Extensions" },
  { ID (CM_IO_NO_RESTRICTIONS),         "page: Preferences, Scene Permissions" },
  { ID (CM_IO_RESTRICT_WRITE),          "page: Preferences, Scene Permissions" },
  { ID (CM_IO_RESTRICT_READWRITE),      "page: Preferences, Scene Permissions" },
  { ID (CM_NO_SHELLOUTS),               "page: Preferences, Scene Permissions" },
  { ID (CM_DROPEDITOR),                 "page: Preferences, Opening and Saving" },
  { ID (CM_DROPRENDERER),               "page: Preferences, Opening and Saving" },
  { ID (CM_CHECKNEWVERSION),            "page: Preferences, General" },
  { ID (CM_SENDSYSTEMINFO),             "page: Preferences, General" },
  { ID (CM_CHECKUPDATENOW),             "Help > Check for Updates" },
  { ID (CM_ALLOWVIDEOCAPTURE),          "page: Preferences, Scene Permissions" },
  { ID (CM_FIRSTVIDEOSOURCE),           "page: Preferences, Scene Permissions" },
  { ID (CM_USETOOLTIPS),                "page: Preferences, General" },
  { ID (CM_RENDERINSERT),               "Tools > Rebuild the Insert Menu's Pictures" },
  { ID (CM_MESSAGEOPTIONS),             "Options > Messages" },
  { ID (CM_LOADTOOLMENU),               "Tools > Reload This Menu" },
  { ID (CM_HELPPOVWIN),                 "Help > Program Help" },
  { ID (CM_HELPBUGS),                   "Help > Report a Bug" },
  { ID (CM_GOPOVRAYORG),                "Help > Program Web Site" },
  { ID (CM_HELPCHANGES),                "Help > What's New in This Version" },
  { ID (CM_POVLEGAL),                   "Help > License" },
  { ID (CM_HELPABOUT),                  "Help > About Program" },
  { ID (CM_CUT),                        "Edit > Cut" },
  { ID (CM_COPY),                       "Edit > Copy" },
  { ID (CM_PASTE),                      "Edit > Paste" },
  { ID (CM_SELECTALL),                  "Edit > Select All" },
  { ID (CM_UNDO),                       "Edit > Undo" },
  { ID (CM_REDO),                       "Edit > Redo" },
  { ID (CM_COMMENTTOGGLE),              "Edit > Comment > Comment or Uncomment Lines" },
  { ID (CM_LINEDUPLICATE),              "Edit > Lines > Duplicate Line or Selection" },
  { ID (CM_TOGGLEBOOKMARK),             "Search > Bookmarks > Set or Remove Bookmark" },
  { ID (CM_FIRSTBOOKMARK),              "Search > Bookmarks > First" },
  { ID (CM_LASTBOOKMARK),               "Search > Bookmarks > Last" },
  { ID (CM_NEXTBOOKMARK),               "Search > Bookmarks > Next" },
  { ID (CM_PREVIOUSBOOKMARK),           "Search > Bookmarks > Previous" },
  { ID (CM_CLEARALLBOOKMARKS),          "Search > Bookmarks > Remove All" },
  { ID (CM_SAVE),                       "File > Save" },
  { ID (CM_SAVEAS),                     "File > Save As" },
  { ID (CM_SAVEALL),                    "File > Save All" },
  { ID (CM_OPENFILE),                   "File > Open" },
  { ID (CM_CLOSEFILE),                  "File > Close" },
  { ID (CM_PRINT),                      "File > Print" },
  { ID (CM_FIND),                       "Search > Find" },
  { ID (CM_REPLACE),                    "Search > Replace" },
  { ID (CM_FINDNEXT),                   "Search > Find Next" },
  { ID (CM_MATCHBRACE),                 "Search > Go to Matching Brace" },
  { ID (CM_GOTOLINE),                   "Search > Go to Line" },
  { ID (CM_INDENTSELECTION),            "Edit > Indent and Tabs > Indent" },
  { ID (CM_INDENTSELECTIONPREVIOUS),    "Edit > Indent and Tabs > Indent Like the Words of the Line Above" },
  { ID (CM_UNDENTSELECTION),            "Edit > Indent and Tabs > Unindent" },
  { ID (CM_UPPERCASESELECTION),         "Edit > Change Case > Upper Case" },
  { ID (CM_LOWERCASESELECTION),         "Edit > Change Case > Lower Case" },
  { ID (CM_SPACESTOTABS),               "Edit > Indent and Tabs > Spaces to Tabs" },
  { ID (CM_TABSTOSPACES),               "Edit > Indent and Tabs > Tabs to Spaces" },
  { ID (CM_TITLECASE),                  "Edit > Change Case > Title Case" },
  { ID (CM_INVERTCASE),                 "Edit > Change Case > Invert Case" },
  { ID (CM_TOGGLEFOLD),                 "View > Folding > Fold or Unfold This Block" },
  { ID (CM_FOLDALL),                    "View > Folding > Fold All" },
  { ID (CM_UNFOLDALL),                  "View > Folding > Unfold All" },
  { ID (CM_OPENFILEUNDERCURSOR),        "Search > Open Include File at the Caret" },
  { ID (CM_CLOSECURRENTFILE),           "File > Close" },
  { ID (CM_CONTEXTHELP),                "Help > Help on This Word" },
  { ID (CM_SHOWMESSAGES),               "View > Message Pane" },
  { ID (CM_PROPERTIES),                 "Options > Editing" },
  { ID (CM_NEWFILE),                    "File > New" },
  { ID (CM_CLOSEALLFILES),              "File > Close All" },
  { ID (CM_PAGESETUP),                  "File > Page Setup" },
  { ID (CM_EXIT),                       "File > Exit" },
  { ID (CM_DELETE),                     "Edit > Delete" },
  { ID (CM_SELECTWORD),                 "Edit > Select > Word" },
  { ID (CM_SELECTLINE),                 "Edit > Select > Line" },
  { ID (CM_SELECTTOBRACE),              "Edit > Select > To Matching Brace" },
  { ID (CM_SELECTBLOCK),                "Edit > Select > Enclosing { } Block" },
  { ID (CM_LINEDELETE),                 "Edit > Lines > Delete Line" },
  { ID (CM_LINEMOVEUP),                 "Edit > Lines > Move Up" },
  { ID (CM_LINEMOVEDOWN),               "Edit > Lines > Move Down" },
  { ID (CM_LINETRANSPOSE),              "Edit > Lines > Swap with the Line Above" },
  { ID (CM_LINEJOIN),                   "Edit > Lines > Join Lines" },
  { ID (CM_LINEBLANKABOVE),             "Edit > Lines > Insert Blank Line Above" },
  { ID (CM_LINEBLANKBELOW),             "Edit > Lines > Insert Blank Line Below" },
  { ID (CM_LINESORTASC),                "Edit > Lines > Sort A to Z" },
  { ID (CM_LINESORTDESC),               "Edit > Lines > Sort Z to A" },
  { ID (CM_LINEDEDUP),                  "Edit > Lines > Remove Duplicate Lines" },
  { ID (CM_LINEREMOVEBLANK),            "Edit > Lines > Remove Blank Lines" },
  { ID (CM_LINETRIMTRAILING),           "Edit > Lines > Remove Spaces at Line Ends" },
  { ID (CM_COMMENTBLOCK),               "Edit > Comment > Comment as Block" },
  { ID (CM_UNCOMMENT),                  "Edit > Comment > Remove Comment" },
  { ID (CM_EOLCRLF),                    "File > Unix Line Ends in This File" },
  { ID (CM_EOLLF),                      "File > Unix Line Ends in This File" },
  { ID (CM_INSERTDATETIME),             "Insert > Date and Time" },
  { ID (CM_INSERTFILENAME),             "Insert > File Name" },
  { ID (CM_INSERTFILEPATH),             "Insert > Full Path of This File" },
  { ID (CM_PREFERENCESDIALOG),          "Options > Preferences" },
  { ID (CM_FINDPREVIOUS),               "Search > Find Previous" },
  { ID (CM_FINDWORDNEXT),               "Search > Next Occurrence of Word" },
  { ID (CM_FINDWORDPREV),               "Search > Previous Occurrence of Word" },
  { ID (CM_MARKALL),                    "Search > Mark All Occurrences" },
  { ID (CM_CLEARMARKS),                 "Search > Clear Marks" },
  { ID (CM_SHOWWHITESPACE),             "View > Spaces and Tabs" },
  { ID (CM_SETREPEATCOUNT),             "Tools > Macros > Repeat Count" },
  { ID (CM_SETTABSIZE),                 "Edit > Indent and Tabs > Tab Size of This File" },
  { ID (CM_ZOOMIN),                     "View > Zoom In" },
  { ID (CM_ZOOMOUT),                    "View > Zoom Out" },
  { ID (CM_ZOOMRESET),                  "View > Reset Zoom" },
  { ID (CM_FOLDLEVEL1),                 "View > Folding > Fold to Level 1 (Outermost Blocks)" },
  { ID (CM_FOLDLEVEL2),                 "View > Folding > Fold to Level 2" },
  { ID (CM_FOLDLEVEL3),                 "View > Folding > Fold to Level 3" },
  { ID (CM_INDENTSTYLENONE),            "Edit > Indent and Tabs > No Auto-Indent in This File" },
  { ID (CM_INDENTSTYLELANGUAGE),        "Edit > Indent and Tabs > Auto-Indent by { } Blocks" },
  { ID (CM_INDENTSTYLECOPY),            "Edit > Indent and Tabs > Auto-Indent Like the Line Above" },
  { ID (CM_AUTOLOADERRORFILE),          "page: Preferences, Messages" },
  { ID (CM_SHOWPARSEMESSAGES),          "page: Preferences, Messages" },
  { ID (CM_AUTOSAVE),                   "page: Preferences, Opening and Saving" },
  { ID (CM_CREATEBACKUPS),              "page: Preferences, Opening and Saving" },
  { ID (CM_UNDOAFTERSAVE),              "page: Preferences, Opening and Saving" },
  { ID (CM_CURSORBEYONDEOL),            "page: Preferences, Editing" },
  { ID (CM_CONSTRAINCARET),             "page: Preferences, Editing" },
  { ID (CM_OVERLAYKEYWORDEXPANSION),    "page: Preferences, Editing" },
  { ID (CM_AUTORELOADNEVER),            "page: Preferences, Opening and Saving" },
  { ID (CM_AUTORELOADASK),              "page: Preferences, Opening and Saving" },
  { ID (CM_AUTORELOADALWAYS),           "page: Preferences, Opening and Saving" },
  { ID (CM_SCROLLNONE),                 "page: Preferences, Editor Display" },
  { ID (CM_SCROLLHORIZONTAL),           "page: Preferences, Editor Display" },
  { ID (CM_SCROLLVERTICAL),             "page: Preferences, Editor Display" },
  { ID (CM_SCROLLBOTH),                 "page: Preferences, Editor Display" },
  { ID (CM_CUSTOMCOLOURS),              "View > Color Scheme > Your Own Colors" },
  { ID (CM_BLACKONWHITE),               "View > Color Scheme > Black on White" },
  { ID (CM_WHITEONBLACK),               "View > Color Scheme > White on Black" },
  { ID (CM_BRACEHIGHLIGHT),             "page: Preferences, Editor Display" },
  { ID (CM_SHOWERRORTEXT),              "page: Preferences, Editor Display" },
  { ID (CM_LINENUMBERS),                "View > Line Numbers" },
  { ID (CM_FOLDMARGIN),                 "View > Folding > Fold Margin" },
  { ID (CM_CHANGEHISTORY),              "page: Preferences, Editor Display" },
  { ID (CM_HIGHLIGHTLINE),              "page: Preferences, Editor Display" },
  { ID (CM_HIGHLIGHTOCCURRENCES),       "page: Preferences, Editor Display" },
  { ID (CM_INDENTGUIDES),               "View > Indentation Guides" },
  { ID (CM_WORDWRAP),                   "View > Word Wrap" },
  { ID (CM_SHOWLINEENDS),               "View > Line Ends" },
  { ID (CM_COMPLETEIDENTIFIERS),        "page: Preferences, Editing" },
  { ID (CM_SYNTAXHIGHLIGHT),            "page: Preferences, Editor Display" },
  { ID (CM_BOOKMARKMARGIN),             "page: Preferences, Editor Display" },
  { ID (CM_RECORDMACRO),                "Tools > Macros > Record Macro" },
  { ID (CM_PLAYMACRO1),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO2),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO3),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO4),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO5),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO6),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO7),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO8),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO9),                 "list: Tools > Macros" },
  { ID (CM_PLAYMACRO10),                "list: Tools > Macros" },
  { ID (CM_PLAYLASTMACRO),              "Tools > Macros > Play Last Recording" },
  { ID (CM_KEYBINDINGS),                "Options > Keyboard" },
  { ID (CM_EDITINSERTMENU),             "Insert > Edit This Menu" },
  { ID (CM_CLOSEALLBUTTHIS),            "Window > Close All Other Tabs" },
  { ID (CM_SHIFTLEFT),                  "Window > Move Tab Left" },
  { ID (CM_SHIFTRIGHT),                 "Window > Move Tab Right" },
  { ID (CM_MULTILINETABS),              "Window > Tabs in Several Rows" },
} ;

// The commands that went, by number, because their names are gone from the program too.
const struct { int Id ; const char *Name ; const char *Reason ; } Gone [] =
{
  { 2250, "CM_TRANSPARENCY_NONE",     "no code showed this menu, and no code obeyed the command" },
  { 2251, "CM_TRANSPARENCY_10",       "no code showed this menu, and no code obeyed the command" },
  { 2252, "CM_TRANSPARENCY_20",       "no code showed this menu, and no code obeyed the command" },
  { 2253, "CM_TRANSPARENCY_30",       "no code showed this menu, and no code obeyed the command" },
  { 2254, "CM_TRANSPARENCY_40",       "no code showed this menu, and no code obeyed the command" },
  { 2255, "CM_TRANSPARENCY_50",       "no code showed this menu, and no code obeyed the command" },
  { 2256, "CM_TRANSPARENCY_60",       "no code showed this menu, and no code obeyed the command" },
  { 2257, "CM_TRANSPARENCY_70",       "no code showed this menu, and no code obeyed the command" },
  { 2258, "CM_TRANSPARENCY_80",       "no code showed this menu, and no code obeyed the command" },
  { 2259, "CM_TRANSPARENCY_90",       "no code showed this menu, and no code obeyed the command" },
  { 2930, "CM_FILEMENUHELP",          "Help On This Menu: F1 on an open menu shows the same page" },
  { 3295, "CM_FILEMENUHELP",          "Help On This Menu: F1 on an open menu shows the same page" },
  { 2931, "CM_EDITMENUHELP",          "Help On This Menu: F1 on an open menu shows the same page" },
  { 3615, "CM_EDITMENUHELP",          "Help On This Menu: F1 on an open menu shows the same page" },
  { 2935, "CM_RENDERMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 2936, "CM_OPTIONSMENUHELP",       "Help On This Menu: F1 on an open menu shows the same page" },
  { 2938, "CM_GUIEXTMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 2475, "CM_RW_SOURCE",             "Permit Read/Write in Current Directory: nothing in the program read it" },
  { 2945, "CM_HIDENEWUSERHELP",       "Hide New User Help hid only the entries Help On This Menu" },
  { 2937, "CM_TOOLSMENUHELP",         "Help On This Menu: F1 on an open menu shows the same page" },
  { 3480, "CM_SEARCHMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 3520, "CM_TEXTMENUHELP",          "Help On This Menu: F1 on an open menu shows the same page" },
  { 3610, "CM_EDITORMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 3800, "CM_INSERTMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 3300, "CM_WINDOWMENUHELP",        "Help On This Menu: F1 on an open menu shows the same page" },
  { 3390, "CM_SPLITHORIZONTALLY",     "the editor has no split view, and the command did nothing" },
  { 3395, "CM_SPLITVERTICALLY",       "the editor has no split view, and the command did nothing" },
  { 3980, "CM_OLDERFILES_DUMMYENTRY", "it kept the place of the list of older files, and was never seen" },
} ;

}

//------------------------------------------------------------------------------------------------------------------------
// the rules of the menus

TEST_GROUP (CommandTable)
{
  for (const std::vector<MenuRow> *table : { &BarRows (), &ClickRows () })
  {
    const bool bar = table == &BarRows () ;
    int        level = -1 ;
    MenuRowKind kind = mrMenu ;

    if (!CHECK (!table->empty ()))
      return ;
    for (const MenuRow& r : *table)
    {
      CHECK_CONTEXT ("%s, row %d, number %d, \"%s\"", bar ? "bar" : "right-click menus", (int) (&r - table->data ()), r.Id, r.Text != NULL ? r.Text : "") ;
      // one step inward at most, and only into a menu
      CHECK (r.Level >= 0 && r.Level <= level + 1) ;
      CHECK (r.Level <= level || kind == mrMenu) ;
      CHECK (r.Level > 0 || r.Kind == mrMenu) ;
      CHECK_EQ (r.Kind == mrLine, r.Id == 0) ;
      level = r.Level ;
      kind = r.Kind ;
      if (r.Kind == mrLine)
        continue ;

      std::string text = r.Text != NULL ? r.Text : CommandText (r.Id) ;
      std::string help = r.Help != NULL ? r.Help : CommandHelp (r.Id) ;
      CHECK (text != "") ;
      CHECK_EQ (text.find ("  "), std::string::npos) ;
      size_t dots = text.find ("...") ;
      CHECK (dots == std::string::npos || r.Text != NULL && text.find ('"') != std::string::npos || dots > 1 && dots == text.size () - 3 && text [dots - 1] == ' ') ;
      if (r.Level == 0 && !bar)
        continue ;                                       // the name of a right-click menu is for the reader of the table
      CHECK (help != "" && help.find ('&') == std::string::npos && help.find ("  ") == std::string::npos) ;
      CHECK (!help.empty () && help [help.size () - 1] == '.') ;
      CHECK (help.size () <= 130) ;                      // the status line at a common width of the window
      if (r.Kind == mrList)
        CHECK_EQ (Letter (text), 0) ;
      else
        CHECK (Letter (text) > 0) ;
    }
  }
}

// the bar has no number twice, a right-click menu neither, and what a right-click menu shares with the bar has its name
TEST_GROUP (CommandNumbers)
{
  std::map<int, const MenuRow *> bar ;
  std::set<int>                  own ;

  for (const MenuRow& r : BarRows ())
  {
    CHECK_CONTEXT ("number %d, \"%s\"", r.Id, S (r.Text).c_str ()) ;
    if (r.Kind == mrLine)
      continue ;
    CHECK (bar.find (r.Id) == bar.end ()) ;
    bar [r.Id] = &r ;
    CHECK_EQ (CommandInBar (r.Id), r.Id) ;
  }
  for (const auto& menu : Menus (ClickRows ()))
  {
    std::set<int> here ;
    for (const MenuRow *r : menu.second)
    {
      CHECK_CONTEXT ("right-click menu %d, number %d, \"%s\"", menu.first, r->Id, S (r->Text).c_str ()) ;
      if (r->Kind == mrLine)
        continue ;
      CHECK (here.insert (r->Id).second) ;
      if (r->Level == 0)
        continue ;
      if (bar.find (r->Id) == bar.end ())
      {
        // texts of its own at its first place
        CHECK (own.count (r->Id) != 0 || r->Text != NULL && r->Help != NULL) ;
        own.insert (r->Id) ;
        CHECK_EQ ((int) r->Kind, (int) mrEntry) ;
        continue ;
      }
      CHECK (r->Help == NULL && r->Words == NULL) ;
      if (r->Kind != mrBarMenu)
        CHECK_EQ ((int) r->Kind, (int) bar [r->Id]->Kind) ;
      else
        CHECK_EQ ((int) bar [r->Id]->Kind, (int) mrMenu) ;
      if (r->Text != NULL && r->Id != CM_OPENFILEUNDERCURSOR && r->Id != CM_SHOWMAINWINDOW)
      {
        std::string text = r->Text ;
        text.erase (std::remove (text.begin (), text.end (), '&'), text.end ()) ;
        if (text.size () > 4 && text.compare (text.size () - 4, 4, " ...") == 0)
          text.erase (text.size () - 4) ;
        CHECK_EQ (text, CommandName (r->Id)) ;
      }
    }
  }
}

// letters, length and lines of every menu
TEST_GROUP (CommandMenuRules)
{
  for (const std::vector<MenuRow> *table : { &BarRows (), &ClickRows () })
  {
    const bool bar = table == &BarRows () ;
    for (const auto& menu : Menus (*table))
    {
      std::map<int, std::string> letters ;
      int                        entries = 0 ;
      int                        lists = 0 ;

      if (menu.first == 0 && !bar)
        continue ;
      for (size_t i = 0 ; i < menu.second.size () ; i++)
      {
        const MenuRow *r = menu.second [i] ;
        std::string   text = r->Text != NULL ? r->Text : r->Kind == mrLine ? "" : CommandText (r->Id) ;

        CHECK_CONTEXT ("menu %d (%s), \"%s\"", menu.first, CommandPath (menu.first).c_str (), text.c_str ()) ;
        if (r->Kind == mrLine)
        {
          // a line stands between two groups
          CHECK (i > 0 && i + 1 < menu.second.size () && menu.second [i - 1]->Kind != mrLine) ;
          continue ;
        }
        if (r->Kind == mrList)
        {
          lists++ ;
          continue ;
        }
        entries++ ;
        CHECK_EQ (letters [Letter (text)], std::string ("")) ;
        letters [Letter (text)] = text ;
      }
      CHECK_CONTEXT ("menu %d (%s)", menu.first, CommandPath (menu.first).c_str ()) ;
      // the place of a list is found by counting the other rows of its menu
      CHECK (lists <= 1) ;
      CHECK (entries + lists > 0) ;
      CHECK (entries <= (bar ? 25 : 15)) ;
    }
  }
}

// a command that the menus had is still there, is a setting or has gone for a reason; none is forgotten
TEST_GROUP (CommandsFormer)
{
  std::set<int>         click ;
  std::set<std::string> pages ;

  for (const MenuRow& r : ClickRows ())
    click.insert (r.Id) ;
  for (int id = CM_FIRSTPREFSPAGE ; id <= CM_LASTPREFSPAGE ; id++)
    pages.insert (CommandName (id)) ;
  CHECK_EQ (pages.size (), (size_t) 17) ;

  for (const auto& f : Former)
  {
    std::string place = f.Place ;
    CHECK_CONTEXT ("%s", f.Name) ;
    if (place.compare (0, 6, "list: ") == 0)
    {
      CHECK (CommandPath (f.Id) == "") ;
      bool found = false ;
      for (int list : Lists)
        found = found || CommandPath (list).compare (0, place.size () - 6 + 3, place.substr (6) + " > ") == 0 ;
      CHECK (found) ;
    }
    else if (place.compare (0, 6, "page: ") == 0)
    {
      size_t comma = place.find ("Preferences, ") ;
      if (comma != std::string::npos)
        CHECK (pages.count (place.substr (comma + 13)) == 1) ;
      CHECK_EQ (CommandPath (f.Id), std::string ("")) ;
      CHECK (click.count (f.Id) == 0) ;
    }
    else
      CHECK_EQ (CommandPath (f.Id), place) ;
  }
  for (const auto& g : Gone)
  {
    CHECK_CONTEXT ("%s, %d", g.Name, g.Id) ;
    CHECK (*g.Reason != '\0') ;
    CHECK_EQ (CommandPath (g.Id), std::string ("")) ;
    CHECK_EQ (S (CommandText (g.Id)), std::string ("")) ;
    CHECK (click.count (g.Id) == 0) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// what stands behind a number

TEST_GROUP (CommandTexts)
{
  CHECK_EQ (S (CommandText (CM_STARTRENDER)), std::string ("&Start Rendering")) ;
  CHECK_EQ (CommandName (CM_STARTRENDER), std::string ("Start Rendering")) ;
  CHECK_EQ (CommandPath (CM_STARTRENDER), std::string ("Render > Start Rendering")) ;
  CHECK (S (CommandHelp (CM_STARTRENDER)) != "") ;
  CHECK (S (CommandWords (CM_STARTRENDER)) != "") ;
  CHECK_EQ (CommandName (CM_OPENFILE), std::string ("Open")) ;
  CHECK_EQ (CommandPath (CM_SMOOTHEDGES), std::string ("Render > Size and Quality > Smooth Edges")) ;
  CHECK_EQ (CommandPath (CM_MORESIZES), std::string ("Render > Size and Quality > More")) ;
  CHECK_EQ (CommandPath (CM_MENURENDER), std::string ("Render")) ;
  CHECK_EQ (CommandPath (CM_MENUSIZE), std::string ("Render > Size and Quality")) ;
  // the entry behind a sub-menu belongs to the menu, not to the sub-menu
  CHECK_EQ (CommandPath (CM_COMMANDLINE), std::string ("Render > Picture Settings")) ;
  CHECK_EQ (CommandPath (CM_EXIT), std::string ("File > Exit")) ;

  // only in a right-click menu: texts, but no way through the bar
  CHECK_EQ (CommandName (CM_PICTUREFIT), std::string ("Fit to the Screen")) ;
  CHECK (S (CommandHelp (CM_PICTUREFIT)) != "") ;
  CHECK_EQ (CommandPath (CM_PICTUREFIT), std::string ("")) ;
  CHECK_EQ (CommandInBar (CM_PICTUREFIT), CM_PICTUREFIT) ;

  // a number beside that of the bar, without and with texts of its own
  CHECK_EQ (CommandInBar (CM_FILESAVE), CM_SAVE) ;
  CHECK_EQ (S (CommandText (CM_FILESAVE)), std::string ("&Save")) ;
  CHECK_EQ (CommandPath (CM_FILESAVE), std::string ("File > Save")) ;
  CHECK_EQ (CommandInBar (CM_PROPERTIES), CM_PREFSEDITING) ;
  CHECK_EQ (CommandName (CM_PROPERTIES), std::string ("Editing Preferences")) ;
  CHECK_EQ (CommandPath (CM_PROPERTIES), std::string ("Options > Editing")) ;

  for (int id : { 0, -1, 1, 99999, (int) CM_FIRSTTOOL })
  {
    CHECK_CONTEXT ("number %d", id) ;
    CHECK_EQ (S (CommandText (id)), std::string ("")) ;
    CHECK_EQ (S (CommandHelp (id)), std::string ("")) ;
    CHECK_EQ (S (CommandWords (id)), std::string ("")) ;
    CHECK_EQ (CommandName (id), std::string ("")) ;
    CHECK_EQ (CommandPath (id), std::string ("")) ;
    CHECK_EQ (CommandInBar (id), id) ;
  }

  // the entries of a list have its sentence, and no text: that is made where the list is filled
  for (auto pair : { std::make_pair ((int) CM_FIRSTINSERTMENUITEM, (int) CM_LISTINSERT), std::make_pair ((int) CM_LASTINSERTMENUITEM, (int) CM_LISTINSERT),
                     std::make_pair (CM_FIRSTWINDOW + 3, (int) CM_LISTTABS), std::make_pair ((int) CM_PLAYMACRO1, (int) CM_LISTMACROS),
                     std::make_pair ((int) CM_PLAYMACRO10, (int) CM_LISTMACROS), std::make_pair ((int) CM_FIRSTSIZE, (int) CM_LISTSIZES),
                     std::make_pair ((int) CM_LASTSIZE, (int) CM_LISTSIZES) })
  {
    CHECK_CONTEXT ("entry %d of list %d", pair.first, pair.second) ;
    CHECK (S (CommandHelp (pair.second)) != "") ;
    CHECK_EQ (S (CommandHelp (pair.first)), S (CommandHelp (pair.second))) ;
    CHECK_EQ (S (CommandText (pair.first)), std::string ("")) ;
  }

  // the heading that something stands below
  CHECK_CONTEXT ("") ;
  CHECK_EQ (CommandHeading (CM_SMOOTHEDGES), CM_MENURENDER) ;
  CHECK_EQ (CommandHeading (CM_MENUSIZE), CM_MENURENDER) ;
  CHECK_EQ (CommandHeading (CM_LISTSIZES), CM_MENURENDER) ;
  CHECK_EQ (CommandHeading (CM_MENUHELP), CM_MENUHELP) ;
  CHECK_EQ (CommandHeading (CM_NEWFILE), CM_MENUFILE) ;
  CHECK_EQ (CommandHeading (CM_FILENEW), CM_MENUFILE) ;
  CHECK_EQ (CommandHeading (CM_PICTUREFIT), 0) ;
  CHECK_EQ (CommandHeading (0), 0) ;

  // the page of the help about the menu that is open
  CHECK_EQ (S (MenuHelpKeyword (CM_MENURENDER)), std::string ("Render Menu")) ;
  CHECK_EQ (S (MenuHelpKeyword (CM_MENUPRIORITY)), std::string ("Render Menu")) ;
  CHECK_EQ (S (MenuHelpKeyword (CM_FOLDALL)), std::string ("Editor Menu")) ;
  CHECK_EQ (S (MenuHelpKeyword (CM_CLICKRENDER)), std::string ("Render Window Menu")) ;
  CHECK_EQ (S (MenuHelpKeyword (CM_MENUHELP)), std::string ("welcome")) ;
  CHECK_EQ (S (MenuHelpKeyword (0)), std::string ("welcome")) ;
  for (int id : Clicks)
  {
    CHECK_CONTEXT ("menu %d", id) ;
    CHECK (S (MenuHelpKeyword (id)) != "welcome") ;
  }

  // the tip of a button: the name, and the key of the bar's entry
  CHECK_CONTEXT ("") ;
  auto key = [] (int Id) { return (std::string (Id == CM_STARTRENDER ? "F5" : Id == CM_FILERENDER ? "Alt+G" : "")) ; } ;
  CHECK_EQ (CommandTip (CM_FILERENDER, key), std::string ("Start Rendering (F5)")) ;
  CHECK_EQ (CommandTip (CM_FILEOPEN, key), std::string ("Open")) ;
  CHECK_EQ (CommandTip (CM_RENDERCLOSE, key), std::string ("Render Window")) ;
  CHECK_EQ (CommandTip (99999, [] (int) { return (std::string ("F5")) ; }), std::string ("")) ;

  // the pages of the Preferences, in the order of their numbers
  std::string pages ;
  for (int id = CM_FIRSTPREFSPAGE ; id <= CM_LASTPREFSPAGE ; id++)
    pages += CommandName (id) + "; " ;
  CHECK_CONTEXT ("") ;
  CHECK_EQ (pages, std::string ("General; Keyboard; Settings Files; Editing; Editor Display; Fonts and Colors; Opening and Saving; Macros; Printing; "
                                "Rendering; When a Render Ends; Render Window; Picture Behind the Text; Messages; Include Folders; Scene Permissions; "
                                "Tools and Extensions; ")) ;

  // what a search goes through: every entry once, no menus, lines or lists
  std::vector<int> commands = CommandsInBar () ;
  size_t           entries = 0 ;
  for (const MenuRow& r : BarRows ())
    entries += IsEntry (r) ? 1 : 0 ;
  CHECK_EQ (commands.size (), entries) ;
  CHECK (commands.size () > 150) ;
  CHECK_EQ (commands.front (), CM_NEWFILE) ;
  CHECK_EQ (commands.back (), CM_HELPABOUT) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the menus

TEST_GROUP (CommandMenus)
{
  HMENU        bar = MakeMenuBar () ;
  MenusOfTable menus = Menus (BarRows ()) ;

  if (!CHECK (bar != NULL))
    return ;
  CHECK_EQ (GetMenuItemCount (bar), (int) (sizeof (Headings) / sizeof (Headings [0]))) ;
  for (size_t i = 0 ; i < sizeof (Headings) / sizeof (Headings [0]) ; i++)
    CHECK_EQ (ItemAt (bar, (int) i).Id, Headings [i]) ;

  for (const auto& menu : menus)
  {
    HMENU h = menu.first == 0 ? bar : FindMenu (bar, menu.first) ;
    CHECK_CONTEXT ("menu %d (%s)", menu.first, CommandPath (menu.first).c_str ()) ;
    if (!CHECK (h != NULL))
      continue ;
    CHECK_EQ (MenuNumber (bar, h), menu.first) ;
    CHECK_EQ (GetMenuItemCount (h), (int) menu.second.size ()) ;
    for (size_t i = 0 ; i < menu.second.size () ; i++)
    {
      const MenuRow *r = menu.second [i] ;
      Item          item = ItemAt (h, (int) i) ;
      CHECK_CONTEXT ("menu %d (%s), entry %d", menu.first, CommandPath (menu.first).c_str (), (int) i) ;
      if (r->Kind == mrLine)
      {
        CHECK ((item.Type & MFT_SEPARATOR) != 0) ;
        continue ;
      }
      CHECK_EQ (item.Text, S (r->Text)) ;
      CHECK_EQ (item.Id, r->Id) ;
      CHECK_EQ (item.SubMenu != NULL, r->Kind == mrMenu) ;
      CHECK_EQ ((item.Type & MFT_RADIOCHECK) != 0, r->Kind == mrBullet) ;
      CHECK_EQ (item.State, (UINT) (r->Kind == mrList ? MFS_GRAYED : 0)) ;
      // everything is found by its number, a sub-menu too, from the bar
      CHECK_EQ (ItemOf (bar, r->Id).Text, S (r->Text)) ;
    }
  }

  // what Windows' own functions do with the number of a sub-menu
  CHECK_CONTEXT ("") ;
  CHECK_EQ ((int) EnableMenuItem (bar, CM_MENUOLDERFILES, MF_BYCOMMAND | MF_GRAYED), (int) MF_ENABLED) ;
  CHECK_EQ (ItemOf (bar, CM_MENUOLDERFILES).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, CM_LISTOLDER).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, CM_LISTRECENT).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, CM_EXIT).State, (UINT) 0) ;

  CHECK (FindMenu (bar, 0) == NULL) ;
  CHECK (FindMenu (bar, CM_CUT) == NULL) ;
  CHECK (FindMenu (bar, 99999) == NULL) ;
  CHECK (FindMenu (NULL, CM_MENUFILE) == NULL) ;
  CHECK_EQ (MenuNumber (bar, bar), 0) ;
  CHECK_EQ (MenuNumber (bar, NULL), 0) ;

  // what WM_MENUSELECT is about: an entry by its number, a heading and a sub-menu by its place, and nothing at the end
  HMENU size = FindMenu (bar, CM_MENUSIZE) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (CM_CUT, MF_HILITE), (LPARAM) FindMenu (bar, CM_MENUEDIT)), CM_CUT) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (CM_SMOOTHEDGES, MF_HILITE | MF_GRAYED), (LPARAM) size), CM_SMOOTHEDGES) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (2, MF_HILITE | MF_POPUP), (LPARAM) bar), CM_MENUSEARCH) ;
  for (int i = 0 ; i < GetMenuItemCount (FindMenu (bar, CM_MENURENDER)) ; i++)
    if (GetSubMenu (FindMenu (bar, CM_MENURENDER), i) == size)
      CHECK_EQ (HighlightedNumber (MAKEWPARAM (i, MF_HILITE | MF_POPUP), (LPARAM) FindMenu (bar, CM_MENURENDER)), CM_MENUSIZE) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (0, 0xFFFF), 0), 0) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (77, MF_POPUP), (LPARAM) bar), 0) ;
  CHECK_EQ (HighlightedNumber (MAKEWPARAM (0, MF_POPUP | MF_SYSMENU), 0), 0) ;
  DestroyMenu (bar) ;
}

TEST_GROUP (CommandKeysInMenus)
{
  HMENU bar = MakeMenuBar () ;

  CheckMenuItem (bar, CM_USETOOLBAR, MF_BYCOMMAND | MF_CHECKED) ;
  EnableMenuItem (bar, CM_UNDO, MF_BYCOMMAND | MF_GRAYED) ;
  SetMenuKeys (bar, [] (int Id) { return (std::string (Id == CM_UNDO ? "Ctrl+Z" : Id == CM_STARTRENDER ? "F5" : "")) ; }) ;
  CHECK_EQ (ItemOf (bar, CM_UNDO).Text, std::string ("&Undo\tCtrl+Z")) ;
  CHECK_EQ (ItemOf (bar, CM_UNDO).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, CM_STARTRENDER).Text, std::string ("&Start Rendering\tF5")) ;
  CHECK_EQ (ItemOf (bar, CM_REDO).Text, std::string ("&Redo")) ;
  CHECK_EQ (ItemOf (bar, CM_USETOOLBAR).State, (UINT) MFS_CHECKED) ;
  CHECK_EQ (ItemOf (bar, CM_MENUEDIT).Text, std::string ("&Edit")) ;
  // a key that was taken away goes from the menu
  SetMenuKeys (bar, [] (int Id) { return (std::string (Id == CM_REDO ? "Ctrl+Y" : "")) ; }) ;
  CHECK_EQ (ItemOf (bar, CM_UNDO).Text, std::string ("&Undo")) ;
  CHECK_EQ (ItemOf (bar, CM_REDO).Text, std::string ("&Redo\tCtrl+Y")) ;
  DestroyMenu (bar) ;
}

TEST_GROUP (CommandLists)
{
  HMENU bar = MakeMenuBar () ;

  for (int list : Lists)
  {
    HMENU       menu = NULL ;
    std::string empty ;
    std::string before ;
    std::string after ;

    CHECK_CONTEXT ("list %d", list) ;
    for (const auto& m : Menus (BarRows ()))
      for (const MenuRow *r : m.second)
        if (r->Id == list)
          menu = FindMenu (bar, m.first) ;
    if (!CHECK (menu != NULL))
      continue ;
    empty = Listing (menu) ;
    std::string placeholder = std::string (CommandText (list)) + "(" + std::to_string (list) + ") gray\n" ;
    size_t at = empty.find (placeholder) ;
    if (!CHECK (at != std::string::npos))
      continue ;
    before = empty.substr (0, at) ;
    after = empty.substr (at + placeholder.size ()) ;

    SetMenuList (bar, list, { { "&1. a", 5001, NULL, 0, 0 }, { "b", 5002, NULL, 0, MFS_GRAYED } }) ;
    CHECK_EQ (Listing (menu), before + "&1. a(5001)\nb(5002) gray\n" + after) ;
    SetMenuList (bar, list, { { "c", 5003, NULL, 0, 0 } }) ;
    CHECK_EQ (Listing (menu), before + "c(5003)\n" + after) ;

    // a sub-menu goes with its entry; it has the number of the list, or its own
    HMENU sub = CreatePopupMenu () ;
    HMENU own = CreatePopupMenu () ;
    AppendMenu (sub, MF_STRING, 5011, "inside") ;
    SetMenuList (bar, list, { { "d", 0, sub, MFT_MENUBARBREAK, 0 }, { "e", 5005, own, 0, 0 } }) ;
    CHECK_EQ (Listing (menu), before + "d(" + std::to_string (list) + ")\ne(5005)\n" + after) ;
    CHECK (FindMenu (bar, list) == sub) ;
    CHECK ((ItemOf (bar, list).Type & MFT_MENUBARBREAK) != 0) ;
    CHECK_EQ (ItemOf (bar, 5011).Text, std::string ("inside")) ;

    std::vector<MenuListEntry> many ;
    std::string                expected ;
    for (int i = 0 ; i < 40 ; i++)
    {
      many.push_back ({ "n" + std::to_string (i), 5100 + i, NULL, 0, 0 }) ;
      expected += "n" + std::to_string (i) + "(" + std::to_string (5100 + i) + ")\n" ;
    }
    SetMenuList (bar, list, many) ;
    CHECK_EQ (Listing (menu), before + expected + after) ;
    CHECK (!IsMenu (sub) && !IsMenu (own)) ;
    SetMenuList (bar, list, {}) ;
    CHECK_EQ (Listing (menu), empty) ;
    SetMenuList (bar, list, {}) ;
    CHECK_EQ (Listing (menu), empty) ;
  }
  CHECK_CONTEXT ("") ;
  // nothing happens for a number that is no list
  std::string file = Listing (FindMenu (bar, CM_MENUFILE)) ;
  SetMenuList (bar, CM_NEWFILE, { { "x", 1, NULL, 0, 0 } }) ;
  SetMenuList (bar, 0, { { "x", 1, NULL, 0, 0 } }) ;
  SetMenuList (NULL, CM_LISTRECENT, { { "x", 1, NULL, 0, 0 } }) ;
  CHECK_EQ (Listing (FindMenu (bar, CM_MENUFILE)), file) ;
  DestroyMenu (bar) ;
}

// a menu made elsewhere becomes a list, and a list goes gray as a whole
TEST_GROUP (CommandListsTaken)
{
  HMENU bar = MakeMenuBar () ;
  HMENU made = CreatePopupMenu () ;
  HMENU sub = CreatePopupMenu () ;
  HMENU nothing = CreatePopupMenu () ;
  HMENU insert = FindMenu (bar, CM_MENUINSERT) ;

  AppendMenu (sub, MF_STRING, 21001, "Sphere") ;
  AppendMenu (made, MF_POPUP, (UINT_PTR) sub, "Shapes && more") ;
  AppendMenu (made, MF_POPUP | MF_MENUBARBREAK, (UINT_PTR) nothing, "Nothing") ;
  EnableMenuItem (made, 1, MF_BYPOSITION | MF_GRAYED) ;
  AppendMenu (made, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (made, MF_STRING, 21002, "Light") ;
  AppendMenu (made, MF_STRING, 21003, std::string (300, 'x').c_str ()) ;

  std::vector<MenuListEntry> entries = TakeMenuEntries (made) ;
  CHECK (!IsMenu (made) && IsMenu (sub) && IsMenu (nothing)) ;
  if (!CHECK_EQ (entries.size (), (size_t) 5))
    return ;
  CHECK (entries [0].Text == "Shapes && more" && entries [0].Id == 0 && entries [0].SubMenu == sub) ;
  CHECK (entries [1].SubMenu == nothing && (entries [1].Type & MFT_MENUBARBREAK) != 0) ;
  CHECK ((entries [2].Type & MFT_SEPARATOR) != 0) ;
  CHECK (entries [3].Text == "Light" && entries [3].Id == 21002 && entries [3].SubMenu == NULL) ;
  CHECK_EQ (entries [4].Text, std::string (300, 'x')) ;

  SetMenuList (bar, CM_LISTINSERT, entries) ;
  std::string on = Listing (insert) ;
  std::string start = "Shapes && more(2733)\nNothing(2733) gray\n" ;
  CHECK_EQ (on.substr (0, start.size ()), start) ;
  CHECK_EQ (ItemOf (bar, 21001).Text, std::string ("Sphere")) ;

  EnableMenuList (bar, CM_LISTINSERT, false) ;
  CHECK_EQ (ItemAt (insert, 0).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, 21002).State, (UINT) MFS_GRAYED) ;
  CHECK_EQ (ItemOf (bar, CM_INSERTDATETIME).State, (UINT) 0) ;
  CHECK_EQ (ItemOf (bar, CM_EDITINSERTMENU).State, (UINT) 0) ;
  // back on: all but the sub-menu with nothing in it
  EnableMenuList (bar, CM_LISTINSERT, true) ;
  CHECK_EQ (Listing (insert), on) ;

  // the line of an empty list never leads anywhere
  SetMenuList (bar, CM_LISTINSERT, TakeMenuEntries (CreatePopupMenu ())) ;
  EnableMenuList (bar, CM_LISTINSERT, true) ;
  CHECK_EQ (ItemOf (bar, CM_LISTINSERT).State, (UINT) MFS_GRAYED) ;
  EnableMenuList (bar, CM_CUT, false) ;
  EnableMenuList (NULL, CM_LISTINSERT, false) ;
  CHECK_EQ (ItemOf (bar, CM_CUT).State, (UINT) 0) ;
  DestroyMenu (bar) ;
}

TEST_GROUP (CommandClickMenus)
{
  HMENU bar = MakeMenuBar () ;

  EnableMenuItem (bar, CM_STOPRENDER, MF_BYCOMMAND | MF_GRAYED) ;
  CheckMenuItem (bar, CM_RENDERSLEEP, MF_BYCOMMAND | MF_CHECKED) ;
  CheckMenuRadioItem (bar, CM_RENDERPRIORITY_BACKGROUND, CM_RENDERPRIORITY_HIGH, CM_RENDERPRIORITY_LOW, MF_BYCOMMAND) ;
  for (int id : Clicks)
  {
    HMENU menu = MakeClickMenu (id, bar, [] (int Id) { return (std::string (Id == CM_STARTRENDER ? "F5" : Id == CM_PICTUREZOOMIN ? "wrong" : "")) ; }) ;
    std::vector<const MenuRow *> rows = Menus (ClickRows ()) [id] ;

    CHECK_CONTEXT ("menu %d", id) ;
    if (!CHECK (menu != NULL) || !CHECK_EQ (GetMenuItemCount (menu), (int) rows.size ()))
      continue ;
    for (size_t i = 0 ; i < rows.size () ; i++)
    {
      Item        item = ItemAt (menu, (int) i) ;
      std::string text = rows [i]->Text != NULL ? rows [i]->Text : CommandText (rows [i]->Id) ;

      CHECK_CONTEXT ("menu %d, entry %d, \"%s\"", id, (int) i, text.c_str ()) ;
      if (rows [i]->Kind == mrLine)
      {
        CHECK ((item.Type & MFT_SEPARATOR) != 0) ;
        continue ;
      }
      if (rows [i]->Key != NULL)
        text += std::string ("\t") + rows [i]->Key ;
      else if (rows [i]->Id == CM_STARTRENDER)
        text += "\tF5" ;
      CHECK_EQ (item.Text, text) ;
      CHECK_EQ (item.Id, rows [i]->Id) ;
      CHECK_EQ (item.State, (UINT) (item.Id == CM_STOPRENDER ? MFS_GRAYED : item.Id == CM_RENDERSLEEP ? MFS_CHECKED : 0)) ;
      CHECK (item.SubMenu == (rows [i]->Kind == mrBarMenu ? FindMenu (bar, item.Id) : NULL)) ;
    }
    // F1 in it asks for the page about this menu, and in one of its sub-menus for that of the bar's
    CHECK_CONTEXT ("menu %d", id) ;
    CHECK_EQ (MenuNumber (bar, menu), id) ;
    DestroyClickMenu (menu) ;
    CHECK (!IsMenu (menu)) ;
  }
  CHECK_EQ (MenuNumber (bar, FindMenu (bar, CM_MENUPRIORITY)), CM_MENUPRIORITY) ;
  // the sub-menus of the bar are still there, and as they were
  CHECK_CONTEXT ("") ;
  CHECK_EQ (ItemOf (bar, CM_RENDERPRIORITY_LOW).State, (UINT) MFS_CHECKED) ;
  CHECK (IsMenu (FindMenu (bar, CM_MENUINSERT)) != FALSE) ;
  CHECK_EQ (ItemOf (bar, CM_EDITINSERTMENU).Id, CM_EDITINSERTMENU) ;
  // a number that is no right-click menu makes none
  CHECK (MakeClickMenu (CM_MENUFILE, bar, NoKey) == NULL) ;
  CHECK (MakeClickMenu (CM_CUT, bar, NoKey) == NULL) ;
  CHECK (MakeClickMenu (0, bar, NoKey) == NULL) ;
  DestroyMenu (bar) ;
}

// What belongs to the place that was clicked: an entry gets its own text and its own state, or it goes, and with it the
// lines that would stand first, last or twice
TEST_GROUP (CommandClickPlace)
{
  HMENU bar = MakeMenuBar () ;
  HMENU menu = MakeClickMenu (CM_CLICKPANE, bar, NoKey) ;
  int   count = GetMenuItemCount (menu) ;

  SetClickEntry (menu, CM_PANEGOTO, true, "&Go to \"a && b.pov\" Line 3") ;
  SetClickEntry (menu, CM_PANEFOLDER, false) ;
  CHECK_EQ (ItemOf (menu, CM_PANEGOTO).Text, std::string ("&Go to \"a && b.pov\" Line 3")) ;
  CHECK_EQ (ItemOf (menu, CM_PANEGOTO).State, (UINT) 0) ;
  CHECK_EQ (ItemOf (menu, CM_PANEFOLDER).Text, S (CommandText (CM_PANEFOLDER))) ;
  CHECK_EQ (ItemOf (menu, CM_PANEFOLDER).State, (UINT) MFS_GRAYED) ;
  SetClickEntry (menu, CM_PANEFOLDER, true) ;
  CHECK_EQ (ItemOf (menu, CM_PANEFOLDER).State, (UINT) 0) ;

  // an entry that this menu does not have
  SetClickEntry (menu, CM_SAVE, false, "wrong") ;
  RemoveClickEntries (menu, { CM_SAVE }) ;
  RemoveClickEntries (menu, {}) ;
  CHECK_EQ (GetMenuItemCount (menu), count) ;

  // the first ones, some in the middle, the last ones, all
  RemoveClickEntries (menu, { CM_PANEGOTO, CM_PANEFOLDER, CM_PANENAME, CM_PANEPATH }) ;
  CHECK_EQ (GetMenuItemCount (menu), count - 5) ;
  CHECK_EQ (ItemAt (menu, 0).Id, CM_PANECOPY) ;
  RemoveClickEntries (menu, { CM_PANEUNFOLDALL, CM_PANEFOLDALL }) ;
  CHECK_EQ (GetMenuItemCount (menu), count - 8) ;
  CHECK ((ItemAt (menu, 3).Type & MFT_SEPARATOR) != 0) ;
  CHECK_EQ (ItemAt (menu, 4).Id, CM_CLEARMESSAGES) ;
  RemoveClickEntries (menu, { CM_CLEARMESSAGES, CM_DUMPPANE, CM_MESSAGEOPTIONS }) ;
  CHECK_EQ (GetMenuItemCount (menu), 3) ;
  CHECK_EQ (ItemAt (menu, 2).Id, CM_PANEFIND) ;
  RemoveClickEntries (menu, { CM_PANECOPY, CM_PANESELECTALL, CM_PANEFIND }) ;
  CHECK_EQ (GetMenuItemCount (menu), 0) ;
  DestroyClickMenu (menu) ;

  // a tick stays when an entry is grayed, and so does the key when it keeps its text
  CheckMenuItem (bar, CM_RENDERSLEEP, MF_BYCOMMAND | MF_CHECKED) ;
  menu = MakeClickMenu (CM_CLICKRENDER, bar, [] (int) { return (std::string ("F5")) ; }) ;
  SetClickEntry (menu, CM_RENDERSLEEP, false) ;
  CHECK_EQ (ItemOf (menu, CM_RENDERSLEEP).State, (UINT) (MFS_GRAYED | MFS_CHECKED)) ;
  CHECK_EQ (ItemOf (menu, CM_RENDERSLEEP).Text, CommandText (CM_RENDERSLEEP) + std::string ("\tF5")) ;
  DestroyClickMenu (menu) ;
  DestroyMenu (bar) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Alt with the letter of a heading opens its menu, unless the program or the editor uses that key: no key set may

TEST_GROUP (CommandBarLetters)
{
  HMENU bar = MakeMenuBar () ;

  CHECK_EQ (MenuBarMnemonics (bar), std::string ("FFile\nEEdit\nASearch\nVView\nIInsert\nRRender\nOOptions\nTTools\nWWindow\nHHelp\n")) ;
  KeymapSetMenuBar (MenuBarMnemonics (bar)) ;
  for (int set = 0 ; set < ksCount ; set++)
  {
    KeyMapVector map ;
    KeymapSetDefaultsFor (set, map) ;
    CHECK (map.size () > 50) ;
    for (const KeyBinding& key : map)
    {
      CHECK_CONTEXT ("key set %s: %s for %s", KeySetNames [set].Name, KeyToString (key.Mods, key.Vk).c_str (), EditCommands [key.Command].Name) ;
      CHECK_EQ (MenuForMnemonic (key.Mods, key.Vk), std::string ("")) ;
    }
  }
  KeymapSetMenuBar ("") ;
  DestroyMenu (bar) ;
}
