//******************************************************************************
///
/// @file tests/windows/test_search.cpp
///
/// Tests of the search for commands and settings.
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

#include "pvsearch.h"
#include "pvcommands.h"
#include "pvprefsdata.h"
#include "resource.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// The words that were typed for 70 tasks, how often each was, and the names of what does the task: a hit is right if its
// name or its place has one of them.
const struct
{
  const char            *Typed ;
  int                   Times ;
  const char            *Right ;
}                       Questions [] =
{
  { "render", 4, "Start Rendering|Picture Settings" },
  { "start render", 1, "Start Rendering|Picture Settings" },
  { "render start", 1, "Start Rendering|Picture Settings" },
  { "start", 6, "Start Rendering|Picture Settings" },
  { "stop", 12, "Stop Rendering" },
  { "pause", 12, "Pause Rendering" },
  { "resolution", 3, "Size and Quality|Picture Settings" },
  { "image size", 9, "Size and Quality|Picture Settings" },
  { "anti-aliasing", 6, "Size and Quality|Smooth Edges|Picture Settings" },
  { "smooth edges", 10, "Size and Quality|Smooth Edges|Picture Settings" },
  { "region", 6, "Select Area to Render|A drag with the mouse" },
  { "render region", 2, "Select Area to Render|A drag with the mouse" },
  { "part of image", 4, "Select Area to Render|A drag with the mouse" },
  { "show image", 16, "Render Window" },
  { "open folder", 11, "Show Last Picture in Folder" },
  { "image folder", 5, "Show Last Picture in Folder" },
  { "output format", 5, "Picture Settings" },
  { "file format", 2, "Picture Settings" },
  { "jpeg format", 2, "Picture Settings" },
  { "jpeg", 2, "Picture Settings" },
  { "file type", 3, "Picture Settings" },
  { "file type jpeg", 2, "Picture Settings" },
  { "resume", 6, "Continue" },
  { "continue", 6, "Continue" },
  { "animation", 16, "Picture Settings|Animation" },
  { "settings", 7, "Preferences" },
  { "all settings", 5, "Preferences" },
  { "sound", 12, "When a picture is finished" },
  { "priority", 11, "Priority|Number of threads" },
  { "cpu usage", 1, "Priority|Number of threads" },
  { "open image", 16, "Open Picture" },
  { "image position", 15, "Side" },
  { "position", 1, "Side" },
  { "always on top", 14, "Keep it in front|Keep Render Window in Front" },
  { "keep on top", 2, "Keep it in front|Keep Render Window in Front" },
  { "background image", 16, "Picture Behind the Text" },
  { "brightness hdr", 4, "Show bright colors|Limit bright lights" },
  { "brightness", 11, "Show bright colors|Limit bright lights" },
  { "hdr brightness", 1, "Show bright colors|Limit bright lights" },
  { "examples", 12, "Open Sample Scene" },
  { "recent files", 10, "castle.pov|Older Files" },
  { "recent", 2, "castle.pov|Older Files" },
  { "light", 4, "Light sources|Ready made scenes|Special shapes" },
  { "lamp", 8, "Light sources|Ready made scenes|Special shapes" },
  { "font size", 12, "Zoom In|Font of the|Zoom" },
  { "word wrap", 12, "Word Wrap|Wrap long lines" },
  { "line numbers", 12, "Line Numbers|Line numbers" },
  { "fold all", 4, "Fold All|Fold to Level" },
  { "fold", 6, "Fold All|Fold to Level" },
  { "collapse", 2, "Fold All|Fold to Level" },
  { "record macro", 6, "Record Macro" },
  { "macro", 3, "Record Macro" },
  { "macro record", 3, "Record Macro" },
  { "bookmark", 12, "Set or Remove" },
  { "keyboard shortcuts", 11, "Keyboard" },
  { "shortcuts", 1, "Keyboard" },
  { "dark theme", 6, "White on Black|Item" },
  { "dark colours", 3, "White on Black|Item" },
  { "dark mode", 3, "White on Black|Item" },
  { "auto reload", 3, "When an open file" },
  { "reload automatically", 1, "When an open file" },
  { "reload files", 1, "When an open file" },
  { "reload file", 7, "When an open file" },
  { "file security", 1, "Scenes may|Permitted|Files a scene may read and write" },
  { "file access", 1, "Scenes may|Permitted|Files a scene may read and write" },
  { "security", 10, "Scenes may|Permitted|Files a scene may read and write" },
  { "camera permission", 2, "Scenes may use a camera|Camera" },
  { "webcam", 9, "Scenes may use a camera|Camera" },
  { "camera", 1, "Scenes may use a camera|Camera" },
  { "library path", 2, "Include Folders" },
  { "include paths", 1, "Include Folders" },
  { "library folder", 1, "Include Folders" },
  { "folders", 8, "Include Folders" },
  { "isosurface", 12, "Help on This Word|Program Help|Scene Language Reference" },
  { "check updates", 4, "Check for Updates|Check for updates" },
  { "update", 8, "Check for Updates|Check for updates" },
  { "hide messages", 9, "Message Pane" },
  { "message panel", 1, "Message Pane" },
  { "hide output", 1, "Message Pane" },
  { "messages", 1, "Message Pane" },
  { "message font", 11, "Font of the" },
  { "output font", 1, "Font of the" },
  { "benchmark", 12, "Benchmark" },
  { "tooltips", 12, "Tooltips" },
  { "comment", 2, "Comment or Uncomment Lines|Comment as Block" },
  { "comment out", 2, "Comment or Uncomment Lines|Comment as Block" },
  { "move line", 4, "Move Up|Move Down|Swap" },
  { "uppercase", 4, "Upper Case" },
  { "line endings", 4, "Unix" },
  { "find all", 3, "Mark All Occurrences|Mark the other" },
  { "highlight all", 1, "Mark All Occurrences|Mark the other" },
  { "matching bracket", 4, "Go to Matching Brace|To Matching Brace|Light up" },
  { "close others", 4, "Close All Other Tabs" },
  { "tabs rows", 2, "Tabs in Several Rows|File tabs" },
  { "tabs", 2, "Tabs in Several Rows|File tabs" },
  { "autosave", 4, "Save automatically" },
  { "backup", 4, "Make a backup" },
  { "go to error", 4, "Open the file that has an error|Error text" },
  { "warning color", 4, "Own color and weight" },
  { "tray icon", 4, "Minimize to System Tray" },
  { "drag drop", 4, "Files dropped" },
  { "single instance", 4, "Keep only one program" },
  { "prevent sleep", 1, "Keep the Computer Awake|Keep the computer awake" },
  { "sleep", 3, "Keep the Computer Awake|Keep the computer awake" },
  { "close image", 3, "Close the render window" },
  { "close image window", 1, "Close the render window" },
  { "keep focus", 4, "Give it the keyboard" },
  { "image position", 1, "Follow" },
  { "window follow", 1, "Follow" },
  { "move together", 2, "Follow" },
  { "processors", 3, "Number of Threads|Number of threads" },
  { "threads", 1, "Number of Threads|Number of threads" },
  { "what's new", 4, "What's New" },
  { "report bug", 4, "Report a Bug" },
  { "add own", 4, "Edit This Menu" },
  { "external program", 1, "Edit the List of Tools|Open the Last Picture" },
  { "add program", 3, "Edit the List of Tools|Open the Last Picture" },
  { "exit when done", 4, "Exit Program|When a Render Ends" },
  { "date", 4, "Date and Time" },
  { "current line", 4, "Shade the current line" },
  { "background image", 1, "Picture Behind the Text" },
  { "background strength", 3, "Picture Behind the Text" },
  { "security", 4, "Scenes may start" },
  { "show image", 3, "Picture in Place of the Text" },
  { "peek image", 1, "Picture in Place of the Text" },
} ;

