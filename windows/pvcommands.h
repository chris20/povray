//******************************************************************************
///
/// @file windows/pvcommands.h
///
/// The one table of the program's commands: what each is called, what it does in
/// one sentence, by which words it is found, and where it stands in the menus. The
/// menu bar and the right-click menus are made from it. Pure Win32 and no window,
/// so that the editor and the tests can use it too.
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

#ifndef POVRAY_WINDOWS_PVCOMMANDS_H
#define POVRAY_WINDOWS_PVCOMMANDS_H

#include <windows.h>

#include <functional>
#include <string>
#include <vector>

// To add a command: give it a number (below, or in resource.h), a row in pvcommands.cpp, and a row
// at the end of the key table in cmedit/keymap.cpp, so that it can be given a key. Its menu, its help line, its tip and
// its place in the list of keys follow from the table. The tests hold the table to the rules of the menus: a menu
// never changes (what cannot be used is gray), a name never changes, a tick or a bullet stands only for something that
// is on or off, the letters behind the "&" are unique in a menu, and no menu is longer than 25 entries.

// Numbers 2700 to 2799. Every heading, sub-menu and list has one too: that is how the program finds them.

// the headings of the bar
#define CM_MENUFILE                     2700
#define CM_MENUEDIT                     2701
#define CM_MENUSEARCH                   2702
#define CM_MENUVIEW                     2703
#define CM_MENUINSERT                   2704
#define CM_MENURENDER                   2705
#define CM_MENUOPTIONS                  2706
#define CM_MENUTOOLS                    2707
#define CM_MENUWINDOW                   2708
#define CM_MENUHELP                     2709

// its sub-menus
#define CM_MENUOLDERFILES               2710
#define CM_MENUSELECT                   2711
#define CM_MENUCOMMENT                  2712
#define CM_MENULINES                    2713
#define CM_MENUINDENT                   2714
#define CM_MENUCASE                     2715
#define CM_MENUBOOKMARKS                2716
#define CM_MENUFOLDING                  2717
#define CM_MENUCOLORS                   2718
#define CM_MENUSIZE                     2719
#define CM_MENURENDEREND                2720
#define CM_MENUPRIORITY                 2721
#define CM_MENUMACROS                   2722
#define CM_MENUEXTENSIONS               2723

// the right-click menus: of the text, the message pane, a tab, the render window, the window of a picture file, and the
// icon beside the clock
#define CM_CLICKTEXT                    2724
#define CM_CLICKPANE                    2725
#define CM_CLICKTAB                     2726
#define CM_CLICKRENDER                  2727
#define CM_CLICKPICTURE                 2728
#define CM_CLICKTRAY                    2729

// the lists, whose entries are put in while the program runs
#define CM_LISTRECENT                   2730
#define CM_LISTOLDER                    2731
#define CM_LISTSIZES                    2732
#define CM_LISTINSERT                   2733
#define CM_LISTMACROS                   2734
#define CM_LISTTOOLS                    2735
#define CM_LISTEXTENSIONS               2736
#define CM_LISTTABS                     2737

// the pages of the Preferences, in their order (pvprefs.h)
#define CM_FIRSTPREFSPAGE               2740
#define CM_PREFSGENERAL                 2740
#define CM_PREFSKEYBOARD                2741
#define CM_PREFSFILES                   2742
#define CM_PREFSEDITING                 2743
#define CM_PREFSDISPLAY                 2744
#define CM_PREFSCOLORS                  2745
#define CM_PREFSSAVING                  2746
#define CM_PREFSMACROS                  2747
#define CM_PREFSPRINTING                2748
#define CM_PREFSRENDERING               2749
#define CM_PREFSRENDEREND               2750
#define CM_PREFSRENDERWINDOW            2751
#define CM_PREFSUNDERLAY                2752
#define CM_PREFSMESSAGES                2753
#define CM_PREFSINCLUDE                 2754
#define CM_PREFSPERMISSIONS             2755
#define CM_PREFSTOOLS                   2756
#define CM_LASTPREFSPAGE                2756

// commands
#define CM_SAMPLESCENE                  2760
#define CM_SHOWLASTPICTURE              2761
#define CM_SHOWFILEINFOLDER             2762
#define CM_COPYFILEPATH                 2763
#define CM_CONTINUERENDER               2764
#define CM_SMOOTHEDGES                  2765
#define CM_SELECTAREA                   2766
#define CM_ANIMATION                    2767
#define CM_RENDERWINDOW                 2768    // shows or closes it, whichever is right
#define CM_UNIXLINEENDS                 2769    // LF or CR LF, whichever the file does not have
#define CM_HDRDISPLAY                   2770
#define CM_RENDERWINSETTINGS            2771
#define CM_MORESIZES                    2772
#define CM_MANAGEMACROS                 2773
#define CM_PANEGOTO                     2774
#define CM_PANEFOLDER                   2775
#define CM_PANENAME                     2776
#define CM_PANEPATH                     2777
#define CM_FINDCOMMAND                  2778    // a command or a setting, by words (pvfind.h)
#define CM_FIRSTSIZE                    2780    // the entries of CM_LISTSIZES
#define CM_LASTSIZE                     2799

