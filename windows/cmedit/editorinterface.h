//******************************************************************************
///
/// @file windows/cmedit/editorinterface.h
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

#ifndef __EDITORINTERFACE_H__
#define __EDITORINTERFACE_H__

#include <string>
#include <vector>
#include "builtin.h"

extern "C" HWND CreateTabWindow (HWND mainWindow, HWND StatusWindow, const char *BinariesPath, const char *DocumentsPath) ;
extern "C" void SetWindowPosition (int x, int y, int w, int h) ;
extern "C" void SetMessageWindow (HWND MsgWindow) ;
extern "C" void RestoreState (int RestoreFiles) ;
extern "C" void SaveState (void) ;
extern "C" bool SelectFile (const char *FileName) ;
extern "C" bool ShowBuiltinFile (const char *Name) ;
extern "C" bool ShowParseError (char *FileName, char *Message, int Line, int Col) ;
extern "C" bool GotoFilePosition (const char *FileName, int Line, int Col) ;
// the message pane's settings and commands (msgoptions.cpp)
struct MessagePaneStyle ;
struct MessageHost ;
extern "C" int GetMessageMaxLines (void) ;
extern "C" void GetMessageLook (MessagePaneStyle *Style) ;
extern "C" void SetMessageHost (const MessageHost *Host) ;
extern "C" void SaveMessageBlocks (void) ;
extern "C" bool MessageOldFontPending (void) ;
extern "C" void CarryOverMessageFont (const char *Face, int SizeCenti, bool IsDefault) ;
extern "C" bool MessagePaneKey (UINT Vk) ;
void MessageLookChanged (void) ;                  // the editor's colour scheme or font changed: the pane follows
bool MessagePaneIsTarget (void) ;                 // the commands below act on the pane (it has the focus)
bool MessagePaneCommand (WORD Id) ;               // one of them, if the pane is the target; true if it was
extern "C" void MessagePaneFindDialog (void) ;    // cscintilla.cpp: the Find dialog, searching the pane
extern "C" void MessagePaneFindNext (bool Reverse) ;
extern "C" bool BrowseFile (bool CreateNewWindow) ;
int OpenChosenFiles (const char *Names, int First) ;    // BrowseFile, after its dialog
extern "C" bool LoadFile (char *FileName) ;
extern "C" bool ExternalLoadFile (char *ParamString) ;
extern "C" bool CloseFile (char *FileName) ;
extern "C" bool SaveFile (char *FileName) ;
extern "C" DWORD GetTab (void) ;
extern "C" DWORD GetFlags (void) ;
extern "C" char *GetFilename (void) ;
extern "C" void NextTab (bool Forward) ;
extern "C" bool CanClose (bool AllFiles) ;
extern "C" bool SaveModified (char *FileName) ;
extern "C" bool ShowMessages (bool on) ;
// what CanClose asks about: the names of the files whose text is not saved. True: it does not ask, but says no, because a window for the
// name of a file is open
extern "C" bool UnsavedFiles (std::vector<std::string> *Names) ;
extern "C" void SetNotifyBase (HWND WindowHandle, int MessageBase) ;
extern "C" void UpdateMenus (HMENU MenuHandle) ;
extern "C" void GetContextHelp (void) ;
extern "C" void SetTabFocus (void) ;
extern "C" bool PassOnMessage (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, DWORD *rVal) ;
extern "C" void SetKeywords (LPCSTR SDLKeywordList, LPCSTR INIKeywords) ;
extern "C" const char **GetWindowList (void);

void PutStatusMessage (LPCSTR Message) ;
void debug (char *format, ...) ;
void TabIndexChanged (void) ;
void ShowMessage (LPCSTR str, int type = 0) ;
void ShowErrorMessage (CStdString Title, const char *Msg, int ErrorCode = 0) ;
void GetFileTimeFromDisk (LPCSTR Filename, FILETIME& time) ;
bool FileExists (LPCSTR FileName) ;                // on the disk, or built into the program

// Before another text is written to a file: what the file has moves aside, to <name>.bak, in place of an older backup. After
// bkFailed (GetLastError has the reason) and bkReadOnly both files are as they were. MoveFromBackup brings it back, in place of
// what has been written since.
enum TBackup { bkNoFile, bkMoved, bkReadOnly, bkFailed } ;
TBackup MoveToBackup (LPCSTR FileName) ;
bool MoveFromBackup (LPCSTR FileName) ;

bool MakeFileNames (EditTagStruct *t, LPCSTR str) ;          // false: it is too long, NameTooLongText says so
std::string NameTooLongText (LPCSTR Name) ;

