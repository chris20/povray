//******************************************************************************
///
/// @file tests/windows/test_permittedlist.cpp
///
/// Tests of the list of permitted folders in the Preferences.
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

#include <windows.h>

#include <stdio.h>

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "pvpermitted.h"
#include "pvpermittedlist.h"

#include "check.h"

// The list on the page Scene Permissions (pvpermittedlist.h): what the entries in pvengine.ini mean, and what is written into the file when one
// is added, changed or removed. The folders are made up, no file is looked at but one that the last group writes.

using namespace povwin ;

namespace
{

const std::vector<PermittedWord> Words =
{
  { "%INSTALLDIR%",   "C:\\Program Files\\POV-Ray\\v3.8\\" },
  { "%PROFILEDIR%",   "C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\" },
  { "%FONTDIR%",      "C:\\Windows\\Fonts" },
} ;

// a section from its entries, the first with this number
PermittedList::Section Numbered (int First, const std::vector<std::string>& Texts)
{
  PermittedList::Section section (First) ;

  section.insert (section.end (), Texts.begin (), Texts.end ()) ;
  return (section) ;
}

std::string Shown (const PermittedEntry& Entry)
{
  return (std::string (Entry.Write ? "write " : "read ") + (Entry.Folder.empty () ? "-" : Entry.Folder) + (Entry.WithFolders ? " all" : " alone")) ;
}

// the file as the steps leave it: for each section the texts by their numbers
typedef std::map<int, std::string> Numbers ;

struct File
{
  Numbers               Of [2] ;

  File (const PermittedList::Section& Write, const PermittedList::Section& Read)
  {
    for (size_t i = 0 ; i < Write.size () ; i++)
      if (!Write [i].empty ())
        Of [1] [(int) i] = Write [i] ;
    for (size_t i = 0 ; i < Read.size () ; i++)
      if (!Read [i].empty ())
        Of [0] [(int) i] = Read [i] ;
  }

  void Do (const PermittedStep& Step)
  {
    if (Step.Text.empty ())
      Of [Step.Write].erase (Step.Number) ;
    else
      Of [Step.Write] [Step.Number] = Step.Text ;
  }

  bool Has (bool Write, const std::string& Text) const
  {
    for (const auto& number : Of [Write])
      if (number.second == Text)
        return (true) ;
    return (false) ;
  }
} ;

// Carries out what a list says has to be written, and looks at the file after each step.
File Written (const PermittedList& List, const PermittedList::Section& Write, const PermittedList::Section& Read)
{
  const File            before (Write, Read) ;
  File                  after (before) ;
  File                  now (before) ;

  for (const PermittedStep& step : List.Steps ())
    after.Do (step) ;
  for (const PermittedStep& step : List.Steps ())
  {
    now.Do (step) ;
    for (int write = 0 ; write < 2 ; write++)
    {
      // what is there now was there before or is there afterwards, and what is in both is not away in between
      for (const auto& number : now.Of [write])
        CHECK (before.Has (write != 0, number.second) || after.Has (write != 0, number.second)) ;
      for (const auto& number : before.Of [write])
        if (after.Has (write != 0, number.second))
          CHECK (now.Has (write != 0, number.second)) ;
        else if (after.Has (write == 0, number.second))
          CHECK (now.Has (true, number.second) || now.Has (false, number.second)) ;
    }
  }
  for (int write = 0 ; write < 2 ; write++)
  {
    std::vector<std::string> texts ;
    std::vector<std::string> numbered ;
    bool changed = false ;
    for (const PermittedEntry& entry : List.Entries ())
      if (entry.Write == (write != 0))
        texts.push_back (entry.Text) ;
    for (const auto& number : after.Of [write])
      numbered.push_back (number.second) ;
    for (const PermittedStep& step : List.Steps ())
      changed = changed || step.Write == (write != 0) ;
    // the entries are those of the list, in its order; where something was written their numbers begin with 0 and have no gap
    CHECK (numbered == texts) ;
    if (changed && !texts.empty ())
      CHECK_EQ (after.Of [write].rbegin ()->first, (int) texts.size () - 1) ;
    if (!changed)
      CHECK (after.Of [write] == before.Of [write]) ;
  }
  return (after) ;
}

}

TEST_GROUP (PermittedMeanings)
{
  const std::string     longest (_MAX_PATH - 5, 'x') ;
  static const struct { const char *Text ; const char *Folder ; } cases [] =
  {
    { "C:\\pics\\",                                     "C:\\pics\\" },
    { "C:\\pics",                                       "C:\\pics\\" },
    { "C:/pics/in here/",                               "C:\\pics\\in here\\" },
    { "C:\\pics\\|this folder only",                    "C:\\pics\\" },
    { "C:\\pics\\x\\..\\y",                             "C:\\pics\\y\\" },
    { "D:\\",                                           "D:\\" },
    { "%INSTALLDIR%",                                   "C:\\Program Files\\POV-Ray\\v3.8\\" },
    { "%installdir%\\include",                          "C:\\Program Files\\POV-Ray\\v3.8\\include\\" },
    { "%PROFILEDIR%\\Insert Menu|this folder only",     "C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\Insert Menu\\" },
    { "%FONTDIR%\\",                                    "C:\\Windows\\Fonts\\" },
    { "\\\\server\\pics",                               "\\\\server\\pics\\" },
    { "\\\\server\\pics\\a\\|this folder only",         "\\\\server\\pics\\a\\" },
    { "",                                               "" },
    { "|this folder only",                              "" },
  } ;

  for (const auto& c : cases)
  {
    CHECK_CONTEXT ("%s", c.Text) ;
    CHECK_EQ (PermittedMeaning (c.Text, Words), std::string (c.Folder)) ;
  }
  // a word counts at the beginning only
  CHECK_CONTEXT ("another word") ;
  CHECK_EQ (PermittedMeaning ("C:\\%FONTDIR%\\a", Words), std::string ("C:\\%FONTDIR%\\a\\")) ;
  // what is too long for a name is none
  CHECK_CONTEXT ("long names") ;
  CHECK_EQ (PermittedMeaning ("C:\\" + longest.substr (4), Words), "C:\\" + longest.substr (4) + "\\") ;
  CHECK_EQ (PermittedMeaning ("C:\\" + longest + "xxx", Words), std::string ()) ;
  CHECK_EQ (PermittedMeaning ("C:\\" + longest + "xxx|this folder only", Words), std::string ()) ;
  CHECK_EQ (PermittedMeaning ("%FONTDIR%\\" + longest, Words), std::string ()) ;
}

// What does not say its whole way is meant from the folder in which the program was started, and never from the current one: that is the
// folder of the last scene.

TEST_GROUP (PermittedMeaningsFromStart)
{
  static const struct { const char *Text ; const char *Start ; const char *Folder ; } cases [] =
  {
    { "pics",                                           "C:\\begun\\here\\",      "C:\\begun\\here\\pics\\" },
    { "pics/in here/|this folder only",                 "C:\\begun\\here\\",      "C:\\begun\\here\\pics\\in here\\" },
    { "..\\pics",                                       "C:\\begun\\here\\",      "C:\\begun\\pics\\" },
    { ".",                                              "C:\\begun\\here\\",      "C:\\begun\\here\\" },
    { "a",                                              "C:\\",                   "C:\\a\\" },
    { "%WINDIR%\\a",                                    "C:\\begun\\",            "C:\\begun\\%WINDIR%\\a\\" },
    { "pics",                                           "\\\\server\\share\\",    "\\\\server\\share\\pics\\" },
    { "\\pics",                                         "D:\\begun\\here\\",      "D:\\pics\\" },
    { "/pics",                                          "D:\\begun\\here\\",      "D:\\pics\\" },
    { "\\",                                             "D:\\begun\\here\\",      "D:\\" },
    { "D:",                                             "C:\\begun\\here\\",      "D:\\" },
    { "D:\\pics",                                       "C:\\begun\\here\\",      "D:\\pics\\" },
    { "%FONTDIR%",                                      "C:\\begun\\here\\",      "C:\\Windows\\Fonts\\" },
    // what is meant from a folder that only Windows knows, or nobody, is none
    { "C:pics",                                         "C:\\begun\\here\\",      "" },
    { "D:pics",                                         "C:\\begun\\here\\",      "" },
    { "\\pics",                                         "\\\\server\\share\\",    "" },
    { "\\pics",                                         "",                       "" },
    { "pics",                                           "",                       "" },
  } ;

  for (const auto& c : cases)
  {
    CHECK_CONTEXT ("%s, from '%s'", c.Text, c.Start) ;
    CHECK_EQ (PermittedMeaning (c.Text, Words, c.Start), std::string (c.Folder)) ;
  }
  CHECK_CONTEXT ("in the list") ;
  const PermittedList   list ({ "pics" }, { "C:pics", "C:\\a" }, Words, "C:\\begun\\") ;
  CHECK (list.Entries ().size () == 3 && list.Entries () [0].Folder == "C:\\begun\\pics\\" && list.Entries () [1].Folder.empty () &&
         list.Entries () [2].Folder == "C:\\a\\") ;
}

TEST_GROUP (PermittedListEntries)
{
  // as the program makes the file at its first start: the numbers begin with 1
  const PermittedList::Section write = Numbered (1, { "%PROFILEDIR%\\Insert Menu" }) ;
  const PermittedList::Section read = Numbered (1, { "%INSTALLDIR%", "%PROFILEDIR%", "%FONTDIR%" }) ;
  const PermittedList   made (write, read, Words) ;
  static const char * const shown [] =
  {
    "write C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\Insert Menu\\ all",
    "read C:\\Program Files\\POV-Ray\\v3.8\\ all",
    "read C:\\Users\\u\\Documents\\POV-Ray\\v3.8\\ all",
    "read C:\\Windows\\Fonts\\ all",
  } ;

  if (CHECK_EQ (made.Entries ().size (), (size_t) 4))
    for (int i = 0 ; i < 4 ; i++)
      CHECK_EQ (Shown (made.Entries () [i]), std::string (shown [i])) ;
  CHECK_EQ (made.Entries () [0].Text, std::string ("%PROFILEDIR%\\Insert Menu")) ;
  // as long as nobody changes anything, nothing is written
  CHECK (made.Steps ().empty ()) ;

  CHECK_CONTEXT ("a folder by its name") ;
  CHECK_EQ (made.Find ("C:\\Windows\\Fonts\\"), 3) ;
  CHECK_EQ (made.Find ("c:/windows/FONTS"), 3) ;
  CHECK_EQ (made.Find ("C:\\Windows\\"), -1) ;
  CHECK_EQ (made.Find ("C:\\Windows\\Fonts\\a\\"), -1) ;
  CHECK_EQ (made.Find (""), -1) ;

  CHECK_CONTEXT ("gaps, and entries without a meaning") ;
  const PermittedList   odd ({ "", "", "C:\\a|this folder only", "", "|this folder only", "\\\\server\\b" }, { "C:\\" + std::string (400, 'x'), "C:\\a" }, Words) ;
  if (CHECK_EQ (odd.Entries ().size (), (size_t) 5))
  {
    CHECK_EQ (Shown (odd.Entries () [0]), std::string ("write C:\\a\\ alone")) ;
    CHECK_EQ (Shown (odd.Entries () [1]), std::string ("write - alone")) ;
    CHECK_EQ (Shown (odd.Entries () [2]), std::string ("write \\\\server\\b\\ all")) ;
    CHECK_EQ (Shown (odd.Entries () [3]), std::string ("read - all")) ;
    CHECK_EQ (Shown (odd.Entries () [4]), std::string ("read C:\\a\\ all")) ;
  }
  CHECK_EQ (odd.Find ("C:\\a\\"), 0) ;

  CHECK_CONTEXT ("nothing at all") ;
  CHECK (PermittedList ().Entries ().empty ()) ;
  CHECK (PermittedList (PermittedList::Section (), PermittedList::Section (PermittedMost), Words).Entries ().empty ()) ;

  // (the program does not read these numbers: they must not get others with which it would)
  CHECK_CONTEXT ("numbers beyond the last one") ;
  CHECK_EQ (PermittedList (Numbered (PermittedMost - 1, { "C:\\a", "C:\\b" }), PermittedList::Section (), Words).Entries ().size (), (size_t) 1) ;
}

TEST_GROUP (PermittedListChanges)
{
  const PermittedList::Section write = Numbered (1, { "%PROFILEDIR%\\Insert Menu", "C:\\a|this folder only", "D:\\b\\" }) ;
  const PermittedList::Section read = { "%INSTALLDIR%", "", "C:\\c|and its folders", "%FONTDIR%" } ;
  const PermittedList   list (write, read, Words) ;

  {
    CHECK_CONTEXT ("a new one") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Add ("E:\\new\\"), 3) ;
    CHECK_EQ (Shown (now.Entries () [3]), std::string ("write E:\\new\\ alone")) ;
    File file = Written (now, write, read) ;
    CHECK_EQ (file.Of [1] [3], std::string ("E:\\new\\|this folder only")) ;
    CHECK_EQ (file.Of [1] [0], std::string ("%PROFILEDIR%\\Insert Menu")) ;
    CHECK_EQ (file.Of [1] [1], std::string ("C:\\a|this folder only")) ;
    // the other section is as it was, gap and all
    CHECK_EQ (file.Of [0] [2], std::string ("C:\\c|and its folders")) ;
  }
  {
    CHECK_CONTEXT ("one goes") ;
    PermittedList now (list) ;
    now.Remove (1) ;
    CHECK_EQ (now.Entries ().size (), (size_t) 5) ;
    File file = Written (now, write, read) ;
    CHECK (!file.Has (true, "C:\\a|this folder only")) ;
    CHECK (file.Has (true, "D:\\b\\")) ;
    CHECK_EQ (file.Of [0].size (), (size_t) 3) ;
  }
  {
    CHECK_CONTEXT ("the last one that scenes may only read goes") ;
    PermittedList now (list) ;
    now.Remove (5) ;
    CHECK (!Written (now, write, read).Has (false, "%FONTDIR%")) ;
  }
  {
    CHECK_CONTEXT ("not only this folder") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (1, true, true), 1) ;
    CHECK_EQ (now.Entries () [1].Text, std::string ("C:\\a")) ;
    CHECK_EQ (Shown (now.Entries () [1]), std::string ("write C:\\a\\ all")) ;
    Written (now, write, read) ;
  }
  {
    CHECK_CONTEXT ("only this folder, one with a word") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (0, true, false), 0) ;
    CHECK_EQ (now.Entries () [0].Text, std::string ("%PROFILEDIR%\\Insert Menu|this folder only")) ;
    CHECK_EQ (now.Entries () [0].Folder, list.Entries () [0].Folder) ;
    Written (now, write, read) ;
  }
  {
    CHECK_CONTEXT ("scenes may only read there any more") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (1, false, false), 5) ;
    CHECK_EQ (Shown (now.Entries () [5]), std::string ("read C:\\a\\ alone")) ;
    File file = Written (now, write, read) ;
    CHECK (!file.Has (true, "C:\\a|this folder only")) ;
    CHECK_EQ (file.Of [0] [3], std::string ("C:\\a|this folder only")) ;
  }
  {
    CHECK_CONTEXT ("scenes may write there too") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (4, true, false), 3) ;
    // (whatever stands behind the mark: it stays as it is, since nothing about the folders has changed)
    CHECK_EQ (now.Entries () [3].Text, std::string ("C:\\c|and its folders")) ;
    CHECK_EQ (Shown (now.Entries () [3]), std::string ("write C:\\c\\ alone")) ;
    File file = Written (now, write, read) ;
    CHECK (!file.Has (false, "C:\\c|and its folders")) ;
    CHECK_EQ (file.Of [1] [3], std::string ("C:\\c|and its folders")) ;
  }
  {
    CHECK_CONTEXT ("both at once") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (5, true, false), 3) ;
    CHECK_EQ (now.Entries () [3].Text, std::string ("%FONTDIR%|this folder only")) ;
    Written (now, write, read) ;
  }
  {
    CHECK_CONTEXT ("nothing new") ;
    PermittedList now (list) ;
    CHECK_EQ (now.Change (3, false, true), 3) ;
    CHECK_EQ (now.Entries () [3].Text, std::string ("%INSTALLDIR%")) ;
    CHECK (now.Steps ().empty ()) ;
  }
  {
    CHECK_CONTEXT ("no such entry") ;
    PermittedList now (list) ;
    now.Remove (6) ;
    now.Remove (-1) ;
    CHECK_EQ (now.Change (6, true, true), -1) ;
    CHECK_EQ (now.Change (-1, true, true), -1) ;
    CHECK_EQ (now.Entries ().size (), (size_t) 6) ;
  }
  {
    CHECK_CONTEXT ("twice the same") ;
    const PermittedList::Section twice = { "C:\\a", "C:\\a", "C:\\b" } ;
    PermittedList now (twice, PermittedList::Section (), Words) ;
    now.Remove (0) ;
    CHECK_EQ (now.Entries ().size (), (size_t) 2) ;
    CHECK_EQ (Written (now, twice, PermittedList::Section ()).Of [1].size (), (size_t) 2) ;
  }
}

