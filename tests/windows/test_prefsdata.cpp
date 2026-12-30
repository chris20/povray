//******************************************************************************
///
/// @file tests/windows/test_prefsdata.cpp
///
/// Tests of the table of all settings that the Preferences show (pvprefsdata.cpp).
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
#include "cmedit/settings.h"
#include "cmedit/options.h"
#include "resource.h"
#include "pvcommands.h"
#include "pvprefsdata.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

//------------------------------------------------------------------------------------------------------------------------
// the rules' own data

// Each control that the pages were designed with, in the order of the design, and what stands for it in the table. 0: it is
// not there, with the reason in Missing.
struct Designed
{
  int                   Page ;
  const char            *Label ;
  int                   Id ;
} ;

const Designed          Design [] =
{
  { ppGeneral,      "Keep only one program running", pcSingle },
  { ppGeneral,      "Toolbar", pcToolbar },
  { ppGeneral,      "Tooltips on the toolbar buttons", pcTooltips },
  { ppGeneral,      "When minimized: only an icon beside the clock (system tray)", 0 },
  { ppGeneral,      "Check for updates regularly", pcUpdates },
  { ppGeneral,      "Send information about the computer with the check", pcSendInfo },
  { ppGeneral,      "Show the notices again that I have switched off", 0 },
  { ppKeyboard,     "Key set", IDC_KEYS_SET },
  { ppKeyboard,     "List of all commands with their keys: Press New Key, Assign, Remove, Reset", IDC_KEYS_FILTER },
  { ppFiles,        "Folder with the settings files", pcSettingsFolder },
  { ppFiles,        "Open the settings file of", pcFileProgram },
  { ppFiles,        "Daily backup copies to keep", 0 },
  { ppEditing,      "Tab size (columns)", pcTabSize },
  { ppEditing,      "The Tab key inserts", pcTabInserts },
  { ppEditing,      "Auto-indent", pcAutoIndent },
  { ppEditing,      "The caret may go beyond the end of a line", pcBeyondEnd },
  { ppEditing,      "Constrain the caret to the text", pcConstrain },
  { ppEditing,      "Block caret in overtype mode", pcOvertypeCaret },
  { ppEditing,      "Rectangular selection with Alt+Shift+arrow keys", pcColumnSelection },
  { ppEditing,      "Drag and drop selected text", pcDragText },
  { ppEditing,      "The Tab key also expands keywords", pcTabExpands },
  { ppEditing,      "Declared names in the Ctrl+Space list", pcDeclaredNames },
  { ppEditing,      "Regular-expression syntax", pcRegexSyntax },
  { ppEditing,      "The Find window opens with", pcFindCase },
  { ppEditing,      "Clear the find and replace history", pcClearHistory },
  { ppDisplay,      "Wrap long lines at the window edge", pcWordWrap },
  { ppDisplay,      "Zoom (points added to the font size)", pcZoom },
  { ppDisplay,      "Drawing", pcDrawing },
  { ppDisplay,      "Line numbers", pcLineNumbers },
  { ppDisplay,      "Fold margin", pcFoldMargin },
  { ppDisplay,      "Bookmark margin", pcBookmarkMargin },
  { ppDisplay,      "Change history", pcChangeHistory },
  { ppDisplay,      "Shade the current line", pcCurrentLine },
  { ppDisplay,      "Indentation guides", pcIndentGuides },
  { ppDisplay,      "Mark the other visible copies of a selected word", pcOccurrences },
  { ppDisplay,      "Light up matching braces", pcBraces },
  { ppDisplay,      "Error text beside the error line", pcErrorText },
  { ppDisplay,      "Syntax coloring", pcSyntax },
  { ppDisplay,      "Show spaces and tabs", pcWhiteSpace },
  { ppDisplay,      "Show line ends", pcLineEnds },
  { ppDisplay,      "Scroll bars", pcScrollBars },
  { ppDisplay,      "File tabs in several rows", pcTabRows },
  { ppColors,       "Lucida Console, 8.25 pt", pcFont },
  { ppColors,       "Black on White", pcBlackOnWhite },
  { ppColors,       "White on Black", pcWhiteOnBlack },
  { ppColors,       "Color of", pcColors },
  { ppSaving,       "When an open file is changed by another program", pcReload },
  { ppSaving,       "Files dropped on the window", pcDropped },
  { ppSaving,       "Save automatically every (minutes, 0 = never)", pcAutoSave },
  { ppSaving,       "Make a backup copy (.bak) the first time a file is saved", pcBackupFile },
  { ppSaving,       "Allow undo after a file is saved", pcUndoAfterSave },
  { ppSaving,       "Folder the Open dialog starts in", pcOpenFrom },
  { ppMacros,       "Saved macros", pcMacros },
  { ppPrinting,     "Font size (points, 0 = as in the editor)", pcPrintSize },
  { ppPrinting,     "Print in color", pcPrintColor },
  { ppPrinting,     "Print the styles of the editor", pcPrintStyles },
  { ppPrinting,     "At the edge of the page", pcPrintBorder },
  { ppPrinting,     "Page Setup ...", pcPageSetup },
  { ppRendering,    "Size, smooth edges, file type and animation", pcPicture },
  { ppRendering,    "Priority", pcPriority },
  { ppRendering,    "Number of threads", pcThreads },
  { ppRendering,    "Keep the computer awake while it renders", pcAwake },
  { ppRendering,    "Render queued files automatically", pcAutoRender },
  { ppRendering,    "Reload the queue at the next start", pcReloadQueue },
  { ppRendering,    "Run them minimized", pcMinimized },
  { ppRendering,    "Do not wait for them", pcNoWait },
  { ppRenderEnd,    "Do nothing, show a message, exit the program", pcWhenDone },
  { ppRenderEnd,    "Close the render window", pcCloseWindow },
  { ppRenderEnd,    "When a picture is finished", pcSoundDone },
  { ppRenderEnd,    "When there is an error in the scene", pcSoundError },
  { ppRenderEnd,    "When a render fails or is stopped", pcSoundFailed },
  { ppRenderWindow, "Open it", pcPlace },
  { ppRenderWindow, "Side", pcSide },
  { ppRenderWindow, "Distance from the main window", pcGap },
  { ppRenderWindow, "Follow the main window", pcFollow },
  { ppRenderWindow, "Keep it in front of the main window", pcAbove },
  { ppRenderWindow, "Give it the keyboard when it opens", pcKeyboardToIt },
  { ppRenderWindow, "Hide it when the main window is minimized", pcHideIt },
  { ppRenderWindow, "Show bright colors on an HDR screen", pcHdr },
  { ppRenderWindow, "Limit bright lights to", pcHdrLimit },
  { ppRenderWindow, "A drag with the mouse", pcDrag },
  { ppRenderWindow, "Keep the last picture during an animation", pcKeepPicture },
  { ppRenderWindow, "Show only 8 bits per color", pc8Bits },
  { ppUnderlay,     "Show behind", pcBehind },
  { ppUnderlay,     "Size", pcBehindSize },
  { ppUnderlay,     "Position (nine places)", pcBehindPlace },
  { ppUnderlay,     "Strength", pcStrength },
  { ppUnderlay,     "Protect the text's contrast", pcContrast },
  { ppUnderlay,     "Hold the picture back on the current line (%)", pcHoldBack },
  { ppUnderlay,     "Fade above and below it (lines)", pcFade },
  { ppUnderlay,     "Keep the render window hidden", pcHideRender },
  { ppMessages,     "Show the message pane when a render starts", pcPaneShows },
  { ppMessages,     "Open the file that has an error, at the place of the error", pcErrorFile },
  { ppMessages,     "Lucida Console, 8.25 pt", pcPaneFont },
  { ppMessages,     "The editor's font", pcPaneEditorFont },
  { ppMessages,     "Wrap long lines", pcPaneWrap },
  { ppMessages,     "Indent per level", pcPaneIndent },
  { ppMessages,     "Wrap at column (0 = window edge)", pcPaneWrapAt },
  { ppMessages,     "Height of the message pane under the editor", pcPaneHeight },
  { ppMessages,     "Own color and weight for", pcPaneColors },
  { ppMessages,     "Open at first", pcPaneBlocks },
  { ppMessages,     "Remember the state I last gave each kind of block", pcPaneRemember },
  { ppMessages,     "Lines kept", pcPaneLines },
  { ppInclude,      "Scenes find include files, pictures and fonts in these folders", 0 },
  { ppInclude,      "Always search the program's own include folder too", pcOwnInclude },
  { ppPermissions,  "Everywhere", pcRestrictions },
  { ppPermissions,  "Read everywhere, write only in the permitted folders (without any: nowhere)", pcRestrictions + 1 },
  { ppPermissions,  "Read and write only in the permitted folders", pcRestrictions + 2 },
  { ppPermissions,  "Permitted folders: Add, Remove", 0 },
  { ppPermissions,  "Scenes may start other programs", pcShellOuts },
  { ppPermissions,  "Scenes may use a camera (webcam)", pcCameraAllowed },
  { ppPermissions,  "Camera", pcCamera },
  { ppTools,        "Use extensions", pcExtensions },
  { ppTools,        "Extensions that are loaded", 0 },
  { ppTools,        "Edit the list of tools", pcToolList },
  { ppTools,        "Only print the commands of tools, for testing", 0 },
} ;

