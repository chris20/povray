//******************************************************************************
///
/// @file windows/cmedit/options.h
///
/// This file is part of the editor's code.
///
/// @author Christopher J. Cason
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

#ifndef __OPTIONS_H__
#define __OPTIONS_H__

#include <functional>
#include <string>

// The editor's settings, as the pages of the Preferences (pvprefs.cpp) read and set them. A change applies to every open
// editor at once and is written to pvedit.ini (keys: pvedit-keys.ini, macros: pvedit-macros.ini) at once through the
// existing code.

enum { otCheck, otNumber, otChoice, otSpecial } ;

// one key of pvedit.ini. Key "*" stands for every key of the section.
typedef struct
{
  const char  *Section ;
  const char  *Key ;
  int         Type ;
  int         Min ;               // of a number; else 0
  int         Max ;               // of a number; otChoice: the last choice; otCheck: 1
} OptionDef ;

extern const OptionDef  OptionDefs [] ;
extern const int        OptionDefCount ;
extern const char       *OptionStateKeys [] ;              // "Section/Key" of pvedit.ini values that are not settings

int  OptionIndex (const char *Name) ;                      // the row of a "Section/Key" that is one number, or -1
int  OptionValue (int Index) ;                             // otCheck, otNumber, otChoice: the value in use
int  OptionDefault (int Index) ;
bool OptionApply (int Index, int Value) ;                  // applies to every editor and writes pvedit.ini; false if out of range
bool OptionsWriteNow (void) ;                              // pvedit.ini's settings sections, now
void OptionsFromEditor (void) ;                            // before values are read: what the open editors show is the truth

void OptionsSetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic) ;
void OptionsSetColour (int Index, COLORREF Colour) ;       // Index into the 31 colours; CLR_INVALID = the Windows colour
void OptionsSetStyle (int Index, int Style) ;              // Index into the 12 styles
void OptionsSetScheme (bool WhiteOnBlack) ;                // the two colour presets
// Colors and styles from a file, and into one (colorfile.h): why it was not done, for the user, or nothing. Before colors are replaced that are
// neither a preset nor in a file, Replace is asked.
std::string OptionsLoadColours (const std::string &File, const std::function<bool (void)> &Replace) ;
std::string OptionsSaveColours (const std::string &File) ;
int  OptionsStyleForColour (int ColourIndex) ;             // the style item a colour belongs to, or -1
std::string OptionsColourLabel (int ColourIndex) ;         // "Keyword foreground"

// what the pages show and do besides the values above
std::string OptionsFontText (void) ;                       // "Lucida Console, 8.25 pt"
void OptionsChooseFont (HWND Owner) ;
void OptionsRestoreLook (void) ;                           // the font, the colours and the styles of the first start
std::string OptionsMarginsText (void) ;
void OptionsRestoreMargins (void) ;
bool OptionsHaveHistory (void) ;                           // of Find and Replace
void OptionsClearHistory (void) ;
std::string OptionsInitialDir (void) ;                     // where the Open window starts
void OptionsSetInitialDir (const std::string &Folder) ;    // "": where it does at the first start
void OptionsPageSetup (HWND Owner) ;                       // the window with the paper and its margins
void OptionsRestoreKeys (void) ;                           // every key back to its default

// the name of one of the editor's settings files, to be opened: it holds what is set now (the one of the macros is only
// there when a macro has been saved)
enum { ofEditor, ofKeys, ofMacros } ;
std::string OptionsFile (int Which) ;
int  OptionsBackupsDefault (void) ;                        // how many daily copies of each file are kept (settings.h)

// A file that a page changes itself may be open in the editor.
bool OptionsFileUnsaved (const std::string &File) ;        // it is, with changes that are not saved
void OptionsFileWritten (const std::string &File) ;        // the page has written it: the editor shows what is in it now

// The parts of the pages that are dialogs of their own (IDD_PREFSKEYS ... in pvengine.rc), as visible child windows. Asked to
// refresh, a part shows what is set now.
const UINT WM_PARTREFRESH = WM_APP + 20 ;
HWND OptionsCreatePart (int Dialog, HWND Parent) ;
void OptionsPartRefresh (HWND Part) ;

// the message pane's settings, kept in [Messages] (msgoptions.cpp)
enum { moWrap, moIndent, moWrapWidth, moMaxLines, moRemember, moCount } ;
int  MessageOptionValue (int Which) ;
int  MessageOptionDefault (int Which) ;
bool MessageOptionApply (int Which, int Value) ;           // applied and written; false if out of range
std::string MessageFontText (void) ;
bool MessageFontIsOwn (void) ;                             // the pane has a font or a size of its own, not the editor's
void MessageChooseFont (HWND Owner) ;
void MessageUseEditorFont (void) ;
void MessageRestoreDefaults (void) ;                       // what the page shows of [Messages]
void SaveMessagePaneZoom (int Zoom) ;                      // the pane has another zoom now
INT_PTR CALLBACK MessageColoursProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) ;
INT_PTR CALLBACK MessageBlocksProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) ;

#endif