namespace povwin
{

// ---- what stands behind a number -------------------------------------------------------------------------------------
//
// The number of a command, a heading, a sub-menu or a list. A number that only the toolbar, a key or another program
// sends (CM_FILESAVE) has the texts of the entry that does the same (CM_SAVE); one that the table does not know has "".
// An entry of a list has the sentence of the list.

const char *CommandText (int Id) ;                      // as a menu shows it: "&Start Rendering"
const char *CommandHelp (int Id) ;                      // what it does, in one sentence: for the status line
const char *CommandWords (int Id) ;                     // more words to find it by, besides those of its text
std::string CommandName (int Id) ;                      // the text without "&" and " ...": "Start Rendering"
std::string CommandPath (int Id) ;                      // the way through the bar: "Render > Size and Quality > Smooth Edges"

int CommandInBar (int Id) ;                             // the number of the bar's entry that does the same; Id if there is none
int CommandHeading (int Id) ;                           // the heading of the bar it stands below; 0 if it is not in the bar

// The keyword of the page in the program's help about a menu, or about the menu that an entry or a sub-menu stands in.
const char *MenuHelpKeyword (int Id) ;
std::vector<int> CommandsInBar () ;                     // the commands of the bar, in its order, without the lists

// ---- the menus -------------------------------------------------------------------------------------------------------

// Every entry of a menu made here has its command's number, and so has every heading and sub-menu (MIIM_ID).

typedef std::function<std::string (int Id)> KeyTextFunction ;

std::string TextWithKey (const std::string& Text, const std::string& Key) ;     // "&Undo", "Ctrl+Z": as a menu shows both
std::string CommandTip (int Id, const KeyTextFunction& KeyText) ;               // for a button: "Start Rendering (F5)"

HMENU MakeMenuBar () ;                                  // everything enabled, nothing ticked, the lists empty

// One of the right-click menus. Its entries are as gray, as ticked and as pressed as those of Bar; what the bar does not
// have is enabled. Sub-menus are those of the bar itself, so they must be given back with DestroyClickMenu.
HMENU MakeClickMenu (int Menu, HMENU Bar, const KeyTextFunction& KeyText) ;
void DestroyClickMenu (HMENU Menu) ;

// What is different in it for the place that was clicked: the state of an entry, and its text unless that is ""; entries
// that do not apply there are taken out, and with them the lines that would stand first, last or twice.
void SetClickEntry (HMENU Menu, int Id, bool Enabled, const std::string& Text = "") ;
void RemoveClickEntries (HMENU Menu, const std::vector<int>& Ids) ;

// Shows it at a point of the screen until an entry is chosen or it is closed, and destroys it. Returns the number of the
// entry, or 0. Nothing is sent to Owner, whose status line describes the entries: what happens is up to the caller.
int TrackClickMenu (HMENU Menu, POINT Point, HWND Owner) ;

// One for this moment, with the states and the keys that the menu bar of the program has now (pvmenu.cpp)
HMENU ClickMenuNow (int Menu) ;

HMENU FindMenu (HMENU Top, int Id) ;                    // the heading, sub-menu with this number; NULL if there is none
int MenuNumber (HMENU Top, HMENU Menu) ;                // the number of a right-click menu, or of a heading or sub-menu in Top; or 0
int HighlightedNumber (WPARAM wParam, LPARAM lParam) ;  // of the entry, heading or sub-menu that WM_MENUSELECT is about; 0: none

void SetMenuKeys (HMENU Bar, const KeyTextFunction& KeyText) ;         // writes each entry's key behind its text

struct MenuListEntry
{
  std::string Text ;                                    // as the menu shows it: an "&" of a name is doubled
  int         Id ;                                      // for a sub-menu 0: it gets the number of the list
  HMENU       SubMenu ;                                 // NULL for a command
  UINT        Type ;                                    // MFT_*, besides MFT_STRING
  UINT        State ;                                   // MFS_*
} ;

// Puts these entries where the list stands, in place of those it had. With none there is one gray line that says so.
void SetMenuList (HMENU Bar, int List, const std::vector<MenuListEntry>& Entries) ;

// The entries of a menu that was made elsewhere, for SetMenuList: its sub-menus go with them, and the menu is destroyed.
std::vector<MenuListEntry> TakeMenuEntries (HMENU Menu) ;

// The commands that a list has now, with those in its sub-menus: for the search.
struct MenuListCommand
{
  int         Id ;
  std::string Text ;                                    // plain, without "&" and key
  std::string Place ;                                   // the sub-menus it stands in, or ""
} ;

std::vector<MenuListCommand> MenuListCommands (HMENU Bar, int List) ;

// Whether the entries of a list can be chosen. What leads nowhere stays gray: the line of a list without entries, and a
// sub-menu without any.
void EnableMenuList (HMENU Bar, int List, bool Enabled) ;

// ---- the table itself, for the tests ---------------------------------------------------------------------------------

enum MenuRowKind { mrMenu, mrEntry, mrTick, mrBullet, mrLine, mrList, mrBarMenu } ;

struct MenuRow
{
  int         Level ;                                   // 0: a heading or a right-click menu, 1: its entries, 2: a sub-menu's
  MenuRowKind Kind ;
  int         Id ;
  const char  *Text ;                                   // for a list: what is shown while it is empty
  const char  *Help ;
  const char  *Words ;
  const char  *Key ;                                    // a key that is not in the key table: one of the render window's own
} ;

const std::vector<MenuRow>& BarRows () ;
const std::vector<MenuRow>& ClickRows () ;              // a text, a sentence or words that are NULL are those of the bar

}

#endif
