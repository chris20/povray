//******************************************************************************
///
/// @file windows/pvsearch.cpp
///
/// Finds commands and settings by the words that somebody types.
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
#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "resource.h"
#include "pvcommands.h"
#include "pvprefsdata.h"
#include "pvsearch.h"

namespace povwin
{

namespace
{

// what a hit in each of these places counts
const double            InName = 10 ;
const double            InWords = 8 ;               // words that mean the same
const double            InPageWords = 7 ;           // the same of a page: a setting on it that has them too comes first
const double            InOldName = 6 ;
const double            InChoices = 5 ;             // of a setting
const double            InPageName = 4 ;
const double            InPath = 3 ;                // the way through the menus
const double            InSentence = 1.5 ;          // the one of the status line

// and how much each kind of thing counts beside the others
const double            WeightPage = 1.05 ;
const double            WeightSetting = 0.97 ;
const double            WeightInner = 0.75 ;        // a button or a field of a list on a page: the list itself comes first
const double            WeightState = 0.8 ;         // a tick or a bullet in a menu: a setting too, or for the moment only
const double            WeightList = 0.9 ;          // what the user has put into a menu
const double            WeightFile = 0.7 ;          // names of files: they come after the program's own
const double            WeightInsert = 0.35 ;       // what is ready to insert: a thousand names, which are words of the menus too
const double            WeightWholeName = 0.45 ;    // the least, if the whole name was typed
const double            WeightMain = 1.45 ;

// the commands that somebody who types a single word means most often
const int               MainCommands [] =
{
  CM_STARTRENDER, CM_STOPRENDER, CM_PREFERENCES, CM_OPENFILE, CM_SAVE, CM_FIND, CM_UNDO, CM_COPY, CM_PASTE, CM_SHOWMESSAGES
} ;

// words that say nothing about what is looked for
const char              *Fillers [] =
{
  "a", "an", "the", "to", "of", "in", "on", "at", "for", "my", "i", "is", "it", "do", "how", "want", "by", "with", "and", "or"
} ;

std::string Small (const std::string &text)
{
  std::string result = text ;

  for (char &c : result)
    if (c >= 'A' && c <= 'Z')
      c = (char) (c - 'A' + 'a') ;
  return (result) ;
}

// (the letters of other languages are letters too: a word with one is not two words)
bool InWord (char c)
{
  return ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (unsigned char) c >= 0x80) ;
}

std::string Join (const std::vector<std::string> &words)
{
  std::string result ;

  for (const std::string &word : words)
    result += (result.empty () ? "" : " ") + word ;
  return (result) ;
}

void AddField (FindEntry &entry, const std::string &text, double weight)
{
  if (!text.empty ())
    entry.Fields.push_back (std::make_pair (Small (text), weight)) ;
}

FindEntry Entry (FindKind kind, int id, const std::string &name, const std::string &place, double weight)
{
  FindEntry entry ;

  entry.Kind = kind ;
  entry.Id = id ;
  entry.Name = name ;
  entry.Place = place ;
  entry.Weight = weight ;
  AddField (entry, name, InName) ;
  return (entry) ;
}

// the old names of the commands for which this is true, one after the other
std::string OldNamesOf (const std::function<bool (int id)> &same)
{
  std::vector<std::string> names ;

  for (int i = 0 ; i < OldNameCount ; i++)
    if (same (OldNames [i].Id))
      names.push_back (OldNames [i].Name) ;
  return (Join (names)) ;
}

// where an entry of the bar stands, without itself: "Render > Size and Quality"
std::string PlaceOf (int id)
{
  std::string path = CommandPath (id) ;
  size_t last = path.rfind (" > ") ;

  return (last == std::string::npos ? "" : path.substr (0, last)) ;
}

double BestHit (const FindEntry &entry, const std::string &word)
{
  double best = 0 ;

  for (const auto &field : entry.Fields)
    best = std::max (best, FindHit (field.first, word) * field.second) ;
  return (best) ;
}

}