// The Insert menu that comes with the program, made from its folder as the program does it: a number in front of a name
// only sorts it, and a name of lines is a line. These are about a thousand names, and many of them are words of the menus.
void AddInsertEntries (const std::string& folder, const std::string& place, std::vector<MenuListCommand>& entries)
{
  WIN32_FIND_DATAA data ;
  HANDLE handle = FindFirstFileA ((folder + "\\*").c_str (), &data) ;

  if (handle == INVALID_HANDLE_VALUE)
    return ;
  do
  {
    std::string name = data.cFileName ;
    std::string shown = name.size () > 5 && name.compare (2, 3, " - ") == 0 ? name.substr (5) : name ;
    if (name == "." || name == ".." || shown == "-.txt" || shown.compare (0, 10, "----------") == 0)
      continue ;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
      AddInsertEntries (folder + "\\" + name, place + (place.empty () ? "" : " > ") + shown, entries) ;
    else if (shown.size () > 4 && shown.substr (shown.size () - 4) == ".txt")
    {
      MenuListCommand entry = { CM_FIRSTINSERTMENUITEM + (int) entries.size (), shown.substr (0, shown.size () - 4), place } ;
      entries.push_back (entry) ;
    }
  } while (FindNextFileA (handle, &data)) ;
  FindClose (handle) ;
}