// An entry for one folder alone must stay one, whatever happens to the others: without its mark it would permit the folders in it too.
TEST_GROUP (PermittedListMark)
{
  const PermittedList::Section write = { "C:\\a\\", "C:\\b\\|this folder only", "C:\\c\\" } ;
  const std::string     marked = write [1] ;

  for (int gone = 0 ; gone < 3 ; gone++)
    for (int read = 0 ; read < 2 ; read++)
    {
      if (gone == 1)
        continue ;
      CHECK_CONTEXT ("the folders where scenes may %s, without number %d", read ? "read" : "write", gone) ;
      const PermittedList::Section none ;
      PermittedList list (read ? none : write, read ? write : none, Words) ;
      const int added = list.Add ("D:\\new\\") ;
      CHECK_EQ (added, read ? 0 : 3) ;
      File file = Written (list, read ? none : write, read ? write : none) ;
      CHECK (file.Has (read == 0, marked)) ;
      list.Remove (read ? gone + 1 : gone) ;
      file = Written (list, read ? none : write, read ? write : none) ;
      CHECK (file.Has (read == 0, marked)) ;
      CHECK (!file.Has (read == 0, write [gone])) ;
      // and it is read as what it was
      PermittedList::Section texts ;
      for (const auto& number : file.Of [read == 0])
        texts.push_back (number.second) ;
      const PermittedList again (read ? none : texts, read ? texts : none, Words) ;
      const int place = again.Find ("C:\\b\\") ;
      if (CHECK (place >= 0))
        CHECK (!again.Entries () [place].WithFolders) ;
    }
}

