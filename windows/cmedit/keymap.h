//******************************************************************************
///
/// @file windows/cmedit/keymap.h
///
/// Editor commands, key bindings (pvedit-keys.ini), the Key Bindings dialog and
/// keystroke macros (pvedit-macros.ini).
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

#ifndef __KEYMAP_H__
#define __KEYMAP_H__

#include <string>
#include <vector>

class CScintilla ;
struct SCNotification ;

//------------------------------------------------------------------------------------------------------------------------
// local actions: commands that run in cmedit itself rather than being posted to the main window or given to Scintilla.
// Every id from ID_FIRSTLOCAL up is local (KeyMapRows counts them as such).

#define ID_FIRSTLOCAL         0xff00
#define ID_CODELIST           0xffff
#define ID_FINDPREV           0xfffe
#define ID_FINDNEXTWORD       0xfffd
#define ID_FINDPREVWORD       0xfffc
#define ID_LINEOPENABOVE      0xfffb
#define ID_SELECTLINE         0xfffa
#define ID_SCROLLLEFT         0xfff9
#define ID_SCROLLRIGHT        0xfff8
#define ID_SENTENCECUT        0xfff7
#define ID_RECORDMACRO        0xfff6
#define ID_REPEATCOUNT        0xfff5
#define ID_KEYWORDEXPAND      0xfff4
#define ID_KEYWORDEXPANDBACK  0xfff3

// the new menu commands CM_KEYBINDINGS and CM_PLAYLASTMACRO are in resource.h

// every command of the main window (CM_*, resource.h) has this number or a higher one; CodeMax's (CODEMAX_CMD_*) are below it
#define CM_FIRSTCOMMAND       1000

//------------------------------------------------------------------------------------------------------------------------
// the command table

enum EditCmdCategory { ccFile, ccEdit, ccSearch, ccNavigate, ccSelect, ccBookmarks, ccView, ccMacros, ccWindow, ccMainWindow, ccCount } ;

typedef struct
{
  const char  *Name ;             // stable name used in the files: "LineDuplicate", "FindNext"
  const char  *Label ;            // shown in the dialog: "Duplicate line"
  BYTE        Category ;          // EditCmdCategory
  BYTE        Macro ;             // 1: a host command a macro may record as a "Cmd" step
  WORD        MenuCmd ;           // CM_* id whose menu entry shows the first key, besides Post's; 0 = none
  WORD        Post ;              // WM_COMMAND id posted to the main window, or an ID_* local action; 0 = see Sci
  int         Sci ;               // SCI_* command (SCI_ASSIGNCMDKEY); 0 = none
  const char  *DefaultKeys ;      // "Ctrl+F, Alt+F3"; "" = no default key
} EditCommand ;

typedef struct
{
  BYTE        Mods ;              // HOTKEYF_CONTROL / HOTKEYF_SHIFT / HOTKEYF_ALT
  UINT        Vk ;
  int         Command ;           // index into EditCommands
} KeyBinding ;

typedef struct
{
  BYTE        Mods ;
  UINT        Vk ;
  const char  *Text ;             // what the main window does with it
} ReservedKey ;

typedef std::vector<KeyBinding> KeyMapVector ;

extern const EditCommand        EditCommands [] ;
extern const int                EditCommandCount ;
extern const char               *EditCategoryNames [] ;
extern KeyMapVector             ActiveKeys ;
extern KeyMapVector             DefaultKeys ;
extern std::vector<std::string> KeymapProblems ;
extern int                      HostActionDepth ;

// raised around every host action, so the Scintilla messages it sends are not recorded in a macro
struct HostAction
{
  HostAction () { HostActionDepth++ ; }
  ~HostAction () { HostActionDepth-- ; }
} ;

// key strings: "Ctrl+Alt+Shift+F3", "Ctrl+]", "Ctrl+Comma", "NumPlus", "VK_E2"
bool KeyFromString (const char *Text, BYTE *Mods, UINT *Vk) ;
std::string KeyToString (BYTE Mods, UINT Vk) ;
std::string KeysForCommand (const KeyMapVector &Map, int Command) ;    // "Ctrl+F, Alt+F3"
std::string MenuKeyText (int Id) ;                                     // the key a menu shows behind a CM_* id: "Ctrl+F"
int FindCommandByName (const char *Name) ;                             // -1 if unknown
int FindCommandBySci (int Sci) ;
int FindCommandByPost (WORD Post) ;
int FindKey (const KeyMapVector &Map, BYTE Mods, UINT Vk) ;            // index into Map, -1 if unbound
bool IsPrintableKey (UINT Vk) ;                                        // a key that types a character
bool IsModifierKey (UINT Vk) ;
int SciKeyFromVk (UINT Vk) ;                                           // the key code Scintilla's key map uses (SCK_*)
bool SciKeyDirect (UINT Vk) ;                                          // false: Scintilla cannot tell the key apart
bool SameKeys (const KeyMapVector &a, const KeyMapVector &b, int Command) ;