std::vector<MenuListCommand> InsertEntries (void)
{
  std::vector<MenuListCommand> entries ;
  std::string source = __FILE__ ;                   // tests\windows\test_search.cpp in the folder of the source

  for (int i = 0 ; i < 3 ; i++)
    source.erase (source.find_last_of ("\\/")) ;
  AddInsertEntries (source + "\\distribution\\platform-specific\\windows\\Insert Menu", "", entries) ;
  return (entries) ;
}

// some of what the lists of the menu bar have while the program runs
std::vector<MenuListCommand> Lists (int list)
{
  switch (list)
  {
    case CM_LISTRECENT : return { { CM_FIRSTRECENTFILE, "castle.pov", "" }, { CM_FIRSTRECENTFILE + 1, "start.pov", "" } } ;
    case CM_LISTTABS :   return { { CM_FIRSTWINDOW, "castle.pov", "" } } ;
    case CM_LISTINSERT : return (InsertEntries ()) ;
    case CM_LISTSIZES :  return { { CM_FIRSTSIZE, "640 x 480", "" }, { CM_FIRSTSIZE + 1, "1280 x 720", "" } } ;
    case CM_LISTTOOLS :  return { { CM_FIRSTTOOL, "Open the Last Picture", "" } } ;
    case CM_LISTMACROS : return { { CM_PLAYMACRO1, "Swap two words", "" } } ;
  }
  return {} ;
}

const FindIndex& All (void)
{
  static FindIndex index ;

  if (index.empty ())
  {
    FindAddCommands (index, Lists) ;
    FindAddSettings (index) ;
  }
  return (index) ;
}

const FindIndex& Settings (void)
{
  static FindIndex index ;

  if (index.empty ())
    FindAddSettings (index) ;
  return (index) ;
}

// small letters, with one blank for everything that is neither letter nor digit
std::string Plain (const std::string& text)
{
  std::string result ;

  for (char c : text)
  {
    if (c >= 'A' && c <= 'Z')
      c = (char) (c + 'a' - 'A') ;
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
      result += c ;
    else if (c != '&' && !result.empty () && result.back () != ' ')
      result += ' ' ;
  }
  if (!result.empty () && result.back () == ' ')
    result.pop_back () ;
  return (result) ;
}

std::string Names (const FindIndex& index, const std::vector<int>& found, size_t most = 3)
{
  std::string result ;

  for (size_t i = 0 ; i < found.size () && i < most ; i++)
    result += (i > 0 ? "; " : "") + index [found [i]].Name ;
  return (result) ;
}

