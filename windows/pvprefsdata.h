//******************************************************************************
///
/// @file windows/pvprefsdata.h
///
/// The table of all settings that the Preferences show, and what can be worked out
/// from it without a window.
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

#ifndef POVRAY_WINDOWS_PVPREFSDATA_H
#define POVRAY_WINDOWS_PVPREFSDATA_H

#include <string>
#include <vector>

#include "pvprefs.h"                // the pages

namespace povwin
{

// One table says what each page of the Preferences holds, from the top to the bottom: the pages are made from it, and the
// search looks in it. It knows nothing of the values, only where they are kept; pvprefsvalues.cpp reads and sets them.

// what a row of the table makes of itself
enum PrefKind
{
  pkGroup,                          // the title of a group; every page begins with one
  pkNote,                           // a sentence that belongs to the group
  pkCheck,                          // a tick box
  pkRadio,                          // one of several, each with a button of its own
  pkCombo,                          // one of several, in a list that drops down
  pkNumber,                         // a field for a number, with two arrows
  pkSlider,                         // a slider from 0 to 100, with its value in percent behind it
  pkText,                           // a text that is only shown (a path, a font); what changes it stands behind it
  pkButton,
  pkPlaces,                         // nine buttons: where the picture stands behind the text
  pkPart,                           // a dialog from pvengine.rc within the page: a list with its buttons, ...
  pkInner                           // one of the controls of such a part; it is in the table for the search
} ;

// which part of the program keeps a value, and so how it is read and set
enum PrefFamily
{
  pfNone,                           // no value: it does something, or shows something
  pfEditor,                         // pvedit.ini, a row of OptionDefs (cmedit\options.cpp)
  pfMessages,                       // pvedit.ini, the message pane's (cmedit\msgoptions.cpp)
  pfToggle,                         // pvengine.ini: its command turns it on and off (toggles [] in pvmisc.cpp)
  pfCommand,                        // pvengine.ini: a command for each choice sets it
  pfProgram,                        // pvengine.ini: a function takes the value
  pfPicture                         // pvengine.ini: the picture behind the text (pvunderlay.h)
} ;

enum PrefFlags
{
  prBeside      = 1,                // it stands behind the control before it, not below
  prInverted    = 2,                // the tick means that the value is off
  prWhenDone    = 4,                // a number that is only taken when its field is left: each value on the way to it would do harm
  prUnder       = 8,                // it belongs to the tick box above it, and stands below that one's text
  prField       = 16,               // a text that is a path: it stands in a field, from which it can be copied
  prNoUpdates   = 32                // only there in a build that does not look for updates
} ;

// The numbers of the controls. Those of a page follow each other from a number of its own. A control's label has its number
// and PrefLabelOffset, the arrows of a number and the percentage of a slider PrefExtraOffset. The controls of a part keep
// the numbers they have in pvengine.rc.
//
// All numbers in the window are from 5000 to 5999: 5000 to 5020 those of its frame (resource.h), up to 5310 those of the
// controls in the pages, up to 5610 their labels, up to 5910 the rest. The dialogs are 6070 to 6099.
enum PrefControl
{
  pcFirst = 5021,
  // General
  pcSingle = pcFirst, pcToolbar, pcTooltips, pcTray, pcUpdates, pcSendInfo, pcNotices,
  // Keyboard
  pcKeys = 5031,
  // Settings Files
  pcSettingsFolder = 5041, pcOpenFolder, pcFileProgram, pcFileEditor, pcFileKeys, pcFileMacros, pcBackupCopies,
  // Editing
  pcTabSize = 5051, pcTabInserts, pcAutoIndent, pcBeyondEnd, pcConstrain, pcOvertypeCaret, pcColumnSelection, pcDragText,
  pcTabExpands, pcDeclaredNames, pcRegexSyntax, pcFindCase, pcFindWord, pcFindRegex, pcClearHistory,
  // Editor Display
  pcWordWrap = 5071, pcZoom, pcDrawing, pcLineNumbers, pcFoldMargin, pcBookmarkMargin, pcChangeHistory, pcCurrentLine,
  pcIndentGuides, pcOccurrences, pcBraces, pcErrorText, pcSyntax, pcWhiteSpace, pcLineEnds, pcScrollBars, pcTabRows,
  // Fonts and Colors
  pcFontText = 5096, pcFont, pcBlackOnWhite, pcWhiteOnBlack, pcColors, pcColorsLoad, pcColorsSave,
  // Opening and Saving
  pcReload = 5111, pcDropped, pcAutoSave, pcBackupFile, pcUndoAfterSave, pcOpenFrom, pcOpenFromBrowse,
  // Macros
  pcMacros = 5126,
  // Printing
  pcPrintSize = 5136, pcPrintColor, pcPrintStyles, pcPrintBorder, pcPrintNumbers, pcPrintDate, pcPrintName, pcMargins, pcPageSetup,
  // Rendering
  pcPicture = 5151, pcPriority, pcThreads, pcAwake, pcAutoRender, pcReloadQueue, pcMinimized, pcNoWait,
  // When a Render Ends
  pcWhenDone = 5166,                // (three buttons)
  pcCloseWindow = 5170, pcSoundDone, pcSoundDoneFile, pcSoundDoneBrowse, pcSoundError, pcSoundErrorFile, pcSoundErrorBrowse,
  pcSoundFailed, pcSoundFailedFile, pcSoundFailedBrowse,
  // Render Window
  pcPlace = 5186, pcSide, pcGap, pcShift, pcFollow, pcAbove, pcKeyboardToIt, pcHideIt, pcHdr, pcHdrLimit, pcDrag, pcKeepPicture, pc8Bits,
  // Picture Behind the Text
  pcBehind = 5211, pcBehindSize, pcStrength, pcContrast, pcHoldBack, pcFade, pcHideRender,
  pcBehindPlace = 5221,             // (nine buttons)
  // Messages
  pcPaneShows = 5236, pcErrorFile, pcPaneFontText, pcPaneFont, pcPaneEditorFont, pcPaneWrap, pcPaneIndent, pcPaneWrapAt,
  pcPaneHeight, pcPaneColors, pcPaneBlocks, pcPaneRemember, pcPaneLines,
  // Include Folders
  pcIncludeFolders = 5266, pcOwnInclude,
  // Scene Permissions
  pcRestrictions = 5276,            // (three buttons)
  pcPermitted = 5280, pcShellOuts, pcCameraAllowed, pcCamera,
  // Tools and Extensions
  pcExtensions = 5296, pcExtensionList, pcToolList, pcToolsPrint,
  pcLast = 5310
} ;

const int               PrefLabelOffset = 300 ;
const int               PrefExtraOffset = 600 ;

const int               PrefMostChoices = 4 ;

struct PrefRow
{
  int                   Id ;                        // the number of the control; 0: a title or a sentence
  int                   Page ;                      // PreferencesPage
  PrefKind              Kind ;
  const char            *Label ;                    // with the letter that Alt goes with; a part's is what the search calls it
  const char            *Name ;                     // what the search calls it, where the label says too little; or NULL
  PrefFamily            Family ;
  const char            *Value ;                    // "Section/Key", several of them divided by |; a * at the end is any key
  int                   Low ;                       // of a number
  int                   High ;
  const char            *Choices ;                  // divided by |
  int                   Commands [PrefMostChoices] ;// that set the same: the one of a tick, or one for each choice
  const char            *Words ;                    // for the search
  const char            *Note ;                     // a sentence below it, where the label leaves a question open
  unsigned              Flags ;
} ;

extern const PrefRow    PrefRows [] ;               // page by page, in their order
extern const int        PrefRowCount ;

std::string             PrefPageName (int Page) ;   // as the Options menu calls it, without what the menu adds
const char              *PrefPageWords (int Page) ; // for the search
const char              *PrefPageHelp (int Page) ;  // the keyword its help is found by
int                     PrefPartDialog (int Id) ;   // the dialog in pvengine.rc that a pkPart is; 0 for any other

int                     PrefRowOf (int Id) ;        // the row of a control, also of its label and its arrows; -1: none
int                     PrefRowOfCommand (int Command) ; // the first row that sets what this command sets; -1: none
int                     PrefFirstRow (int Page) ;   // (PrefFirstRow (Page + 1) is where it ends)

std::string             PrefPlain (const char *Text) ;                  // without the letter's &
std::string             PrefName (const PrefRow &Row) ;                 // what the search calls it, plain
std::vector<std::string> PrefSplit (const char *Text) ;                 // what the | divides
int                     PrefControls (const PrefRow &Row) ;             // how many it is: a button for each choice, or one
bool                    PrefHoldsKey (const PrefRow &Row, const std::string &Key) ; // whether "Section/Key" is one of its values

// A number as somebody typed it: false if it is none, or not from Low to High.
bool                    PrefNumber (const char *Text, int Low, int High, int *Value) ;

}

#endif