const struct
{
  const char            *Label ;
  const char            *Reason ;
}                       Missing [] =
{
  { "When minimized: only an icon beside the clock (system tray)", "the program cannot do it yet" },
  { "Show the notices again that I have switched off", "the program cannot do it yet" },
  { "Daily backup copies to keep", "no function sets it yet" },
  { "Scenes find include files, pictures and fonts in these folders", "the program cannot read and write the list yet" },
  { "Permitted folders: Add, Remove", "the program cannot take a folder out of the list yet" },
  { "Extensions that are loaded", "the program does not list them yet" },
  { "Only print the commands of tools, for testing", "no function sets it yet" },
} ;

// The entries of the menus with a tick or a bullet that are no lasting settings, and so are not in the Preferences.
const struct
{
  int                   Command ;
  const char            *Reason ;
}                       NotLasting [] =
{
  { CM_UNIXLINEENDS,          "belongs to the file that is shown" },
  { CM_SHOWMESSAGES,          "the pane is there or not, for now" },
  { CM_RENDERWINDOW,          "the window is there or not, for now" },
  { CM_RENDERSLEEP,           "a render pauses" },
  { CM_RECORDMACRO,           "a recording runs" },
  { CM_SELECTAREA,            "the next drag of the mouse selects an area" },
  { CM_SMOOTHEDGES,           "a render's own, in Picture Settings" },
  { CM_INDENTSTYLENONE,       "for the file that is shown; the page Editing has the setting for all" },
  { CM_INDENTSTYLELANGUAGE,   "for the file that is shown; the page Editing has the setting for all" },
  { CM_INDENTSTYLECOPY,       "for the file that is shown; the page Editing has the setting for all" },
} ;

