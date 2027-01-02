//******************************************************************************
///
/// @file windows/pvprefsdata.cpp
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

#include <windows.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "resource.h"
#include "pvcommands.h"
#include "pvprefsdata.h"

namespace povwin
{

// The letters are unique on each page, those of the parts' controls included, and none is a G: that is the letter of the
// button that restores a page's defaults. A sentence below a control is there only where its label leaves a question open.

const PrefRow           PrefRows [] =
{
  // ---- the program ------------------------------------------------------------------------------------------------------

  { 0,                  ppGeneral, pkGroup, "Start" },
  { pcSingle,           ppGeneral, pkCheck, "&Keep only one program running", NULL, pfToggle, "General/OneInstance", 0, 1, NULL,
    { CM_SINGLEINSTANCE }, "single instance double click twice second start" },

  { 0,                  ppGeneral, pkGroup, "Window" },
  { pcToolbar,          ppGeneral, pkCheck, "&Toolbar", NULL, pfToggle, "MainWindow/UseToolbar", 0, 1, NULL,
    { CM_USETOOLBAR }, "buttons icons" },
  { pcTooltips,         ppGeneral, pkCheck, "T&ooltips on the toolbar buttons", NULL, pfToggle, "MainWindow/UseTooltips", 0, 1, NULL,
    { CM_USETOOLTIPS }, "hints pop-up explanations balloon" },
  { pcTray,             ppGeneral, pkCheck, "When &minimized: only an icon beside the clock (system tray)", NULL, pfProgram,
    "MainWindow/MinimizeToTray", 0, 1, NULL, { 0 }, "notification area hide",
    "A double click on the icon brings the window back." },

  { 0,                  ppGeneral, pkGroup, "Updates" },
  { pcUpdates,          ppGeneral, pkCheck, "Check for &updates regularly", NULL, pfToggle, "General/CheckNewVersion", 0, 1, NULL,
    { CM_CHECKNEWVERSION }, "newer version" },
  { pcSendInfo,         ppGeneral, pkCheck, "&Send information about the computer with the check", NULL, pfToggle, "General/SendSystemInfo",
    0, 1, NULL, { CM_SENDSYSTEMINFO }, "privacy statistics" },
  { 0,                  ppGeneral, pkNote, "This build of POV-Ray does not look for updates.", NULL, pfNone, NULL, 0, 0, NULL, { 0 }, NULL, NULL,
    prNoUpdates },

  { 0,                  ppGeneral, pkGroup, "Notices" },
  { pcNotices,          ppGeneral, pkButton, "Show the &Notices Again That I Have Switched Off ...", "Notices that I have switched off",
    pfProgram, "DontShowAgain/*", 0, 0, NULL, { 0 }, "show again hints boxes dialogs questions" },

  { 0,                  ppKeyboard, pkGroup, "Keys" },
  { pcKeys,             ppKeyboard, pkPart, "Keys of all commands", NULL, pfNone, NULL, 0, 0, NULL, { CM_KEYBINDINGS },
    "keyboard shortcuts hotkeys change key assign F7" },
  { IDC_KEYS_SET,       ppKeyboard, pkInner, "&Key set", NULL, pfNone, NULL, 0, 0, "Standard|Classic|Notepad++", { 0 },
    "keyboard shortcuts hotkeys classic" },
  { IDC_KEYS_FILTER,    ppKeyboard, pkInner, "&Filter", "List of all commands with their keys", pfNone, NULL, 0, 0, NULL, { 0 },
    "keyboard shortcuts hotkeys change key" },
  { IDC_KEYS_REMOVE,    ppKeyboard, pkInner, "&Remove", "Remove a key", pfNone, NULL, 0, 0, NULL, { 0 }, "keyboard shortcut delete" },
  { IDC_KEYS_RESETONE,  ppKeyboard, pkInner, "Rese&t", "Reset the keys of a command", pfNone, NULL, 0, 0, NULL, { 0 }, "keyboard shortcut default" },
  { IDC_KEYS_SETKEY,    ppKeyboard, pkInner, "Press &New Key", "New key for a command", pfNone, NULL, 0, 0, NULL, { 0 },
    "keyboard shortcut hotkey change key set" },
  { IDC_KEYS_ASSIGN,    ppKeyboard, pkInner, "&Assign", "Assign a key", pfNone, NULL, 0, 0, NULL, { 0 }, "keyboard shortcut hotkey change key set" },
  { IDC_KEYS_CLEAR,     ppKeyboard, pkInner, "C&lear", "Clear the new key", pfNone, NULL, 0, 0, NULL, { 0 }, "" },

  { 0,                  ppFiles, pkGroup, "Folder" },
  { pcSettingsFolder,   ppFiles, pkText, "The settings are kept in", "Folder with the settings files", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini files location", NULL, prField },
  { pcOpenFolder,       ppFiles, pkButton, "Open &Folder", "Open the folder with the settings files", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini files location", NULL, prBeside },
  { 0,                  ppFiles, pkGroup, "Open the settings file of" },
  { pcFileProgram,      ppFiles, pkButton, "The &Program", "Open the settings file of the program", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini pvengine.ini edit" },
  { pcFileEditor,       ppFiles, pkButton, "The &Editor", "Open the settings file of the editor", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini pvedit.ini edit", NULL, prBeside },
  { pcFileKeys,         ppFiles, pkButton, "The &Keys", "Open the settings file of the keys", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini pvedit-keys.ini edit", NULL, prBeside },
  { pcFileMacros,       ppFiles, pkButton, "The &Macros", "Open the settings file of the macros", pfNone, NULL, 0, 0, NULL, { 0 },
    "ini pvedit-macros.ini edit", NULL, prBeside },
  { 0,                  ppFiles, pkNote, "The file opens in the editor, and this window closes. Changes in the files of the editor, the keys and the "
    "macros count as soon as you save them. The program reads its own file only when it starts, and what these pages can change is "
    "written to it again when it ends." },
  { 0,                  ppFiles, pkGroup, "Backup copies" },
  { pcBackupCopies,     ppFiles, pkNumber, "&Daily copies to keep of each settings file (0 = none)", "Daily backup copies of the settings files", pfProgram,
    "General/SettingsBackups", 0, 999, NULL, { 0 }, "backups restore old settings lost",
    "The first time on a day that a settings file is about to change, it is copied into the folder \"backups\" beside it." },

  // ---- the editor -------------------------------------------------------------------------------------------------------

  { 0,                  ppEditing, pkGroup, "Tabs and indentation" },
  { pcTabSize,          ppEditing, pkNumber, "&Tab size (columns)", NULL, pfEditor, "Editor/TabSize", 1, 64, NULL, { CM_SETTABSIZE },
    "tab width columns" },
  { pcTabInserts,       ppEditing, pkCombo, "The Tab key &inserts", NULL, pfEditor, "Editor/TabExpand", 0, 1, "Tab characters|Spaces", { 0 },
    "spaces tabs" },
  { pcAutoIndent,       ppEditing, pkCombo, "&Auto-indent", NULL, pfEditor, "Editor/AutoIndent", 0, 2,
    "None|By { } blocks|Like the line above", { 0 }, "automatic indentation" },

  { 0,                  ppEditing, pkGroup, "Caret and selection" },
  { pcBeyondEnd,        ppEditing, pkCheck, "The caret may go be&yond the end of a line", NULL, pfEditor, "Editor/CursorBeyondEOL", 0, 1, NULL,
    { CM_CURSORBEYONDEOL }, "cursor virtual space" },
  { pcConstrain,        ppEditing, pkCheck, "C&onstrain the caret to the text", NULL, pfEditor, "Editor/SelBoundsEnabled", 0, 1, NULL,
    { CM_CONSTRAINCARET }, "cursor", "This turns the setting above off." },
  { pcOvertypeCaret,    ppEditing, pkCheck, "&Block caret in overtype mode", NULL, pfEditor, "Editor/OvertypeCaret", 0, 1, NULL, { 0 },
    "cursor insert key" },
  { pcColumnSelection,  ppEditing, pkCheck, "&Rectangular selection with Alt+Shift+arrow keys", NULL, pfEditor, "Editor/ColumnSelEnabled", 0, 1,
    NULL, { 0 }, "column selection block" },
  { pcDragText,         ppEditing, pkCheck, "&Drag and drop selected text", NULL, pfEditor, "Editor/DragDropEnabled", 0, 1, NULL, { 0 },
    "mouse move text" },

  { 0,                  ppEditing, pkGroup, "Keywords" },
  { pcTabExpands,       ppEditing, pkCheck, "The Tab key also e&xpands keywords", NULL, pfEditor, "Editor/TabKeywordExpansion", 0, 1, NULL,
    { CM_OVERLAYKEYWORDEXPANSION }, "completion complete words" },
  { pcDeclaredNames,    ppEditing, pkCheck, "Declared &names in the Ctrl+Space list", NULL, pfEditor, "Display/CompleteIdentifiers", 0, 1, NULL,
    { CM_COMPLETEIDENTIFIERS }, "completion autocomplete identifiers" },

  { 0,                  ppEditing, pkGroup, "Find and Replace" },
  { pcRegexSyntax,      ppEditing, pkCombo, "Regular-expression &syntax", NULL, pfEditor, "Display/RegexSyntax", 0, 1, "Basic|ECMAScript", { 0 },
    "regex search" },
  { 0,                  ppEditing, pkNote, "The Find window opens with:" },
  { pcFindCase,         ppEditing, pkCheck, "Match &case", "The Find window opens with: Match case", pfEditor, "Editor/CaseSensitive", 0, 1, NULL,
    { 0 }, "find dialog search" },
  { pcFindWord,         ppEditing, pkCheck, "&Whole word", "The Find window opens with: Whole word", pfEditor, "Editor/WholeWordEnabled", 0, 1,
    NULL, { 0 }, "find dialog search", NULL, prBeside },
  { pcFindRegex,        ppEditing, pkCheck, "Regu&lar expression", "The Find window opens with: Regular expression", pfEditor,
    "Editor/RegexpEnabled", 0, 1, NULL, { 0 }, "find dialog search regex", NULL, prBeside },
  { pcClearHistory,     ppEditing, pkButton, "Clear the Find and Replace &History", NULL, pfEditor, "Editor/FindHistory|Editor/ReplaceHistory",
    0, 0, NULL, { 0 }, "history delete" },

  { 0,                  ppDisplay, pkGroup, "Text" },
  { pcWordWrap,         ppDisplay, pkCheck, "&Wrap long lines at the window edge", NULL, pfEditor, "Display/WordWrap", 0, 1, NULL,
    { CM_WORDWRAP }, "word wrap" },
  { pcZoom,             ppDisplay, pkNumber, "&Zoom (points added to the font size)", "Zoom", pfEditor, "Display/Zoom", -10, 60, NULL, { 0 },
    "font size bigger letters text size" },
  { pcDrawing,          ppDisplay, pkCombo, "&Drawing", NULL, pfEditor, "Display/Technology", 0, 1, "GDI|DirectWrite (smoother)", { 0 },
    "directwrite gdi smooth text cleartype" },

  { 0,                  ppDisplay, pkGroup, "Margins" },
  { pcLineNumbers,      ppDisplay, pkCheck, "Line &numbers", NULL, pfEditor, "Display/LineNumbers", 0, 1, NULL, { CM_LINENUMBERS }, "" },
  { pcFoldMargin,       ppDisplay, pkCheck, "&Fold margin", NULL, pfEditor, "Display/FoldMargin", 0, 1, NULL, { CM_FOLDMARGIN }, "folding blocks" },
  { pcBookmarkMargin,   ppDisplay, pkCheck, "&Bookmark margin", NULL, pfEditor, "Editor/LeftMarginVisible", 0, 1, NULL, { CM_BOOKMARKMARGIN }, "" },
  { pcChangeHistory,    ppDisplay, pkCheck, "Change &history", NULL, pfEditor, "Display/ChangeHistory", 0, 1, NULL, { CM_CHANGEHISTORY },
    "changed lines" },

  { 0,                  ppDisplay, pkGroup, "Highlighting" },
  { pcCurrentLine,      ppDisplay, pkCheck, "Shade the &current line", NULL, pfEditor, "Display/HighlightCurrentLine", 0, 1, NULL,
    { CM_HIGHLIGHTLINE }, "" },
  { pcIndentGuides,     ppDisplay, pkCheck, "&Indentation guides", NULL, pfEditor, "Display/IndentGuides", 0, 1, NULL, { CM_INDENTGUIDES }, "" },
  { pcOccurrences,      ppDisplay, pkCheck, "&Mark the other visible copies of a selected word", NULL, pfEditor, "Display/HighlightOccurrences",
    0, 1, NULL, { CM_HIGHLIGHTOCCURRENCES }, "" },
  { pcBraces,           ppDisplay, pkCheck, "&Light up matching braces", NULL, pfEditor, "Display/BraceHighlight", 0, 1, NULL,
    { CM_BRACEHIGHLIGHT }, "" },
  { pcErrorText,        ppDisplay, pkCheck, "&Error text beside the error line", NULL, pfEditor, "Display/ShowErrorText", 0, 1, NULL,
    { CM_SHOWERRORTEXT }, "" },
  { pcSyntax,           ppDisplay, pkCheck, "&Syntax coloring", NULL, pfEditor, "Editor/SyntaxHighlighting", 0, 1, NULL,
    { CM_SYNTAXHIGHLIGHT }, "" },

  { 0,                  ppDisplay, pkGroup, "Invisible characters" },
  { pcWhiteSpace,       ppDisplay, pkCheck, "Show spaces and &tabs", NULL, pfEditor, "Editor/WhiteSpaceDisplay", 0, 1, NULL,
    { CM_SHOWWHITESPACE }, "" },
  { pcLineEnds,         ppDisplay, pkCheck, "Sh&ow line ends", NULL, pfEditor, "Display/ShowLineEnds", 0, 1, NULL, { CM_SHOWLINEENDS }, "" },

  { 0,                  ppDisplay, pkGroup, "Window" },
  { pcScrollBars,       ppDisplay, pkCombo, "Sc&roll bars", NULL, pfEditor, "Editor/ScrollBars", 0, 3, "None|Horizontal|Vertical|Both",
    { CM_SCROLLNONE, CM_SCROLLHORIZONTAL, CM_SCROLLVERTICAL, CM_SCROLLBOTH }, "" },
  { pcTabRows,          ppDisplay, pkCheck, "File tabs in se&veral rows", NULL, pfEditor, "Editor/MultiLineTabs", 0, 1, NULL,
    { CM_MULTILINETABS }, "" },

  { 0,                  ppColors, pkGroup, "Font" },
  { pcFontText,         ppColors, pkText, "", NULL, pfNone },
  { pcFont,             ppColors, pkButton, "&Font ...", "Font of the editor", pfEditor, "Font/Face|Font/Size|Font/Weight|Font/Italic", 0, 0, NULL,
    { 0 }, "font size letters typeface", NULL, prBeside },
  { 0,                  ppColors, pkGroup, "Colors" },
  { pcBlackOnWhite,     ppColors, pkButton, "&Black on White", NULL, pfEditor, "Colours/*", 0, 0, NULL, { CM_BLACKONWHITE }, "" },
  { pcWhiteOnBlack,     ppColors, pkButton, "White on Blac&k", NULL, pfEditor, "Colours/*", 0, 0, NULL, { CM_WHITEONBLACK }, "", NULL, prBeside },
  { pcColorsLoad,       ppColors, pkButton, "&Load ...", "Colors from a file", pfEditor, "Colours/*", 0, 0, NULL, { 0 },
    "load import open color set theme scheme", NULL, prBeside },
  { pcColorsSave,       ppColors, pkButton, "Sa&ve ...", "Save the colors in a file", pfNone, NULL, 0, 0, NULL, { 0 },
    "export store color set theme scheme", NULL, prBeside },
  { pcColors,           ppColors, pkPart, "Color of each kind of word", NULL, pfEditor, "Colours/*|Styles/*", 0, 0, NULL, { CM_CUSTOMCOLOURS },
    "syntax colors theme keyword comment" },
  { IDC_OPT_COLOURLIST, ppColors, pkInner, "&Item", "Color of a kind of word", pfNone, NULL, 0, 0, NULL, { 0 },
    "syntax colors theme keyword comment" },
  { IDC_OPT_COLOURCHANGE, ppColors, pkInner, "&Change Color ...", NULL, pfNone, NULL, 0, 0, NULL, { 0 }, "syntax colors theme keyword comment" },
  { IDC_OPT_COLOURDEFAULT, ppColors, pkInner, "&Windows Default", "Color as Windows has it", pfNone, NULL, 0, 0, NULL, { 0 }, "system colors" },
  { IDC_OPT_STYLE,      ppColors, pkInner, "&Style of this item's text", "Bold, italic, underline", pfNone, NULL, 0, 0, NULL, { 0 },
    "bold italic underlined text style" },

  { 0,                  ppSaving, pkGroup, "Opening" },
  { pcReload,           ppSaving, pkCombo, "&When an open file is changed by another program", NULL, pfEditor, "Editor/AutoReload", 0, 2,
    "Never reload it|Ask|Always reload it", { CM_AUTORELOADNEVER, CM_AUTORELOADASK, CM_AUTORELOADALWAYS },
    "auto reload reload automatically external change" },
  { pcDropped,          ppSaving, pkCombo, "Files &dropped on the window", NULL, pfCommand, "General/DropToEditor", 0, 2,
    "Are opened in the editor|Are rendered at once|Go to the file queue", { CM_DROPEDITOR, CM_DROPRENDERER, CM_DROPQUEUE },
    "drag drop drag and drop" },
  { pcOpenFrom,         ppSaving, pkText, "The Open window starts in", "Folder the Open dialog starts in", pfEditor, "Editor/InitialDir", 0, 0, NULL,
    { 0 }, "start folder initial", NULL, prField },
  { pcOpenFromBrowse,   ppSaving, pkButton, "B&rowse ...", "Folder the Open dialog starts in: Browse", pfNone, NULL, 0, 0, NULL, { 0 }, "", NULL,
    prBeside },

  { 0,                  ppSaving, pkGroup, "Saving" },
  { pcAutoSave,         ppSaving, pkNumber, "Save &automatically every (minutes, 0 = never)", "Save automatically every (minutes)", pfEditor,
    "Editor/AutoSaveTime", 0, 60, NULL, { CM_AUTOSAVE }, "autosave auto-save auto save" },
  { pcBackupFile,       ppSaving, pkCheck, "Make a &backup copy (.bak) the first time a file is saved", NULL, pfEditor, "Editor/CreateBackups",
    0, 1, NULL, { CM_CREATEBACKUPS }, "" },
  { pcUndoAfterSave,    ppSaving, pkCheck, "Allow &undo after a file is saved", NULL, pfEditor, "Editor/UndoAfterSave", 0, 1, NULL,
    { CM_UNDOAFTERSAVE }, "" },

  { 0,                  ppMacros, pkGroup, "Saved macros" },
  { pcMacros,           ppMacros, pkPart, "Saved macros", NULL, pfNone, NULL, 0, 0, NULL, { 0 }, "macro record rename" },
  { IDC_OPT_MACRONAME,  ppMacros, pkInner, "&Name", "Name of a macro", pfNone, NULL, 0, 0, NULL, { 0 }, "macro record rename" },
  { IDC_OPT_MACRORENAME, ppMacros, pkInner, "&Rename", "Rename a macro", pfNone, NULL, 0, 0, NULL, { 0 }, "macro record name" },
  { IDC_OPT_MACRODELETE, ppMacros, pkInner, "&Delete ...", "Delete a macro", pfNone, NULL, 0, 0, NULL, { 0 }, "macro remove" },
  { IDC_OPT_MACROKEY,   ppMacros, pkInner, "Assign a &Key ...", "Assign a key to a macro", pfNone, NULL, 0, 0, NULL, { 0 }, "macro shortcut" },
  { IDC_OPT_MACROPLAY,  ppMacros, pkInner, "&Play in the Current File", "Play a macro", pfNone, NULL, 0, 0, NULL, { 0 }, "macro run" },

  { 0,                  ppPrinting, pkGroup, "Text" },
  { pcPrintSize,        ppPrinting, pkNumber, "&Font size (points, 0 = as in the editor)", "Font size", pfEditor, "Print/PointSize", 0, 72, NULL, { 0 },
    "print letters" },
  { pcPrintColor,       ppPrinting, pkCheck, "Print in &color", NULL, pfEditor, "Print/UseColor", 0, 1, NULL, { 0 }, "colour printer" },
  { pcPrintStyles,      ppPrinting, pkCheck, "Print the st&yles of the editor", NULL, pfEditor, "Print/UseFancyText", 0, 1, NULL, { 0 },
    "bold italic" },
  { 0,                  ppPrinting, pkGroup, "At the edge of the page" },
  { pcPrintBorder,      ppPrinting, pkCombo, "&Border", "At the edge of the page: Border", pfEditor, "Print/UseBorder", 0, 2, "None|Thin|Thick", { 0 },
    "frame line" },
  { pcPrintNumbers,     ppPrinting, pkCheck, "Page &numbers", "At the edge of the page: Page numbers", pfEditor, "Print/UsePageNumbers", 0, 1, NULL,
    { 0 }, "header footer" },
  { pcPrintDate,        ppPrinting, pkCheck, "&Date and time", "At the edge of the page: Date and time", pfEditor, "Print/UseDateTime", 0, 1, NULL,
    { 0 }, "header footer" },
  { pcPrintName,        ppPrinting, pkCheck, "F&ile name", "At the edge of the page: File name", pfEditor, "Print/UseFileName", 0, 1, NULL, { 0 },
    "header footer" },
  { 0,                  ppPrinting, pkGroup, "Paper" },
  { pcMargins,          ppPrinting, pkText, "", NULL, pfNone },
  { pcPageSetup,        ppPrinting, pkButton, "Page &Setup ...", NULL, pfEditor,
    "Print/LeftMargin|Print/TopMargin|Print/RightMargin|Print/BottomMargin|Print/MarginUnitsMetric", 0, 0, NULL, { CM_PAGESETUP },
    "margins paper", NULL, prBeside },
  { 0,                  ppPrinting, pkNote, "The windows Print and Page Setup have these settings too, and what is chosen there is kept." },

  // ---- rendering --------------------------------------------------------------------------------------------------------

  { 0,                  ppRendering, pkGroup, "Picture" },
  { pcPicture,          ppRendering, pkButton, "&Picture Settings ...", "Size, smooth edges, file type and animation: Picture Settings", pfNone,
    NULL, 0, 0, NULL, { CM_COMMANDLINE }, "image size resolution anti-aliasing output format jpeg png file type animation",
    "Size, smooth edges, file type and animation of the pictures you render." },
  { 0,                  ppRendering, pkGroup, "Computer" },
  { pcPriority,         ppRendering, pkCombo, "P&riority", NULL, pfCommand, "Renderer/Priority", 0, 3, "Lowest|Low|Normal|High",
    { CM_RENDERPRIORITY_BACKGROUND, CM_RENDERPRIORITY_LOW, CM_RENDERPRIORITY_NORMAL, CM_RENDERPRIORITY_HIGH }, "" },
  { pcThreads,          ppRendering, pkNumber, "Number of &threads", NULL, pfProgram, "Renderer/Threads", 1, 255, NULL, { CM_RENDERTHREADCOUNT },
    "" },
  { pcAwake,            ppRendering, pkCheck, "&Keep the computer awake while it renders", NULL, pfToggle, "Renderer/PreventSleep", 0, 1, NULL,
    { CM_PREVENTSLEEP }, "" },
  { 0,                  ppRendering, pkGroup, "File queue" },
  { pcAutoRender,       ppRendering, pkCheck, "Render &queued files automatically", NULL, pfToggle, "Renderer/AutoRender", 0, 1, NULL,
    { CM_AUTORENDER }, "" },
  { pcReloadQueue,      ppRendering, pkCheck, "Re&load the queue at the next start", NULL, pfProgram, "FileQueue/ReloadOnStartup", 0, 1, NULL,
    { 0 }, "file queue restart" },
  { 0,                  ppRendering, pkGroup, "Programs that a scene's INI file starts" },
  { pcMinimized,        ppRendering, pkCheck, "Run them &minimized", "Programs that a scene's INI file starts: Run them minimized", pfToggle,
    "Renderer/SystemNoActive", 0, 1, NULL, { CM_SYSTEMNOACTIVE }, "shellout" },
  { pcNoWait,           ppRendering, pkCheck, "Do not &wait for them", "Programs that a scene's INI file starts: Do not wait for them", pfToggle,
    "Renderer/NoShelloutWait", 0, 1, NULL, { CM_SHELLOUTWAIT }, "shellout" },

  { 0,                  ppRenderEnd, pkGroup, "When a picture is finished" },
  { pcWhenDone,         ppRenderEnd, pkRadio, "When a picture is finished", NULL, pfCommand, "Renderer/Completion", 0, 2,
    "Do &nothing|Show a &message|E&xit the program", { CM_COMPLETION_NOTHING, CM_COMPLETION_MESSAGE, CM_COMPLETION_EXIT }, "",
    "Queued files that are rendered automatically come first. The program does not exit while files are waiting in the queue, and it asks about texts that are not saved." },
  { pcCloseWindow,      ppRenderEnd, pkCheck, "&Close the render window", NULL, pfToggle, "RenderWindow/AutoClose", 0, 1, NULL,
    { CM_RENDERAUTOCLOSE }, "" },
  { 0,                  ppRenderEnd, pkGroup, "Sounds" },
  { pcSoundDone,        ppRenderEnd, pkCheck, "When a &picture is finished", "Sound when a picture is finished", pfProgram,
    "Sounds/RenderCompleteSoundEnabled", 0, 1, NULL, { CM_RENDERSOUNDS }, "play a sound file beep" },
  { pcSoundDoneFile,    ppRenderEnd, pkText, "File", "Sound file for a finished picture", pfProgram, "Sounds/RenderCompleteSound", 0, 0, NULL, { 0 },
    "wav file", NULL, prUnder | prField },
  { pcSoundDoneBrowse,  ppRenderEnd, pkButton, "&Browse ...", "Sound file for a finished picture: Browse", pfNone, NULL, 0, 0, NULL, { 0 },
    "wav file", NULL, prBeside },
  { pcSoundError,       ppRenderEnd, pkCheck, "When a render &fails", "Sound when a render fails", pfProgram,
    "Sounds/ParseErrorSoundEnabled", 0, 1, NULL, { 0 }, "play a sound file parse error in the scene alert" },
  { pcSoundErrorFile,   ppRenderEnd, pkText, "File", "Sound file for a render that fails", pfProgram, "Sounds/ParseErrorSound", 0, 0, NULL, { 0 },
    "wav file", NULL, prUnder | prField },
  { pcSoundErrorBrowse, ppRenderEnd, pkButton, "B&rowse ...", "Sound file for a render that fails: Browse", pfNone, NULL, 0, 0, NULL, { 0 },
    "wav file", NULL, prBeside },
  { pcSoundFailed,      ppRenderEnd, pkCheck, "When a render is &stopped", "Sound when a render is stopped", pfProgram,
    "Sounds/RenderErrorSoundEnabled", 0, 1, NULL, { 0 }, "play a sound file canceled alert" },
  { pcSoundFailedFile,  ppRenderEnd, pkText, "File", "Sound file for a render that is stopped", pfProgram, "Sounds/RenderErrorSound", 0, 0, NULL, { 0 },
    "wav file", NULL, prUnder | prField },
  { pcSoundFailedBrowse, ppRenderEnd, pkButton, "Br&owse ...", "Sound file for a render that is stopped: Browse", pfNone, NULL, 0, 0, NULL, { 0 },
    "wav file", NULL, prBeside },

  { 0,                  ppRenderWindow, pkGroup, "Position" },
  { pcPlace,            ppRenderWindow, pkCombo, "&Open it", "Render window: Open it", pfCommand, "RenderWindow/Placement", 0, 2,
    "Beside the main window at the first render|Beside the main window at every render|Where it was last",
    { CM_RENDERPLACEFIRST, CM_RENDERPLACEEVERY, CM_RENDERPLACELAST }, "image position window position place picture window" },
  { pcSide,             ppRenderWindow, pkCombo, "&Side", "Side of the main window", pfCommand, "RenderWindow/PlacementSide", 0, 2,
    "With more room|Left|Right", { CM_RENDERSIDEAUTO, CM_RENDERSIDELEFT, CM_RENDERSIDERIGHT },
    "image position window position left side right side place" },
  { pcGap,              ppRenderWindow, pkNumber, "Distance from it (pixels): ga&p", "Distance from the main window: gap", pfProgram,
    "RenderWindow/PlacementGap", -200, 200, NULL, { CM_RENDERPLACEOFFSET }, "offset image position window position" },
  { pcShift,            ppRenderWindow, pkNumber, "shift &down", "Distance from the main window: shift down", pfProgram,
    "RenderWindow/PlacementShift", -200, 200, NULL, { 0 }, "offset image position window position", NULL, prBeside },
  { pcFollow,           ppRenderWindow, pkCombo, "&Follow the main window", NULL, pfCommand, "RenderWindow/Follow", 0, 2,
    "While it is dragged|After a move|Never", { CM_RENDERFOLLOWMOVING, CM_RENDERFOLLOWAFTER, CM_RENDERFOLLOWNEVER },
    "move together stick attached dock along image position" },
  { 0,                  ppRenderWindow, pkGroup, "In front or behind" },
  { pcAbove,            ppRenderWindow, pkCheck, "&Keep it in front of the main window", NULL, pfToggle, "RenderWindow/KeepAboveMain", 0, 1, NULL,
    { CM_RENDERABOVEMAIN }, "" },
  { pcKeyboardToIt,     ppRenderWindow, pkCheck, "G&ive it the keyboard when it opens", NULL, pfToggle, "RenderWindow/TakesKeyboard", 0, 1, NULL,
    { CM_RENDERACTIVE }, "keep focus focus keyboard typing cursor" },
  { pcHideIt,           ppRenderWindow, pkCheck, "&Hide it when the main window is minimized", NULL, pfToggle,
    "RenderWindow/HideWhenMainMinimized", 0, 1, NULL, { CM_RENDERHIDE }, "" },
  { 0,                  ppRenderWindow, pkGroup, "Bright colors (HDR)" },
  { pcHdr,              ppRenderWindow, pkCombo, "Show &bright colors on an HDR screen", NULL, pfCommand, "RenderWindow/HDRDisplay", 0, 1,
    "Automatic|Off", { CM_RENDERHDRAUTO, CM_RENDERHDROFF }, "hdr brightness high dynamic range nits" },
  { pcHdrLimit,         ppRenderWindow, pkCombo, "&Limit bright lights to", NULL, pfCommand, "RenderWindow/HDRHighlights", 0, 3,
    "The screen's maximum|8 times white|4 times white|2 times white", { CM_RENDERHDRMAX, CM_RENDERHDR8, CM_RENDERHDR4, CM_RENDERHDR2 },
    "dazzle brightness hdr highlights nits too bright" },
  { 0,                  ppRenderWindow, pkGroup, "Mouse" },
  { pcDrag,             ppRenderWindow, pkCombo, "&A drag with the mouse", NULL, pfToggle, "RenderWindow/DragSelects", 0, 1,
    "Moves the window|Selects an area to render", { CM_RENDERDRAGSELECTS }, "drag select region area mouse" },
  { 0,                  ppRenderWindow, pkGroup, "Picture" },
  { pcKeepPicture,      ppRenderWindow, pkCheck, "K&eep the last picture during an animation", NULL, pfToggle, "RenderWindow/PreserveBitmap",
    0, 1, NULL, { CM_PRESERVERENDERBITMAP }, "" },
  { pc8Bits,            ppRenderWindow, pkCheck, "Show it as on a screen with 256 &colors", NULL, pfToggle, "RenderWindow/Use8BitMode", 0, 1, NULL,
    { CM_FORCE8BITS }, "8 bits per color dither palette", "The picture is dithered then. A change counts from the next render." },

  { 0,                  ppUnderlay, pkGroup, "Picture" },
  { pcBehind,           ppUnderlay, pkCombo, "S&how behind", "Show the picture behind", pfPicture, "RenderWindow/Underlay", 0, 3,
    "Off|Editor|Messages|Both", { CM_UNDERLAYOFF, CM_UNDERLAYEDITOR, CM_UNDERLAYMESSAGES, CM_UNDERLAYBOTH }, "" },
  { pcBehindSize,       ppUnderlay, pkCombo, "&Size", "Size of the picture behind the text", pfPicture, "RenderWindow/UnderlaySize", 0, 2,
    "Fit|Fill|Actual Size", { 0 }, "fit fill actual size placement", NULL, prBeside },
  { pcBehindPlace,      ppUnderlay, pkPlaces, "&Position", "Position of the picture behind the text", pfPicture, "RenderWindow/UnderlayPosition",
    0, 8, NULL, { 0 }, "corner center left right placement" },
  { pcStrength,         ppUnderlay, pkSlider, "S&trength", "Strength of the picture behind the text", pfPicture, "RenderWindow/UnderlayStrength",
    0, 100, NULL, { 0 }, "background strength transparency opacity faint weaker" },
  { pcContrast,         ppUnderlay, pkCheck, "Protect the text's &contrast", NULL, pfPicture, "RenderWindow/UnderlayMinContrast", 0, 1, NULL, { 0 },
    "contrast readable legible" },
  { 0,                  ppUnderlay, pkGroup, "Where you write" },
  { pcHoldBack,         ppUnderlay, pkNumber, "Hold the picture &back on the current line (%)", NULL, pfPicture, "RenderWindow/UnderlayLine", 0, 100,
    NULL, { 0 }, "current line opacity readable fading" },
  { pcFade,             ppUnderlay, pkNumber, "&Fade above and below it (lines)", NULL, pfPicture, "RenderWindow/UnderlayLineFade", 0, 10, NULL, { 0 },
    "fading current line edge" },
  { 0,                  ppUnderlay, pkGroup, "Render window" },
  { pcHideRender,       ppUnderlay, pkCheck, "&Keep the render window hidden", NULL, pfPicture, "RenderWindow/UnderlayHideRenderWindow", 0, 1, NULL,
    { CM_UNDERLAYHIDEWINDOW }, "", "A real-time render (+RTR) is shown in it all the same." },

  { 0,                  ppMessages, pkGroup, "At a render" },
  { pcPaneShows,        ppMessages, pkCheck, "&Show the message pane when a render starts", NULL, pfEditor, "Editor/ShowParseMessages", 0, 1, NULL,
    { CM_SHOWPARSEMESSAGES }, "auto show open messages" },
  { pcErrorFile,        ppMessages, pkCheck, "&Open the file that has an error, at the place of the error", NULL, pfEditor,
    "Editor/AutoLoadErrorFile", 0, 1, NULL, { CM_AUTOLOADERRORFILE }, "go to error jump to error error line parse error" },
  { 0,                  ppMessages, pkGroup, "Text" },
  { pcPaneFontText,     ppMessages, pkText, "", NULL, pfNone },
  { pcPaneFont,         ppMessages, pkButton, "&Font ...", "Font of the messages", pfMessages, "Messages/Font|Messages/FontSize", 0, 0, NULL, { 0 },
    "message font output font size letters", NULL, prBeside },
  { pcPaneEditorFont,   ppMessages, pkButton, "The &Editor's Font", "Font of the messages: the editor's font", pfNone, NULL, 0, 0, NULL, { 0 },
    "message font reset", NULL, prBeside },
  { pcPaneWrap,         ppMessages, pkCheck, "&Wrap long lines", "Wrap long lines of the messages", pfMessages, "Messages/Wrap", 0, 1, NULL, { 0 },
    "message wrap" },
  { pcPaneIndent,       ppMessages, pkNumber, "&Indent per level", "Indent of the messages per level", pfMessages, "Messages/Indent", 0, 8, NULL,
    { 0 }, "blocks" },
  { pcPaneWrapAt,       ppMessages, pkNumber, "Wrap at &column (0 = window edge)", "Wrap the messages at column", pfMessages, "Messages/WrapWidth",
    0, 1000, NULL, { 0 }, "width", NULL, prWhenDone },
  { pcPaneHeight,       ppMessages, pkNumber, "&Height of the message pane under the editor", NULL, pfEditor, "Editor/SmallMessageWindowSize", 24, 2000,
    NULL, { 0 }, "size of the pane", NULL, prWhenDone },
  { 0,                  ppMessages, pkGroup, "Colors and weight" },
  { pcPaneColors,       ppMessages, pkPart, "Own color and weight for each kind of message", NULL, pfMessages,
    "Messages/Colour*|Messages/Weight*|Messages/HeaderWeight|Messages/HeaderColour", 0, 0, NULL, { 0 },
    "warning color message colors error debug orange bold" },
  { 0,                  ppMessages, pkGroup, "Blocks that are open at first" },
  { pcPaneBlocks,       ppMessages, pkPart, "Blocks of messages that are open at first", NULL, pfMessages, "Messages/Open*", 0, 0, NULL, { 0 },
    "blocks fold statistics start-up text warnings" },
  { pcPaneRemember,     ppMessages, pkCheck, "&Remember the state I last gave each kind of block", NULL, pfMessages, "Messages/RememberStates", 0, 1,
    NULL, { 0 }, "blocks fold" },
  { 0,                  ppMessages, pkGroup, "History" },
  { pcPaneLines,        ppMessages, pkNumber, "&Lines kept", "Lines of messages kept", pfMessages, "Messages/MaxLines", 1000, 5000000, NULL, { 0 },
    "history limit memory", NULL, prWhenDone },

  { 0,                  ppInclude, pkGroup, "Scenes find include files, pictures and fonts in these folders" },
  { pcIncludeFolders,   ppInclude, pkPart, "Folders for include files, pictures and fonts", NULL, pfNone, NULL, 0, 0, NULL, { 0 },
    "library path povray.ini directory" },
  { 0,                  ppInclude, pkGroup, "The program's own folder" },
  { pcOwnInclude,       ppInclude, pkCheck, "Always &search the program's own include folder too", NULL, pfProgram, "General/AutoAppendPaths", 0, 1,
    NULL, { 0 }, "standard include append", "Its files come before those that are built into the program, such as colors.inc." },

  { 0,                  ppPermissions, pkGroup, "Files a scene may read and write" },
  { pcRestrictions,     ppPermissions, pkRadio, "Files a scene may read and write", NULL, pfCommand, "Scripting/IO Restrictions", 0, 2,
    "&Everywhere|Read everywhere, &write only in the permitted folders|&Read and write only in the permitted folders",
    { CM_IO_NO_RESTRICTIONS, CM_IO_RESTRICT_WRITE, CM_IO_RESTRICT_READWRITE }, "security file access restrictions write protect sandbox" },
  { pcPermitted,        ppPermissions, pkPart, "Permitted folders", NULL, pfNone, NULL, 0, 0, NULL, { 0 },
    "allow folder directory write save picture elsewhere security" },
  { 0,                  ppPermissions, pkGroup, "Programs and camera" },
  { pcShellOuts,        ppPermissions, pkCheck, "Scenes may start other &programs", NULL, pfToggle, "Scripting/NoShellOuts", 0, 1, NULL,
    { CM_NO_SHELLOUTS }, "security external programs shellout run commands", NULL, prInverted },
  { pcCameraAllowed,    ppPermissions, pkCheck, "Scenes may use a &camera (webcam)", NULL, pfToggle, "RTR/AllowVideoCapture", 0, 1, NULL,
    { CM_ALLOWVIDEOCAPTURE }, "webcam video capture security privacy" },
  { pcCamera,           ppPermissions, pkCombo, "Ca&mera", NULL, pfProgram, "RTR/VideoSource", 0, 0, NULL, { 0 }, "webcam video source" },

  { 0,                  ppTools, pkGroup, "Extensions" },
  { pcExtensions,       ppTools, pkCheck, "&Use extensions", NULL, pfToggle, "GUIExtensions/UseExtensions", 0, 1, NULL, { CM_USEEXTENSIONS }, "",
    "Extensions are loaded when POV-Ray starts. If this was off then, it counts from the next start." },
  { pcExtensionList,    ppTools, pkPart, "Extensions that are loaded", NULL, pfNone, NULL, 0, 0, NULL, { 0 }, "plug-in plugin add-on dll" },
  { 0,                  ppTools, pkGroup, "Tools" },
  { pcToolList,         ppTools, pkButton, "Edit the List of &Tools ...", NULL, pfNone, NULL, 0, 0, NULL, { 0 }, "pvtools.ini external program add",
    "The file pvtools.ini opens in the editor, and this window closes." },
  { pcToolsPrint,       ppTools, pkCheck, "Only &print the commands of tools, for testing", NULL, pfProgram, "General/PrintToolCommands", 0, 1, NULL, { 0 },
    "debug dry run",
    "The command stands in the message pane, and the tool does not run." },
} ;

const int               PrefRowCount = sizeof (PrefRows) / sizeof (PrefRows [0]) ;

namespace
{

// the parts: the dialogs of pvengine.rc that stand within a page
const struct
{
  int                   Id ;
  int                   Dialog ;
}                       Parts [] =
{
  { pcKeys,             IDD_PREFSKEYS },
  { pcColors,           IDD_PREFSCOLORS },
  { pcMacros,           IDD_PREFSMACROS },
  { pcPaneColors,       IDD_PREFSPANECOLORS },
  { pcPaneBlocks,       IDD_PREFSPANEBLOCKS },
  { pcIncludeFolders,   IDD_PREFSINCLUDE },
  { pcPermitted,        IDD_PREFSPERMITTED },
  { pcExtensionList,    IDD_PREFSEXTENSIONS },
} ;

// what the help calls the subject of each page
const char              *HelpKeywords [ppCount] =
{
  "Options Menu", "Options Menu", "Options Menu",
  "Editor Menu", "Editor Menu", "Editor Menu", "File Menu", "Editor Menu", "File Menu",
  "Render Menu", "sounds", "Render Window", "Render Window", "Options Menu", "Options Menu", "Options Menu",
  "Tools Menu"
} ;

}

std::string PrefPageName (int Page)
{
  return (CommandName (CM_FIRSTPREFSPAGE + Page)) ;
}

const char *PrefPageWords (int Page)
{
  return (CommandWords (CM_FIRSTPREFSPAGE + Page)) ;
}

const char *PrefPageHelp (int Page)
{
  return (Page >= 0 && Page < ppCount ? HelpKeywords [Page] : "") ;
}

int PrefPartDialog (int Id)
{
  for (const auto &part : Parts)
    if (part.Id == Id)
      return (part.Dialog) ;
  return (0) ;
}

int PrefRowOf (int Id)
{
  if (Id >= pcFirst + PrefExtraOffset && Id <= pcLast + PrefExtraOffset)
    Id -= PrefExtraOffset ;
  else if (Id >= pcFirst + PrefLabelOffset && Id <= pcLast + PrefLabelOffset)
    Id -= PrefLabelOffset ;
  if (Id <= 0)
    return (-1) ;
  for (int i = 0 ; i < PrefRowCount ; i++)
    if (PrefRows [i].Id != 0 && Id >= PrefRows [i].Id && Id < PrefRows [i].Id + PrefControls (PrefRows [i]))
      return (i) ;
  return (-1) ;
}

int PrefRowOfCommand (int Command)
{
  if (Command <= 0)
    return (-1) ;
  for (int i = 0 ; i < PrefRowCount ; i++)
    for (int command : PrefRows [i].Commands)
      if (command == Command)
        return (i) ;
  return (-1) ;
}

int PrefFirstRow (int Page)
{
  int row = 0 ;

  while (row < PrefRowCount && PrefRows [row].Page < Page)
    row++ ;
  return (row) ;
}

int PrefControls (const PrefRow &Row)
{
  return (Row.Kind == pkRadio ? (int) PrefSplit (Row.Choices).size () : Row.Kind == pkPlaces ? Row.High + 1 : 1) ;
}

std::string PrefPlain (const char *Text)
{
  std::string plain ;

  for (const char *s = Text != NULL ? Text : "" ; *s != '\0' ; s++)
  {
    if (*s == '&' && *++s == '\0')
      break ;
    plain += *s ;
  }
  return (plain) ;
}

std::string PrefName (const PrefRow &Row)
{
  std::string name = Row.Name != NULL ? Row.Name : PrefPlain (Row.Label) ;

  if (name.size () > 4 && name.compare (name.size () - 4, 4, " ...") == 0)
    name.erase (name.size () - 4) ;
  return (name) ;
}

std::vector<std::string> PrefSplit (const char *Text)
{
  std::vector<std::string> parts ;

  if (Text == NULL || *Text == '\0')
    return (parts) ;
  for (const char *s = Text ; ; )
  {
    const char *end = strchr (s, '|') ;
    if (end == NULL)
    {
      parts.push_back (s) ;
      return (parts) ;
    }
    parts.push_back (std::string (s, end)) ;
    s = end + 1 ;
  }
}

bool PrefHoldsKey (const PrefRow &Row, const std::string &Key)
{
  for (const std::string &value : PrefSplit (Row.Value))
  {
    size_t length = value.size () ;
    if (value [length - 1] == '*' ? Key.compare (0, length - 1, value, 0, length - 1) == 0 : Key == value)
      return (true) ;
  }
  return (false) ;
}

bool PrefNumber (const char *Text, int Low, int High, int *Value)
{
  char                  *end ;
  long                  value ;

  while (*Text == ' ')
    Text++ ;
  value = strtol (Text, &end, 10) ;
  if (end == Text)
    return (false) ;
  while (*end == ' ')
    end++ ;
  if (*end != '\0' || value < Low || value > High)
    return (false) ;
  *Value = (int) value ;
  return (true) ;
}

}
