//******************************************************************************
///
/// @file windows/cmedit/keymap.cpp
///
/// The editor's command table, key strings, the run-time key map and the key
/// bindings file pvedit-keys.ini.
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

#include "cmedit.h"
#include "cscintilla.h"
#include "keymap.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "settings.h"
#include "..\pvedit.h"
#include "..\pvcommands.h"

#include <string>
#include <vector>
#include <algorithm>

extern CCodeMax         *Editors [MAX_EDITORS] ;
extern int              EditorCount ;
extern HWND             hMainWindow ;

static void BuildAccelerators (void) ;

//------------------------------------------------------------------------------------------------------------------------
// The command table. The first 87 default keys are those of the editor before Scintilla (CodeMax) and of the program's own
// commands. The rows after them have no default key: the other commands of Scintilla that a macro can record
// (Editor::NotifyMacroRecord in Editor.cxx), and commands that had only a menu entry. The table is also the list of what a
// macro may do: a step can only name a row of it.
// 9 default keys were added (zoom on Ctrl + keypad plus / minus / divide, rectangular selection on
// Alt+Shift+arrows / Home / End: Scintilla's own defaults). Zoom also has the keys of the main keyboard (Ctrl+=, Ctrl+-,
// and Ctrl+0 or Ctrl+Num0 to reset), first so that the menu shows a key a laptop has. With the main window's commands
// (Exit, the 14 rows from Render on, 14 keys, and FindCommand) the defaults are 123 keys. Every command of the menus has a row.

const char *EditCategoryNames [] =
{
  "File", "Edit", "Search", "Navigate", "Select", "Bookmarks", "View", "Macros", "Window", "Main window"
} ;

