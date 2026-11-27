//******************************************************************************
///
/// @file windows/cmedit/options.cpp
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

// Round 4 (coder E): the editor's Options dialog. Learned from (no code taken): the layout of Notepad++'s Preferences
// (Chris's screenshot, and Notepad++ 8 run on this machine: a list of categories on the left, one page at a time on the
// right, one Close button, every change in force at once, no OK or Cancel); Windows' own property sheets for the page
// order in the Tab sequence. Each page is a plain child dialog in cscintilla.rc, created the first time it is shown.
//
// One table (OptionDefs) ties every key of pvedit.ini's settings sections to the one control that sets it; the harness
// checks the file against it, so the dialog cannot drift from the file. A change goes through OptionApply: the value
// is set where the editor keeps it, applied to every open editor, and written through CEditIni (PutOptionSettings).

#include "cmedit.h"
#include "cscintilla.h"
#include "cscintilla_res.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "eventhandlers.h"
#include "keymap.h"
#include "options.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"

#include <string>
#include <vector>
#include <shellapi.h>

extern HWND             hMainWindow ;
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

const char *OptionPageNames [OptionsPageCount] =
{
  "Editor General", "Editing", "Editor Display", "Editor Fonts and Colours", "Editor Keyboard", "Editor Macros", "Editor Printing",
  "Editor Files", "Messages"
} ;

const int OptionPageTemplates [OptionsPageCount] =
{
  IDD_OPTPAGE_GENERAL, IDD_OPTPAGE_EDITING, IDD_OPTPAGE_DISPLAY, IDD_OPTPAGE_COLOURS, IDD_OPTPAGE_KEYS, IDD_OPTPAGE_MACROS,
  IDD_OPTPAGE_PRINT, IDD_OPTPAGE_FILES, IDD_OPTPAGE_MESSAGES
} ;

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

#define G     OptionsPageGeneral
#define E     OptionsPageEditing
#define D     OptionsPageDisplay
#define C     OptionsPageColours
#define P     OptionsPagePrint
#define F     OptionsPageFiles