// The names the entries had in the menus of version 3.7 and of the betas before the menus were put in order; those that have
// a word more than the entry has now, with the words the search knows for it.
const OldName           OldNames [] =
{
  { CM_NEWFILE,                  "New File" },
  { CM_LINESORTASC,              "Sort Lines A To Z" },
  { CM_LINESORTDESC,             "Sort Lines Z To A" },
  { CM_COMMENTTOGGLE,            "Toggle Line Comment" },
  { CM_EOLCRLF,                  "Windows (CR LF)" },
  { CM_SETREPEATCOUNT,           "Set Repeat Count" },
  { CM_INDENTSTYLECOPY,          "Copy From Previous Line" },
  { CM_AUTOLOADERRORFILE,        "Auto-Load Error File" },
  { CM_SHOWPARSEMESSAGES,        "Auto-Show Parse Messages" },
  { CM_AUTOSAVE,                 "Auto-Save Delay" },
  { CM_CREATEBACKUPS,            "Create Backups" },
  { CM_UNDOAFTERSAVE,            "Allow Undo After Manual Save" },
  { CM_CURSORBEYONDEOL,          "Click Beyond EOL" },
  { CM_OVERLAYKEYWORDEXPANSION,  "Overlay Keyword Expansion On Tab Key" },
  { CM_SHOWMESSAGES,             "Show Message Window" },
  { CM_BRACEHIGHLIGHT,           "Brace Highlight" },
  { CM_CHANGEHISTORY,            "Change History Margin" },
  { CM_HIGHLIGHTLINE,            "Highlight Current Line" },
  { CM_HIGHLIGHTOCCURRENCES,     "Highlight Occurrences Of Selected Word" },
  { CM_COMPLETEIDENTIFIERS,      "Declared Names In Keyword List" },
  { CM_PROPERTIES,               "Editor Preferences" },
  { CM_AUTORENDER,               "Auto Render" },
  { CM_SYSTEMNOACTIVE,           "Minimize Shellouts" },
  { CM_SHELLOUTWAIT,             "No Shellout Wait" },
  { CM_USETOOLBAR,               "Show Toolbar" },
  { CM_SHOWMAINWINDOW,           "Place in System Tray" },
  { CM_IO_NO_RESTRICTIONS,       "No Restrictions" },
  { CM_IO_RESTRICT_WRITE,        "Allow Read, Restrict Write" },
  { CM_IO_RESTRICT_READWRITE,    "Restrict Read And Write" },
  { CM_NO_SHELLOUTS,             "Disable Starting Other POV-Rays" },
  { CM_CHECKNEWVERSION,          "Periodically Check For Updates" },
  { CM_SENDSYSTEMINFO,           "Include System Information" },
  { CM_CHECKUPDATENOW,           "Check For Update Now" },
  { CM_ALLOWVIDEOCAPTURE,        "Allow scenes to use video capture" },
  { CM_USETOOLTIPS,              "Show Tooltips" },
  { CM_MESSAGEOPTIONS,           "Message Pane Preferences" },
  { CM_FORCE8BITS,               "Force 8 Bit Display" },
  { CM_PRESERVERENDERBITMAP,     "Preserve Contents During Animation" },
  { CM_RENDERACTIVE,             "Get Focus On Creation" },
  { CM_RENDERPLACELAST,          "Where It Was Last Left" },
  { CM_RENDERFOLLOWNEVER,        "Don't Follow Main" },
  { CM_RENDERHDRAUTO,            "Automatic (When the Monitor Is in HDR Mode)" },
  { CM_RENDERHDRMAX,             "Highlights up to the Display's Maximum" },
  { CM_RENDERHDR8,               "Highlights up to 8 Times White" },
  { CM_RENDERHDR4,               "Highlights up to 4 Times White" },
  { CM_RENDERHDR2,               "Highlights up to 2 Times White" },
  { CM_LOADTOOLMENU,             "Re-load Tool Menu" },
  { CM_CLOSECURRENTFILE,         "Close Window" },
  { CM_HELPBUGS,                 "Bug Reporting" },
  { CM_GOPOVRAYORG,              "Go to the POV-Ray Web Site" },
} ;

const int               OldNameCount = sizeof (OldNames) / sizeof (OldNames [0]) ;