const EditCommand EditCommands [] =
{
  // commands of the program's own code
  { "Save",                     "Save",                                        ccFile,      0, CM_SAVE,                              CM_SAVE,              0, "Ctrl+S" },
  { "SaveAs",                   "Save as ...",                                 ccFile,      0, CM_SAVEAS,                            CM_SAVEAS,            0, "Ctrl+Shift+A" },
  { "SaveAll",                  "Save all",                                    ccFile,      0, CM_SAVEALL,                           CM_SAVEALL,           0, "Ctrl+Shift+V" },
  { "Exit",                     "Exit POV-Ray",                                ccMainWindow, 0, CM_EXIT,                              CM_EXIT,              0, "Alt+X" },
  { "ShowMessages",             "Show or hide the message pane",               ccView,      0, CM_SHOWMESSAGES,                      CM_SHOWMESSAGES,      0, "Alt+M" },
  { "NewFile",                  "New file",                                    ccFile,      0, CM_NEWFILE,                           CM_NEWFILE,           0, "Ctrl+N" },
  { "OpenFile",                 "Open file ...",                               ccFile,      0, CM_OPENFILE,                          CM_OPENFILE,          0, "Ctrl+O" },
  { "CloseFile",                "Close file",                                  ccFile,      0, CM_CLOSECURRENTFILE,                  CM_CLOSECURRENTFILE,  0, "Ctrl+W" },
  { "Print",                    "Print ...",                                   ccFile,      0, CM_PRINT,                             CM_PRINT,             0, "Ctrl+P" },
  // CodeMax's default keys for commands that the program's own code does here
  { "Find",                     "Find ...",                                    ccSearch,    0, CM_FIND,                              CM_FIND,              0, "Ctrl+F, Alt+F3" },
  { "FindNext",                 "Find next",                                   ccSearch,    0, CM_FINDNEXT,                          CM_FINDNEXT,          0, "F3" },
  { "FindPrevious",             "Find previous",                               ccSearch,    0, CM_FINDPREVIOUS,                      ID_FINDPREV,          0, "Shift+F3" },
  { "FindWordNext",             "Find next: the word at the caret",            ccSearch,    1, CM_FINDWORDNEXT,                      ID_FINDNEXTWORD,      0, "Ctrl+F3" },
  { "FindWordPrevious",         "Find previous: the word at the caret",        ccSearch,    1, CM_FINDWORDPREV,                      ID_FINDPREVWORD,      0, "Ctrl+Shift+F3" },
  { "Replace",                  "Replace ...",                                 ccSearch,    0, CM_REPLACE,                           CM_REPLACE,           0, "Ctrl+H, Ctrl+Alt+F3" },
  { "GoToLine",                 "Go to line ...",                              ccNavigate,  0, CM_GOTOLINE,                          CM_GOTOLINE,          0, "Ctrl+G" },
  { "GoToMatchingBrace",        "Go to the matching brace",                    ccNavigate,  1, CM_MATCHBRACE,                        CM_MATCHBRACE,        0, "Ctrl+]" },
  { "SpacesToTabs",             "Spaces to tabs in the selected lines",        ccEdit,      1, CM_SPACESTOTABS,                      CM_SPACESTOTABS,      0, "Ctrl+Shift+T" },
  { "TabsToSpaces",             "Tabs to spaces in the selected lines",        ccEdit,      1, CM_TABSTOSPACES,                      CM_TABSTOSPACES,      0, "Ctrl+Shift+Space" },
  { "ShowWhiteSpace",           "Show spaces and tabs",                        ccView,      0, CM_SHOWWHITESPACE,                    CM_SHOWWHITESPACE,    0, "Ctrl+Alt+T" },
  { "ToggleBookmark",           "Set or remove a bookmark",                    ccBookmarks, 1, CM_TOGGLEBOOKMARK,                    CM_TOGGLEBOOKMARK,    0, "Ctrl+F2" },
  { "NextBookmark",             "Next bookmark",                               ccBookmarks, 1, CM_NEXTBOOKMARK,                      CM_NEXTBOOKMARK,      0, "F2" },
  { "PreviousBookmark",         "Previous bookmark",                           ccBookmarks, 1, CM_PREVIOUSBOOKMARK,                  CM_PREVIOUSBOOKMARK,  0, "Shift+F2" },
  { "Options",                  "Editor preferences ...",                      ccView,      0, CM_PROPERTIES,                        CM_PROPERTIES,        0, "Alt+Enter" },
  { "Preferences",              "Preferences ...",                             ccMainWindow, 0, CM_PREFERENCES,                       CM_PREFERENCES,       0, "" },
  { "CodeList",                 "Keyword list",                                ccEdit,      0, 0,                                    ID_CODELIST,          0, "Ctrl+Space" },
  { "LineOpenAbove",            "Open a line above",                           ccEdit,      1, CM_LINEBLANKABOVE,                    ID_LINEOPENABOVE,     0, "Ctrl+Shift+N" },
  { "SelectLine",               "Select the line text",                        ccSelect,    1, CM_SELECTLINE,                        ID_SELECTLINE,        0, "Ctrl+Alt+F8" },
  { "ScrollLeft",               "Scroll left",                                 ccView,      0, 0,                                    ID_SCROLLLEFT,        0, "Ctrl+PageUp" },
  { "ScrollRight",              "Scroll right",                                ccView,      0, 0,                                    ID_SCROLLRIGHT,       0, "Ctrl+PageDown" },
  { "SentenceCut",              "Cut the paragraph",                           ccEdit,      1, 0,                                    ID_SENTENCECUT,       0, "Ctrl+Alt+K" },
  { "RecordMacro",              "Record a macro, or stop recording",           ccMacros,    0, CM_RECORDMACRO,                       ID_RECORDMACRO,       0, "Ctrl+Shift+R" },
  { "SetRepeatCount",           "Set the repeat count of the next macro",      ccMacros,    0, CM_SETREPEATCOUNT,                    ID_REPEATCOUNT,       0, "Ctrl+R" },
  // CodeMax's default keys for commands that Scintilla does (SCI_ASSIGNCMDKEY)
  { "Undo",                     "Undo",                                        ccEdit,      0, CM_UNDO,                              0, SCI_UNDO,                 "Ctrl+Z, Alt+Backspace" },
  { "Redo",                     "Redo",                                        ccEdit,      0, CM_REDO,                              0, SCI_REDO,                 "Ctrl+Y" },
  { "Cut",                      "Cut",                                         ccEdit,      0, CM_CUT,                               0, SCI_CUT,                  "Ctrl+X, Shift+Delete, Ctrl+Alt+W" },
  { "Copy",                     "Copy",                                        ccEdit,      0, CM_COPY,                              0, SCI_COPY,                 "Ctrl+C, Ctrl+Insert" },
  { "Paste",                    "Paste",                                       ccEdit,      0, CM_PASTE,                             0, SCI_PASTE,                "Ctrl+V, Shift+Insert" },
  { "Clear",                    "Delete the selection or the next character",  ccEdit,      0, CM_DELETE,                            0, SCI_CLEAR,                "Delete" },
  { "DeleteBack",               "Delete the previous character",               ccEdit,      0, 0,                                    0, SCI_DELETEBACK,           "Backspace, Shift+Backspace" },
  { "DelWordLeft",              "Delete to the start of the word",             ccEdit,      0, 0,                                    0, SCI_DELWORDLEFT,          "Ctrl+Backspace" },
  { "DelWordRight",             "Delete to the start of the next word",        ccEdit,      0, 0,                                    0, SCI_DELWORDRIGHT,         "Ctrl+Delete" },
  { "SelectAll",                "Select all",                                  ccSelect,    0, CM_SELECTALL,                         0, SCI_SELECTALL,            "Ctrl+A" },
  { "UpperCase",                "Upper case",                                  ccEdit,      0, CM_UPPERCASESELECTION,                0, SCI_UPPERCASE,            "Ctrl+Shift+U" },
  { "LowerCase",                "Lower case",                                  ccEdit,      0, CM_LOWERCASESELECTION,                0, SCI_LOWERCASE,            "Ctrl+U" },
  { "Tab",                      "Tab, or indent the selected lines",           ccEdit,      0, CM_INDENTSELECTION,                   0, SCI_TAB,                  "Tab" },
  { "BackTab",                  "Unindent the selected lines",                 ccEdit,      0, CM_UNDENTSELECTION,                   0, SCI_BACKTAB,              "Shift+Tab" },
  { "EditToggleOvertype",       "Insert or overtype",                          ccEdit,      0, 0,                                    0, SCI_EDITTOGGLEOVERTYPE,   "Insert" },
  { "SwapMainAnchorCaret",      "Swap the ends of the selection",              ccSelect,    0, 0,                                    0, SCI_SWAPMAINANCHORCARET,  "Ctrl+Shift+X" },
  { "CharLeft",                 "Left",                                        ccNavigate,  0, 0,                                    0, SCI_CHARLEFT,             "Left" },
  { "CharLeftExtend",           "Extend left",                                 ccSelect,    0, 0,                                    0, SCI_CHARLEFTEXTEND,       "Shift+Left" },
  { "CharRight",                "Right",                                       ccNavigate,  0, 0,                                    0, SCI_CHARRIGHT,            "Right" },
  { "CharRightExtend",          "Extend right",                                ccSelect,    0, 0,                                    0, SCI_CHARRIGHTEXTEND,      "Shift+Right" },
  { "WordLeft",                 "Word left",                                   ccNavigate,  0, 0,                                    0, SCI_WORDLEFT,             "Ctrl+Left" },
  { "WordLeftExtend",           "Extend a word left",                          ccSelect,    0, 0,                                    0, SCI_WORDLEFTEXTEND,       "Ctrl+Shift+Left" },
  { "WordRight",                "Word right",                                  ccNavigate,  0, 0,                                    0, SCI_WORDRIGHT,            "Ctrl+Right" },
  { "WordRightExtend",          "Extend a word right",                         ccSelect,    0, 0,                                    0, SCI_WORDRIGHTEXTEND,      "Ctrl+Shift+Right" },
  { "ParaUp",                   "Paragraph up (CodeMax: sentence left)",       ccNavigate,  0, 0,                                    0, SCI_PARAUP,               "Ctrl+Alt+Left" },
  { "ParaDown",                 "Paragraph down (CodeMax: sentence right)",    ccNavigate,  0, 0,                                    0, SCI_PARADOWN,             "Ctrl+Alt+Right" },
  { "LineUp",                   "Line up",                                     ccNavigate,  0, 0,                                    0, SCI_LINEUP,               "Up" },
  { "LineUpExtend",             "Extend a line up",                            ccSelect,    0, 0,                                    0, SCI_LINEUPEXTEND,         "Shift+Up" },
  { "LineDown",                 "Line down",                                   ccNavigate,  0, 0,                                    0, SCI_LINEDOWN,             "Down" },
  { "LineDownExtend",           "Extend a line down",                          ccSelect,    0, 0,                                    0, SCI_LINEDOWNEXTEND,       "Shift+Down" },
  { "LineScrollUp",             "Scroll up one line",                          ccView,      0, 0,                                    0, SCI_LINESCROLLUP,         "Ctrl+Up" },
  { "LineScrollDown",           "Scroll down one line",                        ccView,      0, 0,                                    0, SCI_LINESCROLLDOWN,       "Ctrl+Down" },
  { "VCHome",                   "Line text start, then line start",            ccNavigate,  0, 0,                                    0, SCI_VCHOME,               "Home" },
  { "VCHomeExtend",             "Extend to the line text start",               ccSelect,    0, 0,                                    0, SCI_VCHOMEEXTEND,         "Shift+Home" },
  { "LineEnd",                  "Line end",                                    ccNavigate,  0, 0,                                    0, SCI_LINEEND,              "End" },
  { "LineEndExtend",            "Extend to the line end",                      ccSelect,    0, 0,                                    0, SCI_LINEENDEXTEND,        "Shift+End" },
  { "DocumentStart",            "Document start",                              ccNavigate,  0, 0,                                    0, SCI_DOCUMENTSTART,        "Ctrl+Home" },
  { "DocumentStartExtend",      "Extend to the document start",                ccSelect,    0, 0,                                    0, SCI_DOCUMENTSTARTEXTEND,  "Ctrl+Shift+Home" },
  { "DocumentEnd",              "Document end",                                ccNavigate,  0, 0,                                    0, SCI_DOCUMENTEND,          "Ctrl+End" },
  { "DocumentEndExtend",        "Extend to the document end",                  ccSelect,    0, 0,                                    0, SCI_DOCUMENTENDEXTEND,    "Ctrl+Shift+End" },
  { "PageUp",                   "Page up",                                     ccNavigate,  0, 0,                                    0, SCI_PAGEUP,               "PageUp" },
  { "PageUpExtend",             "Extend a page up",                            ccSelect,    0, 0,                                    0, SCI_PAGEUPEXTEND,         "Shift+PageUp" },
  { "PageDown",                 "Page down",                                   ccNavigate,  0, 0,                                    0, SCI_PAGEDOWN,             "PageDown" },
  { "PageDownExtend",           "Extend a page down",                          ccSelect,    0, 0,                                    0, SCI_PAGEDOWNEXTEND,       "Shift+PageDown" },
  // not in CodeMax's table because CodeMax handled them inside the control; Scintilla needs them bound
  { "NewLine",                  "New line",                                    ccEdit,      0, 0,                                    0, SCI_NEWLINE,              "Enter, Shift+Enter" },
  { "Cancel",                   "Cancel (closes the keyword list)",            ccEdit,      0, 0,                                    0, SCI_CANCEL,               "Escape" },
  // zoom on the numeric keypad (Scintilla's own default keys); one zoom for every file
  { "ZoomIn",                   "Zoom in (all files)",                         ccView,      0, CM_ZOOMIN,                            CM_ZOOMIN,            0, "Ctrl+=, Ctrl+NumPlus" },
  { "ZoomOut",                  "Zoom out (all files)",                        ccView,      0, CM_ZOOMOUT,                           CM_ZOOMOUT,           0, "Ctrl+-, Ctrl+NumMinus" },
  { "ZoomReset",                "Reset the zoom",                              ccView,      0, CM_ZOOMRESET,                         CM_ZOOMRESET,         0, "Ctrl+0, Ctrl+Num0, Ctrl+NumDivide" },

  // ---- no default key from here on ----
  // host commands that only had a menu item
  { "IndentToPrevious",         "Indent to the words of the line above",       ccEdit,      1, CM_INDENTSELECTIONPREVIOUS,             CM_INDENTSELECTIONPREVIOUS, 0, "" },
  { "IndentLines",              "Indent whole lines",                          ccEdit,      1, 0,                                    CM_INDENTSELECTION,   0, "" },      // the menu shows the key of Tab
  { "UnindentLines",            "Unindent whole lines",                        ccEdit,      1, 0,                                    CM_UNDENTSELECTION,   0, "" },      // ... and of BackTab
  { "FirstBookmark",            "First bookmark",                              ccBookmarks, 1, CM_FIRSTBOOKMARK,                     CM_FIRSTBOOKMARK,     0, "" },
  { "LastBookmark",             "Last bookmark",                               ccBookmarks, 1, CM_LASTBOOKMARK,                      CM_LASTBOOKMARK,      0, "" },
  { "ClearBookmarks",           "Clear all bookmarks",                         ccBookmarks, 1, CM_CLEARALLBOOKMARKS,                 CM_CLEARALLBOOKMARKS, 0, "" },
  { "KeywordExpand",            "Expand the keyword at the caret (or Tab)",    ccEdit,      1, 0,                                    ID_KEYWORDEXPAND,     0, "" },
  { "KeywordExpandBack",        "Previous keyword expansion (or Shift+Tab)",   ccEdit,      1, 0,                                    ID_KEYWORDEXPANDBACK, 0, "" },
  { "OpenBuiltinFile",          "Open built-in include file ...",              ccFile,      0, CM_OPENBUILTINFILE,                   CM_OPENBUILTINFILE,   0, "" },
  { "CloseAllFiles",            "Close all files",                             ccFile,      0, CM_CLOSEALLFILES,                     CM_CLOSEALLFILES,     0, "" },
  { "CloseAllButThis",          "Close all other files",                       ccFile,      0, CM_CLOSEALLBUTTHIS,                   CM_CLOSEALLBUTTHIS,   0, "" },
  { "PageSetup",                "Page setup ...",                              ccFile,      0, CM_PAGESETUP,                         CM_PAGESETUP,         0, "" },
  // were ShiftTabLeft / ShiftTabRight with no key (the old names are still read, FindCommandByName);
  // Ctrl+Shift+PageUp / PageDown were free in this table and in help 1.2.7.6.2, and move tabs in several other editors
  { "MoveTabLeft",              "Move the tab left",                           ccWindow,    0, CM_SHIFTLEFT,                         CM_SHIFTLEFT,         0, "Ctrl+Shift+PageUp" },
  { "MoveTabRight",             "Move the tab right",                          ccWindow,    0, CM_SHIFTRIGHT,                        CM_SHIFTRIGHT,        0, "Ctrl+Shift+PageDown" },
  { "ToggleMultiLineTabs",      "Tabs in several rows (else one row that scrolls)", ccWindow, 0, CM_MULTILINETABS,                    CM_MULTILINETABS,     0, "" },
  { "KeyBindings",              "Preferences: keyboard ...",                   ccMainWindow, 0, CM_PREFSKEYBOARD,                     CM_PREFSKEYBOARD,     0, "" },
  { "PlayMacro1",               "Play macro 1",                                ccMacros,    0, CM_PLAYMACRO1,                        CM_PLAYMACRO1,        0, "" },
  { "PlayMacro2",               "Play macro 2",                                ccMacros,    0, CM_PLAYMACRO2,                        CM_PLAYMACRO2,        0, "" },
  { "PlayMacro3",               "Play macro 3",                                ccMacros,    0, CM_PLAYMACRO3,                        CM_PLAYMACRO3,        0, "" },
  { "PlayMacro4",               "Play macro 4",                                ccMacros,    0, CM_PLAYMACRO4,                        CM_PLAYMACRO4,        0, "" },
  { "PlayMacro5",               "Play macro 5",                                ccMacros,    0, CM_PLAYMACRO5,                        CM_PLAYMACRO5,        0, "" },
  { "PlayMacro6",               "Play macro 6",                                ccMacros,    0, CM_PLAYMACRO6,                        CM_PLAYMACRO6,        0, "" },
  { "PlayMacro7",               "Play macro 7",                                ccMacros,    0, CM_PLAYMACRO7,                        CM_PLAYMACRO7,        0, "" },
  { "PlayMacro8",               "Play macro 8",                                ccMacros,    0, CM_PLAYMACRO8,                        CM_PLAYMACRO8,        0, "" },
  { "PlayMacro9",               "Play macro 9",                                ccMacros,    0, CM_PLAYMACRO9,                        CM_PLAYMACRO9,        0, "" },
  { "PlayMacro10",              "Play macro 10",                               ccMacros,    0, CM_PLAYMACRO10,                       CM_PLAYMACRO10,       0, "" },
  { "PlayLastMacro",            "Play the last recording",                     ccMacros,    0, CM_PLAYLASTMACRO,                     CM_PLAYLASTMACRO,     0, "" },
  // Scintilla's other recordable keyboard commands
  { "LineDuplicate",            "Duplicate line",                              ccEdit,      0, 0, 0, SCI_LINEDUPLICATE,            "" },
  { "LineDelete",               "Delete line",                                 ccEdit,      0, CM_LINEDELETE, 0, SCI_LINEDELETE,   "" },
  { "LineCut",                  "Cut line",                                    ccEdit,      0, 0, 0, SCI_LINECUT,                  "" },
  { "LineCopy",                 "Copy line",                                   ccEdit,      0, 0, 0, SCI_LINECOPY,                 "" },
  { "LineTranspose",            "Swap the line with the one above",            ccEdit,      0, CM_LINETRANSPOSE, 0, SCI_LINETRANSPOSE, "" },
  { "LineReverse",              "Reverse the order of the selected lines",     ccEdit,      0, 0, 0, SCI_LINEREVERSE,              "" },
  { "SelectionDuplicate",       "Duplicate the line, or the selection",        ccEdit,      0, CM_LINEDUPLICATE, 0, SCI_SELECTIONDUPLICATE, "Ctrl+D" },
  { "MoveSelectedLinesUp",      "Move the selected lines up",                  ccEdit,      0, CM_LINEMOVEUP, 0, SCI_MOVESELECTEDLINESUP, "Ctrl+Shift+Up" },
  { "MoveSelectedLinesDown",    "Move the selected lines down",                ccEdit,      0, CM_LINEMOVEDOWN, 0, SCI_MOVESELECTEDLINESDOWN, "Ctrl+Shift+Down" },
  { "LineIndent",               "Indent the line",                             ccEdit,      0, 0, 0, SCI_LINEINDENT,               "" },
  { "LineDedent",               "Unindent the line",                           ccEdit,      0, 0, 0, SCI_LINEDEDENT,               "" },
  { "DelWordRightEnd",          "Delete to the end of the word",               ccEdit,      0, 0, 0, SCI_DELWORDRIGHTEND,          "" },
  { "DelLineLeft",              "Delete to the line start",                    ccEdit,      0, 0, 0, SCI_DELLINELEFT,              "" },
  { "DelLineRight",             "Delete to the line end",                      ccEdit,      0, 0, 0, SCI_DELLINERIGHT,             "" },
  { "DeleteBackNotLine",        "Delete the previous character, not a line end", ccEdit,    0, 0, 0, SCI_DELETEBACKNOTLINE,        "" },
  { "FormFeed",                 "Insert a form feed",                          ccEdit,      0, 0, 0, SCI_FORMFEED,                 "" },
  { "CopyAllowLine",            "Copy (the line if nothing is selected)",      ccEdit,      0, 0, 0, SCI_COPYALLOWLINE,            "" },
  { "CutAllowLine",             "Cut (the line if nothing is selected)",       ccEdit,      0, 0, 0, SCI_CUTALLOWLINE,             "" },
  { "ParaUpExtend",             "Extend a paragraph up",                       ccSelect,    0, 0, 0, SCI_PARAUPEXTEND,             "" },
  { "ParaDownExtend",           "Extend a paragraph down",                     ccSelect,    0, 0, 0, SCI_PARADOWNEXTEND,           "" },
  { "WordPartLeft",             "Word part left",                              ccNavigate,  0, 0, 0, SCI_WORDPARTLEFT,             "" },
  { "WordPartLeftExtend",       "Extend a word part left",                     ccSelect,    0, 0, 0, SCI_WORDPARTLEFTEXTEND,       "" },
  { "WordPartRight",            "Word part right",                             ccNavigate,  0, 0, 0, SCI_WORDPARTRIGHT,            "" },
  { "WordPartRightExtend",      "Extend a word part right",                    ccSelect,    0, 0, 0, SCI_WORDPARTRIGHTEXTEND,      "" },
  { "WordLeftEnd",              "Word end left",                               ccNavigate,  0, 0, 0, SCI_WORDLEFTEND,              "" },
  { "WordLeftEndExtend",        "Extend to the word end left",                 ccSelect,    0, 0, 0, SCI_WORDLEFTENDEXTEND,        "" },
  { "WordRightEnd",             "Word end right",                              ccNavigate,  0, 0, 0, SCI_WORDRIGHTEND,             "" },
  { "WordRightEndExtend",       "Extend to the word end right",                ccSelect,    0, 0, 0, SCI_WORDRIGHTENDEXTEND,       "" },
  { "Home",                     "Line start",                                  ccNavigate,  0, 0, 0, SCI_HOME,                     "" },
  { "HomeExtend",               "Extend to the line start",                    ccSelect,    0, 0, 0, SCI_HOMEEXTEND,               "" },
  { "HomeWrap",                 "Wrapped line start",                          ccNavigate,  0, 0, 0, SCI_HOMEWRAP,                 "" },
  { "HomeWrapExtend",           "Extend to the wrapped line start",            ccSelect,    0, 0, 0, SCI_HOMEWRAPEXTEND,           "" },
  { "VCHomeWrap",               "Wrapped line text start",                     ccNavigate,  0, 0, 0, SCI_VCHOMEWRAP,               "" },
  { "VCHomeWrapExtend",         "Extend to the wrapped line text start",       ccSelect,    0, 0, 0, SCI_VCHOMEWRAPEXTEND,         "" },
  { "LineEndWrap",              "Wrapped line end",                            ccNavigate,  0, 0, 0, SCI_LINEENDWRAP,              "" },
  { "LineEndWrapExtend",        "Extend to the wrapped line end",              ccSelect,    0, 0, 0, SCI_LINEENDWRAPEXTEND,        "" },
  { "HomeDisplay",              "Display line start",                          ccNavigate,  0, 0, 0, SCI_HOMEDISPLAY,              "" },
  { "HomeDisplayExtend",        "Extend to the display line start",            ccSelect,    0, 0, 0, SCI_HOMEDISPLAYEXTEND,        "" },
  { "LineEndDisplay",           "Display line end",                            ccNavigate,  0, 0, 0, SCI_LINEENDDISPLAY,           "" },
  { "LineEndDisplayExtend",     "Extend to the display line end",              ccSelect,    0, 0, 0, SCI_LINEENDDISPLAYEXTEND,     "" },
  { "VCHomeDisplay",            "Display line text start",                     ccNavigate,  0, 0, 0, SCI_VCHOMEDISPLAY,            "" },
  { "VCHomeDisplayExtend",      "Extend to the display line text start",       ccSelect,    0, 0, 0, SCI_VCHOMEDISPLAYEXTEND,      "" },
  { "StutteredPageUp",          "Page up, top of page first",                  ccNavigate,  0, 0, 0, SCI_STUTTEREDPAGEUP,          "" },
  { "StutteredPageUpExtend",    "Extend a page up, top of page first",         ccSelect,    0, 0, 0, SCI_STUTTEREDPAGEUPEXTEND,    "" },
  { "StutteredPageDown",        "Page down, bottom of page first",             ccNavigate,  0, 0, 0, SCI_STUTTEREDPAGEDOWN,        "" },
  { "StutteredPageDownExtend",  "Extend a page down, bottom of page first",    ccSelect,    0, 0, 0, SCI_STUTTEREDPAGEDOWNEXTEND,  "" },
  { "VerticalCentreCaret",      "Center the caret line in the window",         ccView,      0, 0, 0, SCI_VERTICALCENTRECARET,      "" },
  { "ScrollToStart",            "Scroll to the start",                         ccView,      0, 0, 0, SCI_SCROLLTOSTART,            "" },
  { "ScrollToEnd",              "Scroll to the end",                           ccView,      0, 0, 0, SCI_SCROLLTOEND,              "" },
  { "LineDownRectExtend",       "Rectangular selection: line down",            ccSelect,    0, 0, 0, SCI_LINEDOWNRECTEXTEND,       "Alt+Shift+Down" },
  { "LineUpRectExtend",         "Rectangular selection: line up",              ccSelect,    0, 0, 0, SCI_LINEUPRECTEXTEND,         "Alt+Shift+Up" },
  { "CharLeftRectExtend",       "Rectangular selection: left",                 ccSelect,    0, 0, 0, SCI_CHARLEFTRECTEXTEND,       "Alt+Shift+Left" },
  { "CharRightRectExtend",      "Rectangular selection: right",                ccSelect,    0, 0, 0, SCI_CHARRIGHTRECTEXTEND,      "Alt+Shift+Right" },
  { "HomeRectExtend",           "Rectangular selection: line start",           ccSelect,    0, 0, 0, SCI_HOMERECTEXTEND,           "" },
  { "VCHomeRectExtend",         "Rectangular selection: line text start",      ccSelect,    0, 0, 0, SCI_VCHOMERECTEXTEND,         "Alt+Shift+Home" },
  { "LineEndRectExtend",        "Rectangular selection: line end",             ccSelect,    0, 0, 0, SCI_LINEENDRECTEXTEND,        "Alt+Shift+End" },
  { "PageUpRectExtend",         "Rectangular selection: page up",              ccSelect,    0, 0, 0, SCI_PAGEUPRECTEXTEND,         "" },
  { "PageDownRectExtend",       "Rectangular selection: page down",            ccSelect,    0, 0, 0, SCI_PAGEDOWNRECTEXTEND,       "" },
  // the display's switches, Fold All and Unfold All (no default keys)
  { "ToggleBraceHighlight",     "Display: brace highlight",                    ccView,      0, CM_BRACEHIGHLIGHT,                    CM_BRACEHIGHLIGHT,    0, "" },
  { "ToggleErrorText",          "Display: error text beside the error line",   ccView,      0, CM_SHOWERRORTEXT,                     CM_SHOWERRORTEXT,     0, "" },
  { "ToggleLineNumbers",        "Display: line numbers",                       ccView,      0, CM_LINENUMBERS,                       CM_LINENUMBERS,       0, "" },
  { "ToggleFoldMargin",         "Display: fold margin",                        ccView,      0, CM_FOLDMARGIN,                        CM_FOLDMARGIN,        0, "" },
  { "ToggleChangeHistory",      "Display: change history margin",              ccView,      0, CM_CHANGEHISTORY,                     CM_CHANGEHISTORY,     0, "" },
  { "ToggleCurrentLine",        "Display: highlight the current line",         ccView,      0, CM_HIGHLIGHTLINE,                     CM_HIGHLIGHTLINE,     0, "" },
  { "ToggleOccurrences",        "Display: highlight occurrences of the selected word", ccView, 0, CM_HIGHLIGHTOCCURRENCES,           CM_HIGHLIGHTOCCURRENCES, 0, "" },
  { "ToggleIndentGuides",       "Display: indentation guides",                 ccView,      0, CM_INDENTGUIDES,                      CM_INDENTGUIDES,      0, "" },
  { "ToggleWordWrap",           "Display: word wrap",                          ccView,      0, CM_WORDWRAP,                          CM_WORDWRAP,          0, "" },
  { "ToggleLineEnds",           "Display: show line endings",                  ccView,      0, CM_SHOWLINEENDS,                      CM_SHOWLINEENDS,      0, "" },
  { "ToggleDeclaredNames",      "Declared names in the keyword list",          ccEdit,      0, CM_COMPLETEIDENTIFIERS,               CM_COMPLETEIDENTIFIERS, 0, "" },
  { "FoldAll",                  "Fold all blocks",                             ccView,      0, CM_FOLDALL,                           CM_FOLDALL,           0, "" },
  { "UnfoldAll",                "Unfold all blocks",                           ccView,      0, CM_UNFOLDALL,                         CM_UNFOLDALL,         0, "" },
  // the Edit, Search, Text and Editor menu commands (editcmds.cpp). Default keys: Ctrl+D, Ctrl+J,
  // Ctrl+Q and Ctrl+Shift+Q as Notepad++ has them, Ctrl+Shift+Up / Down (above, on the Scintilla rows) as several editors;
  // all were free in this table, in the main window's accelerators and in help 1.2.7.6.2
  { "JoinLines",                "Join lines",                                  ccEdit,      1, CM_LINEJOIN,                          CM_LINEJOIN,          0, "Ctrl+J" },
  { "LineOpenBelow",            "Open a line below",                           ccEdit,      1, CM_LINEBLANKBELOW,                    CM_LINEBLANKBELOW,    0, "" },
  { "SortLinesAscending",       "Sort lines, A to Z (all lines if none selected)", ccEdit,  1, CM_LINESORTASC,                       CM_LINESORTASC,       0, "" },
  { "SortLinesDescending",      "Sort lines, Z to A (all lines if none selected)", ccEdit,  1, CM_LINESORTDESC,                      CM_LINESORTDESC,      0, "" },
  { "RemoveDuplicateLines",     "Remove duplicate lines",                      ccEdit,      1, CM_LINEDEDUP,                         CM_LINEDEDUP,         0, "" },
  { "RemoveBlankLines",         "Remove blank lines",                          ccEdit,      1, CM_LINEREMOVEBLANK,                   CM_LINEREMOVEBLANK,   0, "" },
  { "TrimTrailingSpace",        "Remove spaces at line ends",                  ccEdit,      1, CM_LINETRIMTRAILING,                  CM_LINETRIMTRAILING,  0, "" },
  { "TitleCase",                "Title case",                                  ccEdit,      1, CM_TITLECASE,                         CM_TITLECASE,         0, "" },
  { "InvertCase",               "Invert case",                                 ccEdit,      1, CM_INVERTCASE,                        CM_INVERTCASE,        0, "" },
  { "ToggleLineComment",        "Comment or uncomment the lines",              ccEdit,      1, CM_COMMENTTOGGLE,                     CM_COMMENTTOGGLE,     0, "Ctrl+Q" },
  { "BlockComment",             "Block comment the selection",                 ccEdit,      1, CM_COMMENTBLOCK,                      CM_COMMENTBLOCK,      0, "Ctrl+Shift+Q" },
  { "Uncomment",                "Remove the comment",                          ccEdit,      1, CM_UNCOMMENT,                         CM_UNCOMMENT,         0, "" },
  { "SelectWord",               "Select the word",                             ccSelect,    1, CM_SELECTWORD,                        CM_SELECTWORD,        0, "" },
  { "SelectToBrace",            "Select to the matching brace",                ccSelect,    1, CM_SELECTTOBRACE,                     CM_SELECTTOBRACE,     0, "" },
  { "SelectBlock",              "Select the enclosing { } block",              ccSelect,    1, CM_SELECTBLOCK,                       CM_SELECTBLOCK,       0, "" },
  { "MarkAll",                  "Mark all occurrences of the word",            ccSearch,    0, CM_MARKALL,                           CM_MARKALL,           0, "" },
  { "ClearMarks",               "Clear the marks",                             ccSearch,    0, CM_CLEARMARKS,                        CM_CLEARMARKS,        0, "" },
  { "ToggleFold",               "Fold or unfold the current block",            ccView,      0, CM_TOGGLEFOLD,                        CM_TOGGLEFOLD,        0, "" },
  { "FoldLevel1",               "Fold level 1 (the outermost blocks)",         ccView,      0, CM_FOLDLEVEL1,                        CM_FOLDLEVEL1,        0, "" },
  { "FoldLevel2",               "Fold level 2",                                ccView,      0, CM_FOLDLEVEL2,                        CM_FOLDLEVEL2,        0, "" },
  { "FoldLevel3",               "Fold level 3",                                ccView,      0, CM_FOLDLEVEL3,                        CM_FOLDLEVEL3,        0, "" },
  { "InsertDateTime",           "Insert the date and time",                    ccEdit,      1, CM_INSERTDATETIME,                    CM_INSERTDATETIME,    0, "" },
  { "InsertFileName",           "Insert the file name",                        ccEdit,      1, CM_INSERTFILENAME,                    CM_INSERTFILENAME,    0, "" },
  { "InsertFilePath",           "Insert the full path of the file",            ccEdit,      1, CM_INSERTFILEPATH,                    CM_INSERTFILEPATH,    0, "" },
  { "LineEndsCRLF",             "Line ends: CR LF (Windows)",                  ccEdit,      1, CM_EOLCRLF,                           CM_EOLCRLF,           0, "" },
  { "LineEndsLF",               "Line ends: LF (Unix)",                        ccEdit,      1, CM_EOLLF,                             CM_EOLLF,             0, "" },
  { "ToggleSyntaxHighlighting", "Display: syntax coloring",                    ccView,      0, CM_SYNTAXHIGHLIGHT,                   CM_SYNTAXHIGHLIGHT,   0, "" },
  { "ToggleBookmarkMargin",     "Display: bookmark margin",                    ccView,      0, CM_BOOKMARKMARGIN,                    CM_BOOKMARKMARGIN,    0, "" },
  // The main window's commands (with Exit, above). Until these rows they were fixed accelerators in pvengine.rc; now
  // their keys make the main window's accelerator table (BuildAccelerators), which pvengine's message loop applies
  // before any window sees a key, so they act wherever those accelerators did (not inside a dialog). Post is the main
  // window's command id. StartRendering (F5) and StopRendering (Shift+F5) are new, in every key set: F5 only
  // starts a render and Shift+F5 only stops one, while Render (Alt+G) toggles as it always has. Next tab and Previous tab do what
  // Next window and Previous window do; they are rows of their own so that a key set can give them Ctrl+PageDown and
  // Ctrl+PageUp beside the window keys.
  { "Render",                   "Start or stop rendering",                     ccMainWindow, 0, 0,                                   CM_FILERENDER,        0, "Alt+G" },
  { "StartRendering",           "Start rendering",                             ccMainWindow, 0, 0,                                   CM_STARTRENDER,       0, "F5" },
  { "StopRendering",            "Stop rendering",                              ccMainWindow, 0, 0,                                   CM_STOPRENDER,        0, "Shift+F5" },
  { "SelectFileAndRender",      "Select a file and render ...",                ccMainWindow, 0, 0,                                   CM_SOURCEFILE,        0, "Alt+S" },
  { "FileQueue",                "File queue ...",                              ccMainWindow, 0, 0,                                   CM_FILEQUEUE,         0, "Alt+Q" },
  { "CommandLine",              "Go to the line of options",                   ccMainWindow, 0, 0,                                   CM_TOOLBARCMDLINE,    0, "Alt+C" },
  { "SystemTray",               "Minimize to the system tray (or restore)",    ccMainWindow, 0, 0,                                   CM_SHOWMAINWINDOW,    0, "Alt+Y" },
  { "About",                    "About POV-Ray ...",                           ccMainWindow, 0, 0,                                   CM_HELPABOUT,         0, "Alt+B" },
  { "Help",                     "Help on the word at the caret",               ccMainWindow, 0, CM_CONTEXTHELP,                       CM_HELPLOOKUP,        0, "F1" },
  { "NextWindow",               "Next window",                                 ccMainWindow, 0, 0,                                   CM_NEXTWINDOW,        0, "Ctrl+Tab, Alt+Right" },
  { "PreviousWindow",           "Previous window",                             ccMainWindow, 0, 0,                                   CM_PREVWINDOW,        0, "Ctrl+Shift+Tab, Alt+Left" },
  { "NextTab",                  "Next tab",                                    ccMainWindow, 0, 0,                                   CM_NEXTWINDOW,        0, "" },
  { "PreviousTab",              "Previous tab",                                ccMainWindow, 0, 0,                                   CM_PREVWINDOW,        0, "" },
  // the whole render in place of the text while the key is held (pvunderlaygui.cpp sees the key go up: an accelerator
  // knows only that it went down). F9 was free in every key set.
  { "PeekAtRender",             "Picture in place of the text (hold the key)", ccMainWindow, 0, 0,                                   CM_RENDERPEEK,        0, "F9" },
  // the other commands of the menus: no key in any set, but the user can give them one
  { "UnixLineEnds",             "Line ends of this file: Unix (LF), or not",   ccEdit,      0, CM_UNIXLINEENDS,               CM_UNIXLINEENDS,               0, "" },
  { "TabSize",                  "Tab size of this file ...",                   ccEdit,      0, CM_SETTABSIZE,                 CM_SETTABSIZE,                 0, "" },
  { "AutoIndentNone",           "Auto-indent in this file: none",              ccEdit,      0, CM_INDENTSTYLENONE,            CM_INDENTSTYLENONE,            0, "" },
  { "AutoIndentBlocks",         "Auto-indent in this file: by { } blocks",     ccEdit,      0, CM_INDENTSTYLELANGUAGE,        CM_INDENTSTYLELANGUAGE,        0, "" },
  { "AutoIndentCopy",           "Auto-indent in this file: like the line above", ccEdit,      0, CM_INDENTSTYLECOPY,            CM_INDENTSTYLECOPY,            0, "" },
  { "EditInsertMenu",           "Edit the Insert menu (opens its folder)",     ccEdit,      0, CM_EDITINSERTMENU,             CM_EDITINSERTMENU,             0, "" },
  { "OpenIncludeFile",          "Open the include file at the caret",          ccFile,      0, CM_OPENFILEUNDERCURSOR,        CM_OPENFILEUNDERCURSOR,        0, "" },
  { "ShowFileInFolder",         "Show this file in its folder",                ccFile,      0, CM_SHOWFILEINFOLDER,           CM_SHOWFILEINFOLDER,           0, "" },
  { "CopyFilePath",             "Copy the path of this file",                  ccFile,      0, CM_COPYFILEPATH,               CM_COPYFILEPATH,               0, "" },
  { "ColorsBlackOnWhite",       "Colors: black on white",                      ccView,      0, CM_BLACKONWHITE,               CM_BLACKONWHITE,               0, "" },
  { "ColorsWhiteOnBlack",       "Colors: white on black",                      ccView,      0, CM_WHITEONBLACK,               CM_WHITEONBLACK,               0, "" },
  { "ColorsOwn",                "Colors: your own ...",                        ccView,      0, CM_CUSTOMCOLOURS,              CM_CUSTOMCOLOURS,              0, "" },
  { "ManageMacros",             "Manage macros ...",                           ccMacros,    0, CM_MANAGEMACROS,               CM_MANAGEMACROS,               0, "" },
  { "OpenPicture",              "Open a picture ...",                          ccMainWindow, 0, CM_OPENPICTURE,                CM_OPENPICTURE,                0, "" },
  { "OpenSampleScene",          "Open a sample scene ...",                     ccMainWindow, 0, CM_SAMPLESCENE,                CM_SAMPLESCENE,                0, "" },
  { "ShowLastPicture",          "Show the last picture in its folder",         ccMainWindow, 0, CM_SHOWLASTPICTURE,            CM_SHOWLASTPICTURE,            0, "" },
  { "ClearMessages",            "Clear the messages",                          ccMainWindow, 0, CM_CLEARMESSAGES,              CM_CLEARMESSAGES,              0, "" },
  { "CopyAllMessages",          "Copy all messages",                           ccMainWindow, 0, CM_DUMPPANE,                   CM_DUMPPANE,                   0, "" },
  { "Toolbar",                  "Show or hide the toolbar",                    ccMainWindow, 0, CM_USETOOLBAR,                 CM_USETOOLBAR,                 0, "" },
  { "PictureBehindText",        "Picture behind the text ...",                 ccMainWindow, 0, CM_UNDERLAYSETTINGS,           CM_UNDERLAYSETTINGS,           0, "" },
  { "HdrDisplay",               "HDR display ...",                             ccMainWindow, 0, CM_HDRDISPLAY,                 CM_HDRDISPLAY,                 0, "" },
  { "PauseRendering",           "Pause or resume rendering",                   ccMainWindow, 0, CM_RENDERSLEEP,                CM_RENDERSLEEP,                0, "" },
  { "ContinueRender",           "Continue an unfinished render",               ccMainWindow, 0, CM_CONTINUERENDER,             CM_CONTINUERENDER,             0, "" },
  { "SmoothEdges",              "Smooth edges at the chosen size, or not",     ccMainWindow, 0, CM_SMOOTHEDGES,                CM_SMOOTHEDGES,                0, "" },
  { "MoreSizes",                "Size and quality: more ...",                  ccMainWindow, 0, CM_MORESIZES,                  CM_MORESIZES,                  0, "" },
  { "PictureSettings",          "Picture settings ...",                        ccMainWindow, 0, CM_COMMANDLINE,                CM_COMMANDLINE,                0, "" },
  { "SelectArea",               "Select an area to render",                    ccMainWindow, 0, CM_SELECTAREA,                 CM_SELECTAREA,                 0, "" },
  { "Animation",                "Animation ...",                               ccMainWindow, 0, CM_ANIMATION,                  CM_ANIMATION,                  0, "" },
  { "RenderEndNothing",         "When a render ends: do nothing",              ccMainWindow, 0, CM_COMPLETION_NOTHING,         CM_COMPLETION_NOTHING,         0, "" },
  { "RenderEndMessage",         "When a render ends: show a message",          ccMainWindow, 0, CM_COMPLETION_MESSAGE,         CM_COMPLETION_MESSAGE,         0, "" },
  { "RenderEndExit",            "When a render ends: exit POV-Ray",            ccMainWindow, 0, CM_COMPLETION_EXIT,            CM_COMPLETION_EXIT,            0, "" },
  { "RenderEndCloseWindow",     "When a render ends: close the render window", ccMainWindow, 0, CM_RENDERAUTOCLOSE,            CM_RENDERAUTOCLOSE,            0, "" },
  { "RenderEndSounds",          "When a render ends: sounds ...",              ccMainWindow, 0, CM_RENDERSOUNDS,               CM_RENDERSOUNDS,               0, "" },
  { "PriorityLowest",           "Render priority: lowest",                     ccMainWindow, 0, CM_RENDERPRIORITY_BACKGROUND,  CM_RENDERPRIORITY_BACKGROUND,  0, "" },
  { "PriorityLow",              "Render priority: low",                        ccMainWindow, 0, CM_RENDERPRIORITY_LOW,         CM_RENDERPRIORITY_LOW,         0, "" },
  { "PriorityNormal",           "Render priority: normal",                     ccMainWindow, 0, CM_RENDERPRIORITY_NORMAL,      CM_RENDERPRIORITY_NORMAL,      0, "" },
  { "PriorityHigh",             "Render priority: high",                       ccMainWindow, 0, CM_RENDERPRIORITY_HIGH,        CM_RENDERPRIORITY_HIGH,        0, "" },
  { "ThreadCount",              "Number of threads ...",                       ccMainWindow, 0, CM_RENDERTHREADCOUNT,          CM_RENDERTHREADCOUNT,          0, "" },
  { "KeepAwake",                "Keep the computer awake while rendering",     ccMainWindow, 0, CM_PREVENTSLEEP,               CM_PREVENTSLEEP,               0, "" },
  { "PreferencesGeneral",       "Preferences: general ...",                    ccMainWindow, 0, CM_PREFSGENERAL,               CM_PREFSGENERAL,               0, "" },
  { "PreferencesFiles",         "Preferences: settings files ...",             ccMainWindow, 0, CM_PREFSFILES,                 CM_PREFSFILES,                 0, "" },
  { "PreferencesEditing",       "Preferences: editing ...",                    ccMainWindow, 0, CM_PREFSEDITING,               CM_PREFSEDITING,               0, "" },
  { "PreferencesDisplay",       "Preferences: editor display ...",             ccMainWindow, 0, CM_PREFSDISPLAY,               CM_PREFSDISPLAY,               0, "" },
  { "PreferencesColors",        "Preferences: fonts and colors ...",           ccMainWindow, 0, CM_PREFSCOLORS,                CM_PREFSCOLORS,                0, "" },
  { "PreferencesSaving",        "Preferences: opening and saving ...",         ccMainWindow, 0, CM_PREFSSAVING,                CM_PREFSSAVING,                0, "" },
  { "PreferencesMacros",        "Preferences: macros ...",                     ccMainWindow, 0, CM_PREFSMACROS,                CM_PREFSMACROS,                0, "" },
  { "PreferencesPrinting",      "Preferences: printing ...",                   ccMainWindow, 0, CM_PREFSPRINTING,              CM_PREFSPRINTING,              0, "" },
  { "PreferencesRendering",     "Preferences: rendering ...",                  ccMainWindow, 0, CM_PREFSRENDERING,             CM_PREFSRENDERING,             0, "" },
  { "PreferencesRenderEnd",     "Preferences: when a render ends ...",         ccMainWindow, 0, CM_PREFSRENDEREND,             CM_PREFSRENDEREND,             0, "" },
  { "PreferencesRenderWindow",  "Preferences: render window ...",              ccMainWindow, 0, CM_PREFSRENDERWINDOW,          CM_PREFSRENDERWINDOW,          0, "" },
  { "PreferencesPicture",       "Preferences: picture behind the text ...",    ccMainWindow, 0, CM_PREFSUNDERLAY,              CM_PREFSUNDERLAY,              0, "" },
  { "PreferencesMessages",      "Preferences: messages ...",                   ccMainWindow, 0, CM_PREFSMESSAGES,              CM_PREFSMESSAGES,              0, "" },
  { "PreferencesInclude",       "Preferences: include folders ...",            ccMainWindow, 0, CM_PREFSINCLUDE,               CM_PREFSINCLUDE,               0, "" },
  { "PreferencesPermissions",   "Preferences: scene permissions ...",          ccMainWindow, 0, CM_PREFSPERMISSIONS,           CM_PREFSPERMISSIONS,           0, "" },
  { "PreferencesTools",         "Preferences: tools and extensions ...",       ccMainWindow, 0, CM_PREFSTOOLS,                 CM_PREFSTOOLS,                 0, "" },
  { "Benchmark",                "Benchmark (all processors)",                  ccMainWindow, 0, CM_BENCHMARK,                  CM_BENCHMARK,                  0, "" },
  { "BenchmarkOneProcessor",    "Benchmark (one processor)",                   ccMainWindow, 0, CM_BENCHMARKONETHREAD,         CM_BENCHMARKONETHREAD,         0, "" },
  { "ReloadTools",              "Reload the Tools menu",                       ccMainWindow, 0, CM_LOADTOOLMENU,               CM_LOADTOOLMENU,               0, "" },
  { "RebuildInsertPictures",    "Rebuild the Insert menu's pictures ...",      ccMainWindow, 0, CM_RENDERINSERT,               CM_RENDERINSERT,               0, "" },
  { "RenderWindow",             "Show or close the render window",             ccMainWindow, 0, CM_RENDERWINDOW,               CM_RENDERWINDOW,               0, "" },
  { "RenderWindowInFront",      "Keep the render window in front",             ccMainWindow, 0, CM_RENDERABOVEMAIN,            CM_RENDERABOVEMAIN,            0, "" },
  { "RenderWindowSettings",     "Render window settings ...",                  ccMainWindow, 0, CM_RENDERWINSETTINGS,          CM_RENDERWINSETTINGS,          0, "" },
  { "ProgramHelp",              "Program help",                                ccMainWindow, 0, CM_HELPPOVWIN,                 CM_HELPPOVWIN,                 0, "" },
  { "SceneLanguageHelp",        "Scene language reference",                    ccMainWindow, 0, CM_HELPSCENE,                  CM_HELPSCENE,                  0, "" },
  { "WhatsNew",                 "What's new in this version",                  ccMainWindow, 0, CM_HELPCHANGES,                CM_HELPCHANGES,                0, "" },
  { "CheckForUpdates",          "Check for updates",                           ccMainWindow, 0, CM_CHECKUPDATENOW,             CM_CHECKUPDATENOW,             0, "" },
  { "Demo",                     "Show a demo",                                 ccMainWindow, 0, CM_DEMO,                       CM_DEMO,                       0, "" },
  { "WebSite",                  "Program web site",                            ccMainWindow, 0, CM_GOPOVRAYORG,                CM_GOPOVRAYORG,                0, "" },
  { "ReportBug",                "Report a bug",                                ccMainWindow, 0, CM_HELPBUGS,                   CM_HELPBUGS,                   0, "" },
  { "License",                  "License",                                     ccMainWindow, 0, CM_POVLEGAL,                   CM_POVLEGAL,                   0, "" },
  { "FindCommand",              "Find a command or setting ...",               ccMainWindow, 0, CM_FINDCOMMAND,                CM_FINDCOMMAND,                0, "Ctrl+Shift+P" },
} ;