// The file that a name from the "Save As" dialog stands for (Name): one without an ending gets that of the file type that
// was chosen there (Filter, from 1), and a point at its end, which says that it has none, goes. snAsk: the ending was
// added and there is such a file, which the dialog could not know. snTooLong: with its folder it has too many characters.
enum TSaveName { snSave, snAsk, snTooLong } ;
TSaveName FinishSaveName (const std::string &Typed, int Filter, std::string &Name) ;
CStdString GetFilePath (LPCSTR str) ;
CStdString GetFileExt (LPCSTR str) ;
bool ContainsWords (CStdString Text, CStdString Words) ;    // a filter: every word of Words, in any order and letter case
CStdString GetFullPath (LPCSTR str) ;
CStdString GetBaseName (LPCSTR str) ;
CStdString GetFileNameNoExt (LPCSTR str) ;
CStdString FixPath (CStdString Name) ;
CStdString UnquotePath (CStdString Name) ;
int GetFileLength (LPCSTR FileName) ;
void AddToRecent (LPCSTR FileName) ;
void UpdateRecent (void) ;
void ShiftTab(bool left, int index);
CCodeMax *CreateNewEditor (const char *FileName, bool ReadOnly, bool Show, bool IgnoreMissing) ;
bool CopyTextToClipboard (CStdString str) ;
bool CloseAll (CCodeMax *except = NULL) ;
bool CloseFile (char *FileName) ;
bool SaveAllFiles (bool Asked) ;
void ShowMessagePane (void) ;
void ToggleMessagePane (void) ;
CCodeMax *FindEditor (LPCSTR FileName) ;
void InsertTab (LPCSTR title) ;
void DeleteTab (int index) ;
void SetWindowPosition (void) ;

// the folder of the editor's own configuration files, and a file in it
extern CStdString EditIniDir ;
CStdString EditIniFile (const char *Name) ;
void ReloadEditorSettings (void) ;                 // pvedit.ini saved from the editor: read and apply it again
bool EditIniIsSettingsFile (const char *Path) ;    // Path names pvedit.ini

// notices the user should see without a message box. The status text is shown at once and, if the status bar's
// message part is later found empty, shown again (on the 250 ms timer) until the first key press in an
// editor; the detail lines go to the message window (through NotifyEditorMessage) on the first timer tick, so they
// come after pvengine's start-up banner.
void EditNotice (const char *Status, const std::vector<std::string> &Details) ;
void EditNoticeKeyPressed (void) ;
void EditNoticeTimer (void) ;                         // PassOnMessage (WM_TIMER)
void EditMessageLine (const char *Text) ;             // one line to the message window, now
void EditMessageLineLater (const char *Text) ;       // a line for the message window, when it can take one
// A settings file of the editor could not be written: said once per file per run (status bar and message window).
// Returns true if this call reported it.
bool EditReportWriteFailure (const char *File) ;
bool EditFileWritable (const char *File) ;            // false: it exists and cannot be opened for writing
void EditCheckSettingsFilesWritable (void) ;          // at start-up: pvedit.ini, pvedit-keys.ini, pvedit-macros.ini
void EditResetWriteFailures (void) ;                  // for tests: forget which files were reported
void EditQuietOpenErrors (bool Quiet) ;               // an unattended start's files: an open error is a notice, no box

// The Insert menu shows the files of a folder. A thread watches the folder and notes here that something in it was added,
// removed or renamed; the menu and the list of its files are built again on the program's own thread, by RefreshInsertMenu
// (on the 250 ms timer). It returns false if there was nothing to do, or if a menu is open.
extern volatile LONG InsertMenuStale ;
bool RefreshInsertMenu (void) ;

// the editor tabs. Tab 0 is the Messages tab; file tab i + 1 shows Editors [i].
bool MoveEditorTab (int FromTab, int ToTab) ;         // tab indices; false if not a move between file tabs
void SetMultiLineTabs (bool MultiLine) ;
bool GetMultiLineTabs (void) ;

// What is done about a file when the program comes to the front (CheckReload). Setting is AutoReload: 0 never, 1 ask, 2
// always. Known is the time the file had when its text was read or saved, OnDisk the one it has; zero is a file that
// cannot be opened. A text with changes that are not saved is replaced only after a question, whatever the setting.
enum TReloadStep { rlNothing, rlReload, rlAsk, rlMissing } ;
TReloadStep ReloadStep (int Setting, const FILETIME &Known, const FILETIME &OnDisk, bool Modified) ;

// the DPI the editor's own pixel constants (pane limits, divider, margin) are scaled for
int EditCurrentDpi (void) ;
extern "C" void EditorDpiChanged (int Dpi) ;      // new DPI: tab font, margins, divider, pane height, layout
extern "C" void ForwardToEditors (UINT message, WPARAM wParam, LPARAM lParam) ;   // WM_SETTINGCHANGE, WM_SYSCOLORCHANGE

// How much taller a file window would be with no message pane under the file windows, in pixels: the distance from
// its bottom to the bottom of the room the file windows share (the pane and its splitter, or the splitter alone while
// it is held at the bottom); 0 while no pane is under them
int EditUnderlayRoom (HWND Window) ;

#endif