// What no menu has and only the Preferences can set.
const int               OnlyHere [] =
{
  CM_SINGLEINSTANCE, CM_USETOOLTIPS, CM_CHECKNEWVERSION, CM_SENDSYSTEMINFO,
  CM_DROPEDITOR, CM_DROPRENDERER, CM_DROPQUEUE,
  CM_SYSTEMNOACTIVE, CM_SHELLOUTWAIT,
  CM_RENDERACTIVE, CM_RENDERHIDE, CM_PRESERVERENDERBITMAP, CM_RENDERDRAGSELECTS, CM_RENDERPLACEFIRST, CM_RENDERPLACEEVERY,
  CM_RENDERPLACELAST, CM_RENDERSIDEAUTO, CM_RENDERSIDELEFT, CM_RENDERSIDERIGHT, CM_RENDERPLACEOFFSET, CM_RENDERFOLLOWMOVING,
  CM_RENDERFOLLOWAFTER, CM_RENDERFOLLOWNEVER, CM_RENDERHDRAUTO, CM_RENDERHDROFF, CM_RENDERHDRMAX, CM_RENDERHDR8, CM_RENDERHDR4,
  CM_RENDERHDR2, CM_FORCE8BITS,
  CM_IO_NO_RESTRICTIONS, CM_IO_RESTRICT_WRITE, CM_IO_RESTRICT_READWRITE, CM_NO_SHELLOUTS, CM_ALLOWVIDEOCAPTURE,
  CM_USEEXTENSIONS,
} ;