const OptionDef OptionDefs [] =
{
  { "Editor",  "AutoReload",           G, IDC_OPT_AUTORELOAD,     otChoice, 0, 2,   "Never reload it|Ask whether to reload it|Always reload it (without asking)", "reload changed files" },
  { "Editor",  "AutoSaveTime",         G, IDC_OPT_AUTOSAVE,       otNumber, 0, 60,  NULL, "auto-save interval" },
  { "Editor",  "CreateBackups",        G, IDC_OPT_BACKUPS,        otCheck,  0, 1,   NULL, "backup copies" },
  { "Editor",  "UndoAfterSave",        G, IDC_OPT_UNDOAFTERSAVE,  otCheck,  0, 1,   NULL, "undo after saving" },
  { "Editor",  "ShowParseMessages",    G, IDC_OPT_PARSEMESSAGES,  otCheck,  0, 1,   NULL, "message pane when rendering" },
  { "Editor",  "AutoLoadErrorFile",    G, IDC_OPT_ERRORFILE,      otCheck,  0, 1,   NULL, "open the file with the error" },
  { "Editor",  "SmallMessageWindowSize", G, IDC_OPT_PANEHEIGHT,   otNumber, 24, 2000, NULL, "message pane height" },
  { "Editor",  "TabSize",              E, IDC_OPT_TABSIZE,        otNumber, 1, 64,  NULL, "tab size" },
  { "Editor",  "TabExpand",            E, IDC_OPT_TABEXPAND,      otChoice, 0, 1,   "Tab characters|Spaces", "Tab key inserts" },
  { "Editor",  "AutoIndent",           E, IDC_OPT_AUTOINDENT,     otChoice, 0, 2,   "None|By language scope ({ } blocks)|The indentation of the line above", "auto-indent" },
  { "Editor",  "CursorBeyondEOL",      E, IDC_OPT_BEYONDEOL,      otCheck,  0, 1,   NULL, "caret beyond the line end" },
  { "Editor",  "SelBoundsEnabled",     E, IDC_OPT_CONSTRAIN,      otCheck,  0, 1,   NULL, "constrain the caret" },
  { "Editor",  "OvertypeCaret",        E, IDC_OPT_OVERTYPECARET,  otCheck,  0, 1,   NULL, "block caret in overtype" },
  { "Editor",  "ColumnSelEnabled",     E, IDC_OPT_COLUMNSEL,      otCheck,  0, 1,   NULL, "rectangular selection" },
  { "Editor",  "DragDropEnabled",      E, IDC_OPT_DRAGDROP,       otCheck,  0, 1,   NULL, "drag and drop" },
  { "Display", "WordWrap",             E, IDC_OPT_WORDWRAP,       otCheck,  0, 1,   NULL, "word wrap" },
  { "Editor",  "TabKeywordExpansion",  E, IDC_OPT_TABKEYWORD,     otCheck,  0, 1,   NULL, "keyword expansion on Tab" },
  { "Display", "CompleteIdentifiers",  E, IDC_OPT_DECLAREDNAMES,  otCheck,  0, 1,   NULL, "declared names in the keyword list" },
  { "Display", "RegexSyntax",          E, IDC_OPT_REGEXSYNTAX,    otChoice, 0, 1,   "Basic (Scintilla's own)|ECMAScript (C++ <regex>)", "regular-expression syntax" },
  { "Editor",  "CaseSensitive",        E, IDC_OPT_FINDCASE,       otCheck,  0, 1,   NULL, "find: match case" },
  { "Editor",  "WholeWordEnabled",     E, IDC_OPT_FINDWORD,       otCheck,  0, 1,   NULL, "find: whole word" },
  { "Editor",  "RegexpEnabled",        E, IDC_OPT_FINDREGEXP,     otCheck,  0, 1,   NULL, "find: regular expression" },
  { "Display", "LineNumbers",          D, IDC_OPT_LINENUMBERS,    otCheck,  0, 1,   NULL, "line numbers" },
  { "Display", "FoldMargin",           D, IDC_OPT_FOLDMARGIN,     otCheck,  0, 1,   NULL, "fold margin" },
  { "Editor",  "LeftMarginVisible",    D, IDC_OPT_BOOKMARKMARGIN, otCheck,  0, 1,   NULL, "bookmark margin" },
  { "Display", "ChangeHistory",        D, IDC_OPT_CHANGEHISTORY,  otCheck,  0, 1,   NULL, "change history" },
  { "Display", "HighlightCurrentLine", D, IDC_OPT_CURRENTLINE,    otCheck,  0, 1,   NULL, "current line" },
  { "Display", "IndentGuides",         D, IDC_OPT_INDENTGUIDES,   otCheck,  0, 1,   NULL, "indentation guides" },
  { "Display", "HighlightOccurrences", D, IDC_OPT_OCCURRENCES,    otCheck,  0, 1,   NULL, "occurrences" },
  { "Display", "BraceHighlight",       D, IDC_OPT_BRACES,         otCheck,  0, 1,   NULL, "brace highlight" },
  { "Display", "ShowErrorText",        D, IDC_OPT_ERRORTEXT,      otCheck,  0, 1,   NULL, "error text" },
  { "Editor",  "SyntaxHighlighting",   D, IDC_OPT_SYNTAX,         otCheck,  0, 1,   NULL, "syntax colouring" },
  { "Editor",  "WhiteSpaceDisplay",    D, IDC_OPT_WHITESPACE,     otCheck,  0, 1,   NULL, "white space" },
  { "Display", "ShowLineEnds",         D, IDC_OPT_LINEENDS,       otCheck,  0, 1,   NULL, "line ends" },
  { "Display", "Zoom",                 D, IDC_OPT_ZOOM,           otNumber, -10, 60, NULL, "zoom" },
  { "Display", "Technology",           D, IDC_OPT_TECHNOLOGY,     otChoice, 0, 1,   "GDI (as before)|DirectWrite (smoother text)", "drawing" },
  { "Editor",  "ScrollBars",           D, IDC_OPT_SCROLLBARS,     otChoice, 0, 3,   "None|Horizontal only|Vertical only|Both", "scroll bars" },
  { "Editor",  "MultiLineTabs",        D, IDC_OPT_MULTILINETABS,  otCheck,  0, 1,   NULL, "tabs in rows" },
  { "Print",   "PointSize",            P, IDC_OPT_PRINTSIZE,      otNumber, 0, 72,  NULL, "print font size" },
  { "Print",   "UseColor",             P, IDC_OPT_PRINTCOLOUR,    otCheck,  0, 1,   NULL, "print in colour" },
  { "Print",   "UseFancyText",         P, IDC_OPT_PRINTFANCY,     otCheck,  0, 1,   NULL, "print styles" },
  { "Print",   "UseBorder",            P, IDC_OPT_PRINTBORDER,    otChoice, 0, 2,   "None|Thin|Thick", "print border" },
  { "Print",   "UsePageNumbers",       P, IDC_OPT_PRINTPAGENUMBERS, otCheck, 0, 1,  NULL, "page numbers" },
  { "Print",   "UseDateTime",          P, IDC_OPT_PRINTDATETIME,  otCheck,  0, 1,   NULL, "date and time" },
  { "Print",   "UseFileName",          P, IDC_OPT_PRINTFILENAME,  otCheck,  0, 1,   NULL, "file name" },
  // the rest are set through a dialog of their own or a list, not one value per control
  { "Editor",  "FindHistory",          G, IDC_OPT_CLEARHISTORY,   otSpecial, 0, 0,  NULL, "find history" },
  { "Editor",  "ReplaceHistory",       G, IDC_OPT_CLEARHISTORY,   otSpecial, 0, 0,  NULL, "replace history" },
  { "Font",    "Face",                 C, IDC_OPT_FONT,           otSpecial, 0, 0,  NULL, "font" },
  { "Font",    "Size",                 C, IDC_OPT_FONT,           otSpecial, 0, 0,  NULL, "font size" },
  { "Font",    "Weight",               C, IDC_OPT_FONT,           otSpecial, 0, 0,  NULL, "font weight" },
  { "Font",    "Italic",               C, IDC_OPT_FONT,           otSpecial, 0, 0,  NULL, "italic font" },
  { "Colours", "*",                    C, IDC_OPT_COLOURLIST,     otSpecial, 0, 0,  NULL, "colours" },
  { "Styles",  "*",                    C, IDC_OPT_STYLE,          otSpecial, 0, 0,  NULL, "text styles" },
  { "Print",   "LeftMargin",           P, IDC_OPT_PAGESETUP,      otSpecial, 0, 0,  NULL, "left margin" },
  { "Print",   "TopMargin",            P, IDC_OPT_PAGESETUP,      otSpecial, 0, 0,  NULL, "top margin" },
  { "Print",   "RightMargin",          P, IDC_OPT_PAGESETUP,      otSpecial, 0, 0,  NULL, "right margin" },
  { "Print",   "BottomMargin",         P, IDC_OPT_PAGESETUP,      otSpecial, 0, 0,  NULL, "bottom margin" },
  { "Print",   "MarginUnitsMetric",    P, IDC_OPT_PAGESETUP,      otSpecial, 0, 0,  NULL, "margin units" },
  { "Editor",  "InitialDir",           F, IDC_OPT_INITIALDIR,     otSpecial, 0, 0,  NULL, "Open dialog folder" },
  // the message pane's (msgoptions.cpp, msgsettings.h lists the keys)
  { "Messages", "*",                   OptionsPageMessages, IDC_MSG_FONT, otSpecial, 0, 0, NULL, "message pane" },
} ;

#undef G
#undef E
#undef D
#undef C
#undef P
#undef F

const int OptionDefCount = sizeof (OptionDefs) / sizeof (OptionDefs [0]) ;

// values in pvedit.ini that are not settings: no control sets them
const char *OptionStateKeys [] = { "Editor/Version", "Messages/OldFontRead", NULL } ;

//------------------------------------------------------------------------------------------------------------------------
// values