void FindAddSettings (FindIndex &Index)
{
  for (int page = 0 ; page < ppCount ; page++)
  {
    FindEntry entry = Entry (fkPage, page, PrefPageName (page), "A page of the Preferences", WeightPage) ;
    AddField (entry, PrefPageWords (page), InPageWords) ;
    AddField (entry, OldNamesOf ([page] (int id) { return (CommandInBar (id) == CM_FIRSTPREFSPAGE + page) ; }), InOldName) ;
    Index.push_back (entry) ;
  }
  for (int i = 0 ; i < PrefRowCount ; i++)
  {
    const PrefRow &row = PrefRows [i] ;
    // (a button that chooses the path before it is found with that path)
    if (row.Id == 0 || PrefName (row).empty () || PrefPlain (row.Label) == "Browse ...")
      continue ;
    // a button for a command that can be found itself would only be a longer way to it
    int command = row.Kind == pkButton && row.Commands [0] != 0 ? CommandInBar (row.Commands [0]) : 0 ;
    if (command != 0 && std::any_of (Index.begin (), Index.end (), [command] (const FindEntry &e) { return (e.Kind == fkCommand && e.Id == command) ; }))
      continue ;
    FindEntry entry = Entry (fkSetting, row.Id, PrefName (row), "Preferences > " + PrefPageName (row.Page),
                             row.Kind == pkInner ? WeightInner : WeightSetting) ;
    std::string words = row.Words != NULL ? row.Words : "" ;
    for (int id : row.Commands)
      if (id != 0)
        words += std::string (" ") + CommandWords (id) ;
    AddField (entry, words, InWords) ;
    AddField (entry, OldNamesOf ([&row] (int id) { return (std::count (row.Commands, row.Commands + PrefMostChoices, id) != 0) ; }),
              InOldName) ;
    AddField (entry, PrefPageName (row.Page), InPageName) ;
    if (row.Choices != NULL)
      AddField (entry, PrefPlain (row.Choices), InChoices) ;
    Index.push_back (entry) ;
  }
}

// "scene.pov" for "1. scene.pov" and "10 scene.pov": files stand in the menus with a number in front
static std::string WithoutNumber (const std::string &text)
{
  size_t at = text.find_first_not_of ("0123456789") ;

  if (at == 0 || at == std::string::npos)
    return (text) ;
  at += text [at] == '.' ? 1 : 0 ;
  return (at + 1 < text.size () && text [at] == ' ' ? text.substr (at + 1) : text) ;
}

void FindAddCommands (FindIndex &Index, const FindListFunction &Entries)
{
  for (const MenuRow &row : BarRows ())
  {
    // (the pages of the Preferences are there already)
    if (row.Level == 0 || (row.Id >= CM_FIRSTPREFSPAGE && row.Id <= CM_LASTPREFSPAGE))
      continue ;
    if (row.Kind == mrEntry || row.Kind == mrTick || row.Kind == mrBullet)
    {
      bool main = std::count (std::begin (MainCommands), std::end (MainCommands), row.Id) != 0 ;
      FindEntry entry = Entry (fkCommand, row.Id, CommandName (row.Id), PlaceOf (row.Id),
                               main ? WeightMain : row.Kind == mrEntry ? 1 : WeightState) ;
      AddField (entry, CommandWords (row.Id), InWords) ;
      AddField (entry, OldNamesOf ([&row] (int id) { return (CommandInBar (id) == row.Id) ; }), InOldName) ;
      AddField (entry, CommandPath (row.Id), InPath) ;
      AddField (entry, CommandHelp (row.Id), InSentence) ;
      Index.push_back (entry) ;
    }
    else if (row.Kind == mrList && Entries)
    {
      bool files = row.Id == CM_LISTRECENT || row.Id == CM_LISTOLDER || row.Id == CM_LISTTABS ;
      double weight = files ? WeightFile : row.Id == CM_LISTINSERT ? WeightInsert : WeightList ;
      for (const MenuListCommand &command : Entries (row.Id))
      {
        std::string place = PlaceOf (row.Id) + (command.Place.empty () ? "" : " > " + command.Place) ;
        FindEntry entry = Entry (fkCommand, command.Id, files ? WithoutNumber (command.Text) : command.Text, place, weight) ;
        AddField (entry, CommandWords (row.Id), InWords) ;
        AddField (entry, place, InPath) ;
        Index.push_back (entry) ;
      }
    }
  }
}

std::string FindPlaceText (const FindEntry &Entry, bool Possible)
{
  return ((Entry.Kind == fkCommand ? "Command: " : Entry.Kind == fkSetting ? "Setting: " : "") + Entry.Place + (Possible ? "" : " (not possible now)")) ;
}

