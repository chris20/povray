//******************************************************************************
///
/// @file windows/cmedit/options.cpp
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

// The editor's settings, as the pages of the Preferences (pvprefs.cpp) read and set them, and the parts of those pages that
// are dialogs of their own: the colors and the saved macros. (The keys: keydialog.cpp. The message pane's: msgoptions.cpp.)
//
// One table (OptionDefs) names every key of pvedit.ini's settings sections. The Preferences have a table of their own that
// says where each has its control; tests check the two against each other, and the file against them, so none of the three
// can drift. A change goes through OptionApply: the value is set where the editor keeps it, applied to every open editor,
// and written through CEditIni (PutOptionSettings).

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "eventhandlers.h"
#include "keymap.h"
#include "options.h"
#include "colorfile.h"
#include "..\pvcommands.h"
#include "..\pvedit.h"
#include "..\pvprefs.h"
#include "..\pvdpi.h"
#include "..\pvfolder.h"

#include <functional>
#include <string>
#include <vector>

extern HINSTANCE        hInstance ;
extern HWND             hTabWindow ;
extern CCodeMax         *Editor ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern int              EditorCount ;
extern EditConfigStruct EditConfig ;
extern CodemaxColors    DefaultColours ;
extern CodemaxColors    CJCColours ;
extern CodemaxFontStyles DefaultFontStyles ;
extern int              AutoReload ;
extern int              AutoSaveDelay ;
extern int              EditDragOffset ;
extern int              EditStartDragOffset ;
extern bool             CreateBackups ;
extern bool             UndoAfterSave ;
extern int              PrintPointSize ;
extern int              PrintUseBorder ;
extern int              PrintTopMargin ;
extern int              PrintLeftMargin ;
extern int              PrintBottomMargin ;
extern int              PrintRightMargin ;
extern bool             PrintUseColor ;
extern bool             PrintUseFancyText ;
extern bool             PrintUsePageNumbers ;
extern bool             PrintUseDateTime ;
extern bool             PrintUseFileName ;
extern bool             PrintMarginUnitsMetric ;
extern CStdString       InitialDir ;
extern CStdString       DocumentsPath ;

//------------------------------------------------------------------------------------------------------------------------
// the table

// the order of the scalar rows of OptionDefs (OptionValue and OptionApply switch on it)
enum
{
  oAutoReload, oAutoSave, oBackups, oUndoAfterSave, oParseMessages, oErrorFile, oPaneHeight,
  oTabSize, oTabExpand, oAutoIndent, oBeyondEOL, oConstrain, oOvertypeCaret, oColumnSel, oDragDrop, oWordWrap,
  oTabKeyword, oDeclaredNames, oRegexSyntax, oFindCase, oFindWord, oFindRegexp,
  oLineNumbers, oFoldMargin, oBookmarkMargin, oChangeHistory, oCurrentLine, oIndentGuides, oOccurrences, oBraces,
  oErrorText, oSyntax, oWhiteSpace, oLineEnds, oZoom, oTechnology, oScrollBars, oMultiLineTabs,
  oPrintSize, oPrintColour, oPrintFancy, oPrintBorder, oPrintPageNumbers, oPrintDateTime, oPrintFileName,
  oScalarCount
} ;

const OptionDef OptionDefs [] =
{
  { "Editor",  "AutoReload",            otChoice,  0, 2 },
  { "Editor",  "AutoSaveTime",          otNumber,  0, 60 },
  { "Editor",  "CreateBackups",         otCheck,   0, 1 },
  { "Editor",  "UndoAfterSave",         otCheck,   0, 1 },
  { "Editor",  "ShowParseMessages",     otCheck,   0, 1 },
  { "Editor",  "AutoLoadErrorFile",     otCheck,   0, 1 },
  { "Editor",  "SmallMessageWindowSize", otNumber, 24, 2000 },
  { "Editor",  "TabSize",               otNumber,  1, 64 },
  { "Editor",  "TabExpand",             otChoice,  0, 1 },
  { "Editor",  "AutoIndent",            otChoice,  0, 2 },
  { "Editor",  "CursorBeyondEOL",       otCheck,   0, 1 },
  { "Editor",  "SelBoundsEnabled",      otCheck,   0, 1 },
  { "Editor",  "OvertypeCaret",         otCheck,   0, 1 },
  { "Editor",  "ColumnSelEnabled",      otCheck,   0, 1 },
  { "Editor",  "DragDropEnabled",       otCheck,   0, 1 },
  { "Display", "WordWrap",              otCheck,   0, 1 },
  { "Editor",  "TabKeywordExpansion",   otCheck,   0, 1 },
  { "Display", "CompleteIdentifiers",   otCheck,   0, 1 },
  { "Display", "RegexSyntax",           otChoice,  0, 1 },
  { "Editor",  "CaseSensitive",         otCheck,   0, 1 },
  { "Editor",  "WholeWordEnabled",      otCheck,   0, 1 },
  { "Editor",  "RegexpEnabled",         otCheck,   0, 1 },
  { "Display", "LineNumbers",           otCheck,   0, 1 },
  { "Display", "FoldMargin",            otCheck,   0, 1 },
  { "Editor",  "LeftMarginVisible",     otCheck,   0, 1 },
  { "Display", "ChangeHistory",         otCheck,   0, 1 },
  { "Display", "HighlightCurrentLine",  otCheck,   0, 1 },
  { "Display", "IndentGuides",          otCheck,   0, 1 },
  { "Display", "HighlightOccurrences",  otCheck,   0, 1 },
  { "Display", "BraceHighlight",        otCheck,   0, 1 },
  { "Display", "ShowErrorText",         otCheck,   0, 1 },
  { "Editor",  "SyntaxHighlighting",    otCheck,   0, 1 },
  { "Editor",  "WhiteSpaceDisplay",     otCheck,   0, 1 },
  { "Display", "ShowLineEnds",          otCheck,   0, 1 },
  { "Display", "Zoom",                  otNumber,  -10, 60 },
  { "Display", "Technology",            otChoice,  0, 1 },
  { "Editor",  "ScrollBars",            otChoice,  0, 3 },
  { "Editor",  "MultiLineTabs",         otCheck,   0, 1 },
  { "Print",   "PointSize",             otNumber,  0, 72 },
  { "Print",   "UseColor",              otCheck,   0, 1 },
  { "Print",   "UseFancyText",          otCheck,   0, 1 },
  { "Print",   "UseBorder",             otChoice,  0, 2 },
  { "Print",   "UsePageNumbers",        otCheck,   0, 1 },
  { "Print",   "UseDateTime",           otCheck,   0, 1 },
  { "Print",   "UseFileName",           otCheck,   0, 1 },
  // the rest have a window or a list of their own, not one control
  { "Editor",  "FindHistory",           otSpecial, 0, 0 },
  { "Editor",  "ReplaceHistory",        otSpecial, 0, 0 },
  { "Font",    "Face",                  otSpecial, 0, 0 },
  { "Font",    "Size",                  otSpecial, 0, 0 },
  { "Font",    "Weight",                otSpecial, 0, 0 },
  { "Font",    "Italic",                otSpecial, 0, 0 },
  { "Colours", "*",                     otSpecial, 0, 0 },
  { "Styles",  "*",                     otSpecial, 0, 0 },
  { "Print",   "LeftMargin",            otSpecial, 0, 0 },
  { "Print",   "TopMargin",             otSpecial, 0, 0 },
  { "Print",   "RightMargin",           otSpecial, 0, 0 },
  { "Print",   "BottomMargin",          otSpecial, 0, 0 },
  { "Print",   "MarginUnitsMetric",     otSpecial, 0, 0 },
  { "Editor",  "InitialDir",            otSpecial, 0, 0 },
  // the message pane's (msgoptions.cpp, msgsettings.h lists the keys)
  { "Messages","*",                     otSpecial, 0, 0 },
} ;