static bool MenuChecked (DWORD Id)
{
  return (IsMenuItemChecked (Id)) ;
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
    case oParseMessages :     return (MenuChecked (CM_SHOWPARSEMESSAGES)) ;
    case oErrorFile :         return (MenuChecked (CM_AUTOLOADERRORFILE)) ;
    case oPaneHeight :        return (UnscaleForDpi (EditDragOffset, EditCurrentDpi ())) ;
    case oTabSize :           return (c.TabSize) ;
    case oTabExpand :         return (c.TabExpand) ;
    case oAutoIndent :        return (c.AutoIndent) ;
    case oBeyondEOL :         return (MenuChecked (CM_CURSORBEYONDEOL)) ;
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

// the values GetSettings uses for a key that is missing (settings.cpp; the harness checks the two agree)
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
    case oAutoReload :
         AutoReload = v ;
         CheckMenuRadioItem (CM_AUTORELOADFIRST + v, CM_AUTORELOADFIRST, CM_AUTORELOADLAST) ;
         break ;
    case oAutoSave :          AutoSaveDelay = v * 60 ; break ;
    case oBackups :           CreateBackups = v != 0 ; CheckMenuItem (CM_CREATEBACKUPS, v != 0) ; break ;
    case oUndoAfterSave :     UndoAfterSave = v != 0 ; CheckMenuItem (CM_UNDOAFTERSAVE, v != 0) ; break ;
    case oParseMessages :     CheckMenuItem (CM_SHOWPARSEMESSAGES, v != 0) ; break ;
    case oErrorFile :         CheckMenuItem (CM_AUTOLOADERRORFILE, v != 0) ; break ;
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
         CheckMenuRadioItem (CM_INDENTSTYLEFIRST + v, CM_INDENTSTYLEFIRST, CM_INDENTSTYLELAST) ;
         break ;
    case oBeyondEOL :
         CheckMenuItem (CM_CURSORBEYONDEOL, v != 0 && !c.SelBoundsEnabled) ;
         for (int i = 0 ; i < EditorCount ; i++)
           Editors [i]->EnableSelBounds (c.SelBoundsEnabled) ;     // UpdateVirtualSpace reads the tick
         break ;
    case oConstrain :
         c.SelBoundsEnabled = v != 0 ;
         CheckMenuItem (CM_CONSTRAINCARET, v != 0) ;
         if (v)
           CheckMenuItem (CM_CURSORBEYONDEOL, false) ;            // as Editor > Constrain Caret does
         EnableMenuItem (CM_CURSORBEYONDEOL, v == 0) ;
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
         CheckMenuItem (CM_OVERLAYKEYWORDEXPANSION, v != 0) ;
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
         CheckMenuRadioItem (CM_SCROLLFIRST + v, CM_SCROLLFIRST, CM_SCROLLLAST) ;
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

// What every editor shows is the truth (Ctrl + mouse wheel zooms, Text > Show White Space ...): take it into EditConfig
// before the dialog reads values or PutOptionSettings writes them
static void SyncFromEditor (void)
{
  if (Editor != NULL)
    Editor->GetConfigFromInstance (&EditConfig) ;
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

static void RestorePrintMargins (void)
{
  PrintLeftMargin = PrintTopMargin = PrintRightMargin = PrintBottomMargin = -1 ;
  PrintMarginUnitsMetric = false ;
}

void OptionsRestorePage (int Page)
{
  SyncFromEditor () ;
  for (int i = 0 ; i < oScalarCount ; i++)
    if (OptionDefs [i].Page == Page && OptionValue (i) != OptionDefault (i))
      SetValue (i, OptionDefault (i)) ;
  // the caret-beyond tick is cleared while Constrain is on, and Constrain comes after it in the table
  if (Page == OptionsPageEditing)
    SetValue (oBeyondEOL, OptionDefault (oBeyondEOL)) ;
  switch (Page)
  {
    case OptionsPageColours :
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
         MessageLookChanged () ;
         break ;
    case OptionsPageMessages :
         MessagePageRestore () ;
         break ;
    case OptionsPageKeys :
         KeyPageRestoreDefaults () ;
         break ;
    case OptionsPagePrint :
         RestorePrintMargins () ;
         break ;
    case OptionsPageFiles :
         InitialDir = DocumentsPath + "Scenes" ;
         break ;
  }
  SetMenuState () ;
  OptionsWriteNow () ;
}

//------------------------------------------------------------------------------------------------------------------------
// the dialog

static HWND             OptionsDlg ;
static HWND             Pages [OptionsPageCount] ;
static int              CurrentPage = -1 ;
static bool             Loading ;
static std::string      PendingOpen ;
static std::vector<std::vector<BYTE> > ScaledTemplates ;   // in use while the test DPI hook is on
static COLORREF         CustomColours [16] ;

HWND OptionsDialogWindow (void)
{
  return (OptionsDlg) ;
}

void OptionsCloseAndOpen (const char *File)
{
  PendingOpen = File ;
  if (OptionsDlg != NULL)
    EndDialog (OptionsDlg, IDCANCEL) ;
}

// The real DPI of a window, past the test hook (DpiTestOverride changes only what pvdpi reports)
static int RealDpi (HWND Window)
{
  int saved = DpiTestOverrideValue () ;
  DpiTestOverride (0) ;
  int dpi = DpiForWindowOrSystem (Window) ;
  DpiTestOverride (saved) ;
  return (dpi) ;
}

// PROTO-TEST: with the test DPI hook on (CM_TESTDPI), a copy of the template whose font is scaled from the real DPI to
// the test one, so the dialog is laid out as it would be at that DPI (dialog units follow the font). NULL when the hook
// is off. DLGTEMPLATEEX: 26 bytes, then menu, class (each 0x0000, 0xFFFF + ordinal, or a string), title, point size.
static const DLGTEMPLATE *ScaledTemplate (int Id)
{
  int test = DpiTestOverrideValue () ;
  if (test == 0)
    return (NULL) ;
  HRSRC res = FindResource (hInstance, MAKEINTRESOURCE (Id), RT_DIALOG) ;
  HGLOBAL h = res != NULL ? LoadResource (hInstance, res) : NULL ;
  if (h == NULL)
    return (NULL) ;
  const BYTE *p = (const BYTE *) LockResource (h) ;
  std::vector<BYTE> copy (p, p + SizeofResource (hInstance, res)) ;
  if (copy.size () < 30 || *(WORD *) &copy [2] != 0xFFFF)
    return (NULL) ;
  DWORD style = *(DWORD *) &copy [12] ;
  size_t at = 26 ;
  for (int field = 0 ; field < 3 ; field++)
  {
    WORD w = *(WORD *) &copy [at] ;
    if (field < 2 && w == 0x0000)
      at += 2 ;
    else if (field < 2 && w == 0xFFFF)
      at += 4 ;
    else
    {
      while (*(WORD *) &copy [at] != 0)
        at += 2 ;
      at += 2 ;
    }
  }
  if ((style & DS_SETFONT) == 0 || at + 2 > copy.size ())
    return (NULL) ;
  WORD points = *(WORD *) &copy [at] ;
  int real = RealDpi (hMainWindow) ;
  *(WORD *) &copy [at] = (WORD) max (1, MulDiv (points, test, real)) ;
  ScaledTemplates.push_back (copy) ;
  return ((const DLGTEMPLATE *) &ScaledTemplates.back () [0]) ;
}

static void FillChoices (HWND Page, int Page_)
{
  for (int i = 0 ; i < oScalarCount ; i++)
  {
    const OptionDef &d = OptionDefs [i] ;
    if (d.Page != Page_)
      continue ;
    HWND ctl = GetDlgItem (Page, d.Control) ;
    if (d.Type == otChoice)
    {
      std::string all = d.Choices ;
      for (size_t start = 0 ; start <= all.size () ; )
      {
        size_t bar = all.find ('|', start) ;
        if (bar == std::string::npos)
          bar = all.size () ;
        SendMessage (ctl, CB_ADDSTRING, 0, (LPARAM) all.substr (start, bar - start).c_str ()) ;
        start = bar + 1 ;
      }
    }
    else if (d.Type == otNumber)
    {
      HWND spin = GetWindow (ctl, GW_HWNDNEXT) ;   // the up-down control follows its buddy in the template
      char cls [32] = "" ;
      if (spin != NULL)
        GetClassName (spin, cls, sizeof (cls)) ;
      if (_stricmp (cls, UPDOWN_CLASS) == 0)
        SendMessage (spin, UDM_SETRANGE32, d.Min, d.Max) ;
      SendMessage (ctl, EM_SETLIMITTEXT, 6, 0) ;
    }
  }
}

static std::string FontText (void)
{
  std::string s = (LPCSTR) EditConfig.FontFace ;
  s += ", " + std::string ((LPCSTR) CentiPointsToText (EditConfig.FontSizeCenti)) + " pt" ;
  if (EditConfig.FontWeight >= FW_BOLD)
    s += ", bold" ;
  if (EditConfig.FontItalic)
    s += ", italic" ;
  return (s) ;
}

static std::string MarginsText (void)
{
  if (PrintLeftMargin < 0 || PrintTopMargin < 0 || PrintRightMargin < 0 || PrintBottomMargin < 0)
    return ("Margins: the printer's own (not set). Page Setup sets them.") ;
  char buf [256] ;
  if (PrintMarginUnitsMetric)
    sprintf (buf, "Margins: left %.1f, top %.1f, right %.1f, bottom %.1f mm", PrintLeftMargin / 100.0, PrintTopMargin / 100.0, PrintRightMargin / 100.0, PrintBottomMargin / 100.0) ;
  else
    sprintf (buf, "Margins: left %.2f, top %.2f, right %.2f, bottom %.2f inches", PrintLeftMargin / 1000.0, PrintTopMargin / 1000.0, PrintRightMargin / 1000.0, PrintBottomMargin / 1000.0) ;
  return (buf) ;
}

// ---- Fonts and Colours

static int SelectedColour (HWND Page)
{
  int sel = (int) SendDlgItemMessage (Page, IDC_OPT_COLOURLIST, LB_GETCURSEL, 0, 0) ;
  return (sel < 0 ? 0 : sel) ;
}

static void ShowColourItem (HWND Page)
{
  int         ci = SelectedColour (Page) ;
  COLORREF    c = ((COLORREF *) &EditConfig.Colours) [ci] ;
  int         style = OptionsStyleForColour (ci) ;
  std::string s = c == CLR_INVALID ? "Windows default colour" : "Colour " + std::string ((LPCSTR) ColourToText (c)) ;

  SetDlgItemText (Page, IDC_OPT_COLOURTEXT, s.c_str ()) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_COLOURDEFAULT), c != CLR_INVALID) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_STYLE), style >= 0) ;
  SendDlgItemMessage (Page, IDC_OPT_STYLE, CB_SETCURSEL, style >= 0 ? ((BYTE *) &EditConfig.FontStyles) [style] : -1, 0) ;
  SetDlgItemText (Page, IDC_OPT_FONTTEXT, FontText ().c_str ()) ;
  InvalidateRect (GetDlgItem (Page, IDC_OPT_SAMPLE), NULL, TRUE) ;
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