// The editor's values as a fresh start has them, where the design says it: the control and the value.
const int               Fresh [] [2] =
{
  { pcTabSize, 4 }, { pcTabInserts, 1 }, { pcAutoIndent, 2 }, { pcBeyondEnd, 1 }, { pcConstrain, 0 }, { pcOvertypeCaret, 1 },
  { pcColumnSelection, 1 }, { pcDragText, 1 }, { pcTabExpands, 1 }, { pcDeclaredNames, 0 }, { pcRegexSyntax, 0 }, { pcWordWrap, 0 },
  { pcZoom, 0 }, { pcDrawing, 0 }, { pcLineNumbers, 0 }, { pcFoldMargin, 0 }, { pcBookmarkMargin, 1 }, { pcChangeHistory, 0 },
  { pcCurrentLine, 0 }, { pcIndentGuides, 0 }, { pcOccurrences, 0 }, { pcBraces, 1 }, { pcErrorText, 1 }, { pcSyntax, 1 },
  { pcWhiteSpace, 0 }, { pcLineEnds, 0 }, { pcScrollBars, 3 }, { pcTabRows, 1 }, { pcReload, 1 }, { pcAutoSave, 0 }, { pcBackupFile, 1 },
  { pcUndoAfterSave, 1 }, { pcPrintSize, 9 }, { pcPrintColor, 1 }, { pcPrintStyles, 0 }, { pcPrintBorder, 0 }, { pcPaneShows, 1 },
  { pcErrorFile, 1 }, { pcPaneHeight, 96 },
} ;

//------------------------------------------------------------------------------------------------------------------------
// helpers

std::string Lower (std::string s)
{
  std::transform (s.begin (), s.end (), s.begin (), [] (char c) { return ((char) tolower ((unsigned char) c)) ; }) ;
  return (s) ;
}

// the letter that Alt goes with, 0 if there is none
char Letter (const std::string& text)
{
  for (size_t i = 0 ; i + 1 < text.size () ; i++)
    if (text [i] == '&')
    {
      if (text [i + 1] != '&')
        return ((char) tolower ((unsigned char) text [i + 1])) ;
      i++ ;
    }
  return (0) ;
}

bool Plain (const std::string& text)
{
  for (char c : text)
    if (c < ' ' || c > '~')
      return (false) ;
  return (text.find ("  ") == std::string::npos && (text.empty () || (text [0] != ' ' && text [text.size () - 1] != ' '))) ;
}

const PrefRow *RowOf (int id)
{
  int row = PrefRowOf (id) ;

  return (row >= 0 ? &PrefRows [row] : NULL) ;
}

// the row of the editor's table that a value stands for
const OptionDef *EditorOption (const std::string& value)
{
  for (int i = 0 ; i < OptionDefCount ; i++)
    if (std::string (OptionDefs [i].Section) + "/" + OptionDefs [i].Key == value)
      return (&OptionDefs [i]) ;
  return (NULL) ;
}

bool HasValue (const PrefRow& row)
{
  return (row.Kind == pkCheck || row.Kind == pkRadio || row.Kind == pkCombo || row.Kind == pkNumber || row.Kind == pkSlider || row.Kind == pkPlaces) ;
}

}

//------------------------------------------------------------------------------------------------------------------------
// the table itself