std::string FindLookUpText (const std::string &Typed)
{
  const size_t          most = 30 ;                 // (the button is as wide as the window)
  size_t                begin = Typed.find_first_not_of (' ') ;
  std::string           word, text ;

  if (begin == std::string::npos)
    return ("&Look Up a Word in the Scene Language Help") ;
  word = Typed.substr (begin, Typed.find_last_not_of (' ') + 1 - begin) ;
  if (word.size () > most)
  {
    // (a letter can have two bytes)
    const char *at = word.c_str () ;
    while (CharNextA (at) - word.c_str () <= (ptrdiff_t) most)
      at = CharNextA (at) ;
    word = word.substr (0, at - word.c_str ()) + "..." ;
  }
  for (char c : word)
    text += c == '&' ? std::string ("&&") : std::string (1, c) ;
  return ("&Look Up \"" + text + "\" in the Scene Language Help") ;
}

std::vector<std::string> FindWords (const std::string &Typed)
{
  std::vector<std::string> all, words ;
  std::string           word ;

  for (char c : Small (Typed) + " ")
  {
    if (InWord (c) || c == '.' || c == '+' || c == '#')
      word += c ;
    else if (!word.empty ())
    {
      all.push_back (word) ;
      word.clear () ;
    }
  }
  for (const std::string &one : all)
    if (std::none_of (std::begin (Fillers), std::end (Fillers), [&one] (const char *filler) { return (one == filler) ; }))
      words.push_back (one) ;
  // (somebody who types only little words means them)
  return (words.empty () ? all : words) ;
}

double FindHit (const std::string &Text, const std::string &Word)
{
  double best = 0 ;

  if (Word.empty ())
    return (0) ;
  for (size_t at = Text.find (Word) ; at != std::string::npos ; at = Text.find (Word, at + 1))
  {
    bool begins = at == 0 || !InWord (Text [at - 1]) ;
    bool ends = at + Word.size () == Text.size () || !InWord (Text [at + Word.size ()]) ;
    best = std::max (best, begins && ends ? 3 : begins ? 2 : Word.size () > 3 ? 0.4 : 0) ;
  }
  return (best) ;
}

std::vector<int> FindIn (const FindIndex &Index, const std::string &Typed, int Most)
{
  struct Hit
  {
    int                 Entry ;
    double              Score ;
    int                 Words ;                     // how many of them it has
  } ;

  std::vector<std::string> words = FindWords (Typed) ;
  std::string           joined = Join (words) ;
  std::string           typed = Small (Typed) ;
  std::vector<Hit>      hits ;
  std::vector<int>      result ;
  int                   mostWords = 0 ;

  typed.erase (0, typed.find_first_not_of (' ')) ;
  typed.erase (typed.find_last_not_of (' ') + 1) ;
  for (size_t i = 0 ; i < Index.size () && !words.empty () ; i++)
  {
    const FindEntry &entry = Index [i] ;
    const std::string &name = entry.Fields [0].first ;
    Hit hit = { (int) i, 0, 0 } ;
    for (const std::string &word : words)
    {
      double best = BestHit (entry, word) ;
      if (best == 0 && word.size () > 4 && word.back () == 's')
        best = 0.8 * BestHit (entry, word.substr (0, word.size () - 1)) ;       // "borders" finds the border
      if (best > 0)
        hit.Words++ ;
      hit.Score += best ;
    }
    if (hit.Words == 0)
      continue ;
    if (name == typed)
      hit.Score += 40 ;
    else if (name.compare (0, joined.size (), joined) == 0)
      hit.Score += 12 ;
    else if (std::any_of (entry.Fields.begin (), entry.Fields.end (), [&joined] (const std::pair<std::string, double> &field)
                          { return (field.second > InSentence && FindHit (field.first, joined) > 1) ; }))
      hit.Score += 7 ;                              // all words stand together somewhere
    hit.Score *= name == typed ? std::max (entry.Weight, WeightWholeName) : entry.Weight ;
    mostWords = std::max (mostWords, hit.Words) ;
    hits.push_back (hit) ;
  }
  // only what has as many of the words as anything has; of two that are as good, the one that stands first
  hits.erase (std::remove_if (hits.begin (), hits.end (), [mostWords] (const Hit &hit) { return (hit.Words < mostWords) ; }), hits.end ()) ;
  std::stable_sort (hits.begin (), hits.end (), [] (const Hit &a, const Hit &b) { return (a.Score > b.Score) ; }) ;
  for (const Hit &hit : hits)
    if ((int) result.size () < Most)
      result.push_back (hit.Entry) ;
  return (result) ;
}

}