static void ChooseEditorFont (HWND Page)
{
  CHOOSEFONT  cf ;
  LOGFONT     lf ;

  // as CScintilla::ShowProperties did: the chooser works in pixels of this window's DPI; the size comes back in points
  memset (&cf, 0, sizeof (cf)) ;
  memset (&lf, 0, sizeof (lf)) ;
  strncpy (lf.lfFaceName, EditConfig.FontFace, LF_FACESIZE - 1) ;
  lf.lfHeight = -MulDiv (EditConfig.FontSizeCenti > 0 ? EditConfig.FontSizeCenti : DEF_FONTSIZECENTI, DpiForWindowOrSystem (Page), 7200) ;
  lf.lfWeight = EditConfig.FontWeight ;
  lf.lfItalic = EditConfig.FontItalic ;
  lf.lfCharSet = DEFAULT_CHARSET ;
  cf.lStructSize = sizeof (cf) ;
  cf.hwndOwner = GetAncestor (Page, GA_ROOT) ;
  cf.lpLogFont = &lf ;
  cf.Flags = CF_SCREENFONTS | CF_FIXEDPITCHONLY | CF_INITTOLOGFONTSTRUCT ;
  if (!ChooseFont (&cf))
    return ;
  OptionsSetFontSpec (lf.lfFaceName, cf.iPointSize * 10, lf.lfWeight, lf.lfItalic != 0) ;
  ShowColourItem (Page) ;
}