TEST_GROUP (PreferencesTable)
{
  static const int starts [ppCount] =
  {
    pcSingle, pcKeys, pcSettingsFolder, pcTabSize, pcWordWrap, pcFontText, pcReload, pcMacros, pcPrintSize, pcPicture, pcWhenDone, pcPlace,
    pcBehind, pcPaneShows, pcIncludeFolders, pcRestrictions, pcExtensions
  } ;
  std::set<int> ids ;
  int page = -1 ;

  for (int i = 0 ; i < PrefRowCount ; i++)
  {
    const PrefRow& row = PrefRows [i] ;
    CHECK_CONTEXT ("row %d \"%s\"", i, row.Label) ;
    // page by page, each beginning with the title of a group
    if (row.Page != page)
    {
      CHECK_EQ (row.Page, page + 1) ;
      CHECK (row.Kind == pkGroup) ;
      CHECK_EQ (PrefFirstRow (row.Page), i) ;
      page = row.Page ;
    }
    CHECK (row.Label != NULL && Plain (row.Label)) ;
    CHECK (row.Name == NULL || Plain (row.Name)) ;
    CHECK (row.Words == NULL || (Plain (row.Words) && Lower (row.Words) != "" ? true : *row.Words == '\0')) ;
    CHECK ((row.Id == 0) == (row.Kind == pkGroup || row.Kind == pkNote)) ;
    if (row.Kind == pkGroup)
    {
      // no title without anything below it, and none that ends a page
      CHECK (i + 1 < PrefRowCount && PrefRows [i + 1].Page == row.Page && PrefRows [i + 1].Kind != pkGroup) ;
      CHECK (row.Label [strlen (row.Label) - 1] != ':') ;
    }
    else if (row.Kind == pkNote)
      CHECK (strchr (".:", row.Label [strlen (row.Label) - 1]) != NULL) ;
    if (row.Note != NULL)
      CHECK (Plain (row.Note) && row.Note [strlen (row.Note) - 1] == '.') ;
    if (row.Id == 0)
      continue ;

    // what a screen reader or the search calls it
    CHECK (PrefName (row) != "" || row.Kind == pkText) ;
    // the numbers: each once, those of a page behind the start of the page
    for (int c = 0 ; c < PrefControls (row) ; c++)
    {
      CHECK (ids.insert (row.Id + c).second) ;
      CHECK_EQ (PrefRowOf (row.Id + c), i) ;
      if (row.Kind == pkInner)
        continue ;
      CHECK (row.Id + c >= starts [page] && row.Id + c <= pcLast) ;
      CHECK (page + 1 == ppCount || row.Id + c < starts [page + 1]) ;
      CHECK_EQ (PrefRowOf (row.Id + c + PrefLabelOffset), i) ;
      CHECK_EQ (PrefRowOf (row.Id + c + PrefExtraOffset), i) ;
    }
    CHECK_EQ (PrefPartDialog (row.Id) != 0, row.Kind == pkPart) ;

    // each kind has what it needs
    size_t choices = PrefSplit (row.Choices).size () ;
    int commands = 0 ;
    while (commands < PrefMostChoices && row.Commands [commands] != 0)
      commands++ ;
    CHECK_EQ (HasValue (row), row.Family != pfNone && row.High > row.Low || row.Id == pcCamera) ;
    if (HasValue (row))
      CHECK_EQ (PrefSplit (row.Value).size (), 1u) ;
    if (row.Kind == pkCheck)
      CHECK (row.Low == 0 && row.High == 1 && choices == 0) ;
    if (row.Kind == pkRadio || (row.Kind == pkCombo && row.Id != pcCamera))
      CHECK (row.Low == 0 && row.High == (int) choices - 1 && choices > 1) ;
    if (row.Kind == pkNumber)
      CHECK (choices == 0 && row.Low < row.High) ;
    // a setting that commands set has one for each choice, one that a command turns on and off has that
    if (row.Family == pfCommand)
      CHECK_EQ (commands, (int) choices) ;
    if (row.Family == pfToggle)
      CHECK_EQ (commands, 1) ;
    for (int c = 0 ; c < commands ; c++)
      CHECK (CommandText (row.Commands [c]) != NULL) ;
    CHECK ((row.Flags & prInverted) == 0 || row.Kind == pkCheck) ;
    CHECK ((row.Flags & prWhenDone) == 0 || row.Kind == pkNumber) ;
    CHECK ((row.Flags & prBeside) == 0 || (i > 0 && PrefRows [i - 1].Page == page && PrefRows [i - 1].Kind != pkGroup && PrefRows [i - 1].Note == NULL)) ;
  }
  CHECK_EQ (page + 1, (int) ppCount) ;
  CHECK_EQ (PrefFirstRow (ppCount), PrefRowCount) ;

  // a value belongs to one control only (the buttons with a scheme of colors change what the list of colors shows)
  std::map<std::string, int> values ;
  for (int i = 0 ; i < PrefRowCount ; i++)
    for (const std::string& value : PrefSplit (PrefRows [i].Value))
    {
      CHECK_CONTEXT ("%s", value.c_str ()) ;
      CHECK (value.find ('/') != std::string::npos) ;
      CHECK (value == "Colours/*" || values.insert (std::make_pair (value, i)).second) ;
    }

  // the pages are those of the Options menu
  for (int p = 0 ; p < ppCount ; p++)
  {
    CHECK_CONTEXT ("page %d", p) ;
    CHECK (PrefPageName (p) != "" && PrefPageName (p).find ("...") == std::string::npos) ;
    CHECK (*PrefPageWords (p) != '\0') ;
    CHECK (*PrefPageHelp (p) != '\0') ;
  }
  CHECK_EQ (PrefPageName (ppPermissions), std::string ("Scene Permissions")) ;
}