const int OptionDefCount = sizeof (OptionDefs) / sizeof (OptionDefs [0]) ;

// values in pvedit.ini that are not settings: no control sets them
const char *OptionStateKeys [] = { "Editor/Version", "Messages/OldFontRead", NULL } ;

//------------------------------------------------------------------------------------------------------------------------
// values

int OptionIndex (const char *Name)
{
  for (int i = 0 ; i < oScalarCount ; i++)
    if (std::string (OptionDefs [i].Section) + "/" + OptionDefs [i].Key == Name)
      return (i) ;
  return (-1) ;
}

int OptionValue (int Index)
{
  const EditConfigStruct &c = EditConfig ;

  switch (Index)
  {
    case oAutoReload :        return (AutoReload) ;
    case oAutoSave :          return (AutoSaveDelay / 60) ;
    case oBackups :           return (CreateBackups) ;
    case oUndoAfterSave :     return (UndoAfterSave) ;
    case oParseMessages :     return (ShowParseMessages) ;
    case oErrorFile :         return (AutoLoadErrorFile) ;
    case oPaneHeight :        return (UnscaleForDpi (EditDragOffset, EditCurrentDpi ())) ;
    case oTabSize :           return (c.TabSize) ;
    case oTabExpand :         return (c.TabExpand) ;
    case oAutoIndent :        return (c.AutoIndent) ;
    case oBeyondEOL :         return (CursorBeyondEOL) ;
    case oConstrain :         return (c.SelBoundsEnabled) ;
    case oOvertypeCaret :     return (c.OvertypeCaret) ;
    case oColumnSel :         return (c.ColumnSelEnabled) ;
    case oDragDrop :          return (c.DragDropEnabled) ;
    case oWordWrap :          return (c.Display.WordWrap) ;
    case oTabKeyword :        return (c.TabKeywordExpansion) ;
    case oDeclaredNames :     return (c.Display.CompleteIdentifiers) ;
    case oRegexSyntax :       return (c.Display.RegexSyntax) ;
    case oFindCase :          return (c.CaseSensitive) ;
    case oFindWord :          return (c.WholeWordEnabled) ;
    case oFindRegexp :        return (c.RegexpEnabled) ;
    case oLineNumbers :       return (c.Display.LineNumbers) ;
    case oFoldMargin :        return (c.Display.FoldMargin) ;
    case oBookmarkMargin :    return (c.LeftMarginVisible) ;
    case oChangeHistory :     return (c.Display.ChangeHistory) ;
    case oCurrentLine :       return (c.Display.HighlightCurrentLine) ;
    case oIndentGuides :      return (c.Display.IndentGuides) ;
    case oOccurrences :       return (c.Display.HighlightOccurrences) ;
    case oBraces :            return (c.Display.BraceHighlight) ;
    case oErrorText :         return (c.Display.ShowErrorText) ;
    case oSyntax :            return (c.SyntaxHighlighting) ;
    case oWhiteSpace :        return (c.WhiteSpaceDisplay) ;
    case oLineEnds :          return (c.Display.ShowLineEnds) ;
    case oZoom :              return (c.Display.Zoom) ;
    case oTechnology :        return (c.Display.Technology) ;
    case oScrollBars :        return (c.ScrollBars) ;
    case oMultiLineTabs :     return (GetMultiLineTabs ()) ;
    case oPrintSize :         return (PrintPointSize) ;
    case oPrintColour :       return (PrintUseColor) ;
    case oPrintFancy :        return (PrintUseFancyText) ;
    case oPrintBorder :       return (PrintUseBorder) ;
    case oPrintPageNumbers :  return (PrintUsePageNumbers) ;
    case oPrintDateTime :     return (PrintUseDateTime) ;
    case oPrintFileName :     return (PrintUseFileName) ;
  }
  return (0) ;
}