bool IsRight (const FindEntry& entry, const char *right)
{
  std::string name = Plain (entry.Name + " " + entry.Place) ;

  if (entry.Kind == fkSetting)
    name += " " + Plain (PrefRows [PrefRowOf (entry.Id)].Label) ;
  for (const std::string& one : PrefSplit (right))
    if (name.find (Plain (one)) != std::string::npos)
      return (true) ;
  return (false) ;
}

std::string First (const FindIndex& index, const std::string& typed)
{
  std::vector<int> found = FindIn (index, typed, 1) ;

  return (found.empty () ? "" : index [found [0]].Name) ;
}

}

TEST_GROUP (SearchWords)
{
  CHECK (FindWords ("Fold All") == std::vector<std::string> ({ "fold", "all" })) ;
  CHECK (FindWords ("  how do I open the \"colors.inc\"?") == std::vector<std::string> ({ "open", "colors.inc" })) ;
  CHECK (FindWords ("C++, C#") == std::vector<std::string> ({ "c++", "c#" })) ;
  CHECK (FindWords ("undo/redo") == std::vector<std::string> ({ "undo", "redo" })) ;
  // only little words: then they are what is meant
  CHECK (FindWords ("on by the") == std::vector<std::string> ({ "on", "by", "the" })) ;
  CHECK (FindWords ("").empty ()) ;
  CHECK (FindWords (" ?! ,;-").empty ()) ;
  // letters of other languages do not end a word (they come in the code page of Windows)
  CHECK (FindWords ("Gr\xF6\xDF" "e") == std::vector<std::string> ({ "gr\xF6\xDF" "e" })) ;

  CHECK_EQ (FindHit ("line numbers", "numbers"), 3) ;
  CHECK_EQ (FindHit ("line numbers", "num"), 2) ;
  CHECK_EQ (FindHit ("line numbers", "umber"), 0.4) ;
  CHECK_EQ (FindHit ("line numbers", "umb"), 0) ;
  CHECK_EQ (FindHit ("line numbers", "ln"), 0) ;
  CHECK_EQ (FindHit ("unlined lines, line by line", "line"), 3) ;       // the best place counts
  CHECK_EQ (FindHit ("such as colors.inc", "colors.inc"), 3) ;
  CHECK_EQ (FindHit ("line", ""), 0) ;
  CHECK_EQ (FindHit ("", "line"), 0) ;
}