static void ChooseItemColour (HWND Page)
{
  CHOOSECOLOR cc ;
  int         ci = SelectedColour (Page) ;

  memset (&cc, 0, sizeof (cc)) ;
  cc.lStructSize = sizeof (cc) ;
  cc.hwndOwner = GetAncestor (Page, GA_ROOT) ;
  cc.rgbResult = Col (ci, ci == 0 ? GetSysColor (COLOR_WINDOW) : GetSysColor (COLOR_WINDOWTEXT)) ;
  cc.lpCustColors = CustomColours ;
  cc.Flags = CC_RGBINIT | CC_FULLOPEN ;
  if (!ChooseColor (&cc))
    return ;
  OptionsSetColour (ci, cc.rgbResult) ;
  ShowColourItem (Page) ;
}

// ---- Macros

static int SelectedMacro (HWND Page)
{
  HWND lv = GetDlgItem (Page, IDC_OPT_MACROLIST) ;
  int  item = ListView_GetNextItem (lv, -1, LVNI_SELECTED) ;
  return (item < 0 ? 0 : item) ;
}

static int PlayCommand (int Slot)
{
  if (Slot == MACRO_LAST)
    return (FindCommandByName ("PlayLastMacro")) ;
  return (FindCommandByName (("PlayMacro" + std::to_string (Slot + 1)).c_str ())) ;
}

static void FillMacros (HWND Page)
{
  HWND lv = GetDlgItem (Page, IDC_OPT_MACROLIST) ;
  int  keep = SelectedMacro (Page) ;

  ListView_DeleteAllItems (lv) ;
  for (int slot = 0 ; slot <= MACRO_LAST ; slot++)
  {
    std::string cols [4] ;
    cols [0] = slot == MACRO_LAST ? "Last" : std::to_string (slot + 1) ;
    cols [1] = slot == MACRO_LAST ? "(the last recording)" : Macros [slot].empty () ? "(empty)" : MacroNames [slot] ;
    cols [2] = KeysForCommand (ActiveKeys, PlayCommand (slot)) ;
    cols [3] = std::to_string (Macros [slot].size ()) ;
    LVITEM item ;
    memset (&item, 0, sizeof (item)) ;
    item.mask = LVIF_TEXT ;
    item.iItem = slot ;
    item.pszText = (LPSTR) cols [0].c_str () ;
    ListView_InsertItem (lv, &item) ;
    for (int c = 1 ; c < 4 ; c++)
      ListView_SetItemText (lv, slot, c, (LPSTR) cols [c].c_str ()) ;
  }
  ListView_SetItemState (lv, keep, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED) ;
}

static void ShowMacro (HWND Page)
{
  int  slot = SelectedMacro (Page) ;
  bool have = !Macros [slot].empty () ;

  SetDlgItemText (Page, IDC_OPT_MACRONAME, slot == MACRO_LAST ? "" : MacroNames [slot].c_str ()) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_MACRONAME), slot != MACRO_LAST && have) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_MACRORENAME), slot != MACRO_LAST && have) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_MACRODELETE), have) ;
  EnableWindow (GetDlgItem (Page, IDC_OPT_MACROPLAY), have && Editor != NULL && !Editor->IsReadOnly () && !MacroIsRecording ()) ;
  std::string note = "Macros are kept in " + MacrosFileName () + ". Record one with Editor > Record Macro; stopping it "
                     "offers to save it in a slot. Play it with Editor > Play Macro or its key." ;
  if (!MacroProblems.empty ())
    note += " The file has " + std::to_string (MacroProblems.size ()) + " problem(s); the first: " + MacroProblems [0] ;
  SetDlgItemText (Page, IDC_OPT_MACRONOTE, note.c_str ()) ;
}