// the values GetSettings uses for a key that is missing (settings.cpp; a test checks the two agree)
int OptionDefault (int Index)
{
  EditConfigStruct d ;

  SetDefaultSettings (&d) ;
  switch (Index)
  {
    case oAutoReload :        return (1) ;
    case oAutoSave :          return (0) ;
    case oBackups :           return (1) ;
    case oUndoAfterSave :     return (1) ;
    case oParseMessages :     return (1) ;
    case oErrorFile :         return (1) ;
    case oPaneHeight :        return (96) ;
    case oTabSize :           return (d.TabSize) ;
    case oTabExpand :         return (d.TabExpand) ;
    case oAutoIndent :        return (d.AutoIndent) ;
    case oBeyondEOL :         return (1) ;
    case oConstrain :         return (d.SelBoundsEnabled) ;
    case oOvertypeCaret :     return (d.OvertypeCaret) ;
    case oColumnSel :         return (d.ColumnSelEnabled) ;
    case oDragDrop :          return (d.DragDropEnabled) ;
    case oWordWrap :          return (d.Display.WordWrap) ;
    case oTabKeyword :        return (d.TabKeywordExpansion) ;
    case oDeclaredNames :     return (d.Display.CompleteIdentifiers) ;
    case oRegexSyntax :       return (d.Display.RegexSyntax) ;
    case oFindCase :          return (d.CaseSensitive) ;
    case oFindWord :          return (d.WholeWordEnabled) ;
    case oFindRegexp :        return (d.RegexpEnabled) ;
    case oLineNumbers :       return (d.Display.LineNumbers) ;
    case oFoldMargin :        return (d.Display.FoldMargin) ;
    case oBookmarkMargin :    return (d.LeftMarginVisible) ;
    case oChangeHistory :     return (d.Display.ChangeHistory) ;
    case oCurrentLine :       return (d.Display.HighlightCurrentLine) ;
    case oIndentGuides :      return (d.Display.IndentGuides) ;
    case oOccurrences :       return (d.Display.HighlightOccurrences) ;
    case oBraces :            return (d.Display.BraceHighlight) ;
    case oErrorText :         return (d.Display.ShowErrorText) ;
    case oSyntax :            return (d.SyntaxHighlighting) ;
    case oWhiteSpace :        return (d.WhiteSpaceDisplay) ;
    case oLineEnds :          return (d.Display.ShowLineEnds) ;
    case oZoom :              return (d.Display.Zoom) ;
    case oTechnology :        return (d.Display.Technology) ;
    case oScrollBars :        return (d.ScrollBars) ;
    case oMultiLineTabs :     return (1) ;
    case oPrintSize :         return (9) ;
    case oPrintColour :       return (1) ;
    case oPrintFancy :        return (0) ;
    case oPrintBorder :       return (0) ;
    case oPrintPageNumbers :  return (1) ;
    case oPrintDateTime :     return (0) ;
    case oPrintFileName :     return (1) ;
  }
  return (0) ;
}

static void ApplyDisplay (void)
{
  for (int i = 0 ; i < EditorCount ; i++)
  {
    Editors [i]->SetDisplay (EditConfig.Display) ;
    Editors [i]->OnZoom () ;
  }
}

// set the value where the editor keeps it and apply it to every open editor (no write)
static void SetValue (int Index, int v)
{
  EditConfigStruct &c = EditConfig ;

  switch (Index)
  {
    case oAutoReload :        AutoReload = v ; break ;
    case oAutoSave :          AutoSaveDelay = v * 60 ; break ;
    case oBackups :           CreateBackups = v != 0 ; break ;
    case oUndoAfterSave :     UndoAfterSave = v != 0 ; break ;
    case oParseMessages :     ShowParseMessages = v != 0 ; break ;
    case oErrorFile :         AutoLoadErrorFile = v != 0 ; break ;
    case oPaneHeight :
         EditDragOffset = EditStartDragOffset = ScaleForDpi (v, EditCurrentDpi ()) ;
         if (hTabWindow != NULL)
           SetWindowPosition () ;
         break ;
    case oTabSize :
         c.TabSize = v ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->SetTabSize (v) ;
         break ;
    case oTabExpand :
         c.TabExpand = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableTabExpand (v != 0) ;
         break ;
    case oAutoIndent :
         c.AutoIndent = (TAutoIndent) v ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->SetAutoIndent (c.AutoIndent) ;
         break ;
    case oBeyondEOL :
         CursorBeyondEOL = v != 0 && !c.SelBoundsEnabled ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableSelBounds (c.SelBoundsEnabled) ;     // UpdateVirtualSpace reads CursorBeyondEOL
         break ;
    case oConstrain :
         c.SelBoundsEnabled = v != 0 ;
         if (v)
           CursorBeyondEOL = false ;                              // as the command does
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableSelBounds (v != 0) ;
         break ;
    case oOvertypeCaret :
         c.OvertypeCaret = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableOvertypeCaret (v != 0) ;
         break ;
    case oColumnSel :
         c.ColumnSelEnabled = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableColumnSel (v != 0) ;
         break ;
    case oDragDrop :
         c.DragDropEnabled = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableDragDrop (v != 0) ;
         break ;
    case oTabKeyword :
         c.TabKeywordExpansion = v != 0 ;
         break ;
    case oFindCase :
         c.CaseSensitive = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableCaseSensitive (v != 0) ;
         break ;
    case oFindWord :
         c.WholeWordEnabled = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableWholeWord (v != 0) ;
         break ;
    case oFindRegexp :
         c.RegexpEnabled = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableRegExp (v != 0) ;
         break ;
    case oBookmarkMargin :
         c.LeftMarginVisible = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableLeftMargin (v != 0) ;
         break ;
    case oSyntax :
         c.SyntaxHighlighting = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableColorSyntax (v != 0) ;
         break ;
    case oWhiteSpace :
         c.WhiteSpaceDisplay = v != 0 ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableWhitespaceDisplay (v != 0) ;
         CheckMenuItem (CM_SHOWWHITESPACE, v != 0) ;
         break ;
    case oScrollBars :
         c.ScrollBars = (TScrollStyle) v ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->SetScrollBars (c.ScrollBars) ;
         break ;
    case oMultiLineTabs :     SetMultiLineTabs (v != 0) ; break ;
    case oWordWrap :          c.Display.WordWrap = v != 0 ; ApplyDisplay () ; break ;
    case oDeclaredNames :     c.Display.CompleteIdentifiers = v != 0 ; ApplyDisplay () ; break ;
    case oRegexSyntax :       c.Display.RegexSyntax = v ; ApplyDisplay () ; break ;
    case oLineNumbers :       c.Display.LineNumbers = v != 0 ; ApplyDisplay () ; break ;
    case oFoldMargin :        c.Display.FoldMargin = v != 0 ; ApplyDisplay () ; break ;
    case oChangeHistory :     c.Display.ChangeHistory = v != 0 ; ApplyDisplay () ; break ;
    case oCurrentLine :       c.Display.HighlightCurrentLine = v != 0 ; ApplyDisplay () ; break ;
    case oIndentGuides :      c.Display.IndentGuides = v != 0 ; ApplyDisplay () ; break ;
    case oOccurrences :       c.Display.HighlightOccurrences = v != 0 ; ApplyDisplay () ; break ;
    case oBraces :            c.Display.BraceHighlight = v != 0 ; ApplyDisplay () ; break ;
    case oErrorText :         c.Display.ShowErrorText = v != 0 ; ApplyDisplay () ; break ;
    case oLineEnds :          c.Display.ShowLineEnds = v != 0 ; ApplyDisplay () ; break ;
    case oZoom :              c.Display.Zoom = v ; ApplyDisplay () ; break ;
    case oTechnology :        c.Display.Technology = v ; ApplyDisplay () ; break ;
    case oPrintSize :         PrintPointSize = v ; break ;
    case oPrintColour :       PrintUseColor = v != 0 ; break ;
    case oPrintFancy :        PrintUseFancyText = v != 0 ; break ;
    case oPrintBorder :       PrintUseBorder = v ; break ;
    case oPrintPageNumbers :  PrintUsePageNumbers = v != 0 ; break ;
    case oPrintDateTime :     PrintUseDateTime = v != 0 ; break ;
    case oPrintFileName :     PrintUseFileName = v != 0 ; break ;
  }
}