TEST_GROUP (SearchEntries)
{
  std::set<int>         commands ;
  std::set<int>         settings ;
  int                   pages = 0 ;

  for (const FindEntry& entry : All ())
  {
    CHECK_CONTEXT ("%s (%d)", entry.Name.c_str (), entry.Id) ;
    CHECK (!entry.Name.empty ()) ;
    CHECK (!entry.Place.empty ()) ;
    CHECK (entry.Name.find ('&') == std::string::npos && entry.Name.find ('\t') == std::string::npos) ;
    CHECK (entry.Weight > 0) ;
    CHECK (!entry.Fields.empty () && entry.Fields [0].second == 10) ;
    for (const auto& field : entry.Fields)
      CHECK (std::none_of (field.first.begin (), field.first.end (), [] (char c) { return (c >= 'A' && c <= 'Z') ; })) ;
    if (entry.Kind == fkCommand)
      CHECK (commands.insert (entry.Id).second) ;
    else if (entry.Kind == fkSetting)
      CHECK (settings.insert (entry.Id).second) ;
    else
      pages++ ;
  }
  CHECK_EQ (pages, (int) ppCount) ;
  // every command of the bar can be found, except the pages, which are found as pages
  for (int id : CommandsInBar ())
  {
    CHECK_CONTEXT ("%s (%d)", CommandName (id).c_str (), id) ;
    CHECK ((commands.count (id) != 0) != (id >= CM_FIRSTPREFSPAGE && id <= CM_LASTPREFSPAGE)) ;
  }
  // and every control of the Preferences that sets something
  for (int i = 0 ; i < PrefRowCount ; i++)
  {
    const PrefRow& row = PrefRows [i] ;
    CHECK_CONTEXT ("%s (%d)", PrefName (row).c_str (), row.Id) ;
    if (row.Id != 0 && row.Family != pfNone && row.Kind != pkButton)
      CHECK (settings.count (row.Id) != 0) ;
  }
  // the lists of the bar
  CHECK (InsertEntries ().size () > 500) ;
  CHECK_EQ (First (All (), "point light"), std::string ("point light")) ;
  // the program's own come before what is ready to insert, but not before what has the whole name
  CHECK_EQ (First (All (), "smooth"), std::string ("Smooth Edges")) ;
  CHECK_EQ (First (All (), "smooth_triangle"), std::string ("smooth_triangle")) ;
  CHECK_EQ (First (All (), "switch"), std::string ("switch")) ;
  CHECK_EQ (First (All (), "open"), std::string ("Open")) ;
  CHECK_EQ (First (All (), "messages"), std::string ("Messages")) ;
  CHECK_EQ (All () [FindIn (All (), "point light", 1) [0]].Place, CommandName (CM_MENUINSERT) + " > Light sources") ;
  CHECK_EQ (First (All (), "castle"), std::string ("castle.pov")) ;
  CHECK_EQ (First (All (), "1280"), std::string ("1280 x 720")) ;
  // a file with the name of a command comes after the command
  CHECK_EQ (First (All (), "start"), std::string ("Start Rendering")) ;
  // a button of the Preferences for a command is not there beside the command, but the Preferences find it
  for (const FindEntry& entry : All ())
    CHECK (entry.Kind != fkSetting || entry.Id != pcPicture) ;
  CHECK_EQ (Settings () [FindIn (Settings (), "picture settings", 1) [0]].Id, (int) pcPicture) ;
  CHECK_EQ (First (All (), "image size"), std::string ("Picture Settings")) ;
  // the place is where it stands, without its own name
  for (int i : FindIn (All (), "smooth edges", 1))
    CHECK_EQ (All () [i].Place, std::string ("Render > Size and Quality")) ;
}

TEST_GROUP (SearchByName)
{
  std::string           buried ;                    // under eight others
  std::vector<std::string> notFirst ;
  int                   first = 0 ;
  int                   all = 0 ;

  // whoever types the whole name finds it, among the first three at least (some names are there twice: a command and a setting)
  for (const FindIndex *index : { &All (), &Settings () })
    for (const FindEntry& entry : *index)
    {
      std::vector<int> found = FindIn (*index, entry.Name, 8) ;
      size_t at = 0 ;
      while (at < found.size () && (*index) [found [at]].Name != entry.Name)
        at++ ;
      CHECK_CONTEXT ("%s: %s", entry.Name.c_str (), Names (*index, found).c_str ()) ;
      // (what is ready to insert has such names as "open" and "color")
      if (entry.Kind == fkCommand && entry.Id >= CM_FIRSTINSERTMENUITEM)
      {
        if (at >= found.size ())
          buried += entry.Name + "; " ;
        continue ;
      }
      CHECK (at < 3) ;
      first += at == 0 ;
      all++ ;
    }
  CHECK_CONTEXT ("%d of %d", first, all) ;
  CHECK (first * 100 >= all * 97) ;
  CHECK_EQ (buried, std::string ("open; messages; ")) ;

  // by the names of earlier versions
  for (int i = 0 ; i < OldNameCount ; i++)
  {
    std::vector<int> found = FindIn (All (), OldNames [i].Name, 3) ;
    int command = CommandInBar (OldNames [i].Id) ;
    int row = PrefRowOfCommand (OldNames [i].Id) ;
    bool there = false ;
    for (int hit : found)
    {
      const FindEntry& entry = All () [hit] ;
      there = there || (entry.Kind == fkCommand && entry.Id == command) || (entry.Kind == fkSetting && row >= 0 && entry.Id == PrefRows [row].Id) ||
              (entry.Kind == fkPage && CM_FIRSTPREFSPAGE + entry.Id == command) ;
    }
    CHECK_CONTEXT ("%s: %s", OldNames [i].Name, Names (All (), found).c_str ()) ;
    CHECK (there) ;
  }
}