// Names that no folder can have, but that a file can: they stay as they are, and none is written anew.
TEST_GROUP (PermittedListStrange)
{
  const std::string     strange = "C:\\Users\\me|\\pictures\\|this folder only" ;
  const PermittedList::Section write = { "C:\\a\\", strange, "|", "C:\\b\\" } ;
  PermittedList         list (write, PermittedList::Section (), Words) ;

  CHECK_CONTEXT ("what it means") ;
  CHECK_EQ (Shown (list.Entries () [1]), std::string ("write C:\\Users\\me\\ alone")) ;

  CHECK_CONTEXT ("the others are changed") ;
  list.Remove (0) ;
  CHECK_EQ (list.Change (2, true, false), 2) ;
  File file = Written (list, write, PermittedList::Section ()) ;
  CHECK_EQ (file.Of [1] [0], strange) ;
  CHECK_EQ (file.Of [1] [1], std::string ("|")) ;
  CHECK_EQ (file.Of [1] [2], std::string ("C:\\b\\|this folder only")) ;

  CHECK_CONTEXT ("changed itself, it is written as what it means") ;
  PermittedList other (write, PermittedList::Section (), Words) ;
  CHECK_EQ (other.Change (1, true, true), 1) ;
  CHECK_EQ (other.Entries () [1].Text, std::string ("C:\\Users\\me")) ;

  // there is no text for these, and an empty one would stand for no entry, or push another one aside
  CHECK_CONTEXT ("no text") ;
  PermittedList         third (write, PermittedList::Section (), Words) ;
  CHECK_EQ (third.Add ("C:\\Users\\me|\\pictures\\"), -1) ;
  CHECK_EQ (third.Add (""), -1) ;
  CHECK_EQ (third.Change (2, true, true), -1) ;
  CHECK_EQ (third.Change (2, false, true), -1) ;
  CHECK_EQ (third.Entries ().size (), (size_t) 4) ;
  CHECK (third.Steps ().empty ()) ;
}