// What every editor shows is the truth (Ctrl + mouse wheel zooms, View > Spaces and Tabs ...): take it into EditConfig
// before the Preferences read values or PutOptionSettings writes them
static void SyncFromEditor (void)
{
  if (Editor != NULL)
    Editor->GetConfigFromInstance (&EditConfig) ;
}

void OptionsFromEditor (void)
{
  SyncFromEditor () ;
}

bool OptionsWriteNow (void)
{
  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Editor") ;
  PutOptionSettings (&ini, &EditConfig) ;
  return (ini.m_Failures == 0) ;
}

bool OptionApply (int Index, int Value)
{
  if (Index < 0 || Index >= oScalarCount || Value < OptionDefs [Index].Min || Value > OptionDefs [Index].Max)
    return (false) ;
  SyncFromEditor () ;
  SetValue (Index, Value) ;
  SetMenuState () ;
  OptionsWriteNow () ;
  return (true) ;
}

void OptionsSetFontSpec (const char *Face, int SizeCenti, int Weight, bool Italic)
{
  SyncFromEditor () ;
  EditConfig.FontFace = Face ;
  EditConfig.FontSizeCenti = SizeCenti ;
  EditConfig.FontWeight = Weight > 0 ? Weight : FW_NORMAL ;
  EditConfig.FontItalic = Italic ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetFontSpec (Face, SizeCenti, EditConfig.FontWeight, Italic) ;
  OptionsWriteNow () ;
  MessageLookChanged () ;                           // the message pane uses the editor's font unless it has its own
}

void OptionsSetColour (int Index, COLORREF Colour)
{
  if (Index < 0 || Index >= ColourCount ())
    return ;
  SyncFromEditor () ;
  ((COLORREF *) &EditConfig.Colours) [Index] = Colour ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetColors (&EditConfig.Colours) ;
  OptionsWriteNow () ;
  MessageLookChanged () ;                           // the message pane follows the colour scheme
}

void OptionsSetStyle (int Index, int Style)
{
  if (Index < 0 || Index >= FontStyleCount () || Style < CODEMAX_FONT_NORMAL || Style > CODEMAX_FONT_UNDERLINE)
    return ;
  SyncFromEditor () ;
  ((BYTE *) &EditConfig.FontStyles) [Index] = (BYTE) Style ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetFontStyles (&EditConfig.FontStyles) ;
  OptionsWriteNow () ;
}

void OptionsSetScheme (bool WhiteOnBlack)
{
  SyncFromEditor () ;
  EditConfig.Colours = WhiteOnBlack ? CJCColours : DefaultColours ;
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->SetColors (&EditConfig.Colours) ;
  OptionsWriteNow () ;
  MessageLookChanged () ;
}

static std::string      ColoursInFile ;             // the colors and styles that were read from a file last, or written into one

static std::string ColoursAndStyles (const CodemaxColors &Colours, const CodemaxFontStyles &Styles)
{
  return (std::string ((const char *) &Colours, sizeof (Colours)) + std::string ((const char *) &Styles, sizeof (Styles))) ;
}

std::string OptionsLoadColours (const std::string &File, const std::function<bool (void)> &Replace)
{
  CodemaxColors         colours ;
  CodemaxFontStyles     styles ;
  std::string           why = povwin::ReadColorFile (File, &colours, &styles) ;

  if (!why.empty ())
    return (why) ;
  SyncFromEditor () ;
  std::string           now = ColoursAndStyles (EditConfig.Colours, EditConfig.FontStyles) ;
  if (now != ColoursInFile && now != ColoursAndStyles (colours, styles) && now != ColoursAndStyles (DefaultColours, DefaultFontStyles) &&
      now != ColoursAndStyles (CJCColours, DefaultFontStyles) && !Replace ())
    return ("") ;
  EditConfig.Colours = colours ;
  EditConfig.FontStyles = styles ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    Editors [i]->SetColors (&EditConfig.Colours) ;
    Editors [i]->SetFontStyles (&EditConfig.FontStyles) ;
  }
  OptionsWriteNow () ;
  MessageLookChanged () ;
  ColoursInFile = ColoursAndStyles (colours, styles) ;
  return ("") ;
}

std::string OptionsSaveColours (const std::string &File)
{
  SyncFromEditor () ;
  std::string why = povwin::WriteColorFile (File, EditConfig.Colours, EditConfig.FontStyles) ;

  if (why.empty ())
    ColoursInFile = ColoursAndStyles (EditConfig.Colours, EditConfig.FontStyles) ;
  return (why) ;
}

// colours 4..27 come in foreground / background pairs, one pair per style item (cscintilla.cpp, ApplyStyles)
int OptionsStyleForColour (int ColourIndex)
{
  if (ColourIndex < 4 || ColourIndex > 27)
    return (-1) ;
  return ((ColourIndex - 4) / 2) ;
}

// "KeywordForeground" -> "Keyword foreground"; a few names are said more plainly
std::string OptionsColourLabel (int ColourIndex)
{
  static const char * const plain [][2] =
  {
    { "WindowBackground", "Window background" }, { "LeftMarginBackground", "Bookmark margin background" },
    { "ScopeKeywordForeground", "Directive (#declare ...) foreground" }, { "ScopeKeywordBackground", "Directive (#declare ...) background" },
    { "HDividerLines", "Horizontal divider lines (unused)" }, { "VDividerLines", "Vertical divider lines (unused)" },
    { "HighlightedLine", "Parse error line" },
  } ;
  std::string name = ColourName (ColourIndex) ;
  for (size_t i = 0 ; i < sizeof (plain) / sizeof (plain [0]) ; i++)
    if (name == plain [i] [0])
      return (plain [i] [1]) ;
  std::string out ;
  for (size_t i = 0 ; i < name.size () ; i++)
  {
    char ch = name [i] ;
    if (i > 0 && isupper ((unsigned char) ch))
    {
      out += ' ' ;
      ch = (char) tolower ((unsigned char) ch) ;
    }
    out += ch ;
  }
  return (out) ;
}