const int EditCommandCount = sizeof (EditCommands) / sizeof (EditCommands [0]) ;

#define C_                HOTKEYF_CONTROL
#define S_                HOTKEYF_SHIFT
#define A_                HOTKEYF_ALT

// Keys Windows itself needs. A binding would take them from DefWindowProc (TranslateKey consumes a
// bound WM_SYSKEYDOWN and its WM_SYSCHAR), so they are refused in the dialog and in pvedit-keys.ini. Alt+Tab, Alt+Esc and
// Ctrl+Esc never reach a program, so a binding would never run.
const ReservedKey SystemKeys [] =
{
  { A_,       VK_F4,      "Windows: closes POV-Ray" },
  { A_,       VK_SPACE,   "Windows: opens the window menu" },
  { 0,        VK_F10,     "Windows: goes to the menu bar" },
  { S_,       VK_F10,     "Windows: opens the context menu" },
  { 0,        VK_APPS,    "Windows: opens the context menu" },
  { A_,       VK_TAB,     "Windows: switches programs" },
  { A_ | S_,  VK_TAB,     "Windows: switches programs" },
  { A_,       VK_ESCAPE,  "Windows: switches programs" },
  { C_,       VK_ESCAPE,  "Windows: opens the Start menu" },
} ;

const int SystemKeyCount = sizeof (SystemKeys) / sizeof (SystemKeys [0]) ;