static void MacroCommand (HWND Page, int Id)
{
  int slot = SelectedMacro (Page) ;
  HWND root = GetAncestor (Page, GA_ROOT) ;

  switch (Id)
  {
    case IDC_OPT_MACRORENAME :
         {
           char name [MACRO_NAME_MAX + 1] ;
           GetDlgItemText (Page, IDC_OPT_MACRONAME, name, sizeof (name)) ;
           std::string n = name ;
           if (n.find_first_not_of (' ') == std::string::npos)
           {
             MessageBeep (MB_ICONEXCLAMATION) ;
             return ;
           }
           MacroNames [slot] = n ;
           MacrosSave (slot) ;
           MacroUpdateMenu () ;
         }
         break ;

    case IDC_OPT_MACRODELETE :
         {
           std::string q = "Delete macro " + (slot == MACRO_LAST ? std::string ("'the last recording'") : std::to_string (slot + 1) + " '" + MacroNames [slot] + "'") +
                           " (" + std::to_string (Macros [slot].size ()) + " steps)?\n\nThis cannot be undone." ;
           if (MessageBox (root, q.c_str (), "Macros", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
             return ;
           Macros [slot].clear () ;
           MacroNames [slot] = "" ;
           MacrosSave (slot) ;
           MacroUpdateMenu () ;
         }
         break ;

    case IDC_OPT_MACROKEY :
         {
           int command = PlayCommand (slot) ;
           SendMessage (root, WM_COMMAND, MAKEWPARAM (IDC_OPT_PAGES, 0xFFFF), OptionsPageKeys) ;   // show the Keyboard page
           KeyPageSelectCommand (command) ;
         }
         return ;

    case IDC_OPT_MACROPLAY :
         MacroPlaySlot (slot) ;
         break ;
  }
  FillMacros (Page) ;
  ShowMacro (Page) ;
}

// ---- loading values into a page

static void LoadPage (HWND Page, int PageNo)
{
  Loading = true ;
  for (int i = 0 ; i < oScalarCount ; i++)
  {
    const OptionDef &d = OptionDefs [i] ;
    if (d.Page != PageNo)
      continue ;
    int v = OptionValue (i) ;
    switch (d.Type)
    {
      case otCheck :  CheckDlgButton (Page, d.Control, v ? BST_CHECKED : BST_UNCHECKED) ; break ;
      case otNumber : SetDlgItemInt (Page, d.Control, v, TRUE) ; break ;
      case otChoice : SendDlgItemMessage (Page, d.Control, CB_SETCURSEL, v, 0) ; break ;
    }
  }
  switch (PageNo)
  {
    case OptionsPageEditing :
         EnableWindow (GetDlgItem (Page, IDC_OPT_BEYONDEOL), !EditConfig.SelBoundsEnabled) ;
         break ;
    case OptionsPageColours :
         ShowColourItem (Page) ;
         break ;
    case OptionsPageMacros :
         FillMacros (Page) ;
         ShowMacro (Page) ;
         break ;
    case OptionsPageMessages :
         MessagePageLoad (Page) ;
         break ;
    case OptionsPagePrint :
         SetDlgItemText (Page, IDC_OPT_PRINTMARGINS, MarginsText ().c_str ()) ;
         break ;
    case OptionsPageFiles :
         SetDlgItemText (Page, IDC_OPT_INIPATH, EditIniFile (EDIT_INI_NAME)) ;
         SetDlgItemText (Page, IDC_OPT_KEYSPATH, KeysFileName ().c_str ()) ;
         SetDlgItemText (Page, IDC_OPT_MACROSPATH, MacrosFileName ().c_str ()) ;
         EnableWindow (GetDlgItem (Page, IDC_OPT_OPENMACROS), GetFileAttributes (MacrosFileName ().c_str ()) != INVALID_FILE_ATTRIBUTES) ;
         SetDlgItemText (Page, IDC_OPT_INITIALDIR, InitialDir) ;
         SetDlgItemText (Page, IDC_OPT_FILESNOTE,
                         "Open puts the file in POV-Ray's editor (this dialog closes first). Saving it there applies it at "
                         "once: no restart is needed. This dialog writes the same files whenever you change a setting. "
                         "The Macros file appears once a macro has been saved.") ;
         break ;
  }
  Loading = false ;
}

static int DefForControl (int PageNo, int Control)
{
  for (int i = 0 ; i < oScalarCount ; i++)
    if (OptionDefs [i].Page == PageNo && OptionDefs [i].Control == Control)
      return (i) ;
  return (-1) ;
}

static INT_PTR CALLBACK PageProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  int pageNo = (int) GetWindowLongPtr (hDlg, GWLP_USERDATA) ;

  switch (message)
  {
    case WM_INITDIALOG :
         pageNo = (int) lParam ;
         SetWindowLongPtr (hDlg, GWLP_USERDATA, pageNo) ;
         FillChoices (hDlg, pageNo) ;
         if (pageNo == OptionsPageColours)
         {
           for (int i = 0 ; i < ColourCount () ; i++)
             SendDlgItemMessage (hDlg, IDC_OPT_COLOURLIST, LB_ADDSTRING, 0, (LPARAM) OptionsColourLabel (i).c_str ()) ;
           SendDlgItemMessage (hDlg, IDC_OPT_COLOURLIST, LB_SETCURSEL, 4, 0) ;   // text foreground
           static const char * const styles [] = { "Normal", "Bold", "Italic", "Bold italic", "Underline" } ;
           for (int i = 0 ; i < 5 ; i++)
             SendDlgItemMessage (hDlg, IDC_OPT_STYLE, CB_ADDSTRING, 0, (LPARAM) styles [i]) ;
         }
         if (pageNo == OptionsPageMacros)
         {
           HWND lv = GetDlgItem (hDlg, IDC_OPT_MACROLIST) ;
           ListView_SetExtendedListViewStyle (lv, LVS_EX_FULLROWSELECT) ;
           RECT r ;
           GetClientRect (lv, &r) ;
           int w = r.right ;
           static const char * const heads [] = { "Slot", "Name", "Key", "Steps" } ;
           static const int widths [] = { 12, 52, 24, 12 } ;          // per cent of the width
           for (int c = 0 ; c < 4 ; c++)
           {
             LVCOLUMN col ;
             memset (&col, 0, sizeof (col)) ;
             col.mask = LVCF_TEXT | LVCF_WIDTH ;
             col.pszText = (LPSTR) heads [c] ;
             col.cx = w * widths [c] / 100 ;
             ListView_InsertColumn (lv, c, &col) ;
           }
           SendDlgItemMessage (hDlg, IDC_OPT_MACRONAME, EM_SETLIMITTEXT, MACRO_NAME_MAX, 0) ;
         }
         LoadPage (hDlg, pageNo) ;
         return (FALSE) ;

    case WM_DRAWITEM :
         if (wParam == IDC_OPT_SAMPLE)
         {
           DrawSample ((const DRAWITEMSTRUCT *) lParam) ;
           return (TRUE) ;
         }
         break ;

    case WM_NOTIFY :
         {
           NMHDR *nm = (NMHDR *) lParam ;
           if (nm->idFrom == IDC_OPT_MACROLIST && nm->code == LVN_ITEMCHANGED && !Loading)
           {
             NMLISTVIEW *lv = (NMLISTVIEW *) lParam ;
             if ((lv->uNewState & LVIS_SELECTED) != 0)
               ShowMacro (hDlg) ;
             return (TRUE) ;
           }
         }
         break ;

    case WM_COMMAND :
         {
           int id = LOWORD (wParam) ;
           int code = HIWORD (wParam) ;
           if (Loading)
             break ;
           int def = DefForControl (pageNo, id) ;
           if (def >= 0)
           {
             const OptionDef &d = OptionDefs [def] ;
             if (d.Type == otCheck && code == BN_CLICKED)
               OptionApply (def, IsDlgButtonChecked (hDlg, id) == BST_CHECKED) ;
             else if (d.Type == otChoice && code == CBN_SELCHANGE)
               OptionApply (def, (int) SendDlgItemMessage (hDlg, id, CB_GETCURSEL, 0, 0)) ;
             else if (d.Type == otNumber && code == EN_CHANGE)
             {
               BOOL ok ;
               int v = (int) GetDlgItemInt (hDlg, id, &ok, TRUE) ;
               if (ok && v >= d.Min && v <= d.Max && v != OptionValue (def))
                 OptionApply (def, v) ;             // a value out of range waits; leaving the field puts the value in use back
             }
             else if (d.Type == otNumber && code == EN_KILLFOCUS)
             {
               Loading = true ;
               SetDlgItemInt (hDlg, id, OptionValue (def), TRUE) ;
               Loading = false ;
             }
             if (def == oConstrain)
               LoadPage (hDlg, pageNo) ;             // the caret-beyond box follows it
             return (TRUE) ;
           }
           switch (id)
           {
             case IDC_OPT_CLEARHISTORY :
                  if (MessageBox (GetAncestor (hDlg, GA_ROOT), "Clear the lists of texts searched for and replaced with?\n\nThis cannot be undone.", "Preferences", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                  {
                    CCodeMax::SetFindReplaceMRUList ("", true) ;
                    CCodeMax::SetFindReplaceMRUList ("", false) ;
                    EditConfig.FindMRUList = EditConfig.ReplaceMRUList = "" ;
                    OptionsWriteNow () ;
                  }
                  return (TRUE) ;

             case IDC_OPT_FONT :
                  ChooseEditorFont (hDlg) ;
                  return (TRUE) ;

             case IDC_OPT_COLOURLIST :
                  if (code == LBN_SELCHANGE)
                    ShowColourItem (hDlg) ;
                  else if (code == LBN_DBLCLK)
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
                  if (code == CBN_SELCHANGE)
                  {
                    int style = OptionsStyleForColour (SelectedColour (hDlg)) ;
                    if (style >= 0)
                      OptionsSetStyle (style, (int) SendDlgItemMessage (hDlg, IDC_OPT_STYLE, CB_GETCURSEL, 0, 0)) ;
                    ShowColourItem (hDlg) ;
                  }
                  return (TRUE) ;

             case IDC_OPT_BLACKONWHITE :
             case IDC_OPT_WHITEONBLACK :
                  OptionsSetScheme (id == IDC_OPT_WHITEONBLACK) ;
                  ShowColourItem (hDlg) ;
                  return (TRUE) ;

             case IDC_OPT_MACRORENAME :
             case IDC_OPT_MACRODELETE :
             case IDC_OPT_MACROKEY :
             case IDC_OPT_MACROPLAY :
                  MacroCommand (hDlg, id) ;
                  return (TRUE) ;

             case IDC_OPT_PAGESETUP :
                  PageSetupClick (GetAncestor (hDlg, GA_ROOT)) ;
                  OptionsWriteNow () ;
                  LoadPage (hDlg, pageNo) ;
                  return (TRUE) ;

             case IDC_OPT_OPENINI :
                  OptionsCloseAndOpen (EditIniFile (EDIT_INI_NAME)) ;
                  return (TRUE) ;

             case IDC_OPT_OPENKEYS :
                  KeymapCreateFile () ;
                  OptionsCloseAndOpen (KeysFileName ().c_str ()) ;
                  return (TRUE) ;

             case IDC_OPT_OPENMACROS :
                  OptionsCloseAndOpen (MacrosFileName ().c_str ()) ;
                  return (TRUE) ;

             case IDC_OPT_OPENFOLDER :
                  ShellExecute (GetAncestor (hDlg, GA_ROOT), "open", EditIniDir, NULL, NULL, SW_SHOWNORMAL) ;
                  return (TRUE) ;

             case IDC_OPT_INITIALDIR :
                  if (code == EN_KILLFOCUS)
                  {
                    char dir [_MAX_PATH] ;
                    GetDlgItemText (hDlg, id, dir, sizeof (dir)) ;
                    CStdString d = dir ;
                    d.Trim () ;
                    InitialDir = d.IsEmpty () ? DocumentsPath + "Scenes" : d ;
                    OptionsWriteNow () ;
                    LoadPage (hDlg, pageNo) ;
                  }
                  return (TRUE) ;
           }
         }
         break ;
  }
  return (FALSE) ;
}

HWND OptionsCreatePage (int Page, HWND Parent)
{
  if (Page < 0 || Page >= OptionsPageCount)
    return (NULL) ;
  DLGPROC proc = Page == OptionsPageKeys ? KeyPageProc : Page == OptionsPageMessages ? MessagePageProc : PageProc ;
  const DLGTEMPLATE *t = ScaledTemplate (OptionPageTemplates [Page]) ;
  if (t != NULL)
    return (CreateDialogIndirectParam (hInstance, t, Parent, proc, Page)) ;
  return (CreateDialogParam (hInstance, MAKEINTRESOURCE (OptionPageTemplates [Page]), Parent, proc, Page)) ;
}

static void ShowPage (HWND hDlg, int Page)
{
  if (Page < 0 || Page >= OptionsPageCount)
    Page = 0 ;
  // leaving the Messages page: the numbers typed there are taken
  if (CurrentPage == OptionsPageMessages && Page != CurrentPage)
    MessagePageTakeNumbers (Pages [CurrentPage]) ;
  if (Pages [Page] == NULL)
  {
    Pages [Page] = OptionsCreatePage (Page, hDlg) ;
    RECT r ;
    GetWindowRect (GetDlgItem (hDlg, IDC_OPT_FRAME), &r) ;
    MapWindowPoints (NULL, hDlg, (POINT *) &r, 2) ;
    // after the page list in the Z order, so Tab goes from the list into the page and on to the buttons
    SetWindowPos (Pages [Page], GetDlgItem (hDlg, IDC_OPT_PAGES), r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE) ;
  }
  else
  {
    SyncFromEditor () ;
    if (Page != OptionsPageKeys)
      LoadPage (Pages [Page], Page) ;
  }
  if (CurrentPage >= 0 && CurrentPage != Page && Pages [CurrentPage] != NULL)
    ShowWindow (Pages [CurrentPage], SW_HIDE) ;
  ShowWindow (Pages [Page], SW_SHOW) ;
  CurrentPage = Page ;
  SendDlgItemMessage (hDlg, IDC_OPT_PAGES, LB_SETCURSEL, Page, 0) ;
  EnableWindow (GetDlgItem (hDlg, IDC_OPT_RESTORE), Page != OptionsPageMacros) ;
  std::string title = std::string ("Preferences - ") + OptionPageNames [Page] ;
  SetWindowText (hDlg, title.c_str ()) ;
}

// [Options Dialog] in pvedit.ini: the page shown last and where the dialog was (state, not a setting)
static void SaveDialogState (HWND hDlg)
{
  RECT r ;
  GetWindowRect (hDlg, &r) ;
  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Options Dialog") ;
  ini.WriteInt ("Page", CurrentPage) ;
  ini.WriteInt ("Left", r.left) ;
  ini.WriteInt ("Top", r.top) ;
}

static void PlaceDialog (HWND hDlg)
{
  CEditIni ini (EditIniFile (EDIT_INI_NAME), "Options Dialog") ;
  RECT     r ;
  GetWindowRect (hDlg, &r) ;
  int w = r.right - r.left ;
  int h = r.bottom - r.top ;
  if (ini.HasValue ("Left") && ini.HasValue ("Top"))
  {
    POINT p = { ini.ReadInt ("Left", 0), ini.ReadInt ("Top", 0) } ;
    // only where its title bar is on a monitor now (monitors come and go)
    POINT title = { p.x + w / 2, p.y + GetSystemMetrics (SM_CYCAPTION) / 2 } ;
    if (MonitorFromPoint (title, MONITOR_DEFAULTTONULL) != NULL)
    {
      SetWindowPos (hDlg, NULL, p.x, p.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
      return ;
    }
  }
  RECT m ;
  GetWindowRect (hMainWindow != NULL ? hMainWindow : GetDesktopWindow (), &m) ;
  SetWindowPos (hDlg, NULL, (m.left + m.right - w) / 2, (m.top + m.bottom - h) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE) ;
}

static INT_PTR CALLBACK OptionsProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_INITDIALOG :
         {
           OptionsDlg = hDlg ;
           for (int i = 0 ; i < OptionsPageCount ; i++)
           {
             Pages [i] = NULL ;
             SendDlgItemMessage (hDlg, IDC_OPT_PAGES, LB_ADDSTRING, 0, (LPARAM) OptionPageNames [i]) ;
           }
           CurrentPage = -1 ;
           int page = (int) lParam ;
           if (page < 0)
           {
             CEditIni ini (EditIniFile (EDIT_INI_NAME), "Options Dialog") ;
             page = ini.ReadInt ("Page", 0) ;
           }
           ShowPage (hDlg, page) ;
           PlaceDialog (hDlg) ;
           SetFocus (GetDlgItem (hDlg, IDC_OPT_PAGES)) ;
         }
         return (FALSE) ;

    case WM_COMMAND :
         switch (LOWORD (wParam))
         {
           case IDC_OPT_PAGES :
                if (HIWORD (wParam) == LBN_SELCHANGE)
                  ShowPage (hDlg, (int) SendDlgItemMessage (hDlg, IDC_OPT_PAGES, LB_GETCURSEL, 0, 0)) ;
                else if (HIWORD (wParam) == 0xFFFF)
                  ShowPage (hDlg, (int) lParam) ;   // from a page (Macros: Assign a Key)
                return (TRUE) ;

           case IDC_OPT_RESTORE :
                {
                  std::string q = std::string ("Put every setting on the ") + OptionPageNames [CurrentPage] +
                                  " page back to its default?\n\nThis cannot be undone." ;
                  if (MessageBox (hDlg, q.c_str (), "Preferences", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
                    return (TRUE) ;
                  OptionsRestorePage (CurrentPage) ;
                  if (CurrentPage != OptionsPageKeys && Pages [CurrentPage] != NULL)
                    LoadPage (Pages [CurrentPage], CurrentPage) ;
                  PutStatusMessage ((std::string ("Defaults restored: ") + OptionPageNames [CurrentPage]).c_str ()) ;
                }
                return (TRUE) ;

           case IDOK :
                // Enter in a field: nothing to confirm, every change is in force; a number typed is taken now
                if (CurrentPage == OptionsPageMessages)
                  MessagePageTakeNumbers (Pages [CurrentPage]) ;
                return (TRUE) ;

           case IDCANCEL :
                if (CurrentPage == OptionsPageMessages)
                  MessagePageTakeNumbers (Pages [CurrentPage]) ;
                SaveDialogState (hDlg) ;
                EndDialog (hDlg, IDCANCEL) ;
                return (TRUE) ;
         }
         break ;

    case WM_DESTROY :
         for (int i = 0 ; i < OptionsPageCount ; i++)
           if (Pages [i] != NULL)
           {
             DestroyWindow (Pages [i]) ;
             Pages [i] = NULL ;
           }
         OptionsDlg = NULL ;
         break ;
  }
  return (FALSE) ;
}

void ShowOptionsDialog (int Page)
{
  if (OptionsDlg != NULL)
  {
    // already open (a key bound to it, pressed from a page): show the page asked for
    if (Page >= 0)
      ShowPage (OptionsDlg, Page) ;
    return ;
  }
  SyncFromEditor () ;
  PendingOpen.clear () ;
  ScaledTemplates.clear () ;
  const DLGTEMPLATE *t = ScaledTemplate (IDD_OPTIONS) ;
  if (t != NULL)
    DialogBoxIndirectParam (hInstance, t, hMainWindow, OptionsProc, Page) ;
  else
    DialogBoxParam (hInstance, MAKEINTRESOURCE (IDD_OPTIONS), hMainWindow, OptionsProc, Page) ;
  ScaledTemplates.clear () ;
  if (!PendingOpen.empty ())
  {
    std::string file = PendingOpen ;
    PendingOpen.clear () ;
    LoadFile ((char *) file.c_str ()) ;
  }
}