//------------------------------------------------------------------------------------------------------------------------
// for the pages of the Preferences: what is more than one number

std::string OptionsFontText (void)
{
  std::string s = (LPCSTR) EditConfig.FontFace ;
  s += ", " + std::string ((LPCSTR) CentiPointsToText (EditConfig.FontSizeCenti)) + " pt" ;
  if (EditConfig.FontWeight >= FW_BOLD)
    s += ", bold" ;
  if (EditConfig.FontItalic)
    s += ", italic" ;
  return (s) ;
}

void OptionsChooseFont (HWND Owner)
{
  CHOOSEFONT  cf ;
  LOGFONT     lf ;

  // as CScintilla::ShowProperties did: the chooser works in pixels of this window's DPI; the size comes back in points
  memset (&cf, 0, sizeof (cf)) ;
  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, EditConfig.FontFace, LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (EditConfig.FontSizeCenti > 0 ? EditConfig.FontSizeCenti : DEF_FONTSIZECENTI, DpiForWindowOrSystem (Owner), 7200) ;
  lf.lfWeight = EditConfig.FontWeight ;
  lf.lfItalic = EditConfig.FontItalic ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  cf.lStructSize = sizeof (cf) ;
  cf.hwndOwner = Owner ;
  cf.lpLogFont = &lf ;
  cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_INITTOLOGFONTSTRUCT ;
  if (ChooseFont (&cf))
    OptionsSetFontSpec (lf.lfFaceName, cf.iPointSize * 10, lf.lfWeight, lf.lfItalic != 0) ;
}

void OptionsRestoreLook (void)
{
  SyncFromEditor () ;
  EditConfig.FontFace = DEF_FONTFACE ;
  EditConfig.FontSizeCenti = DEF_FONTSIZECENTI ;
  EditConfig.FontWeight = FW_NORMAL ;
  EditConfig.FontItalic = false ;
  EditConfig.Colours = DefaultColours ;
  EditConfig.FontStyles = DefaultFontStyles ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    Editors [i]->SetFontSpec (EditConfig.FontFace, EditConfig.FontSizeCenti, EditConfig.FontWeight, false) ;
    Editors [i]->SetColors (&EditConfig.Colours) ;
    Editors [i]->SetFontStyles (&EditConfig.FontStyles) ;
  }
  OptionsWriteNow () ;
  MessageLookChanged () ;
}

std::string OptionsMarginsText (void)
{
  char buf [256] ;

  if (PrintLeftMargin < 0 || PrintTopMargin < 0 || PrintRightMargin < 0 || PrintBottomMargin < 0)
    return ("Margins: 0.75 inch (19 mm) on each side") ;      // (MarginsOfPage)
  if (PrintMarginUnitsMetric)
    sprintf (buf, "Margins: left %.1f, top %.1f, right %.1f, bottom %.1f mm", PrintLeftMargin / 100.0, PrintTopMargin / 100.0, PrintRightMargin / 100.0, PrintBottomMargin / 100.0) ;
  else
    sprintf (buf, "Margins: left %.2f, top %.2f, right %.2f, bottom %.2f inches", PrintLeftMargin / 1000.0, PrintTopMargin / 1000.0, PrintRightMargin / 1000.0, PrintBottomMargin / 1000.0) ;
  return (buf) ;
}

void OptionsRestoreMargins (void)
{
  PrintLeftMargin = PrintTopMargin = PrintRightMargin = PrintBottomMargin = -1 ;
  PrintMarginUnitsMetric = false ;
  OptionsWriteNow () ;
}

int OptionsBackupsDefault (void)
{
  return (SettingsBackupsDefault) ;
}

bool OptionsHaveHistory (void)
{
  SyncFromEditor () ;
  return (!EditConfig.FindMRUList.IsEmpty () || !EditConfig.ReplaceMRUList.IsEmpty ()) ;
}

void OptionsClearHistory (void)
{
  CCodeMax::SetFindReplaceMRUList ("", true) ;
  CCodeMax::SetFindReplaceMRUList ("", false) ;
  EditConfig.FindMRUList = EditConfig.ReplaceMRUList = "" ;
  OptionsWriteNow () ;
}

std::string OptionsInitialDir (void)
{
  return ((LPCSTR) InitialDir) ;
}

void OptionsSetInitialDir (const std::string &Folder)
{
  if (Folder.empty ())
    InitialDir = DocumentsPath + "Scenes" ;
  else
    InitialDir = Folder.c_str () ;
  OptionsWriteNow () ;
}

void OptionsPageSetup (HWND Owner)
{
  PageSetupClick (Owner) ;
  OptionsWriteNow () ;
}

void OptionsRestoreKeys (void)
{
  KeyPageRestoreDefaults () ;
}

std::string OptionsFile (int Which)
{
  switch (Which)
  {
    case ofKeys :
         KeymapCreateFile () ;
         return (KeysFileName ()) ;

    case ofMacros :
         return (MacrosFileName ()) ;
  }
  OptionsWriteNow () ;
  return ((LPCSTR) EditIniFile (EDIT_INI_NAME)) ;
}

bool OptionsFileUnsaved (const std::string &File)
{
  CCodeMax *e = FindEditor (GetFullPath (File.c_str ())) ;

  return (e != NULL && e->IsModified ()) ;
}

void OptionsFileWritten (const std::string &File)
{
  CCodeMax *e = FindEditor (GetFullPath (File.c_str ())) ;

  if (e != NULL)
    e->ReloadFile () ;
}

//------------------------------------------------------------------------------------------------------------------------
// The parts of these pages that are dialogs of their own, in pvengine.rc. Each is there once at most; the window tells it
// from time to time that it is to show what is set now (OptionsPartRefresh), and it does so where that has changed.

static bool             Loading ;                   // a part's controls are being filled: what they report changes nothing
static COLORREF         CustomColours [16] ;

// ---- Fonts and Colors

static std::string      ColoursShown ;              // what the part was drawn from

static std::string ColoursNow (void)
{
  return (std::string ((const char *) &EditConfig.Colours, sizeof (EditConfig.Colours)) +
          std::string ((const char *) &EditConfig.FontStyles, sizeof (EditConfig.FontStyles)) + OptionsFontText () +
          (EditConfig.LeftMarginVisible ? "1" : "0") + (EditConfig.SyntaxHighlighting ? "1" : "0")) ;
}