TEST_GROUP (SearchQuestions)
{
  std::string           missed ;
  int                   all = 0 ;
  int                   among [3] = { 0, 0, 0 } ;   // the first, the first three, the first eight

  for (const auto& question : Questions)
  {
    std::vector<int> found = FindIn (All (), question.Typed, 8) ;
    size_t at = 0 ;
    while (at < found.size () && !IsRight (All () [found [at]], question.Right))
      at++ ;
    all += question.Times ;
    for (int i = 0 ; i < 3 ; i++)
      if (at < found.size () && at < (size_t) (i == 0 ? 1 : i == 1 ? 3 : 8))
        among [i] += question.Times ;
    if (at >= 3 || at >= found.size ())
      missed += std::string ("\n    \"") + question.Typed + "\" x " + std::to_string (question.Times) + " wants " + question.Right + ", has at " +
                std::to_string (at + 1) + ": " + Names (All (), found) ;
  }
  CHECK_CONTEXT ("%d: %d, %d, %d%s", all, among [0], among [1], among [2], missed.c_str ()) ;
  CHECK (among [0] * 100 >= all * 75) ;
  CHECK (among [1] * 100 >= all * 95) ;
  CHECK (among [2] * 100 >= all * 98) ;
}

// the field in the Preferences finds only what is there: how well it does with those questions that a setting answers
TEST_GROUP (SearchInPreferences)
{
  std::string           missed ;
  int                   all = 0 ;
  int                   among [2] = { 0, 0 } ;      // the first three, the first fourteen

  for (const auto& question : Questions)
  {
    if (std::none_of (Settings ().begin (), Settings ().end (), [&question] (const FindEntry& entry) { return (IsRight (entry, question.Right)) ; }))
      continue ;
    std::vector<int> found = FindIn (Settings (), question.Typed, 14) ;
    size_t at = 0 ;
    while (at < found.size () && !IsRight (Settings () [found [at]], question.Right))
      at++ ;
    all += question.Times ;
    if (at < found.size () && at < 3)
      among [0] += question.Times ;
    if (at < found.size ())
      among [1] += question.Times ;
    if (at >= 3 || at >= found.size ())
      missed += std::string ("\n    \"") + question.Typed + "\" x " + std::to_string (question.Times) + " wants " + question.Right + ": " + Names (Settings (), found) ;
  }
  CHECK_CONTEXT ("%d: %d, %d%s", all, among [0], among [1], missed.c_str ()) ;
  CHECK (all > 400) ;
  CHECK (among [0] * 100 >= all * 92) ;
  CHECK (among [1] * 100 >= all * 96) ;
}