TEST_GROUP (PermittedListFull)
{
  std::vector<std::string> all ;

  for (int i = 0 ; i < PermittedMost ; i++)
    all.push_back ("C:\\" + std::to_string (i) + "\\") ;
  {
    CHECK_CONTEXT ("where scenes may write") ;
    PermittedList list (all, { "C:\\r" }, Words) ;
    CHECK_EQ (list.Entries ().size (), (size_t) PermittedMost + 1) ;
    CHECK_EQ (list.Add ("D:\\"), -1) ;
    CHECK_EQ (list.Change (PermittedMost, true, true), -1) ;
    CHECK (list.Steps ().empty ()) ;
    // in it there is no lack of room for a change
    CHECK_EQ (list.Change (5, true, false), 5) ;
    CHECK_EQ (list.Change (5, false, false), PermittedMost) ;
    CHECK_EQ (list.Add ("D:\\"), PermittedMost - 1) ;
    Written (list, all, { "C:\\r" }) ;
  }
  {
    CHECK_CONTEXT ("where they may read") ;
    PermittedList list (PermittedList::Section (), all, Words) ;
    CHECK_EQ (list.Add ("D:\\"), 0) ;
    CHECK_EQ (list.Change (0, false, false), -1) ;
    CHECK_EQ (list.Change (1, true, true), 1) ;
    CHECK_EQ (list.Change (0, false, false), PermittedMost) ;
    Written (list, PermittedList::Section (), all) ;
  }
}

