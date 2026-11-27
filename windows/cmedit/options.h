//******************************************************************************
///
/// @file windows/cmedit/options.h
///
/// This file is part of the CodeMax editor support code.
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
#include <string>
#define __OPTIONS_H__

// Round 4 (coder E): the editor's Options dialog. A list of pages on the left, the selected page on the right, one
// Close button; a change applies to every open editor at once and is written to pvedit.ini (keys: pvedit-keys.ini,
// macros: pvedit-macros.ini) at once through the existing code.

enum
{
  OptionsPageGeneral, OptionsPageEditing, OptionsPageDisplay, OptionsPageColours, OptionsPageKeys, OptionsPageMacros,
  OptionsPagePrint, OptionsPageFiles, OptionsPageMessages, OptionsPageCount
} ;

enum { otCheck, otNumber, otChoice, otSpecial } ;

// one key of pvedit.ini and the page control that sets it. Key "*" stands for every key of the section (the 31
// colours and the 12 styles each have one list or combo box on the Fonts and Colours page).
typedef struct
{
  const char  *Section ;
  const char  *Key ;
  int         Page ;
  int         Control ;
  int         Type ;
  int         Min ;               // otNumber: range; otChoice: 0
  int         Max ;               // otChoice: the last index
  const char  *Choices ;          // otChoice: "Never|Ask first|Always"
  const char  *Label ;            // what the setting is, for messages
} OptionDef ;

extern const OptionDef  OptionDefs [] ;
extern const int        OptionDefCount ;
extern const char       *OptionPageNames [OptionsPageCount] ;
extern const int        OptionPageTemplates [OptionsPageCount] ;
extern const char       *OptionStateKeys [] ;              // "Section/Key" of pvedit.ini values that are not settings

void ShowOptionsDialog (int Page) ;                        // -1: the page shown last
int  OptionValue (int Index) ;                             // otCheck, otNumber, otChoice: the value in use
int  OptionDefault (int Index) ;
bool OptionApply (int Index, int Value) ;                  // applies to every editor and writes pvedit.ini; false if out of range
void OptionsRestorePage (int Page) ;                       // every setting of the page back to its default (no question)
bool OptionsWriteNow (void) ;                              // pvedit.ini's settings sections, now
void OptionsSetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic) ;
void OptionsSetColour (int Index, COLORREF Colour) ;       // Index into the 31 colours; CLR_INVALID = the Windows colour
void OptionsSetStyle (int Index, int Style) ;              // Index into the 12 styles
void OptionsSetScheme (bool WhiteOnBlack) ;                // the two colour presets
int  OptionsStyleForColour (int ColourIndex) ;             // the style item a colour belongs to, or -1
std::string OptionsColourLabel (int ColourIndex) ;        // "Keyword foreground"
HWND OptionsCreatePage (int Page, HWND Parent) ;           // a page as a hidden child dialog (the dialog and the harness)
HWND OptionsDialogWindow (void) ;                          // the dialog while it is open, else NULL (harness)
void OptionsCloseAndOpen (const char *File) ;              // close the dialog, then open File in the editor

// the Messages page (msgoptions.cpp): the message pane's settings, kept in [Messages]
INT_PTR CALLBACK MessagePageProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) ;
void MessagePageLoad (HWND Page) ;
void MessagePageRestore (void) ;
void MessagePageTakeNumbers (HWND Page) ;                  // the numbers typed in its fields, taken (Enter, leaving)

#endif