// The main window's accelerators before they joined the key map (pvengine.rc, PVENGINE_MENU), with the command that has
// each now. The old editor refused to bind them, and they never acted in it. A keys file without a Base line was written
// then: in it they stay refused (KeymapParse), and an import of the old editor's keys skips them. The Alt + letter ones
// were ASCII accelerators, which matched with Shift held as well.
typedef struct
{
  BYTE        Mods ;
  UINT        Vk ;
  const char  *Command ;
  const char  *Text ;
} FormerAccelerator ;

static const FormerAccelerator FormerAccelerators [] =
{
  { A_,       'G',        "Render",               "Start rendering" },
  { A_,       'S',        "SelectFileAndRender",  "Select file and render" },
  { A_,       'Q',        "FileQueue",            "File queue" },
  { A_,       'C',        "CommandLine",          "Toolbar command line" },
  { A_,       'Y',        "SystemTray",           "Minimize to the system tray" },
  { A_,       'B',        "About",                "About POV-Ray" },
  { A_,       'X',        "Exit",                 "Exit POV-Ray" },
  { 0,        VK_F1,      "Help",                 "Help on the word at the caret" },
  { C_,       VK_TAB,     "NextWindow",           "Next window" },
  { C_ | S_,  VK_TAB,     "PreviousWindow",       "Previous window" },
  { A_,       VK_RIGHT,   "NextWindow",           "Next window" },
  { A_,       VK_LEFT,    "PreviousWindow",       "Previous window" },
} ;

static int FindFormerAccelerator (BYTE Mods, UINT Vk)
{
  for (int i = 0 ; i < (int) (sizeof (FormerAccelerators) / sizeof (FormerAccelerators [0])) ; i++)
  {
    const FormerAccelerator &f = FormerAccelerators [i] ;
    if (f.Vk != Vk)
      continue ;
    if (f.Mods == Mods || (f.Mods == A_ && Vk >= 'A' && Vk <= 'Z' && Mods == (A_ | S_)))
      return (i) ;
  }
  return (-1) ;
}

// A main-window key acts wherever the focus is, outside dialogs: one without Ctrl or Alt (Enter, Tab, an arrow ...) would
// be taken from the editor, the message pane and the toolbar's fields. Only the function keys may go without them.
bool MainWindowPlainKey (int Command, BYTE Mods, UINT Vk)
{
  return (IsMainWindowCommand (Command) && (Mods & (HOTKEYF_CONTROL | HOTKEYF_ALT)) == 0 && !(Vk >= VK_F1 && Vk <= VK_F24)) ;
}

// the menu bar shown while an editor is current: "F" "File" pairs, one per line (see KeymapSetMenuBar)
static std::string        MenuBarKeys ;

KeyMapVector              ActiveKeys ;
KeyMapVector              DefaultKeys ;
std::vector<std::string>  KeymapProblems ;
int                       HostActionDepth ;

//------------------------------------------------------------------------------------------------------------------------
// key strings

typedef struct { UINT Vk ; const char *Name ; } KeyName ;

// written names first; the aliases after them are accepted when reading
static const KeyName KeyNames [] =
{
  { VK_LEFT, "Left" },            { VK_RIGHT, "Right" },          { VK_UP, "Up" },                { VK_DOWN, "Down" },
  { VK_HOME, "Home" },            { VK_END, "End" },              { VK_PRIOR, "PageUp" },         { VK_NEXT, "PageDown" },
  { VK_INSERT, "Insert" },        { VK_DELETE, "Delete" },        { VK_BACK, "Backspace" },       { VK_TAB, "Tab" },
  { VK_RETURN, "Enter" },         { VK_ESCAPE, "Escape" },        { VK_SPACE, "Space" },
  { VK_ADD, "NumPlus" },          { VK_SUBTRACT, "NumMinus" },    { VK_MULTIPLY, "NumMultiply" }, { VK_DIVIDE, "NumDivide" },
  { VK_DECIMAL, "NumDecimal" },   { VK_OEM_COMMA, "Comma" },
  { VK_OEM_1, ";" },              { VK_OEM_PLUS, "=" },           { VK_OEM_MINUS, "-" },          { VK_OEM_PERIOD, "." },
  { VK_OEM_2, "/" },              { VK_OEM_3, "`" },              { VK_OEM_4, "[" },              { VK_OEM_5, "\\" },
  { VK_OEM_6, "]" },              { VK_OEM_7, "'" },
  { VK_PAUSE, "Pause" },          { VK_APPS, "Menu" },
  // aliases, read only
  { VK_ESCAPE, "Esc" },           { VK_RETURN, "Return" },        { VK_PRIOR, "PgUp" },           { VK_NEXT, "PgDn" },
  { VK_INSERT, "Ins" },           { VK_DELETE, "Del" },           { VK_BACK, "Back" },            { VK_OEM_COMMA, "," },
  { 0, NULL }
} ;

static std::string Trim (const std::string &s)
{
  size_t b = s.find_first_not_of (" \t") ;
  if (b == std::string::npos)
    return ("") ;
  size_t e = s.find_last_not_of (" \t") ;
  return (s.substr (b, e - b + 1)) ;
}

static bool SameText (const std::string &a, const char *b)
{
  return (_stricmp (a.c_str (), b) == 0) ;
}

static bool KeyNameToVk (const std::string &Name, UINT *Vk)
{
  if (Name.length () == 1)
  {
    char c = (char) toupper ((unsigned char) Name [0]) ;
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
    {
      *Vk = (UINT) c ;
      return (true) ;
    }
  }
  for (const KeyName *k = KeyNames ; k->Name != NULL ; k++)
  {
    if (SameText (Name, k->Name))
    {
      *Vk = k->Vk ;
      return (true) ;
    }
  }
  if ((Name [0] == 'F' || Name [0] == 'f') && Name.length () <= 3 && isdigit ((unsigned char) Name [1]))
  {
    int n = atoi (Name.c_str () + 1) ;
    if (n >= 1 && n <= 24 && (Name.length () == 2 || isdigit ((unsigned char) Name [2])))
    {
      *Vk = VK_F1 + n - 1 ;
      return (true) ;
    }
  }
  if (Name.length () == 4 && _strnicmp (Name.c_str (), "Num", 3) == 0 && isdigit ((unsigned char) Name [3]))
  {
    *Vk = VK_NUMPAD0 + (Name [3] - '0') ;
    return (true) ;
  }
  if (Name.length () >= 4 && Name.length () <= 5 && _strnicmp (Name.c_str (), "VK_", 3) == 0)
  {
    char *end ;
    unsigned long v = strtoul (Name.c_str () + 3, &end, 16) ;
    if (*end == '\0' && v > 0 && v < 0xff && !IsModifierKey ((UINT) v))
    {
      *Vk = (UINT) v ;
      return (true) ;
    }
  }
  return (false) ;
}

bool KeyFromString (const char *Text, BYTE *Mods, UINT *Vk)
{
  std::string s = Trim (Text != NULL ? Text : "") ;
  BYTE        mods = 0 ;
  size_t      start = 0 ;

  if (s == "")
    return (false) ;
  for (;;)
  {
    size_t plus = s.find ('+', start) ;
    std::string part = Trim (s.substr (start, plus == std::string::npos ? std::string::npos : plus - start)) ;
    if (part == "")
      return (false) ;                              // "Ctrl+", "+A", "Ctrl++A"
    if (plus == std::string::npos)
    {
      if (!KeyNameToVk (part, Vk))
        return (false) ;
      *Mods = mods ;
      return (true) ;
    }
    if (SameText (part, "Ctrl") || SameText (part, "Control"))
      mods |= HOTKEYF_CONTROL ;
    else if (SameText (part, "Alt"))
      mods |= HOTKEYF_ALT ;
    else if (SameText (part, "Shift"))
      mods |= HOTKEYF_SHIFT ;
    else
      return (false) ;                              // "Foo+A", or a key before the last '+'
    start = plus + 1 ;
  }
}

std::string KeyToString (BYTE Mods, UINT Vk)
{
  std::string s ;
  char        buf [16] ;

  if (Mods & HOTKEYF_CONTROL)
    s += "Ctrl+" ;
  if (Mods & HOTKEYF_ALT)
    s += "Alt+" ;
  if (Mods & HOTKEYF_SHIFT)
    s += "Shift+" ;
  if ((Vk >= 'A' && Vk <= 'Z') || (Vk >= '0' && Vk <= '9'))
    return (s + (char) Vk) ;
  if (Vk >= VK_F1 && Vk <= VK_F24)
  {
    sprintf (buf, "F%u", Vk - VK_F1 + 1) ;
    return (s + buf) ;
  }
  if (Vk >= VK_NUMPAD0 && Vk <= VK_NUMPAD9)
  {
    sprintf (buf, "Num%u", Vk - VK_NUMPAD0) ;
    return (s + buf) ;
  }
  for (const KeyName *k = KeyNames ; k->Name != NULL ; k++)
    if (k->Vk == Vk)
      return (s + k->Name) ;                        // the first name of a key is the written one
  sprintf (buf, "VK_%02X", Vk & 0xff) ;
  return (s + buf) ;
}

std::string KeysForCommand (const KeyMapVector &Map, int Command)
{
  std::string s ;

  for (size_t i = 0 ; i < Map.size () ; i++)
  {
    if (Map [i].Command != Command)
      continue ;
    if (s != "")
      s += ", " ;
    s += KeyToString (Map [i].Mods, Map [i].Vk) ;
  }
  return (s) ;
}

bool IsModifierKey (UINT Vk)
{
  switch (Vk)
  {
    case VK_SHIFT : case VK_CONTROL : case VK_MENU : case VK_LSHIFT : case VK_RSHIFT : case VK_LCONTROL :
    case VK_RCONTROL : case VK_LMENU : case VK_RMENU : case VK_LWIN : case VK_RWIN : case VK_CAPITAL :
    case VK_NUMLOCK : case VK_SCROLL :
         return (true) ;
  }
  return (false) ;
}

bool IsPrintableKey (UINT Vk)
{
  return ((Vk >= 'A' && Vk <= 'Z') || (Vk >= '0' && Vk <= '9') || Vk == VK_SPACE ||
          (Vk >= VK_OEM_1 && Vk <= VK_OEM_3) || (Vk >= VK_OEM_4 && Vk <= VK_OEM_8) || Vk == VK_OEM_102 ||
          (Vk >= VK_NUMPAD0 && Vk <= VK_DIVIDE && Vk != VK_SEPARATOR)) ;
}

int FindSystemKey (BYTE Mods, UINT Vk)
{
  for (int i = 0 ; i < SystemKeyCount ; i++)
    if (SystemKeys [i].Vk == Vk && SystemKeys [i].Mods == Mods)
      return (i) ;
  return (-1) ;
}

