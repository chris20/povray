//******************************************************************************
///
/// @file windows/pvedit.cpp
///
/// This file contains editor support code.
///
/// @author Christopher J. Cason.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2021 Persistence of Vision Raytracer Pty. Ltd.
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
//*******************************************************************************

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <shellapi.h>
#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include "pvengine.h"
#include "pvedit.h"
#include "pvlibfolders.h"
#include "pvstartupfiles.h"
#include "cmedit/builtin.h"
#include "base/builtinfiles.h"
#include "parser/reservedwords.h"

// this must be the last file included
#include "syspovdebug.h"

namespace pov_frontend
{
  extern struct ProcessOptions::INI_Parser_Table RenderOptions_INI_Table[];
}

namespace povwin
{

using namespace pov_parser;

extern bool             AutoAppendPaths ;
extern bool             debugging ;
extern HWND             main_window ;

static bool             EditorInitialised ;

// cmedit is compiled into pvengine.exe: these are its entry points (cmedit/editorinterface.h, cmedit/cmedit.cpp).
extern "C"
{
  void CMEditInitialise (HINSTANCE hInst) ;
  void CMEditShutdown (void) ;
  HWND CreateTabWindow (HWND ParentWindow, HWND StatusWindow, const char *BinariesPath, const char *DocumentsPath) ;
  void SetWindowPosition (int x, int y, int w, int h) ;
  void SetMessageWindow (HWND MessageWindow) ;
  void RestoreState (int RestoreFiles) ;
  void SaveState (void) ;
  bool SelectFile (const char *FileName) ;
  bool ShowBuiltinFile (const char *Name) ;
  bool BrowseFile (bool CreateNewWindow) ;
  bool LoadFile (char *FileName) ;
  bool CloseFile (char *FileName) ;
  bool SaveFile (char *FileName) ;
  bool ExternalLoadFile (char *ParamString) ;
  DWORD GetTab (void) ;
  DWORD GetFlags (void) ;
  char *GetFilename (void) ;
  void NextTab (bool Forward) ;
  bool CanClose (bool AllFiles) ;
  bool UnsavedFiles (std::vector<std::string> *Names) ;
  bool SaveModified (char *FileName) ;
  bool ShowMessages (bool on) ;
  void SetNotifyBase (HWND WindowHandle, int MessageBase) ;
  void UpdateMenus (HMENU MenuHandle) ;
  void GetContextHelp (void) ;
  void SetTabFocus (void) ;
  bool ShowParseError (char *FileName, char *Message, int Line, int Col) ;
  bool GotoFilePosition (const char *FileName, int Line, int Col) ;
  int GetMessageMaxLines (void) ;
  void GetMessageLook (MessagePaneStyle *Style) ;
  void SetMessageHost (const MessageHost *Host) ;
  void SaveMessageBlocks (void) ;
  bool MessageOldFontPending (void) ;
  void CarryOverMessageFont (const char *Face, int SizeCenti, bool IsDefault) ;
  bool MessagePaneKey (UINT Vk) ;
  void MessagePaneFindDialog (void) ;
  void MessagePaneFindNext (bool Reverse) ;
  bool PassOnMessage (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, DWORD *rVal) ;
  void SetKeywords (LPCSTR SDLKeywordList, LPCSTR INIKeywords) ;
  const char **GetWindowList (void) ;
  void SetInheritVersions (const char * const *Versions) ;
  void SetUnwantedFiles (const std::vector<std::string> &Files) ;
  void SetLibraryFolders (std::vector<std::string> (*Folders) (const std::string &IniFile)) ;
  void EditorDpiChanged (int Dpi) ;
  void ForwardToEditors (UINT message, WPARAM wParam, LPARAM lParam) ;
  void SetSettingsFolder (const char *Folder, bool NoEarlierInstallation, bool MayCreate) ;
  HACCEL GetAccelerators (void) ;
  const char *GetMenuKeyText (int Id) ;
  void AskKeySet (void) ;
  bool BesideKey (UINT Vk) ;
  bool TypedWithAltGr (UINT Vk) ;
}

void EditInitialise (HINSTANCE hInst)
{
  if (EditorInitialised)
    return ;
  CMEditInitialise (hInst) ;
  EditorInitialised = true ;
}

// TODO FIXME - This is almost identical to Parser::Get_Reserved_Words() in parser/parser_tokenizer.cpp.
char *Get_Reserved_Words (const char *additional_words)
{
  int length = 0 ;
  int i ;

  for (i = 0; Reserved_Words[i].Token_Number != TOKEN_COUNT; i++)
  {
    if (!isalpha (Reserved_Words [i].Token_Name [0]))
      continue ;
    if (strchr (Reserved_Words [i].Token_Name, ' ') != NULL)
      continue ;
    length += (int)strlen (Reserved_Words[i].Token_Name) + 1 ;
  }

  length += (int)strlen (additional_words) + 2;

  char *result = (char *) malloc (++length) ;
  strcpy (result, additional_words) ;
  strcat (result, "#\n");
  char *s = result + strlen (additional_words) + 2;

  for (i = 0; Reserved_Words[i].Token_Number != TOKEN_COUNT; i++)
  {
    if (!isalpha (Reserved_Words [i].Token_Name [0]))
      continue ;
    if (strchr (Reserved_Words [i].Token_Name, ' ') != NULL)
      continue ;
    s += sprintf (s, "%s\n", Reserved_Words[i].Token_Name) ;
  }
  *--s = '\0' ;

  return (result) ;
}

char *Get_INI_Keywords(void)
{
  int length = 0 ;

  for (struct pov_frontend::ProcessOptions::INI_Parser_Table *op = pov_frontend::RenderOptions_INI_Table; op->keyword != NULL; op++)
    length += strlen(op->keyword) + 1;
  char *result = (char *) malloc (++length) ;
  char *s = result;
  for (struct pov_frontend::ProcessOptions::INI_Parser_Table *op = pov_frontend::RenderOptions_INI_Table; op->keyword != NULL; op++)
    s += sprintf (s, "%s\n", op->keyword) ;
  *--s = '\0' ;
  return (result) ;
}

char *Get_User_Keywords(const char *DocumentsPath)
{
  char        str[_MAX_PATH];
  char        *s;
  FILE        *f;
  string      result;

  sprintf(str, "%suser-keywords.txt", SettingsPath);
  if ((f = fopen(str, "rt")) == NULL)
    return _strdup("");
  while (fgets(str, sizeof (str), f) != NULL)
  {
    s = clean(str);
    if (*s != '\0' && *s != '#')
    {
      // don't allow any words with spaces
      if (strchr(s, ' ') != NULL)
        continue;
      result += s;
      result += '\n';
    }
  }
  fclose (f) ;
  return _strdup(result.c_str());
}

// the files that are left out when the editor takes over the lists of files of an older version: the lists of changes that
// came with it. its installer and the program itself had put changes.txt and revision.txt among the files that were open
// there, so without this they are opened again by the version that follows.
static std::vector<std::string> unwanted_files (const char *DocumentsPath)
{
#ifdef POV_RAY_HOST_VERSION
  // a development version that works in the folder and with the settings of an installed one takes the lists over as they
  // are: the files in them are that version's own
  return std::vector<std::string> () ;
#else
  std::vector<std::string>  versions ;

  for (const char **oldVer = TakenOverVersions ; *oldVer != NULL ; ++oldVer)
    versions.push_back (*oldVer) ;
  return OldChangeLists (DocumentsPath, versions, TakenOverFolders) ;
#endif
}

// what the editor asks for the files that are built into the program (cmedit/builtin.h)

static bool read_builtin_file (std::string &Name, std::string &Text)
{
  std::string           text ;

  try
  {
    std::unique_ptr<pov_base::IMemStream> stream (pov_base::OpenBuiltinFile (pov_base::ASCIItoUCS2String (Name.c_str ()))) ;
    if (stream == nullptr)
      return (false) ;
    std::string name = pov_base::UCS2toASCIIString (stream->Name ()) ;
    if (!IsTextFileName (name))
      return (false) ;
    for (int c = stream->Read_Byte () ; c != EOF ; c = stream->Read_Byte ())
      text += (char) c ;
    Name = name ;
  }
  catch (pov_base::Exception&)
  {
    // the built-in file is damaged
    return (false) ;
  }
  Text = WithWindowsLineEnds (text.data (), text.size ()) ;
  return (true) ;
}

static std::vector<std::string> list_builtin_files (void)
{
  std::vector<std::string>  names ;

  for (size_t i = 0 ; i < pov_base::kBuiltinFileCount ; i++)
    if (IsTextFileName (pov_base::kBuiltinFiles [i].name))
      names.push_back (pov_base::kBuiltinFiles [i].name) ;
  return (names) ;
}

static const BuiltinFiles builtin_files = { read_builtin_file, list_builtin_files } ;

// Where a render looks for an include file, for the editor's command that opens it: the folders that an INI file names, or, asked without a file,
// the program's own folder, which comes after them.
static std::vector<std::string> include_folders (const std::string &IniFile)
{
  if (!IniFile.empty ())
    return (LibraryFolders (IniFile)) ;
  return (std::vector<std::string> (AutoAppendPaths ? 1 : 0, std::string (DocumentsPath) + "include")) ;
}

HWND InitialiseEditor (HWND ParentWindow, HWND StatusWindow, const char *BinariesPath, const char *DocumentsPath)
{
  HWND        hwnd ;

  char *s1 = Get_User_Keywords(DocumentsPath);
  char *s2 = Get_Reserved_Words(s1) ;
  char *s3 = Get_INI_Keywords() ;
  EditSetKeywords (s2, s3) ;
  free(s1) ;
  free(s2);
  free(s3);
  // The registry key the editor may bring its settings from, once, into a settings folder that has no pvedit.ini: that
  // of the earlier version whose settings the user took over at this start. Without a take-over the registry is not
  // looked at, and the editor starts with its defaults.
  SetInheritVersions (TakenOverVersions) ;
  SetUnwantedFiles (unwanted_files (DocumentsPath)) ;
  SetBuiltinFiles (&builtin_files) ;
  SetLibraryFolders (include_folders) ;
  // the folder of its settings files; an unattended start makes neither the folder nor a file in it
  SetSettingsFolder (SettingsPath, TakenOverVersions [0] == NULL, !UnattendedStart ()) ;
  // NULL is a critical start-up error, reported by WinMain
  hwnd = CreateTabWindow (ParentWindow, StatusWindow, BinariesPath, DocumentsPath) ;
  return (hwnd) ;
}

void SetEditorPosition (int x, int y, int w, int h)
{
  SetWindowPosition (x, y, w, h) ;
}

void EditSetMessageWindow (HWND MessageWindow)
{
  SetMessageWindow (MessageWindow) ;
}

void EditRestoreState (int RestoreFiles)
{
  RestoreState (RestoreFiles) ;
}

void EditSaveState (void)
{
  // the editor's state (its open files, their places) is not written by an unattended start (/EXIT, /DEMO, /BENCHMARK)
  if (UnattendedStart ())
    return ;
  SaveState () ;
}

// shows a file that is built into the program, such as <builtin>/changes.txt, in a tab of its own. it cannot be changed
// there, but it can be saved under another name. the file must be a text.
bool EditShowBuiltinFile (const char *Path)
{
  return (EditorInitialised && ShowBuiltinFile (Path)) ;
}

bool EditSelectFile (char *FileName)
{
  return (SelectFile (FileName)) ;
}

bool EditBrowseFile (bool CreateNewWindow)
{
  return (BrowseFile (CreateNewWindow)) ;
}

// NULL means create a new, untitled, editor window.
bool EditOpenFile (char *FileName)
{
  return (LoadFile (FileName)) ;
}

// NULL means currently selected file
bool EditCloseFile (char *FileName)
{
  return (CloseFile (FileName)) ;
}

// NULL means currently selected file
bool EditSaveFile (char *FileName)
{
  return (SaveFile (FileName)) ;
}

bool EditExternalOpenFile (char *ParamString)
{
  return (ExternalLoadFile (ParamString)) ;
}

DWORD EditGetTab (void)
{
  return (GetTab ()) ;
}

DWORD EditGetFlags (void)
{
  return (GetFlags ()) ;
}

char *EditGetFilename (bool IncludeModifiedIndicator)
{
  char                  *s;
  static char           str [_MAX_PATH + 2] ;

  s = GetFilename();
  if (IncludeModifiedIndicator == false || s == NULL || *s == '\0')
    return s;
  if ((GetFlags() & EDIT_CURRENT_MODIFIED) == 0)
    return s;
  strcpy(str, s);
  strcat(str, "*");
  return str;
}

void EditNextTab (bool Forward)
{
  NextTab (Forward) ;
}

bool EditCanClose (bool AllFiles)
{
  return (CanClose (AllFiles)) ;
}

bool EditUnsavedFiles (std::vector<std::string> *Names)
{
  return (UnsavedFiles (Names)) ;
}

bool EditSaveModified (char *FileName)
{
  return (SaveModified (FileName)) ;
}

bool EditShowMessages (bool on)
{
  // return true if the caller should show the message window themselves
  return (ShowMessages (on)) ;
}

void EditUpdateMenus (HMENU MenuHandle)
{
  UpdateMenus (MenuHandle) ;
}

void EditSetFocus (void)
{
  SetTabFocus () ;
}

void EditSetNotifyBase (HWND WindowHandle, int MessageBase)
{
  SetNotifyBase (WindowHandle, MessageBase) ;
}

void EditContextHelp (void)
{
  GetContextHelp () ;
}

bool EditShowParseError (const char *FileName, const char *Message, int Line, int Col)
{
  return (ShowParseError (const_cast<char *> (FileName), const_cast<char *> (Message), Line, Col)) ;
}

// the message pane's way to a file: no error marker, Auto-Load Error File does not apply
bool EditGotoFilePosition (const char *FileName, int Line, int Col)
{
  return (GotoFilePosition (FileName, Line, Col)) ;
}

int EditGetMessageMaxLines (void)
{
  return (GetMessageMaxLines ()) ;
}

// the message pane's look from the editor's settings, over the style given
void EditGetMessageLook (MessagePaneStyle *Style)
{
  GetMessageLook (Style) ;
}

// the kinds of block whose open state is a setting, and how the host applies the settings
void EditSetMessageHost (const MessageHost *Host)
{
  SetMessageHost (Host) ;
}

// the blocks' states as they are now, to the settings file (the user changed one, with "remember" on)
void EditSaveMessageBlocks (void)
{
  SaveMessageBlocks () ;
}

// whether the old message window's font has yet to be looked at
bool EditMessageOldFontPending (void)
{
  return (MessageOldFontPending ()) ;
}

// the old message window's font: carried over to the pane once, if it was not the old default
void EditCarryOverMessageFont (const char *Face, int SizeCenti, bool IsDefault)
{
  CarryOverMessageFont (Face, SizeCenti, IsDefault) ;
}

// a key pressed in the message pane: true if it is bound to a command that acts on the pane
bool EditMessagePaneKey (UINT Vk)
{
  return (MessagePaneKey (Vk)) ;
}

void EditMessagePaneFind (void)
{
  MessagePaneFindDialog () ;
}

void EditMessagePaneFindNext (bool Reverse)
{
  MessagePaneFindNext (Reverse) ;
}

bool EditPassOnMessage (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, DWORD *rVal)
{
  return (PassOnMessage (hwnd, message, wParam, lParam, rVal)) ;
}

void EditUnload (void)
{
  if (EditorInitialised)
    CMEditShutdown () ;
  EditorInitialised = false ;
}

void EditSetKeywords (LPCSTR SDLKeywordList, LPCSTR INIKeywordList)
{
  SetKeywords (SDLKeywordList, INIKeywordList) ;
}

// the main window moved to another DPI: the editor redoes its own pixel sizes
void EditDpiChanged (int Dpi)
{
  EditorDpiChanged (Dpi) ;
}

// WM_SETTINGCHANGE and WM_SYSCOLORCHANGE, which Scintilla wants from its container
void EditForwardMessage (UINT message, WPARAM wParam, LPARAM lParam)
{
  ForwardToEditors (message, wParam, lParam) ;
}

// the main window's accelerator table: the keys of the key map's main-window commands (pvedit-keys.ini)
HACCEL EditGetAccelerators (void)
{
  return (GetAccelerators ()) ;
}

bool EditKeyIsTyped (UINT Vk)
{
  return (TypedWithAltGr (Vk)) ;
}

bool EditBesideKey (UINT Vk)
{
  return (BesideKey (Vk)) ;
}

const char *EditMenuKeyText (int Id)
{
  return (GetMenuKeyText (Id)) ;
}

// asks which key set the editor is to use, once, if the keys file does not say yet (not called for unattended runs)
void EditAskKeySet (void)
{
  AskKeySet () ;
}

const char **EditGetWindowList (void)
{
  return GetWindowList();
}

}