// Alt and a letter goes to one control: each has one, no two on a page the same, and none that of the button that restores the
// defaults, which stands below every page.
TEST_GROUP (PreferencesLetters)
{
  for (int page = 0 ; page < ppCount ; page++)
  {
    std::map<char, std::string> used ;
    used ['g'] = "Restore Defaults for This Page" ;
    for (int i = PrefFirstRow (page) ; i < PrefFirstRow (page + 1) ; i++)
    {
      const PrefRow& row = PrefRows [i] ;
      std::vector<std::string> texts (1, row.Label) ;
      if (row.Kind == pkRadio)
        texts = PrefSplit (row.Choices) ;
      bool none = row.Kind == pkGroup || row.Kind == pkNote || row.Kind == pkText || row.Kind == pkPart ;
      for (const std::string& text : texts)
      {
        char letter = Letter (text) ;
        CHECK_CONTEXT ("%s, \"%s\": %c, also of \"%s\"", PrefPageName (page).c_str (), text.c_str (), letter != 0 ? letter : '-',
                       letter != 0 && used.count (letter) != 0 ? used [letter].c_str () : "") ;
        CHECK_EQ (letter == 0, none) ;
        if (letter != 0)
          CHECK (used.insert (std::make_pair (letter, text)).second) ;
      }
    }
  }
}

// every control of the design is there, on its page and in its order
TEST_GROUP (PreferencesDesign)
{
  int last = -1 ;
  size_t missing = 0 ;

  for (const Designed& designed : Design)
  {
    CHECK_CONTEXT ("%s, \"%s\"", PrefPageName (designed.Page).c_str (), designed.Label) ;
    if (designed.Id == 0)
    {
      bool known = false ;
      for (const auto& m : Missing)
        known = known || (m.Label != NULL && strcmp (m.Label, designed.Label) == 0) ;
      CHECK (known) ;
      missing++ ;
      continue ;
    }
    int row = PrefRowOf (designed.Id) ;
    if (!CHECK (row >= 0))
      continue ;
    CHECK_EQ (PrefRows [row].Page, designed.Page) ;
    // (the folder that the Open window starts in belongs to opening, and stands before what belongs to saving)
    if (designed.Id != pcOpenFrom)
    {
      CHECK (row >= last) ;
      last = row ;
    }
  }
  CHECK_EQ (sizeof (Design) / sizeof (Design [0]), 116u) ;
  CHECK_EQ (missing, (size_t) std::count_if (std::begin (Missing), std::end (Missing), [] (decltype (Missing [0]) m) { return (m.Label != NULL) ; })) ;
}