static int SelectedColour (HWND Part)
{
  int sel = (int) SendDlgItemMessage (Part, IDC_OPT_COLOURLIST, LB_GETCURSEL, 0, 0) ;
  return (sel < 0 ? 0 : sel) ;
}

static void ShowColourItem (HWND Part)
{
  int         ci = SelectedColour (Part) ;
  COLORREF    c = ((COLORREF *) &EditConfig.Colours) [ci] ;
  int         style = OptionsStyleForColour (ci) ;
  std::string s = c == CLR_INVALID ? "Windows default color" : "Color " + std::string ((LPCSTR) ColourToText (c)) ;

  SetDlgItemText (Part, IDC_OPT_COLOURTEXT, s.c_str ()) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_COLOURDEFAULT), c != CLR_INVALID) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_STYLE), style >= 0) ;
  SendDlgItemMessage (Part, IDC_OPT_STYLE, CB_SETCURSEL, style >= 0 ? ((BYTE *) &EditConfig.FontStyles) [style] : -1, 0) ;
  InvalidateRect (GetDlgItem (Part, IDC_OPT_SAMPLE), NULL, TRUE) ;
  ColoursShown = ColoursNow () ;
}

static COLORREF Col (int Index, COLORREF Default)
{
  COLORREF c = ((COLORREF *) &EditConfig.Colours) [Index] ;
  return (c == CLR_INVALID ? Default : c) ;
}

// the live sample: a few lines of a scene in the colours, styles and font in use, with the line-number margin, the
// bookmark margin (a bookmark on line 2) and the parse-error line (line 4)
static void DrawSample (const DRAWITEMSTRUCT *di)
{
  typedef struct { int Class ; const char *Text ; } Token ;      // Class: the style item (0 Text ... 6 String), -1 ends a line
  static const Token tokens [] =
  {
    { 5, "// sample scene" }, { -1, NULL },
    { 4, "#declare" }, { 0, " R = " }, { 1, "1.5" }, { 3, ";" }, { -1, NULL },
    { 2, "sphere" }, { 3, " { <" }, { 1, "0, 1, 0" }, { 3, ">, " }, { 0, "R" }, { 3, " }" }, { -1, NULL },
    { 4, "#include" }, { 0, " " }, { 6, "\"colors.inc\"" }, { -1, NULL },
  } ;
  HDC         dc = di->hDC ;
  RECT        r = di->rcItem ;
  int         dpi = DpiForWindowOrSystem (di->hwndItem) ;
  COLORREF    back = Col (0, GetSysColor (COLOR_WINDOW)) ;
  COLORREF    text = Col (4, GetSysColor (COLOR_WINDOWTEXT)) ;
  LOGFONT     lf ;

  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, EditConfig.FontFace, LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (EditConfig.FontSizeCenti > 0 ? EditConfig.FontSizeCenti : DEF_FONTSIZECENTI, dpi, 7200) ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  HFONT fonts [5] ;
  for (int s = 0 ; s < 5 ; s++)
  {
    LOGFONT l = lf ;
    l.lfWeight = (s == CODEMAX_FONT_BOLD || s == CODEMAX_FONT_BOLDITALIC) ? FW_BOLD : EditConfig.FontWeight ;
    l.lfItalic = (BYTE) (s == CODEMAX_FONT_ITALIC || s == CODEMAX_FONT_BOLDITALIC || (s == 0 && EditConfig.FontItalic)) ;
    l.lfUnderline = (BYTE) (s == CODEMAX_FONT_UNDERLINE) ;
    fonts [s] = CreateFontIndirect (&l) ;
  }
  HGDIOBJ old = SelectObject (dc, fonts [0]) ;
  TEXTMETRIC tm ;
  GetTextMetrics (dc, &tm) ;
  int lineH = tm.tmHeight + MulDiv (2, dpi, 96) ;
  int numW = tm.tmAveCharWidth * 3 ;
  int markW = MulDiv (12, dpi, 96) ;

  HBRUSH b = CreateSolidBrush (back) ;
  FillRect (dc, &r, b) ;
  DeleteObject (b) ;
  RECT m = { r.left, r.top, r.left + numW, r.bottom } ;
  b = CreateSolidBrush (Col (27, GetSysColor (COLOR_BTNFACE))) ;      // line numbers' background
  FillRect (dc, &m, b) ;
  DeleteObject (b) ;
  RECT bm = { m.right, r.top, m.right + markW, r.bottom } ;
  if (EditConfig.LeftMarginVisible)
  {
    b = CreateSolidBrush (Col (1, GetSysColor (COLOR_BTNFACE))) ;
    FillRect (dc, &bm, b) ;
    DeleteObject (b) ;
  }
  else
    bm.right = bm.left ;
  SetBkMode (dc, TRANSPARENT) ;
  int line = 0 ;
  int x = bm.right + MulDiv (4, dpi, 96) ;
  int y = r.top + MulDiv (3, dpi, 96) ;
  for (size_t i = 0 ; i < sizeof (tokens) / sizeof (tokens [0]) ; i++)
  {
    if (x == bm.right + MulDiv (4, dpi, 96))
    {
      // start of a line: its number, the error band, the bookmark
      char num [8] ;
      sprintf (num, "%d", line + 1) ;
      SelectObject (dc, fonts [EditConfig.FontStyles.LineNumber <= 4 ? EditConfig.FontStyles.LineNumber : 0]) ;
      SetTextColor (dc, Col (26, text)) ;
      RECT nr = { m.left, y, m.right - 2, y + lineH } ;
      DrawText (dc, num, -1, &nr, DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX) ;
      if (line == 3)
      {
        RECT er = { bm.right, y, r.right, y + lineH } ;
        b = CreateSolidBrush (Col (30, RGB (255, 255, 0))) ;
        FillRect (dc, &er, b) ;
        DeleteObject (b) ;
      }
      if (line == 1 && bm.right > bm.left)
      {
        int d = min (markW, lineH) - MulDiv (4, dpi, 96) ;
        RECT mr = { bm.left + (markW - d) / 2, y + (lineH - d) / 2, bm.left + (markW - d) / 2 + d, y + (lineH - d) / 2 + d } ;
        b = CreateSolidBrush (Col (3, RGB (0, 255, 255))) ;
        HPEN pen = CreatePen (PS_SOLID, 1, Col (2, RGB (0, 0, 128))) ;
        HGDIOBJ ob = SelectObject (dc, b), op = SelectObject (dc, pen) ;
        RoundRect (dc, mr.left, mr.top, mr.right, mr.bottom, d / 2, d / 2) ;
        SelectObject (dc, ob) ;
        SelectObject (dc, op) ;
        DeleteObject (b) ;
        DeleteObject (pen) ;
      }
    }
    const Token &t = tokens [i] ;
    if (t.Class < 0)
    {
      line++ ;
      x = bm.right + MulDiv (4, dpi, 96) ;
      y += lineH ;
      continue ;
    }
    int style = (&EditConfig.FontStyles.Text) [t.Class] ;
    SelectObject (dc, fonts [style <= 4 ? style : 0]) ;
    COLORREF fg = EditConfig.SyntaxHighlighting ? Col (4 + 2 * t.Class, text) : text ;
    COLORREF bg = EditConfig.SyntaxHighlighting ? Col (5 + 2 * t.Class, CLR_INVALID) : CLR_INVALID ;
    SIZE sz ;
    GetTextExtentPoint32 (dc, t.Text, (int) strlen (t.Text), &sz) ;
    if (bg != CLR_INVALID && line != 3)
    {
      RECT tr = { x, y, x + sz.cx, y + lineH } ;
      b = CreateSolidBrush (bg) ;
      FillRect (dc, &tr, b) ;
      DeleteObject (b) ;
    }
    SetTextColor (dc, fg) ;
    TextOut (dc, x, y, t.Text, (int) strlen (t.Text)) ;
    x += sz.cx ;
  }
  SelectObject (dc, old) ;
  for (int s = 0 ; s < 5 ; s++)
    DeleteObject (fonts [s]) ;
}