enum { kvOk, kvPrintable, kvAltGr, kvSystem } ;
int KeyValidity (BYTE Mods, UINT Vk) ;

// Whether a key that goes down now types a character because AltGr is held. Windows reports AltGr as Ctrl and Alt, but such a key is no
// command, whatever is bound to it with Ctrl+Alt: on a Czech or Hungarian keyboard AltGr+B is "{". With Ctrl and the left Alt key it is the
// command there too.
extern "C" bool TypedWithAltGr (UINT Vk) ;
bool KeyboardTypes (UINT Vk) ;                                         // a character, with AltGr (and Shift, if that is held), on the keyboard in use
extern bool                     (*AltGrTypes) (UINT Vk) ;              // KeyboardTypes; a test has a keyboard of its own here

// keys Windows needs (Alt+F4, Alt+Space, F10 ...) are refused outright
extern const ReservedKey        SystemKeys [] ;
extern const int                SystemKeyCount ;
int FindSystemKey (BYTE Mods, UINT Vk) ;                               // index into SystemKeys, -1 if not one

// Alt + a letter that opens a menu of the menu bar shown while an editor is current. Such a key may
// be bound, but only after a warning. The letters and the names of the menus ("FFile\nEEdit\n...") are taken from the menu
// bar at start-up (CreateTabWindow).
std::string MenuBarMnemonics (HMENU Bar) ;                             // "FFile\nEEdit\n": letter, then the name without '&'
void KeymapSetMenuBar (const std::string &Mnemonics) ;
std::string MenuForMnemonic (BYTE Mods, UINT Vk) ;                     // "Edit" if Alt(+Shift)+E opens the Edit menu, else ""

// Key sets: the defaults that the lines of pvedit-keys.ini are measured against ("Base=" in [Keys]; missing: classic)
enum { ksClassic, ksStandard, ksNotepadPlusPlus, ksCount } ;

typedef struct
{
  const char  *Name ;             // in the file: "classic"
  const char  *Label ;            // shown: "Classic POV-Ray"
} KeySetName ;

extern const KeySetName         KeySetNames [ksCount] ;
extern int                      KeySetActive ;

int FindKeySet (const char *Name) ;                                    // -1 if unknown
std::string KeySetDefaultKeys (int Set, int Command) ;                 // the set's key string for a command
void KeymapSetDefaultsFor (int Set, KeyMapVector &Map) ;
bool IsMainWindowCommand (int Command) ;                               // its keys are main-window accelerators
int KeymapOwnChanges (void) ;                                          // commands whose keys differ from the set's

// A key pressed in a window that stays open beside the main one (the file queue, the settings of the picture behind the
// text): the command of the main window it stands for there, or 0 when the key is that window's own. Handed on are the
// commands for files, for searching, for going to a place, for bookmarks, for the view and for the tabs. What changes the
// text or selects in it is not: it belongs to where the text is, and a field in that window needs the same keys itself.
WORD KeyBeside (const KeyMapVector &Map, BYTE Mods, UINT Vk) ;

bool KeymapChangeSet (int Set, bool KeepOwnChanges) ;                  // saved and applied
std::string KeySetDifferences (int From, int To) ;                     // one line per command, CR LF between them

// a key without Ctrl or Alt that is not a function key, for a main-window command: refused (it would be taken from every
// field and from the editor)
bool MainWindowPlainKey (int Command, BYTE Mods, UINT Vk) ;

// first start: the key set to use when the keys file does not name one, and the import of the old editor's keys
void KeymapStartup (void) ;                                            // at start-up, in place of KeymapLoad
bool KeySetQuestionDue (void) ;
void KeySetAnswer (int Set) ;                                          // the answer to the question: saved and applied
int ShowKeySetQuestion (HWND Parent) ;                                 // keydialog.cpp: ksClassic or ksStandard

// CodeMax's KeyBindings registry value (the editor before Scintilla): one byte version (1), a DWORD count, then 18-byte
// records: WORD command, BYTE modifiers, 3 pad bytes, DWORD key, then the second keystroke the same way
typedef struct
{
  WORD        Cmd ;
  BYTE        Mods1 ;
  UINT        Vk1 ;
  BYTE        Mods2 ;
  UINT        Vk2 ;
} CodeMaxBinding ;

bool DecodeCodeMaxKeys (const std::string &Blob, std::vector<CodeMaxBinding> &Out, std::string *Why) ;
bool CodeMaxKeysUnaltered (const std::vector<CodeMaxBinding> &Keys) ;
// the classic map with the old keys' differences from CodeMax's defaults; Skipped names each one not carried over
int ImportCodeMaxKeys (const std::vector<CodeMaxBinding> &Keys, KeyMapVector &Map, std::vector<std::string> &Skipped) ;