// what a menu sets for good can be set here too, and so can what no menu has any more
TEST_GROUP (PreferencesMenu)
{
  std::set<int> exceptions ;

  for (const auto& e : NotLasting)
    exceptions.insert (e.Command) ;
  for (const std::vector<MenuRow> *rows : { &BarRows (), &ClickRows () })
    for (const MenuRow& row : *rows)
    {
      if (row.Kind != mrTick && row.Kind != mrBullet)
        continue ;
      CHECK_CONTEXT ("\"%s\" (%d)", row.Text, row.Id) ;
      CHECK ((PrefRowOfCommand (row.Id) >= 0) != (exceptions.count (row.Id) != 0)) ;
    }
  for (int command : OnlyHere)
  {
    CHECK_CONTEXT ("command %d", command) ;
    CHECK (PrefRowOfCommand (command) >= 0) ;
    CHECK_EQ (CommandHeading (command), 0) ;
  }
  CHECK_EQ (PrefRowOfCommand (0), -1) ;
  CHECK_EQ (PrefRowOfCommand (CM_SAVE), -1) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the editor's settings: the table says of each what the editor's own table says

TEST_GROUP (PreferencesEditorValues)
{
  for (int i = 0 ; i < PrefRowCount ; i++)
  {
    const PrefRow& row = PrefRows [i] ;
    if (row.Family != pfEditor)
      continue ;
    CHECK_CONTEXT ("%s", row.Value) ;
    for (const std::string& value : PrefSplit (row.Value))
    {
      const OptionDef *option = EditorOption (value) ;
      if (!CHECK (option != NULL))
        continue ;
      CHECK_EQ (HasValue (row), option->Type != otSpecial) ;
      CHECK_EQ (OptionIndex (value.c_str ()), option->Type == otSpecial ? -1 : (int) (option - OptionDefs)) ;
      if (option->Type == otSpecial)
        continue ;
      CHECK_EQ (row.Low, option->Min) ;
      CHECK_EQ (row.High, option->Max) ;
      CHECK_EQ ((int) PrefSplit (row.Choices).size (), option->Type == otChoice ? option->Max + 1 : 0) ;
      CHECK (row.Kind == (option->Type == otCheck ? pkCheck : option->Type == otNumber ? pkNumber : pkCombo)) ;
    }
  }

  // and none of the editor's settings is without a control
  for (int i = 0 ; i < OptionDefCount ; i++)
  {
    std::string key = std::string (OptionDefs [i].Section) + "/" + OptionDefs [i].Key ;
    CHECK_CONTEXT ("%s", key.c_str ()) ;
    bool found = false ;
    for (int r = 0 ; r < PrefRowCount && !found ; r++)
      if (key == "Messages/*")
        found = PrefRows [r].Family == pfMessages ;
      else
        found = PrefRows [r].Family == pfEditor && PrefHoldsKey (PrefRows [r], key) ;
    CHECK (found) ;
  }

  for (const auto& fresh : Fresh)
  {
    const PrefRow *row = RowOf (fresh [0]) ;
    if (!CHECK (row != NULL))
      continue ;
    CHECK_CONTEXT ("%s", row->Value) ;
    const OptionDef *option = EditorOption (row->Value) ;
    if (CHECK (option != NULL))
      CHECK_EQ (OptionDefault ((int) (option - OptionDefs)), fresh [1]) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// the small functions

TEST_GROUP (PreferencesNumbers)
{
  int value = 77 ;

  CHECK (PrefNumber ("12", 0, 60, &value) && value == 12) ;
  CHECK (PrefNumber (" 5 ", 0, 60, &value) && value == 5) ;
  CHECK (PrefNumber ("-10", -10, 60, &value) && value == -10) ;
  CHECK (PrefNumber ("+3", -10, 60, &value) && value == 3) ;
  CHECK (PrefNumber ("0", 0, 60, &value) && value == 0) ;
  CHECK (PrefNumber ("5000000", 1000, 5000000, &value) && value == 5000000) ;
  value = 77 ;
  CHECK (!PrefNumber ("", 0, 60, &value)) ;
  CHECK (!PrefNumber (" ", 0, 60, &value)) ;
  CHECK (!PrefNumber ("-", -10, 60, &value)) ;
  CHECK (!PrefNumber ("61", 0, 60, &value)) ;
  CHECK (!PrefNumber ("-1", 0, 60, &value)) ;
  CHECK (!PrefNumber ("-11", -10, 60, &value)) ;
  CHECK (!PrefNumber ("12a", 0, 60, &value)) ;
  CHECK (!PrefNumber ("1 2", 0, 60, &value)) ;
  CHECK (!PrefNumber ("99999999999999999999", 0, 2147483647 - 1, &value)) ;
  CHECK (!PrefNumber ("-99999999999999999999", -2147483647, 60, &value)) ;
  CHECK_EQ (value, 77) ;
}

TEST_GROUP (PreferencesTexts)
{
  CHECK_EQ (PrefPlain ("Save &automatically"), std::string ("Save automatically")) ;
  CHECK_EQ (PrefPlain ("Black && White"), std::string ("Black & White")) ;
  CHECK_EQ (PrefPlain ("End&"), std::string ("End")) ;
  CHECK_EQ (PrefPlain (""), std::string ("")) ;
  CHECK_EQ (PrefPlain (NULL), std::string ("")) ;

  CHECK_EQ (PrefSplit ("a|b c|d").size (), 3u) ;
  CHECK_EQ (PrefSplit ("a|b c|d") [1], std::string ("b c")) ;
  CHECK_EQ (PrefSplit ("a").size (), 1u) ;
  CHECK_EQ (PrefSplit ("").size (), 0u) ;
  CHECK_EQ (PrefSplit (NULL).size (), 0u) ;
  CHECK_EQ (PrefSplit ("a||b") [1], std::string ("")) ;

  CHECK_EQ (PrefName (*RowOf (pcSingle)), std::string ("Keep only one program running")) ;
  CHECK_EQ (PrefName (*RowOf (pcFont)), std::string ("Font of the editor")) ;
  CHECK_EQ (PrefName (*RowOf (pcPageSetup)), std::string ("Page Setup")) ;

  CHECK_EQ (PrefRowOf (0), -1) ;
  CHECK_EQ (PrefRowOf (-1), -1) ;
  CHECK_EQ (PrefRowOf (1), -1) ;
  CHECK_EQ (PrefRowOf (pcSingle + PrefLabelOffset), PrefRowOf (pcSingle)) ;
  CHECK_EQ (PrefRowOf (pcTabSize + PrefExtraOffset), PrefRowOf (pcTabSize)) ;
  CHECK_EQ (PrefRowOf (pcWhenDone + 2), PrefRowOf (pcWhenDone)) ;
  CHECK_EQ (PrefRowOf (pcWhenDone + 3), -1) ;
  CHECK_EQ (PrefRowOf (pcBehindPlace + 8), PrefRowOf (pcBehindPlace)) ;
  CHECK_EQ (PrefControls (*RowOf (pcWhenDone)), 3) ;
  CHECK_EQ (PrefControls (*RowOf (pcBehindPlace)), 9) ;
  CHECK_EQ (PrefControls (*RowOf (pcPriority)), 1) ;

  CHECK (PrefHoldsKey (*RowOf (pcTabSize), "Editor/TabSize")) ;
  CHECK (!PrefHoldsKey (*RowOf (pcTabSize), "Editor/TabSiz")) ;
  CHECK (PrefHoldsKey (*RowOf (pcColors), "Styles/Text")) ;
  CHECK (PrefHoldsKey (*RowOf (pcPaneColors), "Messages/ColourWarning")) ;
  CHECK (!PrefHoldsKey (*RowOf (pcPaneColors), "Messages/Zoom")) ;
  CHECK (!PrefHoldsKey (*RowOf (pcPicture), "Messages/Zoom")) ;
}