TEST_GROUP (SearchOddThings)
{
  const FindIndex& all = All () ;

  CHECK (FindIn (all, "", 8).empty ()) ;
  CHECK (FindIn (all, "   ", 8).empty ()) ;
  CHECK (FindIn (all, "?!", 8).empty ()) ;
  CHECK (FindIn (all, "xyzzy", 8).empty ()) ;
  CHECK (FindIn (all, "Gr\xF6\xDF" "e", 8).empty ()) ;
  CHECK (FindIn (FindIndex (), "save", 8).empty ()) ;
  CHECK (FindIn (all, "save", 0).empty ()) ;
  // capital letters, blanks at the ends
  CHECK (FindIn (all, "  FOLD all ", 8) == FindIn (all, "fold all", 8)) ;
  // one letter: names that begin with it
  std::vector<int> z = FindIn (all, "z", 8) ;
  CHECK (!z.empty ()) ;
  // little words only
  CHECK (!FindIn (all, "on", 8).empty ()) ;
  // a word with a full stop
  CHECK_CONTEXT ("%s", Names (all, FindIn (all, "colors.inc", 8)).c_str ()) ;
  CHECK (!FindIn (all, "pvedit.ini", 8).empty ()) ;
  CHECK_EQ (First (all, "pvtools.ini"), std::string ("Edit the List of Tools")) ;
  // very long
  CHECK (FindIn (all, std::string (200, 'a'), 8).empty ()) ;
  std::string many ;
  for (int i = 0 ; i < 50 ; i++)
    many += "save " ;
  CHECK (FindIn (all, many, 8).size () == 8) ;
  // no more than asked for, and none twice
  for (int most = 1 ; most <= 14 ; most++)
  {
    std::vector<int> found = FindIn (all, "e", most) ;
    CHECK_EQ (found.size (), (size_t) most) ;
    CHECK_EQ (std::set<int> (found.begin (), found.end ()).size (), found.size ()) ;
  }
  // one more word never brings things that do not have it, if there is one that has both
  for (int i : FindIn (all, "render window", 8))
  {
    CHECK_CONTEXT ("%s", all [i].Name.c_str ()) ;
    double render = 0, window = 0 ;
    for (const auto& field : all [i].Fields)
    {
      render = std::max (render, FindHit (field.first, "render")) ;
      window = std::max (window, FindHit (field.first, "window")) ;
    }
    CHECK (render > 0 && window > 0) ;
  }
}

// the commands of the lists, from a menu bar as the program has it
TEST_GROUP (SearchMenuLists)
{
  HMENU bar = MakeMenuBar () ;
  HMENU lights = CreatePopupMenu () ;
  HMENU shapes = CreatePopupMenu () ;
  HMENU round = CreatePopupMenu () ;

  CHECK (MenuListCommands (bar, CM_LISTRECENT).empty ()) ;      // (only the line that says that there are none)
  SetMenuList (bar, CM_LISTRECENT, { { "&1 castle && moat.pov\tCtrl+1", CM_FIRSTRECENTFILE, NULL, 0, 0 }, { "&2 lamps.pov", CM_FIRSTRECENTFILE + 1, NULL, 0, 0 } }) ;
  std::vector<MenuListCommand> recent = MenuListCommands (bar, CM_LISTRECENT) ;
  CHECK_EQ (recent.size (), (size_t) 2) ;
  if (recent.size () == 2)
  {
    CHECK_EQ (recent [0].Id, (int) CM_FIRSTRECENTFILE) ;
    CHECK_EQ (recent [0].Text, std::string ("1 castle & moat.pov")) ;
    CHECK_EQ (recent [1].Text, std::string ("2 lamps.pov")) ;
    CHECK_EQ (recent [0].Place, std::string ("")) ;
  }
  AppendMenu (lights, MF_STRING, CM_FIRSTINSERTMENUITEM, "Point light") ;
  AppendMenu (lights, MF_SEPARATOR, 0, NULL) ;
  AppendMenu (round, MF_STRING, CM_FIRSTINSERTMENUITEM + 1, "Sphere") ;
  AppendMenu (shapes, MF_POPUP, (UINT_PTR) round, "Round") ;
  SetMenuList (bar, CM_LISTINSERT, { { "Light sources", 0, lights, 0, 0 }, { "", 0, NULL, MFT_SEPARATOR, 0 }, { "Shapes", 0, shapes, 0, 0 } }) ;
  std::vector<MenuListCommand> insert = MenuListCommands (bar, CM_LISTINSERT) ;
  CHECK_EQ (insert.size (), (size_t) 2) ;
  if (insert.size () == 2)
  {
    CHECK_EQ (insert [0].Text, std::string ("Point light")) ;
    CHECK_EQ (insert [0].Place, std::string ("Light sources")) ;
    CHECK_EQ (insert [1].Id, (int) CM_FIRSTINSERTMENUITEM + 1) ;
    CHECK_EQ (insert [1].Place, std::string ("Shapes > Round")) ;
  }
  // and the way from there to the index
  FindIndex index ;
  FindAddCommands (index, [bar] (int list) { return (MenuListCommands (bar, list)) ; }) ;
  CHECK_EQ (First (index, "sphere"), std::string ("Sphere")) ;
  // (a file without the number that it has in the menu)
  CHECK_EQ (First (index, "moat"), std::string ("castle & moat.pov")) ;
  SetMenuList (bar, CM_LISTRECENT, { { "&3. 12 balls.pov", CM_FIRSTRECENTFILE, NULL, 0, 0 }, { "&4. 5", CM_FIRSTRECENTFILE + 1, NULL, 0, 0 } }) ;
  SetMenuList (bar, CM_LISTTABS, { { "1&0 100.pov", CM_FIRSTWINDOW, NULL, 0, 0 }, { "11 Messages", CM_FIRSTWINDOW + 1, NULL, 0, 0 } }) ;
  index.clear () ;
  FindAddCommands (index, [bar] (int list) { return (MenuListCommands (bar, list)) ; }) ;
  CHECK_EQ (First (index, "balls"), std::string ("12 balls.pov")) ;
  CHECK_EQ (First (index, "100.pov"), std::string ("100.pov")) ;
  CHECK_EQ (First (index, "5"), std::string ("5")) ;
  DestroyMenu (bar) ;
}