// the letter of each top-level item of a menu bar, and the item's name without the '&'
std::string MenuBarMnemonics (HMENU Bar)
{
  std::string result ;
  char        text [256] ;

  if (Bar == NULL)
    return (result) ;
  int count = GetMenuItemCount (Bar) ;
  for (int i = 0 ; i < count ; i++)
  {
    if (GetMenuString (Bar, i, text, sizeof (text), MF_BYPOSITION) <= 0)
      continue ;
    std::string name ;
    char        letter = 0 ;
    for (const char *s = text ; *s != '\0' && *s != '\t' ; s++)
    {
      if (*s == '&' && s [1] == '&')
      {
        name += '&' ;
        s++ ;
        continue ;
      }
      if (*s == '&' && s [1] != '\0')
      {
        if (letter == 0)
          letter = (char) toupper ((unsigned char) s [1]) ;
        continue ;
      }
      name += *s ;
    }
    if ((letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9'))
      result += std::string (1, letter) + name + "\n" ;
  }
  return (result) ;
}

void KeymapSetMenuBar (const std::string &Mnemonics)
{
  MenuBarKeys = Mnemonics ;
}

// Alt+letter and Alt+Shift+letter open a menu (Windows matches the mnemonic in WM_SYSCHAR, case ignored)
std::string MenuForMnemonic (BYTE Mods, UINT Vk)
{
  if (Mods != HOTKEYF_ALT && Mods != (HOTKEYF_ALT | HOTKEYF_SHIFT))
    return ("") ;
  if (!((Vk >= 'A' && Vk <= 'Z') || (Vk >= '0' && Vk <= '9')))
    return ("") ;
  for (size_t start = 0 ; start < MenuBarKeys.size () ; )
  {
    size_t end = MenuBarKeys.find ('\n', start) ;
    if (end == std::string::npos)
      end = MenuBarKeys.size () ;
    if (end > start && (UINT) (unsigned char) MenuBarKeys [start] == Vk)
      return (MenuBarKeys.substr (start + 1, end - start - 1)) ;
    start = end + 1 ;
  }
  return ("") ;
}

int KeyValidity (BYTE Mods, UINT Vk)
{
  if (FindSystemKey (Mods, Vk) >= 0)
    return (kvSystem) ;
  if (IsPrintableKey (Vk))
  {
    if ((Mods & ~HOTKEYF_SHIFT) == 0)
      return (kvPrintable) ;                        // it would stop that character being typed
    if ((Mods & (HOTKEYF_CONTROL | HOTKEYF_ALT)) == (HOTKEYF_CONTROL | HOTKEYF_ALT))
      return (kvAltGr) ;                            // AltGr arrives as Ctrl+Alt on many European layouts
  }
  return (kvOk) ;
}

// Windows is asked about all keys at once, and again only when the keyboard is another one. Before Windows 10 the question counts as a key that
// is pressed (flag 4 says that it does not), so asking at each key would spoil the accents that are typed with AltGr and a letter after it.
bool KeyboardTypes (UINT Vk)
{
  static HKL  asked = NULL ;
  static bool types [2] [256] ;                     // without Shift and with it
  const HKL   keyboard = GetKeyboardLayout (0) ;

  if (keyboard != asked)
  {
    for (int shift = 0 ; shift < 2 ; shift++)
    {
      BYTE        held [256] = { 0 } ;
      held [VK_CONTROL] = held [VK_LCONTROL] = held [VK_MENU] = held [VK_RMENU] = 0x80 ;
      held [VK_SHIFT] = shift != 0 ? 0x80 : 0 ;
      for (UINT vk = 0 ; vk < 256 ; vk++)
      {
        const UINT  scan = MapVirtualKeyEx (vk, MAPVK_VK_TO_VSC, keyboard) ;
        wchar_t     text [8] ;
        const int   count = ToUnicodeEx (vk, scan, held, text, 8, 1 | 4, keyboard) ;    // (1: no codes from the number pad)
        types [shift] [vk] = count < 0 || (count > 0 && text [0] >= ' ') ;
        if (count < 0)
          ToUnicodeEx (vk, scan, held, text, 8, 1 | 4, keyboard) ;    // an accent: pressed twice it does not wait for a letter
      }
    }
    asked = keyboard ;
  }
  return (Vk < 256 && types [GetKeyState (VK_SHIFT) < 0 ? 1 : 0] [Vk]) ;
}

bool (*AltGrTypes) (UINT Vk) = KeyboardTypes ;

bool TypedWithAltGr (UINT Vk)
{
  return (GetKeyState (VK_RMENU) < 0 && GetKeyState (VK_CONTROL) < 0 && AltGrTypes (Vk)) ;
}

// The key code Scintilla's key map is indexed by (SCI_ASSIGNCMDKEY). ScintillaDoc.html, "Keyboard commands": a key is
// either one of the SCK_* codes below or a character. Our own table, written from that list: the Windows key for each
// SCK_* code, in place of a copy of KeyTranslate (ScintillaWin.cxx).
typedef struct { int Sci ; UINT Vk ; } SciKeyCode ;

static const SciKeyCode SciKeyCodes [] =
{
  { SCK_DOWN,     VK_DOWN },      { SCK_UP,       VK_UP },        { SCK_LEFT,     VK_LEFT },      { SCK_RIGHT,    VK_RIGHT },
  { SCK_HOME,     VK_HOME },      { SCK_END,      VK_END },       { SCK_PRIOR,    VK_PRIOR },     { SCK_NEXT,     VK_NEXT },
  { SCK_DELETE,   VK_DELETE },    { SCK_INSERT,   VK_INSERT },    { SCK_ESCAPE,   VK_ESCAPE },    { SCK_BACK,     VK_BACK },
  { SCK_TAB,      VK_TAB },       { SCK_RETURN,   VK_RETURN },    { SCK_ADD,      VK_ADD },       { SCK_SUBTRACT, VK_SUBTRACT },
  { SCK_DIVIDE,   VK_DIVIDE },    { SCK_WIN,      VK_LWIN },      { SCK_RWIN,     VK_RWIN },      { SCK_MENU,     VK_APPS },
} ;

int SciKeyFromVk (UINT Vk)
{
  for (size_t i = 0 ; i < sizeof (SciKeyCodes) / sizeof (SciKeyCodes [0]) ; i++)
    if (SciKeyCodes [i].Vk == Vk)
      return (SciKeyCodes [i].Sci) ;
  // The "character" of a key: letters and digits are their own virtual-key codes. Of the punctuation keys, Scintilla's
  // Windows layer gives the five whose US character is / ` [ \ ] that character (its key map's defaults use Ctrl+[ and
  // Ctrl+] and so on); the others it passes on as their virtual-key codes. The character is the key's name in our own
  // key-name table, which holds the US character for these keys.
  if (Vk == VK_OEM_2 || Vk == VK_OEM_3 || Vk == VK_OEM_4 || Vk == VK_OEM_5 || Vk == VK_OEM_6)
  {
    std::string name = KeyToString (0, Vk) ;
    if (name.size () == 1)
      return ((unsigned char) name [0]) ;
  }
  return ((int) Vk) ;
}

// KeyTranslate gives Num0 (VK_NUMPAD0 = 0x60, passed through) and ` (VK_OEM_3, mapped to '`' = 0x60) the same code, so
// Scintilla's key map cannot tell them apart: a Scintilla command bound to either is run by the host instead
bool SciKeyDirect (UINT Vk)
{
  return (Vk != VK_NUMPAD0 && Vk != VK_OEM_3) ;
}

//------------------------------------------------------------------------------------------------------------------------
// lookups

int FindCommandByName (const char *Name)
{
  // names a command had before, still read in pvedit-keys.ini and pvedit-macros.ini
  static const char * const OldNames [] = { "ShiftTabLeft", "MoveTabLeft", "ShiftTabRight", "MoveTabRight", "Properties", "Options", NULL } ;

  for (int i = 0 ; i < EditCommandCount ; i++)
    if (_stricmp (EditCommands [i].Name, Name) == 0)
      return (i) ;
  for (int i = 0 ; OldNames [i] != NULL ; i += 2)
    if (_stricmp (OldNames [i], Name) == 0)
      return (FindCommandByName (OldNames [i + 1])) ;
  return (-1) ;
}

int FindCommandBySci (int Sci)
{
  for (int i = 0 ; i < EditCommandCount ; i++)
    if (EditCommands [i].Sci == Sci && EditCommands [i].Post == 0)
      return (i) ;
  return (-1) ;
}

int FindCommandByPost (WORD Post)
{
  for (int i = 0 ; i < EditCommandCount ; i++)
    if (EditCommands [i].Post == Post)
      return (i) ;
  return (-1) ;
}

int FindKey (const KeyMapVector &Map, BYTE Mods, UINT Vk)
{
  for (size_t i = 0 ; i < Map.size () ; i++)
    if (Map [i].Mods == Mods && Map [i].Vk == Vk)
      return ((int) i) ;
  return (-1) ;
}

bool SameKeys (const KeyMapVector &a, const KeyMapVector &b, int Command)
{
  size_t i = 0 ;
  size_t j = 0 ;

  // the same keys in the same order (the first key is the one the menus show)
  for (;;)
  {
    while (i < a.size () && a [i].Command != Command)
      i++ ;
    while (j < b.size () && b [j].Command != Command)
      j++ ;
    if (i == a.size () || j == b.size ())
      return (i == a.size () && j == b.size ()) ;
    if (a [i].Mods != b [j].Mods || a [i].Vk != b [j].Vk)
      return (false) ;
    i++ ;
    j++ ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// defaults and the file

static std::vector<std::string> SplitKeys (const std::string &Value)
{
  std::vector<std::string> keys ;
  size_t                   start = 0 ;

  for (;;)
  {
    size_t comma = Value.find (',', start) ;
    std::string k = Trim (Value.substr (start, comma == std::string::npos ? std::string::npos : comma - start)) ;
    if (k != "")
      keys.push_back (k) ;
    if (comma == std::string::npos)
      return (keys) ;
    start = comma + 1 ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// key sets. Classic POV-Ray is the command table's own keys. Standard is a list of changes to it. Notepad++ gives each
// command the key Notepad++ has for the same action (its default keys, read from its source, PowerEditor/src/
// Parameters.cpp, tables winKeyDefs and scintKeyDefs; the keys only) and no key to a command Notepad++ has no key for,
// except the main window's commands and the zoom rows, which keep the table's keys. No set has a two-stroke key.

typedef struct
{
  const char  *Name ;             // command
  const char  *Keys ;             // its keys in the set; "" = no key
} KeySetChange ;

static const KeySetChange StandardKeys [] =
{
  { "SaveAs",                 "Ctrl+Shift+S" },
  { "SaveAll",                "" },
  { "Replace",                "Ctrl+H" },
  { "SpacesToTabs",           "" },
  { "TabsToSpaces",           "" },
  { "ShowWhiteSpace",         "" },
  { "Preferences",            "Ctrl+Comma" },
  { "LineOpenAbove",          "Ctrl+Shift+Enter" },
  { "LineOpenBelow",          "Ctrl+Enter" },
  { "SelectLine",             "" },
  { "ScrollLeft",             "" },
  { "ScrollRight",            "" },
  { "SentenceCut",            "" },
  { "SetRepeatCount",         "" },
  { "Redo",                   "Ctrl+Y, Ctrl+Shift+Z" },
  { "Cut",                    "Ctrl+X, Shift+Delete" },
  { "SwapMainAnchorCaret",    "" },
  { "ParaUp",                 "" },
  { "ParaDown",               "" },
  { "CloseAllFiles",          "Ctrl+Shift+W" },
  { "LineDelete",             "Ctrl+Shift+L" },
  { "LineCut",                "Ctrl+L" },
  { "LineTranspose",          "Ctrl+T" },
  { "MoveSelectedLinesUp",    "Alt+Up, Ctrl+Shift+Up" },
  { "MoveSelectedLinesDown",  "Alt+Down, Ctrl+Shift+Down" },
  { "ToggleWordWrap",         "Alt+Z" },
  { "FoldAll",                "Alt+0" },
  { "UnfoldAll",              "Alt+Shift+0" },
  { "ToggleLineComment",      "Ctrl+/, Ctrl+Q" },
  { "Uncomment",              "Ctrl+Shift+K" },
  { "NextTab",                "Ctrl+PageDown" },
  { "PreviousTab",            "Ctrl+PageUp" },
  { NULL,                     NULL }
} ;

static const KeySetChange NotepadPlusPlusKeys [] =
{
  { "Save",                   "Ctrl+S" },
  { "SaveAs",                 "Ctrl+Alt+S" },
  { "SaveAll",                "Ctrl+Shift+S" },
  { "NewFile",                "Ctrl+N" },
  { "OpenFile",               "Ctrl+O" },
  { "CloseFile",              "Ctrl+W" },
  { "CloseAllFiles",          "Ctrl+Shift+W" },
  { "Print",                  "Ctrl+P" },
  { "Find",                   "Ctrl+F" },
  { "FindNext",               "F3" },
  { "FindPrevious",           "Shift+F3" },
  { "FindWordNext",           "Ctrl+F3" },
  { "FindWordPrevious",       "Ctrl+Shift+F3" },
  { "Replace",                "Ctrl+H" },
  { "GoToLine",               "Ctrl+G" },
  { "GoToMatchingBrace",      "Ctrl+B" },
  { "SelectToBrace",          "Ctrl+Alt+B" },
  { "ToggleBookmark",         "Ctrl+F2" },
  { "NextBookmark",           "F2" },
  { "PreviousBookmark",       "Shift+F2" },
  { "CodeList",               "Ctrl+Space" },
  { "LineOpenAbove",          "Ctrl+Alt+Enter" },
  { "LineOpenBelow",          "Ctrl+Alt+Shift+Enter" },
  { "RecordMacro",            "Ctrl+Shift+R" },
  { "PlayLastMacro",          "Ctrl+Shift+P" },
  { "Undo",                   "Ctrl+Z, Alt+Backspace" },
  { "Redo",                   "Ctrl+Y, Ctrl+Shift+Z" },
  { "Cut",                    "Ctrl+X, Shift+Delete" },
  { "Copy",                   "Ctrl+C, Ctrl+Insert" },
  { "Paste",                  "Ctrl+V, Shift+Insert" },
  { "Clear",                  "Delete" },
  { "DeleteBack",             "Backspace, Shift+Backspace" },
  { "DelWordLeft",            "Ctrl+Backspace" },
  { "DelWordRight",           "Ctrl+Delete" },
  { "DelLineLeft",            "Ctrl+Shift+Backspace" },
  { "DelLineRight",           "Ctrl+Shift+Delete" },
  { "SelectAll",              "Ctrl+A" },
  { "UpperCase",              "Ctrl+Shift+U" },
  { "LowerCase",              "Ctrl+U" },
  { "TitleCase",              "Alt+U" },
  { "Tab",                    "Tab" },
  { "BackTab",                "Shift+Tab" },
  { "EditToggleOvertype",     "Insert" },
  { "CharLeft",               "Left" },
  { "CharLeftExtend",         "Shift+Left" },
  { "CharRight",              "Right" },
  { "CharRightExtend",        "Shift+Right" },
  { "WordLeft",               "Ctrl+Left" },
  { "WordLeftExtend",         "Ctrl+Shift+Left" },
  { "WordRight",              "Ctrl+Right" },
  { "WordRightEndExtend",     "Ctrl+Shift+Right" },
  { "WordPartLeft",           "Ctrl+/" },
  { "WordPartLeftExtend",     "Ctrl+Shift+/" },
  { "WordPartRight",          "Ctrl+\\" },
  { "WordPartRightExtend",    "Ctrl+Shift+\\" },
  { "ParaUp",                 "Ctrl+[" },
  { "ParaUpExtend",           "Ctrl+Shift+[" },
  { "ParaDown",               "Ctrl+]" },
  { "ParaDownExtend",         "Ctrl+Shift+]" },
  { "LineUp",                 "Up" },
  { "LineUpExtend",           "Shift+Up" },
  { "LineDown",               "Down" },
  { "LineDownExtend",         "Shift+Down" },
  { "LineScrollUp",           "Ctrl+Up" },
  { "LineScrollDown",         "Ctrl+Down" },
  { "VCHomeWrap",             "Home" },
  { "VCHomeWrapExtend",       "Shift+Home" },
  { "LineEndWrap",            "End" },
  { "LineEndWrapExtend",      "Shift+End" },
  { "HomeDisplay",            "Alt+Home" },
  { "LineEndDisplay",         "Alt+End" },
  { "DocumentStart",          "Ctrl+Home" },
  { "DocumentStartExtend",    "Ctrl+Shift+Home" },
  { "DocumentEnd",            "Ctrl+End" },
  { "DocumentEndExtend",      "Ctrl+Shift+End" },
  { "PageUp",                 "PageUp" },
  { "PageUpExtend",           "Shift+PageUp" },
  { "PageDown",               "PageDown" },
  { "PageDownExtend",         "Shift+PageDown" },
  { "NewLine",                "Enter, Shift+Enter" },
  { "Cancel",                 "Escape" },
  { "SelectionDuplicate",     "Ctrl+D" },
  { "MoveSelectedLinesUp",    "Ctrl+Shift+Up" },
  { "MoveSelectedLinesDown",  "Ctrl+Shift+Down" },
  { "LineDelete",             "Ctrl+Shift+L" },
  { "LineCut",                "Ctrl+L" },
  { "LineCopy",               "Ctrl+Shift+X" },
  { "LineTranspose",          "Ctrl+T" },
  { "LineDownRectExtend",     "Alt+Shift+Down" },
  { "LineUpRectExtend",       "Alt+Shift+Up" },
  { "CharLeftRectExtend",     "Alt+Shift+Left" },
  { "CharRightRectExtend",    "Alt+Shift+Right" },
  { "VCHomeRectExtend",       "Alt+Shift+Home" },
  { "LineEndRectExtend",      "Alt+Shift+End" },
  { "PageUpRectExtend",       "Alt+Shift+PageUp" },
  { "PageDownRectExtend",     "Alt+Shift+PageDown" },
  { "MoveTabLeft",            "Ctrl+Shift+PageUp" },
  { "MoveTabRight",           "Ctrl+Shift+PageDown" },
  { "JoinLines",              "Ctrl+J" },
  { "ToggleLineComment",      "Ctrl+Q" },
  { "BlockComment",           "Ctrl+Shift+Q" },
  { "Uncomment",              "Ctrl+Shift+K" },
  { "FoldAll",                "Alt+0" },
  { "UnfoldAll",              "Alt+Shift+0" },
  { "FoldLevel1",             "Alt+1" },
  { "FoldLevel2",             "Alt+2" },
  { "FoldLevel3",             "Alt+3" },
  // the main window's commands that Notepad++ has a key for and the table has none (the others keep the table's keys:
  // Notepad++'s Ctrl+Tab and Ctrl+Shift+Tab are theirs already, and it uses Alt+Right and Alt+Left for nothing)
  { "NextTab",                "Ctrl+PageDown" },
  { "PreviousTab",            "Ctrl+PageUp" },
  // (its key in the table plays a macro in Notepad++)
  { "FindCommand",            "Ctrl+Shift+A" },
  { NULL,                     NULL }
} ;

typedef struct
{
  const KeySetChange  *Changes ;  // NULL: the table itself
  bool                Replaces ;  // a command the list does not name has no key (but see KeySetDefaultKeys)
} KeySetData ;

static const KeySetData KeySets [ksCount] =
{
  { NULL,                 false },
  { StandardKeys,         false },
  { NotepadPlusPlusKeys,  true  },
} ;

const KeySetName KeySetNames [ksCount] =
{
  { "classic",            "Classic POV-Ray" },
  { "standard",           "Standard" },
  { "notepad++",          "Notepad++" },
} ;

int KeySetActive = ksClassic ;

int FindKeySet (const char *Name)
{
  for (int i = 0 ; i < ksCount ; i++)
    if (_stricmp (KeySetNames [i].Name, Name) == 0)
      return (i) ;
  return (-1) ;
}

bool IsMainWindowCommand (int Command)
{
  return (Command >= 0 && Command < EditCommandCount && EditCommands [Command].Category == ccMainWindow) ;
}

WORD KeyBeside (const KeyMapVector &Map, BYTE Mods, UINT Vk)
{
  int at = FindKey (Map, Mods, Vk) ;
  if (at < 0 || FindSystemKey (Mods, Vk) >= 0)
    return (0) ;
  const EditCommand &c = EditCommands [Map [at].Command] ;
  switch (c.Category)
  {
    case ccFile :
    case ccSearch :
    case ccNavigate :
    case ccBookmarks :
    case ccView :
    case ccWindow :
         if (c.Post != 0 && c.Post < ID_FIRSTLOCAL)
           return (c.Post) ;
         // Find Previous and the like: a local action of the editor's window, and a command of the menu. (CodeMax's own
         // numbers are no commands of the main window.)
         if (c.Post != 0 && c.MenuCmd >= CM_FIRSTCOMMAND)
           return (c.MenuCmd) ;
         break ;
  }
  return (0) ;
}

extern "C" bool BesideKey (UINT Vk)
{
  BYTE        mods = 0 ;

  if (TypedWithAltGr (Vk))
    return (false) ;
  if (GetKeyState (VK_CONTROL) < 0)
    mods |= HOTKEYF_CONTROL ;
  if (GetKeyState (VK_SHIFT) < 0)
    mods |= HOTKEYF_SHIFT ;
  if (GetKeyState (VK_MENU) < 0)
    mods |= HOTKEYF_ALT ;
  WORD command = KeyBeside (ActiveKeys, mods, Vk) ;
  if (command != 0)
    PostMessage (hMainWindow, WM_COMMAND, command, 0) ;
  return (command != 0) ;
}

std::string KeySetDefaultKeys (int Set, int Command)
{
  const EditCommand &c = EditCommands [Command] ;

  if (Set <= ksClassic || Set >= ksCount)
    return (c.DefaultKeys) ;
  for (const KeySetChange *k = KeySets [Set].Changes ; k->Name != NULL ; k++)
    if (strcmp (k->Name, c.Name) == 0)
      return (k->Keys) ;
  if (!KeySets [Set].Replaces || c.Category == ccMainWindow)
    return (c.DefaultKeys) ;
  // the zoom rows keep the table's keys in every set
  if (c.Post == CM_ZOOMIN || c.Post == CM_ZOOMOUT || c.Post == CM_ZOOMRESET)
    return (c.DefaultKeys) ;
  return ("") ;
}

// "Save as ...: Ctrl+Shift+A, now Ctrl+Shift+S", one line per command whose keys differ, in table order
std::string KeySetDifferences (int From, int To)
{
  std::string s ;

  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    std::string a = KeySetDefaultKeys (From, i) ;
    std::string b = KeySetDefaultKeys (To, i) ;
    if (a == b)
      continue ;
    if (s != "")
      s += "\r\n" ;
    s += std::string (EditCommands [i].Label) + ": " + (a == "" ? "no key" : a) + ", now " + (b == "" ? "no key" : b) ;
  }
  return (s) ;
}

void KeymapSetDefaults (KeyMapVector &Map)
{
  KeymapSetDefaultsFor (KeySetActive, Map) ;
}

void KeymapSetDefaultsFor (int Set, KeyMapVector &Map)
{
  Map.clear () ;
  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    std::vector<std::string> keys = SplitKeys (KeySetDefaultKeys (Set, i)) ;
    for (size_t k = 0 ; k < keys.size () ; k++)
    {
      KeyBinding b ;
      if (KeyFromString (keys [k].c_str (), &b.Mods, &b.Vk))
      {
        b.Command = i ;
        Map.push_back (b) ;
      }
    }
  }
}

std::string KeysFileName (void)
{
  return (std::string ((LPCSTR) EditIniFile ("pvedit-keys.ini"))) ;
}

std::string MacrosFileName (void)
{
  return (std::string ((LPCSTR) EditIniFile ("pvedit-macros.ini"))) ;
}

typedef struct
{
  int                       Command ;
  std::vector<KeyBinding>   Keys ;
} FileLine ;

void KeymapParse (const char *Section, KeyMapVector &Map, std::vector<std::string> &Problems)
{
  std::vector<FileLine> lines ;
  bool                  hasBase = false ;

  KeymapSetDefaults (Map) ;
  for (const char *p = Section ; p != NULL && *p != '\0' ; p += strlen (p) + 1)
  {
    std::string line = Trim (p) ;
    if (SameText (Trim (line.substr (0, line.find ('='))), "Base") && line.find ('=') != std::string::npos)
      hasBase = true ;
  }
  for (const char *p = Section ; p != NULL && *p != '\0' ; p += strlen (p) + 1)
  {
    std::string line = Trim (p) ;
    if (line == "" || line [0] == ';' || line [0] == '#')
      continue ;
    size_t eq = line.find ('=') ;
    if (eq == std::string::npos)
    {
      Problems.push_back ("'" + line + "' has no '='") ;
      continue ;
    }
    std::string name = Trim (line.substr (0, eq)) ;
    std::string value = Trim (line.substr (eq + 1)) ;
    if (SameText (name, "Version"))
    {
      if (value != "1")
        Problems.push_back ("Version " + value + " is not known; read as version 1") ;
      continue ;
    }
    if (SameText (name, "Base"))
      continue ;                                    // the key set: KeymapLoad has read it
    int command = FindCommandByName (name.c_str ()) ;
    if (command < 0)
    {
      Problems.push_back ("unknown command '" + name + "'") ;
      continue ;
    }
    FileLine fl ;
    fl.Command = command ;
    std::vector<std::string> keys = SplitKeys (value) ;
    for (size_t k = 0 ; k < keys.size () ; k++)
    {
      KeyBinding b ;
      if (!KeyFromString (keys [k].c_str (), &b.Mods, &b.Vk))
      {
        Problems.push_back (name + ": '" + keys [k] + "' is not a key") ;
        continue ;
      }
      switch (KeyValidity (b.Mods, b.Vk))
      {
        case kvPrintable :
             Problems.push_back (name + ": " + KeyToString (b.Mods, b.Vk) + " types a character and cannot be bound") ;
             continue ;

        case kvSystem :
             Problems.push_back (name + ": " + KeyToString (b.Mods, b.Vk) + " cannot be bound (" +
                                 SystemKeys [FindSystemKey (b.Mods, b.Vk)].Text + ")") ;
             continue ;
      }
      // a file without a Base line was written when the main window's keys were fixed: refused as they were then
      int former = hasBase ? -1 : FindFormerAccelerator (b.Mods, b.Vk) ;
      if (former >= 0)
      {
        Problems.push_back (name + ": " + KeyToString (b.Mods, b.Vk) + " is fixed (main window: " + FormerAccelerators [former].Text + ")") ;
        continue ;
      }
      if (MainWindowPlainKey (command, b.Mods, b.Vk))
      {
        Problems.push_back (name + ": " + KeyToString (b.Mods, b.Vk) + " has neither Ctrl nor Alt, which a main-window command needs (it would take the key from every field)") ;
        continue ;
      }
      b.Command = command ;
      fl.Keys.push_back (b) ;
    }
    // A line with keys, none of which could be used, is a typo, not a wish for "no key": the command
    // keeps its default keys (an empty value still means "no key")
    if (!keys.empty () && fl.Keys.empty ())
    {
      Problems.back () += std::string ("; nothing on the line could be used, so ") + EditCommands [command].Name + " keeps its default keys" ;
      continue ;
    }
    for (size_t i = 0 ; i < lines.size () ; i++)
    {
      if (lines [i].Command == command)
      {
        Problems.push_back (name + " is listed twice; the later line is used") ;
        lines.erase (lines.begin () + i) ;
        break ;
      }
    }
    lines.push_back (fl) ;
  }

  // the commands in the file lose their default keys; then each line's keys go in, in file order: a key already on
  // another command moves (the later line wins)
  for (size_t i = 0 ; i < lines.size () ; i++)
    for (size_t j = Map.size () ; j-- > 0 ; )
      if (Map [j].Command == lines [i].Command)
        Map.erase (Map.begin () + j) ;
  for (size_t i = 0 ; i < lines.size () ; i++)
  {
    for (size_t k = 0 ; k < lines [i].Keys.size () ; k++)
    {
      const KeyBinding &b = lines [i].Keys [k] ;
      int at = FindKey (Map, b.Mods, b.Vk) ;
      if (at >= 0)
      {
        int other = Map [at].Command ;
        bool inFile = false ;
        for (size_t j = 0 ; j < i ; j++)
          inFile |= lines [j].Command == other ;
        if (other == b.Command)
          continue ;                                // the same key twice on one line
        // A file without a Base line was written before F5 and Shift+F5 were defaults: a line of it that has one of
        // them is older than that default, so the key moves without a note. Any later save writes the Base line and
        // the command that lost the key, after which there is nothing to note.
        if (inFile || hasBase || !IsMainWindowCommand (other))
          Problems.push_back (KeyToString (b.Mods, b.Vk) + (inFile ? " is on two lines (" : " was a default of (") +
                              EditCommands [other].Name + "); it goes to " + EditCommands [b.Command].Name) ;
        Map.erase (Map.begin () + at) ;
      }
      Map.push_back (b) ;
    }
  }

  // ... and whatever its lines said, the main window kept those keys: "Exit=Ctrl+Q" still exited on Alt+X. So the
  // command that has such a key now keeps it (after the line's own keys); the first save writes it on the line.
  for (int i = 0 ; !hasBase && i < (int) (sizeof (FormerAccelerators) / sizeof (FormerAccelerators [0])) ; i++)
  {
    const FormerAccelerator &f = FormerAccelerators [i] ;
    int owner = FindCommandByName (f.Command) ;
    if (owner >= 0 && FindKey (Map, f.Mods, f.Vk) < 0)
    {
      KeyBinding b ;
      b.Mods = f.Mods ;
      b.Vk = f.Vk ;
      b.Command = owner ;
      Map.push_back (b) ;
    }
  }
}

static std::string ReadSection (const std::string &File, const char *Section)
{
  std::vector<char> buf (65536) ;

  DWORD n = GetPrivateProfileSection (Section, &buf [0], (DWORD) buf.size (), File.c_str ()) ;
  return (std::string (&buf [0], n) + std::string (2, '\0')) ;
}

// SetWithoutBase: the key set of a file that names none, or of no file
static void LoadKeys (int SetWithoutBase)
{
  std::string              file = KeysFileName () ;
  std::vector<std::string> problems ;

  // the key set first: the file's lines are its differences from that set's keys
  std::string base = ProfileString (file.c_str (), "Keys", "Base", "") ;
  int set = base == "" ? SetWithoutBase : FindKeySet (base.c_str ()) ;
  if (set < 0)
  {
    problems.push_back ("Base=" + base + " is not a key set (classic, standard or notepad++); Classic POV-Ray is used") ;
    set = ksClassic ;
  }
  KeySetActive = set ;
  KeymapSetDefaults (DefaultKeys) ;
  std::string section = ReadSection (file, "Keys") ;
  KeymapParse (section.c_str (), ActiveKeys, problems) ;
  BuildAccelerators () ;
  KeymapProblems.clear () ;
  for (size_t i = 0 ; i < problems.size () ; i++)
    KeymapProblems.push_back ("pvedit-keys.ini: " + problems [i]) ;
  if (!KeymapProblems.empty ())
  {
    // at start-up this runs before the rest of start-up writes its own status text, so the notice is
    // kept and shown again until the first key press, and the problems themselves go to the message window
    std::string status = "pvedit-keys.ini: " + std::to_string (KeymapProblems.size ()) + " problem(s) (see Options > Keyboard)" ;
    EditNotice (status.c_str (), KeymapProblems) ;
  }
}

// a file without a Base line keeps the keys from before there were sets: Classic
void KeymapLoad (void)
{
  LoadKeys (ksClassic) ;
}

static const char KeysFileHeader [] =
  "; POV-Ray for Windows key bindings: the editor's and the main window's.\r\n"
  "; Only commands whose keys differ from the defaults are listed. A missing line means \"the default\".\r\n"
  "; Base names the key set whose keys are the defaults: classic, standard or notepad++ (missing: classic).\r\n"
  "; Value: one or more keys separated by commas. An empty value means \"no key\".\r\n"
  "; Modifiers: Ctrl, Alt, Shift. Keys: A-Z, 0-9, F1-F24, Left, Right, Up, Down, Home, End, PageUp, PageDown,\r\n"
  "; Insert, Delete, Backspace, Tab, Enter, Escape, Space, Num0-Num9, NumPlus, NumMinus, NumMultiply, NumDivide,\r\n"
  "; NumDecimal, punctuation as on a US keyboard ( ] [ ; ' . / \\ - = ` ), Comma, or VK_xx (hex) for any other key.\r\n"
  "; Command names are listed in Options > Keyboard; the dialog shows the name of the selected command.\r\n"
  "; Change these with Options > Keyboard, or edit this file in POV-Ray: it is reloaded when you save it.\r\n"
  "[Keys]\r\n"
  "Version=1\r\n" ;

static bool WriteNewFile (const std::string &File, const char *Text)
{
  CreateDirectory ((LPCSTR) EditIniDir, NULL) ;     // one level; normally there already
  HANDLE h = CreateFile (File.c_str (), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL) ;
  if (h == INVALID_HANDLE_VALUE)
    return (GetFileAttributes (File.c_str ()) != INVALID_FILE_ATTRIBUTES) ;
  DWORD wrote = 0 ;
  BOOL ok = WriteFile (h, Text, (DWORD) strlen (Text), &wrote, NULL) ;
  return (CloseHandle (h) && ok) ;
}

bool KeymapCreateFile (void)
{
  return (WriteNewFile (KeysFileName (), KeysFileHeader)) ;
}

bool KeymapSave (const KeyMapVector &Map)
{
  std::string file = KeysFileName () ;
  bool        ok = KeymapCreateFile () ;
  std::string current ;

  if (!ok)
  {
    EditReportWriteFailure (file.c_str ()) ;
    return (false) ;
  }
  current = ProfileString (file.c_str (), "Keys", "Version", "") ;
  if (current != "1")
    ok &= SettingsWriteString ("Keys", "Version", "1", file.c_str ()) != 0 ;
  current = ProfileString (file.c_str (), "Keys", "Base", "") ;
  if (current != KeySetNames [KeySetActive].Name)
    ok &= SettingsWriteString ("Keys", "Base", KeySetNames [KeySetActive].Name, file.c_str ()) != 0 ;
  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    const char *name = EditCommands [i].Name ;
    // a probe default that no value can have tells a missing line from an empty one (read in full, however long a
    // hand-edited line is)
    current = ProfileString (file.c_str (), "Keys", name, "\x01") ;
    bool present = current != "\x01" ;
    if (SameKeys (Map, DefaultKeys, i))
    {
      if (present)
        ok &= SettingsWriteString ("Keys", name, NULL, file.c_str ()) != 0 ;
      continue ;
    }
    std::string value = KeysForCommand (Map, i) ;
    if (!present || value != current)
      ok &= SettingsWriteString ("Keys", name, value.c_str (), file.c_str ()) != 0 ;
  }
  if (!ok)
    EditReportWriteFailure (file.c_str ()) ;
  return (ok) ;
}

void KeymapApply (void)
{
  for (int i = 0 ; i < EditorCount ; i++)
    Editors [i]->InstallKeyMap () ;
  SetMenuShortcuts () ;
}

// The map goes to pvedit-keys.ini and back: the file is the truth, and every editor gets it at once. If the file cannot be
// written, the map counts as it is, until the program ends or the file is read again.
bool KeymapChange (const KeyMapVector &Map)
{
  const KeyMapVector map = Map ;                    // (it can be ActiveKeys itself, which KeymapLoad fills anew)
  const bool         ok = KeymapSave (map) ;        // (a failure is reported there: status bar, message window)

  KeymapLoad () ;
  if (!ok)
  {
    ActiveKeys = map ;
    BuildAccelerators () ;
  }
  KeymapApply () ;
  return (ok) ;
}

static bool SamePath (const std::string &a, const char *b)
{
  char fa [_MAX_PATH] ;
  char fb [_MAX_PATH] ;

  if (GetFullPathName (a.c_str (), sizeof (fa), fa, NULL) == 0 || GetFullPathName (b, sizeof (fb), fb, NULL) == 0)
    return (false) ;
  return (_stricmp (fa, fb) == 0) ;
}

// called after the editor saved a file: the editor's own configuration files take effect at once
void EditConfigFileSaved (const char *Path)
{
  if (SamePath (KeysFileName (), Path))
  {
    KeymapLoad () ;
    KeymapApply () ;
    if (KeymapProblems.empty ())
      PutStatusMessage ("File saved; key bindings reloaded") ;
    else
    {
      std::string str = "File saved; key bindings reloaded with " + std::to_string (KeymapProblems.size ()) + " problem(s) (see Options > Keyboard)" ;
      PutStatusMessage (str.c_str ()) ;
    }
  }
  else if (EditIniIsSettingsFile (Path))
  {
    // pvedit.ini, the editor's settings
    ReloadEditorSettings () ;
    PutStatusMessage ("File saved; editor settings reloaded") ;
  }
  else if (SamePath (MacrosFileName (), Path))
  {
    MacrosLoad () ;
    if (MacroProblems.empty ())
      PutStatusMessage ("File saved; macros reloaded") ;
    else
    {
      // the first problem, so a typo can be found without a dialog
      std::string msg = "File saved; macros reloaded, " + std::to_string (MacroProblems.size ()) + " step(s) skipped: " + MacroProblems [0] ;
      PutStatusMessage (msg.c_str ()) ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// the main window's keys

static HACCEL             Accelerators ;

// The keys of the main-window commands, as an accelerator table that pvengine's message loop applies before any window
// sees the key (the same place pvengine.rc's table had). Remade at every load of the key map.
static void BuildAccelerators (void)
{
  std::vector<ACCEL> table ;

  for (size_t i = 0 ; i < ActiveKeys.size () ; i++)
  {
    const KeyBinding &k = ActiveKeys [i] ;
    if (!IsMainWindowCommand (k.Command))
      continue ;
    ACCEL a ;
    a.fVirt = FVIRTKEY | FNOINVERT ;
    if (k.Mods & HOTKEYF_CONTROL)
      a.fVirt |= FCONTROL ;
    if (k.Mods & HOTKEYF_ALT)
      a.fVirt |= FALT ;
    if (k.Mods & HOTKEYF_SHIFT)
      a.fVirt |= FSHIFT ;
    a.key = (WORD) k.Vk ;
    a.cmd = EditCommands [k.Command].Post ;
    table.push_back (a) ;
    // pvengine.rc's Alt + letter accelerators were ASCII ones, which Alt+Shift + the letter matched too: so does this
    // table, as long as Alt+Shift + the letter is not bound to a command of its own
    if (k.Mods == HOTKEYF_ALT && k.Vk >= 'A' && k.Vk <= 'Z' && FindKey (ActiveKeys, HOTKEYF_ALT | HOTKEYF_SHIFT, k.Vk) < 0)
    {
      a.fVirt |= FSHIFT ;
      table.push_back (a) ;
    }
  }
  if (Accelerators != NULL)
    DestroyAcceleratorTable (Accelerators) ;
  Accelerators = table.empty () ? NULL : CreateAcceleratorTable (&table [0], (int) table.size ()) ;
}

extern "C" HACCEL GetAccelerators (void)
{
  return (Accelerators) ;
}

std::string MenuKeyText (int Id)
{
  for (int i = 0 ; Id > 0 && i < EditCommandCount ; i++)
  {
    if (EditCommands [i].MenuCmd != Id && EditCommands [i].Post != Id)
      continue ;
    for (const KeyBinding& key : ActiveKeys)
      if (key.Command == i)
        return (KeyToString (key.Mods, key.Vk)) ;
  }
  return ("") ;
}

extern "C" const char *GetMenuKeyText (int Id)
{
  static std::string text ;

  text = MenuKeyText (Id) ;
  return (text.c_str ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// changing the key set

int KeymapOwnChanges (void)
{
  int n = 0 ;

  for (int i = 0 ; i < EditCommandCount ; i++)
    if (!SameKeys (ActiveKeys, DefaultKeys, i))
      n++ ;
  return (n) ;
}

// Keep: the user's lines stay, now measured against the new set. A key that a line takes from one of the new set's
// defaults is noted once (in KeymapProblems, which the Keyboard page shows) and saved as such, so that the next start
// has nothing to say about it. Not keep: every command line goes.
bool KeymapChangeSet (int Set, bool KeepOwnChanges)
{
  std::string file = KeysFileName () ;
  bool        ok = KeymapCreateFile () ;
  std::vector<std::string> notes ;

  if (Set < 0 || Set >= ksCount)
    return (false) ;
  if (ok && KeepOwnChanges)
  {
    ok = SettingsWriteString ("Keys", "Base", KeySetNames [Set].Name, file.c_str ()) != 0 ;
    KeymapLoad () ;
    notes = KeymapProblems ;
    ok &= KeymapSave (ActiveKeys) ;
  }
  else if (ok)
  {
    KeySetActive = Set ;
    KeymapSetDefaults (DefaultKeys) ;
    ok = KeymapSave (DefaultKeys) ;
  }
  else
    EditReportWriteFailure (file.c_str ()) ;
  KeymapLoad () ;
  for (size_t i = 0 ; i < notes.size () ; i++)
    if (std::find (KeymapProblems.begin (), KeymapProblems.end (), notes [i]) == KeymapProblems.end ())
      KeymapProblems.push_back (notes [i]) ;
  KeymapApply () ;
  return (ok) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the old editor's keys (CodeMax, the KeyBindings value of HKCU\Software\POV-Ray\<version>\POV-Edit)

// CodeMax's commands, by number, and the command of this editor that does the same (NULL: none does). The numbers are
// CodeMax's CMD_* constants; the ones our code still names are in cscintilla.h.
typedef struct
{
  WORD        Cmd ;
  const char  *Row ;
  const char  *What ;
} CodeMaxCommand ;

static const CodeMaxCommand CodeMaxCommands [] =
{
  { 100, NULL,                    "upper-case the word" },
  { 101, NULL,                    "swap two words" },
  { 102, "WordRightExtend",       "extend a word right" },
  { 103, "WordRight",             "word right" },
  { 104, "WordRightEnd",          "word end right" },
  { 105, "WordRightEndExtend",    "extend to the word end right" },
  { 106, NULL,                    "lower-case the word" },
  { 107, "WordLeftExtend",        "extend a word left" },
  { 108, "WordLeft",              "word left" },
  { 109, "WordLeftEnd",           "word end left" },
  { 110, "WordLeftEndExtend",     "extend to the word end left" },
  { 111, "DelWordLeft",           "delete to the start of the word" },
  { 112, "DelWordRight",          "delete to the end of the word" },
  { 113, NULL,                    "capitalize the word" },
  { 114, NULL,                    "caret to the top of the window" },
  { 115, "LineScrollDown",        "scroll the window (CodeMax: up)" },
  { 116, NULL,                    "scroll the caret line to the top" },
  { 117, "VerticalCentreCaret",   "scroll the caret line to the center" },
  { 118, NULL,                    "scroll the caret line to the bottom" },
  { 119, "ScrollRight",           "scroll right" },
  { 120, "ScrollLeft",            "scroll left" },
  { 121, "LineScrollUp",          "scroll the window (CodeMax: down)" },
  { 122, NULL,                    "caret to the right edge of the window" },
  { 123, NULL,                    "caret to the left edge of the window" },
  { 124, NULL,                    "caret to the bottom of the window" },
  { 125, "UpperCase",             "upper-case the selection" },
  { 126, "TabsToSpaces",          "tabs to spaces" },
  { 127, "BackTab",               "unindent the selection" },
  { 128, NULL,                    "undo all changes" },
  { 129, "Undo",                  "undo" },
  { 130, "SpacesToTabs",          "spaces to tabs" },
  { 131, "ParaDown",              "sentence right" },
  { 132, "ParaUp",                "sentence left" },
  { 133, "SentenceCut",           "cut the sentence" },
  { 134, "SwapMainAnchorCaret",   "swap the ends of the selection" },
  { 135, NULL,                    "select the paragraph" },
  { 136, "SelectLine",            "select the line" },
  { 137, "SelectAll",             "select all" },
  { 138, NULL,                    "redo all changes" },
  { 139, "Redo",                  "redo" },
  { 140, "Paste",                 "paste" },
  { 141, "ParaUp",                "paragraph up" },
  { 142, "ParaDown",              "paragraph down" },
  { 143, "PageUpExtend",          "extend a page up" },
  { 144, "PageUp",                "page up" },
  { 145, "PageDownExtend",        "extend a page down" },
  { 146, "PageDown",              "page down" },
  { 147, "LowerCase",             "lower-case the selection" },
  { 148, "LineUpExtend",          "extend a line up" },
  { 149, "LineUp",                "line up" },
  { 150, "LineTranspose",         "swap two lines" },
  { 151, "Home",                  "line start" },
  { 152, "LineOpenBelow",         "open a line below" },
  { 153, "LineOpenAbove",         "open a line above" },
  { 154, "LineEndExtend",         "extend to the line end" },
  { 155, "LineEnd",               "line end" },
  { 156, "LineDownExtend",        "extend a line down" },
  { 157, "LineDown",              "line down" },
  { 158, "DelLineLeft",           "delete to the line start" },
  { 159, "DelLineRight",          "delete to the line end" },
  { 160, "LineDelete",            "delete the line" },
  { 161, "LineCut",               "cut the line" },
  { 162, "IndentToPrevious",      "indent to the line above" },
  { 163, "Tab",                   "indent the selection" },
  { 164, "VCHomeExtend",          "extend to the line text start" },
  { 165, "VCHome",                "line text start" },
  { 166, "GoToMatchingBrace",     "go to the matching brace" },
  { 167, NULL,                    "go to the indentation" },
  { 168, "GoToLine",              "go to line" },
  { 169, "Replace",               "find and replace" },
  { 170, NULL,                    "replace once" },
  { 171, NULL,                    "replace all in the file" },
  { 172, NULL,                    "replace all in the selection" },
  { 173, "FindWordPrevious",      "find the word, backwards" },
  { 174, "FindPrevious",          "find previous" },
  { 175, "FindWordNext",          "find the word" },
  { 176, "FindNext",              "find next" },
  { 177, NULL,                    "bookmark every match" },
  { 178, "Find",                  "find" },
  { 179, NULL,                    "set the find text" },
  { 180, NULL,                    "set the replace text" },
  { 181, NULL,                    "preserve case on or off" },
  { 182, NULL,                    "whole word on or off" },
  { 183, NULL,                    "match case on or off" },
  { 185, "ShowWhiteSpace",        "show white space" },
  { 186, "EditToggleOvertype",    "insert or overtype" },
  { 187, "SetRepeatCount",        "set the repeat count" },
  { 188, "DocumentStartExtend",   "extend to the document start" },
  { 189, "DocumentStart",         "document start" },
  { 190, "DocumentEndExtend",     "extend to the document end" },
  { 191, "DocumentEnd",           "document end" },
  { 192, NULL,                    "delete the spaces around the caret" },
  { 193, NULL,                    "delete the blank lines around the caret" },
  { 194, "DeleteBack",            "delete the previous character" },
  { 195, "Clear",                 "delete" },
  { 196, "Cut",                   "cut the selection" },
  { 197, "Cut",                   "cut" },
  { 198, "Copy",                  "copy" },
  { 199, NULL,                    "swap two characters" },
  { 200, "CharRightExtend",       "extend right" },
  { 201, "CharRight",             "right" },
  { 202, "CharLeftExtend",        "extend left" },
  { 203, "CharLeft",              "left" },
  { 204, "ToggleBookmark",        "toggle bookmark" },
  { 205, "PreviousBookmark",      "previous bookmark" },
  { 206, "NextBookmark",          "next bookmark" },
  { 207, "ClearBookmarks",        "clear all bookmarks" },
  { 208, "FirstBookmark",         "first bookmark" },
  { 209, "LastBookmark",          "last bookmark" },
  { 210, NULL,                    "append the next cut" },
  { 211, NULL,                    "insert a character" },
  { 212, "NewLine",               "new line" },
  { 213, "RecordMacro",           "record a macro" },
  { 214, "PlayMacro1",            "play macro 1" },
  { 215, "PlayMacro2",            "play macro 2" },
  { 216, "PlayMacro3",            "play macro 3" },
  { 217, "PlayMacro4",            "play macro 4" },
  { 218, "PlayMacro5",            "play macro 5" },
  { 219, "PlayMacro6",            "play macro 6" },
  { 220, "PlayMacro7",            "play macro 7" },
  { 221, "PlayMacro8",            "play macro 8" },
  { 222, "PlayMacro9",            "play macro 9" },
  { 223, "PlayMacro10",           "play macro 10" },
  { 224, "Options",               "editor properties" },
  { 242, "CodeList",              "keyword list (POV-Ray's own command)" },
} ;

// CodeMax's default keys, as the old editor stored them when the user never changed one: 75 bindings, the classic
// table above without the 9 keys the old editor added itself (Save ... Print) and the 3 cmedit added (Enter, Shift+Enter,
// Escape). An old value equal to this set (in any order) was never altered.
typedef struct
{
  WORD        Cmd ;
  const char  *Key ;
} CodeMaxDefault ;

static const CodeMaxDefault CodeMaxDefaults [] =
{
  { 102, "Ctrl+Shift+Right" },  { 103, "Ctrl+Right" },        { 107, "Ctrl+Shift+Left" },   { 108, "Ctrl+Left" },
  { 111, "Ctrl+Backspace" },    { 112, "Ctrl+Delete" },       { 115, "Ctrl+Down" },         { 119, "Ctrl+PageDown" },
  { 120, "Ctrl+PageUp" },       { 121, "Ctrl+Up" },           { 125, "Ctrl+Shift+U" },      { 126, "Ctrl+Shift+Space" },
  { 127, "Shift+Tab" },         { 129, "Alt+Backspace" },     { 129, "Ctrl+Z" },            { 130, "Ctrl+Shift+T" },
  { 131, "Ctrl+Alt+Right" },    { 132, "Ctrl+Alt+Left" },     { 133, "Ctrl+Alt+K" },        { 134, "Ctrl+Shift+X" },
  { 136, "Ctrl+Alt+F8" },       { 137, "Ctrl+A" },            { 139, "Ctrl+Y" },            { 140, "Ctrl+V" },
  { 140, "Shift+Insert" },      { 143, "Shift+PageUp" },      { 144, "PageUp" },            { 145, "Shift+PageDown" },
  { 146, "PageDown" },          { 147, "Ctrl+U" },            { 148, "Shift+Up" },          { 149, "Up" },
  { 153, "Ctrl+Shift+N" },      { 154, "Shift+End" },         { 155, "End" },               { 156, "Shift+Down" },
  { 157, "Down" },              { 163, "Tab" },               { 164, "Shift+Home" },        { 165, "Home" },
  { 166, "Ctrl+]" },            { 168, "Ctrl+G" },            { 169, "Ctrl+Alt+F3" },       { 169, "Ctrl+H" },
  { 173, "Ctrl+Shift+F3" },     { 174, "Shift+F3" },          { 175, "Ctrl+F3" },           { 176, "F3" },
  { 178, "Alt+F3" },            { 178, "Ctrl+F" },            { 185, "Ctrl+Alt+T" },        { 186, "Insert" },
  { 187, "Ctrl+R" },            { 188, "Ctrl+Shift+Home" },   { 189, "Ctrl+Home" },         { 190, "Ctrl+Shift+End" },
  { 191, "Ctrl+End" },          { 194, "Backspace" },         { 194, "Shift+Backspace" },   { 195, "Delete" },
  { 196, "Ctrl+Alt+W" },        { 197, "Ctrl+X" },            { 197, "Shift+Delete" },      { 198, "Ctrl+C" },
  { 198, "Ctrl+Insert" },       { 200, "Shift+Right" },       { 201, "Right" },             { 202, "Shift+Left" },
  { 203, "Left" },              { 204, "Ctrl+F2" },           { 205, "Shift+F2" },          { 206, "F2" },
  { 213, "Ctrl+Shift+R" },      { 224, "Alt+Enter" },         { 242, "Ctrl+Space" },
} ;

static const CodeMaxCommand *FindCodeMaxCommand (WORD Cmd)
{
  for (size_t i = 0 ; i < sizeof (CodeMaxCommands) / sizeof (CodeMaxCommands [0]) ; i++)
    if (CodeMaxCommands [i].Cmd == Cmd)
      return (&CodeMaxCommands [i]) ;
  return (NULL) ;
}

static DWORD LittleDword (const BYTE *p)
{
  return ((DWORD) p [0] | ((DWORD) p [1] << 8) | ((DWORD) p [2] << 16) | ((DWORD) p [3] << 24)) ;
}

static std::string CodeMaxName (WORD Cmd) ;

// the value must be exactly what the old editor wrote; anything else is refused whole (the pad bytes were never
// initialised and are not looked at)
bool DecodeCodeMaxKeys (const std::string &Blob, std::vector<CodeMaxBinding> &Out, std::string *Why)
{
  const BYTE *b = (const BYTE *) Blob.data () ;

  Out.clear () ;
  if (Blob.size () < 5)
  {
    *Why = "it is " + std::to_string (Blob.size ()) + " bytes long, too short to hold anything" ;
    return (false) ;
  }
  if (b [0] != 1)
  {
    *Why = "its format number is " + std::to_string (b [0]) + ", and only 1 is known" ;
    return (false) ;
  }
  DWORD count = LittleDword (b + 1) ;
  if (count > 4096 || Blob.size () != 5 + 18 * (size_t) count)
  {
    *Why = "it is " + std::to_string (Blob.size ()) + " bytes long, where " + std::to_string (count) + " bindings take " +
           (count > 4096 ? std::string ("more") : std::to_string (5 + 18 * (size_t) count)) ;
    return (false) ;
  }
  for (DWORD i = 0 ; i < count ; i++)
  {
    const BYTE *p = b + 5 + 18 * i ;
    CodeMaxBinding k ;
    k.Cmd = (WORD) (p [0] | (p [1] << 8)) ;
    k.Mods1 = p [2] ;
    k.Vk1 = LittleDword (p + 6) ;
    k.Mods2 = p [10] ;
    k.Vk2 = LittleDword (p + 14) ;
    if (k.Cmd == 0 || k.Vk1 == 0 || k.Vk1 > 0xfe || k.Vk2 > 0xfe || (k.Mods1 & ~7) != 0 || (k.Mods2 & ~7) != 0 || (k.Vk2 == 0 && k.Mods2 != 0))
    {
      *Why = "binding " + std::to_string (i + 1) + " of " + std::to_string (count) + " is not one the old editor could have written" ;
      Out.clear () ;
      return (false) ;
    }
    Out.push_back (k) ;
  }
  // The old editor always had its plain movement and deletion keys (it was not usable without them). A value with no
  // binding, or without one of these, is not taken as the user's keys: refusing it loses an import, taking it could
  // leave the editor without its arrow keys.
  static const struct { WORD Cmd ; UINT Vk ; } plain [] =
  {
    { 203, VK_LEFT },  { 201, VK_RIGHT }, { 149, VK_UP },    { 157, VK_DOWN },  { 165, VK_HOME },
    { 155, VK_END },   { 144, VK_PRIOR }, { 146, VK_NEXT },  { 194, VK_BACK },  { 195, VK_DELETE },
  } ;
  if (count == 0)
  {
    *Why = "it holds no bindings at all" ;
    return (false) ;
  }
  for (size_t p = 0 ; p < sizeof (plain) / sizeof (plain [0]) ; p++)
  {
    bool found = false ;
    for (size_t i = 0 ; i < Out.size () && !found ; i++)
      found = Out [i].Cmd == plain [p].Cmd && Out [i].Mods1 == 0 && Out [i].Vk1 == plain [p].Vk && Out [i].Vk2 == 0 ;
    if (!found)
    {
      *Why = "it does not give " + KeyToString (0, plain [p].Vk) + " to " + CodeMaxName (plain [p].Cmd) + ", which the old editor always did" ;
      Out.clear () ;
      return (false) ;
    }
  }
  return (true) ;
}

static bool SameCodeMaxBinding (const CodeMaxBinding &a, const CodeMaxBinding &b)
{
  return (a.Cmd == b.Cmd && a.Mods1 == b.Mods1 && a.Vk1 == b.Vk1 && a.Mods2 == b.Mods2 && a.Vk2 == b.Vk2) ;
}

static bool HasCodeMaxBinding (const std::vector<CodeMaxBinding> &Keys, const CodeMaxBinding &k)
{
  for (size_t i = 0 ; i < Keys.size () ; i++)
    if (SameCodeMaxBinding (Keys [i], k))
      return (true) ;
  return (false) ;
}

static std::vector<CodeMaxBinding> CodeMaxDefaultBindings (void)
{
  std::vector<CodeMaxBinding> keys ;

  for (size_t i = 0 ; i < sizeof (CodeMaxDefaults) / sizeof (CodeMaxDefaults [0]) ; i++)
  {
    CodeMaxBinding k ;
    k.Cmd = CodeMaxDefaults [i].Cmd ;
    k.Mods2 = 0 ;
    k.Vk2 = 0 ;
    if (KeyFromString (CodeMaxDefaults [i].Key, &k.Mods1, &k.Vk1))
      keys.push_back (k) ;
  }
  return (keys) ;
}

bool CodeMaxKeysUnaltered (const std::vector<CodeMaxBinding> &Keys)
{
  std::vector<CodeMaxBinding> defaults = CodeMaxDefaultBindings () ;

  for (size_t i = 0 ; i < Keys.size () ; i++)
    if (!HasCodeMaxBinding (defaults, Keys [i]))
      return (false) ;
  for (size_t i = 0 ; i < defaults.size () ; i++)
    if (!HasCodeMaxBinding (Keys, defaults [i]))
      return (false) ;
  return (true) ;
}

static std::string CodeMaxName (WORD Cmd)
{
  const CodeMaxCommand *c = FindCodeMaxCommand (Cmd) ;

  return ("CodeMax command " + std::to_string (Cmd) + (c != NULL ? std::string (", ") + c->What : std::string (", not known"))) ;
}

// The old keys' differences from CodeMax's defaults, made on the classic map: a default key the user removed goes, a
// key the user added comes in (and leaves the command that had it). What cannot come in is named in Skipped.
int ImportCodeMaxKeys (const std::vector<CodeMaxBinding> &Keys, KeyMapVector &Map, std::vector<std::string> &Skipped)
{
  std::vector<CodeMaxBinding> defaults = CodeMaxDefaultBindings () ;
  int                         changes = 0 ;

  KeymapSetDefaultsFor (ksClassic, Map) ;
  for (size_t i = 0 ; i < defaults.size () ; i++)
  {
    const CodeMaxBinding &d = defaults [i] ;
    if (HasCodeMaxBinding (Keys, d))
      continue ;
    const CodeMaxCommand *c = FindCodeMaxCommand (d.Cmd) ;
    int row = c != NULL && c->Row != NULL ? FindCommandByName (c->Row) : -1 ;
    int at = FindKey (Map, d.Mods1, d.Vk1) ;
    if (row >= 0 && at >= 0 && Map [at].Command == row)
    {
      Map.erase (Map.begin () + at) ;
      changes++ ;
    }
  }
  for (size_t i = 0 ; i < Keys.size () ; i++)
  {
    const CodeMaxBinding &k = Keys [i] ;
    if (HasCodeMaxBinding (defaults, k))
      continue ;
    std::string key = KeyToString (k.Mods1, (UINT) k.Vk1) ;
    if (k.Vk2 != 0)
    {
      Skipped.push_back (key + " then " + KeyToString (k.Mods2, (UINT) k.Vk2) + " (" + CodeMaxName (k.Cmd) + "): keys of two strokes cannot be bound") ;
      continue ;
    }
    int former = FindFormerAccelerator (k.Mods1, (UINT) k.Vk1) ;
    if (former >= 0)
    {
      Skipped.push_back (key + " (" + CodeMaxName (k.Cmd) + "): the old main window kept this key (" + FormerAccelerators [former].Text + "), so it never acted in the editor") ;
      continue ;
    }
    const CodeMaxCommand *c = FindCodeMaxCommand (k.Cmd) ;
    int row = c != NULL && c->Row != NULL ? FindCommandByName (c->Row) : -1 ;
    if (row < 0)
    {
      Skipped.push_back (key + " (" + CodeMaxName (k.Cmd) + "): no command of this editor does that") ;
      continue ;
    }
    switch (KeyValidity (k.Mods1, (UINT) k.Vk1))
    {
      case kvPrintable :
           Skipped.push_back (key + " (" + CodeMaxName (k.Cmd) + "): it types a character") ;
           continue ;

      case kvSystem :
           Skipped.push_back (key + " (" + CodeMaxName (k.Cmd) + "): it belongs to Windows") ;
           continue ;
    }
    int at = FindKey (Map, k.Mods1, (UINT) k.Vk1) ;
    if (at >= 0)
    {
      if (Map [at].Command == row)
        continue ;
      Map.erase (Map.begin () + at) ;
    }
    KeyBinding b ;
    b.Mods = k.Mods1 ;
    b.Vk = (UINT) k.Vk1 ;
    b.Command = row ;
    Map.push_back (b) ;
    changes++ ;
  }
  return (changes) ;
}

//------------------------------------------------------------------------------------------------------------------------
// first start: which key set, when pvedit-keys.ini does not name one

static bool               QuestionDue ;

// a command line of the user's own: anything but the comments, Version and Base
static bool FileHasOwnLines (const std::string &File)
{
  std::string section = ReadSection (File, "Keys") ;

  for (const char *p = section.c_str () ; *p != '\0' ; p += strlen (p) + 1)
  {
    std::string line = Trim (p) ;
    if (line == "" || line [0] == ';' || line [0] == '#')
      continue ;
    std::string name = Trim (line.substr (0, line.find ('='))) ;
    if (!SameText (name, "Version") && !SameText (name, "Base"))
      return (true) ;
  }
  return (false) ;
}

static bool WriteBase (int Set)
{
  std::string file = KeysFileName () ;

  if (KeymapCreateFile () && SettingsWriteString ("Keys", "Base", KeySetNames [Set].Name, file.c_str ()) != 0)
    return (true) ;
  EditReportWriteFailure (file.c_str ()) ;
  return (false) ;
}

// A file that names its set: that set. A file with lines of the user's own but no set: Classic, as before sets existed.
// No file and no old editor keys: a new installation, Standard. Old keys the user changed: imported onto Classic. Old
// keys never changed, old keys in a form not known, or a file with no lines of the user's own: the user is asked once
// (EditAskKeySet, after start-up and never in an unattended run); until then Classic, and nothing is written.
// An unattended start (no EditMayCreate) that finds no file writes none and brings nothing over: it has the keys of a
// new installation, in memory only, and the next ordinary start decides.
void KeymapStartup (void)
{
  std::string file = KeysFileName () ;
  bool        exists = GetFileAttributes (file.c_str ()) != INVALID_FILE_ATTRIBUTES ;
  std::string version ;
  std::string blob ;

  DWORD       type = 0 ;
  std::vector<CodeMaxBinding> old ;
  std::string                 why ;
  std::vector<std::string>    details ;

  QuestionDue = false ;
  if (exists)
  {
    if (ProfileString (file.c_str (), "Keys", "Base", "") == "" && !FileHasOwnLines (file))
    {
      QuestionDue = true ;
      // the old editor's keys, if the user changed them, are not imported over a keys file: say so, and how to get them
      if (ReadLegacyKeyBindings (&version, &blob, &type) && type == REG_BINARY && DecodeCodeMaxKeys (blob, old, &why) && !CodeMaxKeysUnaltered (old))
      {
        details.push_back ("The changed key bindings of POV-Ray " + version + " were not imported, because the keys file " + file +
                           " already exists. To import them, close POV-Ray, delete that file and start POV-Ray again.") ;
        EditNotice ("Key bindings of the earlier version not imported (see the message window)", details) ;
      }
    }
    KeymapLoad () ;
    return ;
  }
  if (!EditMayCreate)
  {
    LoadKeys (ksStandard) ;
    return ;
  }
  if (!ReadLegacyKeyBindings (&version, &blob, &type))
  {
    WriteBase (ksStandard) ;
    KeymapLoad () ;
    return ;
  }
  std::string                 from = "POV-Ray " + version + "'s editor (registry, KeyBindings)" ;
  if (type != REG_BINARY)
    why = "it is not binary data (registry type " + std::to_string (type) + ")" ;
  if (type != REG_BINARY || !DecodeCodeMaxKeys (blob, old, &why))
  {
    details.push_back ("The key bindings of " + from + " were not imported: " + why + ".") ;
    EditNotice ("Key bindings of the earlier version not imported (see the message window)", details) ;
    QuestionDue = true ;
    KeymapLoad () ;
    return ;
  }
  if (CodeMaxKeysUnaltered (old))
  {
    QuestionDue = true ;
    KeymapLoad () ;
    return ;
  }
  KeyMapVector             map ;
  std::vector<std::string> skipped ;
  int changes = ImportCodeMaxKeys (old, map, skipped) ;
  KeySetActive = ksClassic ;
  KeymapSetDefaults (DefaultKeys) ;
  if (WriteBase (ksClassic))
    KeymapSave (map) ;
  KeymapLoad () ;
  details.push_back ("From " + from + ": " + std::to_string (changes) + " change(s) to the classic POV-Ray keys carried over, into " + file + ".") ;
  for (size_t i = 0 ; i < skipped.size () ; i++)
    details.push_back ("Not carried over: " + skipped [i]) ;
  std::string status = "Key bindings imported from POV-Ray " + version + (skipped.empty () ? std::string ("") : ", " + std::to_string (skipped.size ()) + " not carried over") + " (see the message window)" ;
  EditNotice (status.c_str (), details) ;
}

bool KeySetQuestionDue (void)
{
  return (QuestionDue) ;
}

void KeySetAnswer (int Set)
{
  QuestionDue = false ;
  WriteBase (Set) ;
  KeymapLoad () ;
  KeymapApply () ;
}

extern "C" void AskKeySet (void)
{
  if (!QuestionDue)
    return ;
  KeySetAnswer (ShowKeySetQuestion (hMainWindow)) ;
}