TEST_GROUP (PermittedListInFile)
{
  static const char * const texts [] =
  {
    "C:\\pics\\", "C:\\pics\\|this folder only", "C:\\a = b\\", "C:\\a;b\\", "C:\\#a\\", " C:\\a\\", "C:\\a ", "\"C:\\a\"", "'C:\\a'", "\"C:\\a", "C:\\a'",
    "%PROFILEDIR%\\Insert Menu", "\\\\server\\b\\", "C:\\[a]\\", "C:\\\xE4\xF6\\"
  } ;
  char                  folder [MAX_PATH] = "" ;
  char                  name [MAX_PATH + 64] ;
  char                  text [1000] ;

  // it has to come back from Windows as it was
  GetTempPathA (sizeof (folder), folder) ;
  sprintf (name, "%spovwintests-permitted-%lu.ini", folder, (unsigned long) GetCurrentProcessId ()) ;
  for (size_t i = 0 ; i < sizeof (texts) / sizeof (texts [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", texts [i]) ;
    CHECK (WritePrivateProfileStringA ("Permitted Output Paths", std::to_string (i).c_str (), PermittedIniText (texts [i]).c_str (), name) != 0) ;
  }
  for (size_t i = 0 ; i < sizeof (texts) / sizeof (texts [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", texts [i]) ;
    GetPrivateProfileStringA ("Permitted Output Paths", std::to_string (i).c_str (), "", text, sizeof (text), name) ;
    CHECK_EQ (std::string (text), std::string (texts [i])) ;
  }
  CHECK_CONTEXT ("only where it is needed") ;
  CHECK_EQ (PermittedIniText ("C:\\pics\\"), std::string ("C:\\pics\\")) ;
  CHECK_EQ (PermittedIniText (""), std::string ()) ;
  DeleteFileA (name) ;
}

TEST_GROUP (PermittedHolds)
{
  const std::vector<std::string> others = { "C:\\Windows", "C:\\Users\\u\\AppData\\Roaming\\" } ;

  CHECK (HoldsOneOf ("C:\\", others)) ;
  CHECK (HoldsOneOf ("c:/users", others)) ;
  CHECK (HoldsOneOf ("C:\\Windows\\", others)) ;
  CHECK (!HoldsOneOf ("C:\\Windows\\Temp\\", others)) ;
  CHECK (!HoldsOneOf ("C:\\Users\\u2\\", others)) ;
  CHECK (!HoldsOneOf ("D:\\", others)) ;
  CHECK (!HoldsOneOf ("", others)) ;
  CHECK (!HoldsOneOf ("C:\\", std::vector<std::string> ())) ;
}