static void ChooseItemColour (HWND Part)
{
  CHOOSECOLOR cc ;
  int         ci = SelectedColour (Part) ;

  memset (&cc, 0, sizeof (cc)) ;
  cc.lStructSize = sizeof (cc) ;
  cc.hwndOwner = GetAncestor (Part, GA_ROOT) ;
  cc.rgbResult = Col (ci, ci == 0 ? GetSysColor (COLOR_WINDOW) : GetSysColor (COLOR_WINDOWTEXT)) ;
  cc.lpCustColors = CustomColours ;
  cc.Flags = CC_RGBINIT | CC_FULLOPEN ;
  if (!povwin::PreferencesAsk ([&cc] { return (ChooseColor (&cc)) ; }))
    return ;
  OptionsSetColour (ci, cc.rgbResult) ;
  ShowColourItem (Part) ;
}

static INT_PTR CALLBACK ColourPartProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  static const char * const styles [] = { "Normal", "Bold", "Italic", "Bold italic", "Underline" } ;
  int style ;

  switch (message)
  {
    case WM_INITDIALOG :
         for (int i = 0 ; i < ColourCount () ; i++)
           SendDlgItemMessage (hDlg, IDC_OPT_COLOURLIST, LB_ADDSTRING, 0, (LPARAM) OptionsColourLabel (i).c_str ()) ;
         SendDlgItemMessage (hDlg, IDC_OPT_COLOURLIST, LB_SETCURSEL, 4, 0) ;   // text foreground
         for (const char *text : styles)
           SendDlgItemMessage (hDlg, IDC_OPT_STYLE, CB_ADDSTRING, 0, (LPARAM) text) ;
         ShowColourItem (hDlg) ;
         return (FALSE) ;

    case WM_PARTREFRESH :
         if (ColoursShown != ColoursNow ())
           ShowColourItem (hDlg) ;
         return (TRUE) ;

    case WM_DRAWITEM :
         if (wParam != IDC_OPT_SAMPLE)
           break ;
         DrawSample ((const DRAWITEMSTRUCT *) lParam) ;
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_OPT_COLOURLIST :
                if (HIWORD (wParam) == LBN_SELCHANGE)
                  ShowColourItem (hDlg) ;
                else if (HIWORD (wParam) == LBN_DBLCLK)
                  ChooseItemColour (hDlg) ;
                return (TRUE) ;

           case IDC_OPT_COLOURCHANGE :
                ChooseItemColour (hDlg) ;
                return (TRUE) ;

           case IDC_OPT_COLOURDEFAULT :
                OptionsSetColour (SelectedColour (hDlg), CLR_INVALID) ;
                ShowColourItem (hDlg) ;
                return (TRUE) ;

           case IDC_OPT_STYLE :
                if (HIWORD (wParam) != CBN_SELCHANGE)
                  return (TRUE) ;
                style = OptionsStyleForColour (SelectedColour (hDlg)) ;
                if (style >= 0)
                  OptionsSetStyle (style, (int) SendDlgItemMessage (hDlg, IDC_OPT_STYLE, CB_GETCURSEL, 0, 0)) ;
                ShowColourItem (hDlg) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

// ---- Macros

static std::string      MacrosShown ;               // what the list was filled from

static int SelectedMacro (HWND Part)
{
  HWND lv = GetDlgItem (Part, IDC_OPT_MACROLIST) ;
  int  item = ListView_GetNextItem (lv, -1, LVNI_SELECTED) ;
  return (item < 0 ? 0 : item) ;
}

static int PlayCommand (int Slot)
{
  if (Slot == MACRO_LAST)
    return (FindCommandByName ("PlayLastMacro")) ;
  return (FindCommandByName (("PlayMacro" + std::to_string (Slot + 1)).c_str ())) ;
}

static std::string MacroColumn (int Slot, int Column)
{
  switch (Column)
  {
    case 0 :  return (Slot == MACRO_LAST ? "Last" : std::to_string (Slot + 1)) ;
    case 1 :  return (Slot == MACRO_LAST ? "(the last recording)" : Macros [Slot].empty () ? "(empty)" : MacroNames [Slot]) ;
    case 2 :  return (KeysForCommand (ActiveKeys, PlayCommand (Slot))) ;
    default : return (std::to_string (Macros [Slot].size ())) ;
  }
}

static std::string MacrosNow (void)
{
  std::string s ;

  for (int slot = 0 ; slot <= MACRO_LAST ; slot++)
    for (int column = 1 ; column < 4 ; column++)
      s += MacroColumn (slot, column) + "\n" ;
  return (s + (MacroIsRecording () ? "1" : "0") + (Editor != NULL && !Editor->IsReadOnly () ? "1" : "0")) ;
}

static void ShowMacro (HWND Part)
{
  int  slot = SelectedMacro (Part) ;
  bool have = !Macros [slot].empty () ;

  SetDlgItemText (Part, IDC_OPT_MACRONAME, slot == MACRO_LAST ? "" : MacroNames [slot].c_str ()) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_MACRONAME), slot != MACRO_LAST && have) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_MACRORENAME), slot != MACRO_LAST && have) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_MACRODELETE), have) ;
  EnableWindow (GetDlgItem (Part, IDC_OPT_MACROPLAY), have && Editor != NULL && !(Editor->IsReadOnly () && MacroChanges (Macros [slot])) && !MacroIsRecording ()) ;
  std::string note = povwin::CommandPath (CM_RECORDMACRO) + " records one; stopping it offers to save it. Play it from " +
                     povwin::CommandPath (CM_MENUMACROS) + " or with its key." ;
  if (!MacroProblems.empty ())
    note += " The file has " + std::to_string (MacroProblems.size ()) + " problem(s); the first: " + MacroProblems [0] ;
  SetDlgItemText (Part, IDC_OPT_MACRONOTE, note.c_str ()) ;
}