// what the window Find a Command or Setting says of a hit, and of the way to the help
TEST_GROUP (SearchTexts)
{
  for (const FindEntry& entry : All ())
  {
    CHECK_CONTEXT ("%s", entry.Name.c_str ()) ;
    std::string text = FindPlaceText (entry, true) ;
    if (entry.Kind == fkPage)
      CHECK_EQ (text, std::string ("A page of the Preferences")) ;
    else
      CHECK_EQ (text, (entry.Kind == fkCommand ? "Command: " : "Setting: ") + entry.Place) ;
    CHECK_EQ (FindPlaceText (entry, false), text + " (not possible now)") ;
  }
  CHECK_CONTEXT ("") ;
  CHECK_EQ (FindPlaceText (All () [FindIn (All (), "smooth edges", 1) [0]], true), std::string ("Command: Render > Size and Quality")) ;
  CHECK_EQ (FindPlaceText (All () [FindIn (All (), "tab size columns", 1) [0]], true), std::string ("Setting: Preferences > Editing")) ;

  CHECK_EQ (FindLookUpText ("light_source"), std::string ("&Look Up \"light_source\" in the Scene Language Help")) ;
  CHECK_EQ (FindLookUpText ("  union  "), std::string ("&Look Up \"union\" in the Scene Language Help")) ;
  CHECK_EQ (FindLookUpText (""), std::string ("&Look Up a Word in the Scene Language Help")) ;
  CHECK_EQ (FindLookUpText ("   "), std::string ("&Look Up a Word in the Scene Language Help")) ;
  CHECK_EQ (FindLookUpText ("a && b"), std::string ("&Look Up \"a &&&& b\" in the Scene Language Help")) ;
  // no longer than the button
  CHECK_EQ (FindLookUpText ("123456789 123456789 123456789 "), std::string ("&Look Up \"123456789 123456789 123456789\" in the Scene Language Help")) ;
  CHECK_EQ (FindLookUpText ("123456789 123456789 123456789 12345"), std::string ("&Look Up \"123456789 123456789 123456789 ...\" in the Scene Language Help")) ;
  CHECK (FindLookUpText (std::string (200, 'w')).size () < 80) ;
}