// pvedit-keys.ini
void KeymapSetDefaults (KeyMapVector &Map) ;                           // the active set's
void KeymapParse (const char *Section, KeyMapVector &Map, std::vector<std::string> &Problems) ;   // GetPrivateProfileSection text
void KeymapLoad (void) ;
bool KeymapSave (const KeyMapVector &Map) ;
bool KeymapChange (const KeyMapVector &Map) ;                          // saved, read back and applied; not saved: applied all the same
void KeymapApply (void) ;
bool KeymapCreateFile (void) ;                                         // the comment header, if the file is missing
void EditConfigFileSaved (const char *Path) ;
std::string KeysFileName (void) ;
std::string MacrosFileName (void) ;

// Key Bindings dialog (keydialog.cpp); the logic works on a copy of ActiveKeys and is reachable from tests
typedef struct
{
  BYTE        Mods ;
  UINT        Vk ;
  bool        Have ;
  bool        Types ;               // with AltGr it types a character, so no command would ever get it
} CaptureState ;

LRESULT CaptureKeyMessage (CaptureState *s, UINT Message, WPARAM wParam, LPARAM lParam) ;
std::vector<int> KeyDialogRows (const KeyMapVector &Map, const char *Filter) ;   // command indices, sorted
std::string KeyDialogStatus (const KeyMapVector &Map, int Command, const CaptureState &c) ;
enum { kaAdded, kaNeedsMove, kaRefusedPrintable, kaAlready, kaNothing, kaRefusedSystem, kaNeedsMenuKeyConfirm, kaRefusedPlain } ;
// TakeMenuKey: the user has agreed that an Alt + menu letter key may take that menu's key in the editor
int KeyDialogAssign (KeyMapVector &Map, int Command, BYTE Mods, UINT Vk, bool Move, bool TakeMenuKey = false) ;
void KeyDialogRemove (KeyMapVector &Map, int Command, BYTE Mods, UINT Vk) ;
void KeyDialogResetCommand (KeyMapVector &Map, int Command) ;
// the list of all commands with their keys, a part of the page Keyboard of the Preferences (keydialog.cpp)
INT_PTR CALLBACK KeyPageProc (HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) ;
void KeyPageRestoreDefaults (void) ;                                  // every key back to its default, saved and applied
void KeyPageSelectCommand (int Command) ;                             // the page shows Command, ready for a new key

//------------------------------------------------------------------------------------------------------------------------
// keystroke macros (macros.cpp)

#define MACRO_SLOTS           10
#define MACRO_LAST            10          // index of the last recording in Macros []
#define MACRO_NAME_MAX        60          // the longest macro name, typed or read from pvedit-macros.ini

enum { msSci, msText, msCmd, msFind, msReplace } ;
enum { mfCase = 1, mfWord = 2, mfRegExp = 4, mfUp = 8, mfAll = 16 } ;

typedef struct
{
  int         Kind ;
  int         Command ;           // msSci, msCmd: index into EditCommands
  std::string Text ;              // msText: document bytes; msFind, msReplace: what to find (system code page)
  std::string With ;              // msReplace
  int         Flags ;             // msFind, msReplace: mf*
} MacroStep ;

typedef std::vector<MacroStep> Macro ;

extern Macro                    Macros [MACRO_SLOTS + 1] ;
extern std::string              MacroNames [MACRO_SLOTS + 1] ;
extern std::vector<std::string> MacroProblems ;
extern int                      MacroRepeatCount ;

void MacroStartRecording (CScintilla *e) ;
void MacroStopRecording (bool AskToSave) ;
void MacroToggleRecording (void) ;
bool MacroIsRecording (void) ;
bool MacroIsPlaying (void) ;
void MacroEditorChanged (CScintilla *Current) ;      // tab change: stops a recording made in another editor
void MacroEditorClosing (CScintilla *e) ;
void MacroRecordNotify (CScintilla *e, const SCNotification *scn) ;
void MacroRecordCommand (int Command) ;
void MacroRecordFind (bool Replace, bool All, bool Up, const std::string &What, const std::string &With, int Flags) ;
void MacroNoteUndo (void) ;
bool MacroChanges (const Macro &m) ;                 // whether a step of it changes the text
bool MacroPlay (CScintilla *e, const Macro &m, int Times) ;
bool MacroPlaySlot (int Slot) ;
void MacroSetRepeatCount (void) ;
void MacrosLoad (void) ;
bool MacrosSave (int Slot) ;
std::string MacroStepToString (const MacroStep &s) ;
bool MacroStepFromString (const char *Text, MacroStep *s, std::string *Problem) ;
std::string MacroMenuText (int Slot) ;
void MacroUpdateMenu (void) ;
bool ShowSaveMacroDialog (int *Slot, std::string *Name) ;

// HandleCommand runs inside one of these: a whitelisted command is recorded once, and what it sends to Scintilla is not
class MacroCommandScope
{
public:
  MacroCommandScope (WORD Id) ;
  ~MacroCommandScope () ;
} ;

#endif