static void FillMacros (HWND Part)
{
  HWND lv = GetDlgItem (Part, IDC_OPT_MACROLIST) ;
  int  keep = SelectedMacro (Part) ;

  Loading = true ;
  ListView_DeleteAllItems (lv) ;
  for (int slot = 0 ; slot <= MACRO_LAST ; slot++)
  {
    std::string text = MacroColumn (slot, 0) ;
    LVITEM item ;
    memset (&item, 0, sizeof (item)) ;
    item.mask = LVIF_TEXT ;
    item.iItem = slot ;
    item.pszText = (LPSTR) text.c_str () ;
    ListView_InsertItem (lv, &item) ;
    for (int c = 1 ; c < 4 ; c++)
    {
      text = MacroColumn (slot, c) ;
      ListView_SetItemText (lv, slot, c, (LPSTR) text.c_str ()) ;
    }
  }
  ListView_SetItemState (lv, keep, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED) ;
  Loading = false ;
  MacrosShown = MacrosNow () ;
  ShowMacro (Part) ;
}

static void MacroCommand (HWND Part, int Id)
{
  int         slot = SelectedMacro (Part) ;
  char        name [MACRO_NAME_MAX + 1] ;
  std::string text ;

  switch (Id)
  {
    case IDC_OPT_MACRORENAME :
         GetDlgItemText (Part, IDC_OPT_MACRONAME, name, sizeof (name)) ;
         text = name ;
         if (text.find_first_not_of (' ') == std::string::npos)
         {
           MessageBeep (MB_ICONEXCLAMATION) ;
           return ;
         }
         MacroNames [slot] = text ;
         break ;

    case IDC_OPT_MACRODELETE :
         text = "Delete macro " + (slot == MACRO_LAST ? std::string ("'the last recording'") : std::to_string (slot + 1) + " '" + MacroNames [slot] + "'") +
                " (" + std::to_string (Macros [slot].size ()) + " steps)?\n\nThis cannot be undone." ;
         if (!povwin::PreferencesQuestion (text, "Macros"))
           return ;
         Macros [slot].clear () ;
         MacroNames [slot] = "" ;
         break ;

    case IDC_OPT_MACROKEY :
         povwin::ShowPreferences (povwin::ppKeyboard) ;
         KeyPageSelectCommand (PlayCommand (slot)) ;
         return ;

    case IDC_OPT_MACROPLAY :
         MacroPlaySlot (slot) ;
         return ;
  }
  MacrosSave (slot) ;
  MacroUpdateMenu () ;
  FillMacros (Part) ;
}

static INT_PTR CALLBACK MacroPartProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  static const struct { const char *Text ; int Percent ; } columns [] = { { "Slot", 12 }, { "Name", 52 }, { "Key", 24 }, { "Steps", 12 } } ;
  HWND lv ;
  RECT r ;

  switch (message)
  {
    case WM_INITDIALOG :
         lv = GetDlgItem (hDlg, IDC_OPT_MACROLIST) ;
         ListView_SetExtendedListViewStyle (lv, LVS_EX_FULLROWSELECT) ;
         GetClientRect (lv, &r) ;
         for (int c = 0 ; c < 4 ; c++)
         {
           LVCOLUMN col ;
           memset (&col, 0, sizeof (col)) ;
           col.mask = LVCF_TEXT | LVCF_WIDTH ;
           col.pszText = (LPSTR) columns [c].Text ;
           col.cx = r.right * columns [c].Percent / 100 ;
           ListView_InsertColumn (lv, c, &col) ;
         }
         SendDlgItemMessage (hDlg, IDC_OPT_MACRONAME, EM_SETLIMITTEXT, MACRO_NAME_MAX, 0) ;
         FillMacros (hDlg) ;
         return (FALSE) ;

    case WM_PARTREFRESH :
         if (MacrosShown != MacrosNow ())
           FillMacros (hDlg) ;
         return (TRUE) ;

    case WM_NOTIFY :
         if (((NMHDR *) lParam)->idFrom != IDC_OPT_MACROLIST || ((NMHDR *) lParam)->code != LVN_ITEMCHANGED || Loading)
           break ;
         if ((((NMLISTVIEW *) lParam)->uNewState & LVIS_SELECTED) != 0)
           ShowMacro (hDlg) ;
         return (TRUE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_OPT_MACRORENAME :
           case IDC_OPT_MACRODELETE :
           case IDC_OPT_MACROKEY :
           case IDC_OPT_MACROPLAY :
                MacroCommand (hDlg, LOWORD (wParam)) ;
                return (TRUE) ;
         }
         break ;
  }
  return (FALSE) ;
}

HWND OptionsCreatePart (int Dialog, HWND Parent)
{
  DLGPROC proc = Dialog == IDD_PREFSKEYS ? KeyPageProc : Dialog == IDD_PREFSCOLORS ? ColourPartProc : Dialog == IDD_PREFSMACROS ? MacroPartProc :
                 Dialog == IDD_PREFSPANECOLORS ? MessageColoursProc : Dialog == IDD_PREFSPANEBLOCKS ? MessageBlocksProc : NULL ;

  return (proc != NULL ? CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, proc, 0) : NULL) ;
}

void OptionsPartRefresh (HWND Part)
{
  SendMessage (Part, WM_PARTREFRESH, 0, 0) ;
}
