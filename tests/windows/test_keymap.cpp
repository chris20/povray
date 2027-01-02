//******************************************************************************
///
/// @file tests/windows/test_keymap.cpp
///
/// Tests of the editor's key map in windows/cmedit/keymap.cpp.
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

#include "cmedit/cmedit.h"
#include "cmedit/cscintilla.h"
#include "cmedit/keymap.h"
#include "cmedit/settings.h"
#include "cmedit/editorinterface.h"
#include "resource.h"
#include "pvcommands.h"

#include <commctrl.h>
#include <stdio.h>
#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "check.h"

// What these groups rely on:
// - The rules are those written in keymap.h and keymap.cpp: the key string form (modifiers in the order Ctrl, Alt,
//   Shift, then the key, the names of pvedit-keys.ini's header), the command table and its comment (123 default keys),
//   the three key sets and the rules above KeySetDefaultKeys, the rules of KeymapParse (a line replaces the command's
//   keys, an empty value means no key, a line of unusable keys is a typo and changes nothing, a later line wins, a file
//   without a Base line keeps the main window's former keys), the dialog's rules in keydialog.cpp and the CodeMax
//   value's layout above DecodeCodeMaxKeys. The expected numbers were counted from the tables by hand and by a script
//   that reads them, not taken from what the functions return.
// - Nothing here opens an editor, a window or a dialog, reads the registry or writes it. KeymapLoad is called (it makes
//   an accelerator table, which is not a window, and reports problems through EditNotice, whose status bar and message
//   pane do not exist here), and so is KeymapChange, which finds no editor to give the keys to. KeymapChangeSet,
//   KeySetAnswer and the dialog procedures are not called: they apply the keys to editor windows or ask a question.
// - Every group that changes ActiveKeys, DefaultKeys, KeySetActive, KeymapProblems, the menu bar letters
//   (KeymapSetMenuBar), EditIniDir or EditSettingsFolder puts them back before it returns. The menu bar letters have no
//   getter: they are empty in this program (only TabIndexChanged sets them), and are set back to empty.

extern "C" HACCEL GetAccelerators (void) ;          // keymap.cpp; the program has it through pvedit.cpp

namespace
{

const BYTE C_ = HOTKEYF_CONTROL ;
const BYTE A_ = HOTKEYF_ALT ;
const BYTE S_ = HOTKEYF_SHIFT ;

// the number of rows of the command table and of keys and commands with keys in each key set, counted from
// keymap.cpp's tables (see the KeymapKeySets group)
const int CommandRows = 293 ;

//------------------------------------------------------------------------------------------------------------------------
// helpers

// modifiers and key as "CAS 72" (a letter for each modifier held, '-' for one not held), formatted here and not by the
// product
std::string ModsVk (BYTE Mods, UINT Vk)
{
  char buffer [32] ;
  sprintf (buffer, "%c%c%c%s %02X", (Mods & C_) ? 'C' : '-', (Mods & A_) ? 'A' : '-', (Mods & S_) ? 'S' : '-',
           (Mods & ~(C_ | A_ | S_)) != 0 ? "+other" : "", Vk) ;
  return (buffer) ;
}

// what KeyFromString makes of a text: "refused", or ModsVk's form
std::string Parsed (const char *Text)
{
  BYTE mods = 0 ;
  UINT vk = 0 ;
  if (!KeyFromString (Text, &mods, &vk))
    return ("refused") ;
  return (ModsVk (mods, vk)) ;
}

int Cmd (const char *Name)
{
  return (FindCommandByName (Name)) ;
}

std::string Keys (const KeyMapVector &Map, const char *Name)
{
  int c = Cmd (Name) ;
  return (c < 0 ? std::string ("(no such command)") : KeysForCommand (Map, c)) ;
}

KeyMapVector SetMap (int Set)
{
  KeyMapVector map ;
  KeymapSetDefaultsFor (Set, map) ;
  return (map) ;
}

// The first difference between two maps, ignoring their order: "" when each key is on the same command in both.
std::string MapDifference (const KeyMapVector &a, const KeyMapVector &b)
{
  if (a.size () != b.size ())
    return ("sizes " + std::to_string (a.size ()) + " and " + std::to_string (b.size ())) ;
  for (size_t i = 0 ; i < a.size () ; i++)
  {
    bool found = false ;
    for (size_t j = 0 ; j < b.size () && !found ; j++)
      found = a [i].Mods == b [j].Mods && a [i].Vk == b [j].Vk && a [i].Command == b [j].Command ;
    if (!found)
      return (KeyToString (a [i].Mods, a [i].Vk) + " on " + EditCommands [a [i].Command].Name + " only in the first") ;
  }
  return ("") ;
}

// keys that are on the map twice, as text; "" when none is
std::string Duplicates (const KeyMapVector &Map)
{
  std::string s ;
  for (size_t i = 0 ; i < Map.size () ; i++)
    for (size_t j = i + 1 ; j < Map.size () ; j++)
      if (Map [i].Mods == Map [j].Mods && Map [i].Vk == Map [j].Vk)
        s += KeyToString (Map [i].Mods, Map [i].Vk) + " (" + EditCommands [Map [i].Command].Name + ", " + EditCommands [Map [j].Command].Name + ") " ;
  return (s) ;
}

// a section as GetPrivateProfileSection gives it: each line ends in a NUL, and a NUL more ends the section
std::string SectionOf (const char * const *Lines)
{
  std::string s ;
  for (const char * const *l = Lines ; *l != NULL ; l++)
    s += std::string (*l) + std::string (1, '\0') ;
  return (s + std::string (2, '\0')) ;
}

int CountLines (const std::string &Text)
{
  if (Text.empty ())
    return (0) ;
  int n = 1 ;
  for (size_t at = Text.find ("\r\n") ; at != std::string::npos ; at = Text.find ("\r\n", at + 2))
    n++ ;
  return (n) ;
}

bool HasLine (const std::string &Text, const std::string &Line)
{
  std::string t = "\r\n" + Text + "\r\n" ;
  return (t.find ("\r\n" + Line + "\r\n") != std::string::npos) ;
}

// Every key-map global a group may change, saved when made and put back when destroyed (also on an early return).
// the command that a key of the main window's table has, 0 for none
int MainWindowCommand (BYTE Mods, WORD Vk)
{
  const HACCEL       table = GetAccelerators () ;
  std::vector<ACCEL> keys (table != NULL ? CopyAcceleratorTable (table, NULL, 0) : 0) ;
  const BYTE         wanted = FVIRTKEY | ((Mods & HOTKEYF_CONTROL) != 0 ? FCONTROL : 0) | ((Mods & HOTKEYF_ALT) != 0 ? FALT : 0) |
                              ((Mods & HOTKEYF_SHIFT) != 0 ? FSHIFT : 0) ;

  if (!keys.empty ())
    CopyAcceleratorTable (table, keys.data (), (int) keys.size ()) ;
  for (const ACCEL& key : keys)
    if (key.key == Vk && (key.fVirt & (FVIRTKEY | FCONTROL | FALT | FSHIFT)) == wanted)
      return (key.cmd) ;
  return (0) ;
}

class KeymapState
{
public:
  KeymapState () :
    m_Active (ActiveKeys), m_Default (DefaultKeys), m_Set (KeySetActive), m_Problems (KeymapProblems),
    m_IniDir (EditIniDir), m_Folder (EditSettingsFolder), m_Registry (EditRegistryBase)
  {
  }

  ~KeymapState ()
  {
    ActiveKeys = m_Active ;
    DefaultKeys = m_Default ;
    KeySetActive = m_Set ;
    KeymapProblems = m_Problems ;
    EditIniDir = m_IniDir ;
    EditSettingsFolder = m_Folder ;
    EditRegistryBase = m_Registry ;
    KeymapSetMenuBar ("") ;
  }

private:
  KeyMapVector             m_Active ;
  KeyMapVector             m_Default ;
  int                      m_Set ;
  std::vector<std::string> m_Problems ;
  CStdString               m_IniDir ;
  CStdString               m_Folder ;
  CStdString               m_Registry ;
} ;

// A folder of its own under the system's temporary folder. Remove deletes the files in its backups\ subfolder (the
// dated copies SettingsFileBackup makes before a settings file's first change of the day) and in the folder itself,
// one by one, then the two empty folders.
class TempFolder
{
public:
  explicit TempFolder (const char *Tag) : m_Ok (false), m_Removed (false)
  {
    static int counter ;
    char       base [MAX_PATH] ;
    char       name [MAX_PATH + 128] ;

    DWORD n = GetTempPathA (sizeof (base), base) ;
    if (n == 0 || n >= sizeof (base))
      return ;
    sprintf (name, "%spovwintests-%s-%lu-%lu-%d", base, Tag, (unsigned long) GetCurrentProcessId (),
             (unsigned long) GetTickCount (), ++counter) ;
    m_Ok = CreateDirectoryA (name, NULL) != 0 ;
    m_Path = std::string (name) + "\\" ;
    m_Removed = !m_Ok ;
  }

  ~TempFolder ()
  {
    Remove () ;
  }

  bool Ok (void) const { return (m_Ok) ; }
  const std::string& Path (void) const { return (m_Path) ; }
  std::string File (const char *Name) const { return (m_Path + Name) ; }

  bool Remove (void)
  {
    if (m_Removed)
      return (true) ;
    m_Removed = true ;
    std::string backups = m_Path + "backups\\" ;
    DeleteFilesIn (backups) ;
    RemoveDirectoryA ((m_Path + "backups").c_str ()) ;
    DeleteFilesIn (m_Path) ;
    return (RemoveDirectoryA (m_Path.substr (0, m_Path.size () - 1).c_str ()) != 0) ;
  }

private:
  static void DeleteFilesIn (const std::string &Folder)
  {
    WIN32_FIND_DATAA         fd ;
    std::vector<std::string> names ;
    HANDLE h = FindFirstFileA ((Folder + "*").c_str (), &fd) ;
    if (h == INVALID_HANDLE_VALUE)
      return ;
    do
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
        names.push_back (fd.cFileName) ;
    while (FindNextFileA (h, &fd)) ;
    FindClose (h) ;
    for (size_t i = 0 ; i < names.size () ; i++)
      DeleteFileA ((Folder + names [i]).c_str ()) ;
  }

  std::string m_Path ;
  bool        m_Ok ;
  bool        m_Removed ;
} ;

std::string ReadFileBytes (const std::string &Path)
{
  std::string s ;
  FILE *f = fopen (Path.c_str (), "rb") ;
  if (f == NULL)
    return (s) ;
  char   buffer [4096] ;
  size_t n ;
  while ((n = fread (buffer, 1, sizeof (buffer), f)) > 0)
    s.append (buffer, n) ;
  fclose (f) ;
  return (s) ;
}

bool WriteFileBytes (const std::string &Path, const std::string &Text)
{
  FILE *f = fopen (Path.c_str (), "wb") ;
  if (f == NULL)
    return (false) ;
  bool ok = fwrite (Text.data (), 1, Text.size (), f) == Text.size () ;
  return (fclose (f) == 0 && ok) ;
}

std::string WriteTimeText (const std::string &Path)
{
  WIN32_FILE_ATTRIBUTE_DATA fa ;
  memset (&fa, 0, sizeof (fa)) ;
  GetFileAttributesExA (Path.c_str (), GetFileExInfoStandard, &fa) ;
  return (std::to_string (fa.ftLastWriteTime.dwHighDateTime) + ":" + std::to_string (fa.ftLastWriteTime.dwLowDateTime)) ;
}

// a section's lines as the profile functions read them, joined with " | "
std::string SectionText (const std::string &File, const char *Section)
{
  std::vector<char> buffer (65536) ;
  DWORD n = GetPrivateProfileSectionA (Section, &buffer [0], (DWORD) buffer.size (), File.c_str ()) ;
  std::string s ;
  for (const char *p = &buffer [0] ; p < &buffer [0] + n && *p != '\0' ; p += strlen (p) + 1)
    s += (s.empty () ? "" : " | ") + std::string (p) ;
  return (s) ;
}

// a made-up registry key name under HKEY_CURRENT_USER, for EditRegistryBase while a group touches the editor's files
std::string NoSuchKey (void)
{
  char name [128] ;
  sprintf (name, "Software\\POV-Ray-Tests-NoSuchKey-%lu-%lu", (unsigned long) GetCurrentProcessId (), (unsigned long) GetTickCount ()) ;
  return (name) ;
}

} // namespace

//------------------------------------------------------------------------------------------------------------------------
// the command table (keymap.h, keymap.cpp)

// The table's own rules: each row has a unique name that FindCommandByName finds, a label, a category below ccCount, a
// WM_COMMAND id or local action (Post) or a Scintilla command (Sci); a row a macro may record (Macro) is a host command,
// so it has a Post id; every local action is at or above ID_FIRSTLOCAL; every default key is a key string KeyFromString
// reads. The comment above the table: 123 default keys, the first 87 of them on the rows up to Cancel. The main window
// runs 75 of the rows: Exit, the 14 from Render on that have keys, 59 that only have a menu entry, and FindCommand.
TEST_GROUP (KeymapTable)
{
  CHECK_EQ (EditCommandCount, CommandRows) ;

  std::string badNames, badRows, badKeys ;
  int         keys = 0, keysToCancel = 0, mainRows = 0, localRows = 0, macroRows = 0 ;
  int         cancel = Cmd ("Cancel") ;
  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    const EditCommand &c = EditCommands [i] ;
    if (c.Name == NULL || c.Label == NULL || c.Label [0] == '\0' || FindCommandByName (c.Name) != i)
      badNames += std::to_string (i) + " " ;
    for (int j = i + 1 ; j < EditCommandCount ; j++)
      if (_stricmp (c.Name, EditCommands [j].Name) == 0)
        badNames += std::string (c.Name) + " twice " ;
    if (c.Category >= ccCount || (c.Post == 0 && c.Sci == 0) || (c.Macro && c.Post == 0))
      badRows += std::string (c.Name) + " " ;
    if (c.Post >= ID_FIRSTLOCAL)
      localRows++ ;
    if (c.Macro)
      macroRows++ ;
    if (c.Category == ccMainWindow)
      mainRows++ ;
    // the default keys, split at the commas as the file's values are
    std::string d = c.DefaultKeys ;
    for (size_t start = 0 ; start < d.size () ; )
    {
      size_t comma = d.find (',', start) ;
      std::string k = d.substr (start, comma == std::string::npos ? std::string::npos : comma - start) ;
      while (!k.empty () && k [0] == ' ')
        k.erase (0, 1) ;
      if (Parsed (k.c_str ()) == "refused")
        badKeys += std::string (c.Name) + ": " + k + " " ;
      keys++ ;
      if (i <= cancel)
        keysToCancel++ ;
      if (comma == std::string::npos)
        break ;
      start = comma + 1 ;
    }
  }
  CHECK_EQ (badNames, std::string ("")) ;
  CHECK_EQ (badRows, std::string ("")) ;
  CHECK_EQ (badKeys, std::string ("")) ;
  CHECK_EQ (keys, 123) ;
  CHECK_EQ (keysToCancel, 87) ;
  CHECK_EQ (mainRows, 75) ;
  // the 13 ID_* local actions of keymap.h, each on one row
  CHECK_EQ (localRows, 13) ;
  CHECK (macroRows > 0) ;
  for (int i = 0 ; i < ccCount ; i++)
  {
    CHECK_CONTEXT ("category %d", i) ;
    CHECK (EditCategoryNames [i] != NULL && EditCategoryNames [i] [0] != '\0') ;
  }
  CHECK_CONTEXT ("") ;
  CHECK_EQ (std::string (EditCategoryNames [ccMainWindow]), std::string ("Main window")) ;
}

//------------------------------------------------------------------------------------------------------------------------
// key strings (keymap.h: "Ctrl+Alt+Shift+F3", "Ctrl+]", "Ctrl+Comma", "NumPlus", "VK_E2"; pvedit-keys.ini's header lists
// the key names)

namespace
{

struct KeyNameCase
{
  const char  *Text ;             // read
  UINT        Vk ;
  const char  *Written ;          // KeyToString (0, Vk)
} ;

const KeyNameCase KeyNameCases [] =
{
  // letters and digits: themselves, either case read, upper case written
  { "A",            'A',            "A" },
  { "a",            'A',            "A" },
  { "z",            'Z',            "Z" },
  { "0",            '0',            "0" },
  { "9",            '9',            "9" },
  // function keys F1 to F24
  { "F1",           VK_F1,          "F1" },
  { "f5",           VK_F5,          "F5" },
  { "F12",          VK_F12,         "F12" },
  { "F13",          VK_F13,         "F13" },
  { "F24",          VK_F24,         "F24" },
  // the named keys of the header, any case
  { "Left",         VK_LEFT,        "Left" },
  { "RIGHT",        VK_RIGHT,       "Right" },
  { "up",           VK_UP,          "Up" },
  { "Down",         VK_DOWN,        "Down" },
  { "Home",         VK_HOME,        "Home" },
  { "End",          VK_END,         "End" },
  { "pageup",       VK_PRIOR,       "PageUp" },
  { "PageDown",     VK_NEXT,        "PageDown" },
  { "Insert",       VK_INSERT,      "Insert" },
  { "Delete",       VK_DELETE,      "Delete" },
  { "Backspace",    VK_BACK,        "Backspace" },
  { "Tab",          VK_TAB,         "Tab" },
  { "Enter",        VK_RETURN,      "Enter" },
  { "Escape",       VK_ESCAPE,      "Escape" },
  { "Space",        VK_SPACE,       "Space" },
  { "Num0",         VK_NUMPAD0,     "Num0" },
  { "num9",         VK_NUMPAD9,     "Num9" },
  { "NumPlus",      VK_ADD,         "NumPlus" },
  { "NUMMINUS",     VK_SUBTRACT,    "NumMinus" },
  { "NumMultiply",  VK_MULTIPLY,    "NumMultiply" },
  { "NumDivide",    VK_DIVIDE,      "NumDivide" },
  { "NumDecimal",   VK_DECIMAL,     "NumDecimal" },
  { "Comma",        VK_OEM_COMMA,   "Comma" },
  { "Pause",        VK_PAUSE,       "Pause" },
  { "Menu",         VK_APPS,        "Menu" },
  // punctuation as on a US keyboard
  { "]",            VK_OEM_6,       "]" },
  { "[",            VK_OEM_4,       "[" },
  { ";",            VK_OEM_1,       ";" },
  { "'",            VK_OEM_7,       "'" },
  { ".",            VK_OEM_PERIOD,  "." },
  { "/",            VK_OEM_2,       "/" },
  { "\\",           VK_OEM_5,       "\\" },
  { "-",            VK_OEM_MINUS,   "-" },
  { "=",            VK_OEM_PLUS,    "=" },
  { "`",            VK_OEM_3,       "`" },
  // the aliases, read only: the written name is the key's first name
  { "Esc",          VK_ESCAPE,      "Escape" },
  { "Return",       VK_RETURN,      "Enter" },
  { "PgUp",         VK_PRIOR,       "PageUp" },
  { "PgDn",         VK_NEXT,        "PageDown" },
  { "Ins",          VK_INSERT,      "Insert" },
  { "Del",          VK_DELETE,      "Delete" },
  { "back",         VK_BACK,        "Backspace" },
  { ",",            VK_OEM_COMMA,   "Comma" },
  // VK_xx, two hex digits, for any other key; a key with a name is written by its name
  { "VK_E2",        VK_OEM_102,     "VK_E2" },
  { "vk_e2",        VK_OEM_102,     "VK_E2" },
  { "VK_2",         0x02,           "VK_02" },
  { "VK_6C",        VK_SEPARATOR,   "VK_6C" },
  { "VK_FE",        0xfe,           "VK_FE" },
  { "VK_41",        'A',            "A" },
  { "VK_13",        VK_PAUSE,       "Pause" },
  { "VK_70",        VK_F1,          "F1" },
} ;

struct ModsCase
{
  const char  *Text ;
  BYTE        Mods ;
  const char  *Written ;
} ;

// every combination of the three modifiers, in the written order and in others; the modifier names in any case
const ModsCase ModsCases [] =
{
  { "F3",                 0,                "F3" },
  { "Ctrl+F3",            C_,               "Ctrl+F3" },
  { "Control+F3",         C_,               "Ctrl+F3" },
  { "Alt+F3",             A_,               "Alt+F3" },
  { "Shift+F3",           S_,               "Shift+F3" },
  { "Ctrl+Alt+F3",        C_ | A_,          "Ctrl+Alt+F3" },
  { "Alt+Ctrl+F3",        C_ | A_,          "Ctrl+Alt+F3" },
  { "Ctrl+Shift+F3",      C_ | S_,          "Ctrl+Shift+F3" },
  { "shift+ctrl+f3",      C_ | S_,          "Ctrl+Shift+F3" },
  { "Alt+Shift+F3",       A_ | S_,          "Alt+Shift+F3" },
  { "Shift+Alt+F3",       A_ | S_,          "Alt+Shift+F3" },
  { "Ctrl+Alt+Shift+F3",  C_ | A_ | S_,     "Ctrl+Alt+Shift+F3" },
  { "Shift+Alt+Ctrl+F3",  C_ | A_ | S_,     "Ctrl+Alt+Shift+F3" },
  { "CTRL+ALT+SHIFT+F3",  C_ | A_ | S_,     "Ctrl+Alt+Shift+F3" },
  // blanks around the parts are ignored
  { "  Ctrl + Alt + F3 ", C_ | A_,          "Ctrl+Alt+F3" },
  // punctuation after a modifier: the '+' separates, so Ctrl+= is the plus key
  { "Ctrl+=",             C_,               "Ctrl+=" },
  { "Ctrl+]",             C_,               "Ctrl+]" },
  { "Ctrl+Comma",         C_,               "Ctrl+Comma" },
  { "Ctrl+,",             C_,               "Ctrl+Comma" },
} ;

const UINT ModsCaseVk [] =
{
  VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3, VK_F3,
  VK_OEM_PLUS, VK_OEM_6, VK_OEM_COMMA, VK_OEM_COMMA,
} ;

} // namespace

TEST_GROUP (KeymapKeyNames)
{
  for (size_t i = 0 ; i < sizeof (KeyNameCases) / sizeof (KeyNameCases [0]) ; i++)
  {
    const KeyNameCase &k = KeyNameCases [i] ;
    CHECK_CONTEXT ("key \"%s\"", k.Text) ;
    CHECK_EQ (Parsed (k.Text), ModsVk (0, k.Vk)) ;
    CHECK_EQ (KeyToString (0, k.Vk), std::string (k.Written)) ;
  }
  CHECK_EQ (sizeof (ModsCases) / sizeof (ModsCases [0]), sizeof (ModsCaseVk) / sizeof (ModsCaseVk [0])) ;
  for (size_t i = 0 ; i < sizeof (ModsCases) / sizeof (ModsCases [0]) ; i++)
  {
    const ModsCase &m = ModsCases [i] ;
    CHECK_CONTEXT ("key \"%s\"", m.Text) ;
    CHECK_EQ (Parsed (m.Text), ModsVk (m.Mods, ModsCaseVk [i])) ;
    CHECK_EQ (KeyToString (m.Mods, ModsCaseVk [i]), std::string (m.Written)) ;
  }
}

// Every key that is not a modifier, with each of the 8 combinations of modifiers: KeyToString writes it, and
// KeyFromString reads that text back to the same modifiers and key. The written modifiers come first, in the order
// Ctrl, Alt, Shift.
TEST_GROUP (KeymapKeyRoundTrip)
{
  static const char * const Prefix [8] =
  {
    "", "Shift+", "Ctrl+", "Ctrl+Shift+", "Alt+", "Alt+Shift+", "Ctrl+Alt+", "Ctrl+Alt+Shift+"
  } ;
  // HOTKEYF_SHIFT 1, HOTKEYF_CONTROL 2, HOTKEYF_ALT 4: the index above is the modifiers
  CHECK_EQ ((int) S_, 1) ;
  CHECK_EQ ((int) C_, 2) ;
  CHECK_EQ ((int) A_, 4) ;
  int keys = 0 ;
  for (BYTE m = 0 ; m < 8 ; m++)
  {
    std::string failures ;
    keys = 0 ;
    for (UINT vk = 1 ; vk <= 0xfe ; vk++)
    {
      if (IsModifierKey (vk))
        continue ;
      keys++ ;
      std::string s = KeyToString (m, vk) ;
      if (s.compare (0, strlen (Prefix [m]), Prefix [m]) != 0 || s.size () == strlen (Prefix [m]))
        failures += "written " + s + "; " ;
      else if (Parsed (s.c_str ()) != ModsVk (m, vk))
        failures += s + " read as " + Parsed (s.c_str ()) + "; " ;
    }
    CHECK_CONTEXT ("modifiers %s", Prefix [m]) ;
    CHECK_EQ (failures, std::string ("")) ;
  }
  CHECK_CONTEXT ("") ;
  // 254 codes less the 14 modifier and lock keys of IsModifierKey
  CHECK_EQ (keys, 240) ;
}

// Text that is not a key: refused. A modifier alone, a '+' with nothing on one side, an unknown name or modifier, a
// function key outside F1 to F24, a keypad digit that is not one digit, a VK_ code that is 0, FF, more than two hex
// digits, not hex, or a modifier or lock key (IsModifierKey: such a key is never bound on its own).
TEST_GROUP (KeymapKeyRefused)
{
  static const char * const Refused [] =
  {
    "", "   ", "Ctrl", "Shift", "Alt", "Ctrl+", "Ctrl+Alt", "+A", "Ctrl++A", "Ctrl++", "A+B", "Foo+A", "Meta+A", "Win+A",
    "Ctrl+Foo", "AB", "Plus", "F0", "F25", "F100", "Num", "Num10", "NumA", "VK_", "VK_00", "VK_FF", "VK_123", "VK_1G",
    "VK_10", "VK_11", "VK_12", "VK_14", "VK_5B", "VK_90", "VK_A0", "VK_A5",
  } ;
  for (size_t i = 0 ; i < sizeof (Refused) / sizeof (Refused [0]) ; i++)
  {
    CHECK_CONTEXT ("text \"%s\"", Refused [i]) ;
    CHECK_EQ (Parsed (Refused [i]), std::string ("refused")) ;
  }
  CHECK_CONTEXT ("no text") ;
  CHECK_EQ (Parsed (NULL), std::string ("refused")) ;

  // IsModifierKey: the Shift, Ctrl, Alt and Windows keys, left and right, and the three lock keys
  static const UINT Modifiers [] =
  {
    VK_SHIFT, VK_CONTROL, VK_MENU, VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN,
    VK_CAPITAL, VK_NUMLOCK, VK_SCROLL,
  } ;
  int count = 0 ;
  for (UINT vk = 0 ; vk <= 0xff ; vk++)
    count += IsModifierKey (vk) ? 1 : 0 ;
  CHECK_CONTEXT ("") ;
  CHECK_EQ (count, (int) (sizeof (Modifiers) / sizeof (Modifiers [0]))) ;
  for (size_t i = 0 ; i < sizeof (Modifiers) / sizeof (Modifiers [0]) ; i++)
  {
    CHECK_CONTEXT ("modifier key %02X", Modifiers [i]) ;
    CHECK (IsModifierKey (Modifiers [i])) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// which keys may be bound (KeyValidity, FindSystemKey, MainWindowPlainKey)

namespace
{

struct ValidityCase
{
  BYTE        Mods ;
  UINT        Vk ;
  int         Validity ;
  int         System ;            // FindSystemKey: index into SystemKeys, -1 if not one
} ;

// Rules: a key Windows needs (SystemKeys) is kvSystem; a key that types a character (IsPrintableKey: letters, digits,
// Space, the OEM punctuation keys, the keypad digits and operators) with no modifier but Shift is kvPrintable; such a
// key with both Ctrl and Alt is kvAltGr (AltGr arrives as Ctrl+Alt); anything else is kvOk.
const ValidityCase ValidityCases [] =
{
  // the keys Windows needs, in SystemKeys' order
  { A_,           VK_F4,        kvSystem,     0 },
  { A_,           VK_SPACE,     kvSystem,     1 },      // a printable key, but Windows' own first
  { 0,            VK_F10,       kvSystem,     2 },
  { S_,           VK_F10,       kvSystem,     3 },
  { 0,            VK_APPS,      kvSystem,     4 },
  { A_,           VK_TAB,       kvSystem,     5 },
  { A_ | S_,      VK_TAB,       kvSystem,     6 },
  { A_,           VK_ESCAPE,    kvSystem,     7 },
  { C_,           VK_ESCAPE,    kvSystem,     8 },
  // their neighbours are not
  { A_ | S_,      VK_F4,        kvOk,        -1 },
  { C_,           VK_F4,        kvOk,        -1 },
  { C_,           VK_F10,       kvOk,        -1 },
  { A_,           VK_F10,       kvOk,        -1 },
  { S_,           VK_APPS,      kvOk,        -1 },
  { C_ | A_,      VK_TAB,       kvOk,        -1 },
  { C_ | S_,      VK_ESCAPE,    kvOk,        -1 },
  { 0,            VK_ESCAPE,    kvOk,        -1 },
  { A_,           VK_RETURN,    kvOk,        -1 },
  // keys that type a character
  { 0,            'A',          kvPrintable, -1 },
  { S_,           'A',          kvPrintable, -1 },
  { 0,            '5',          kvPrintable, -1 },
  { S_,           '5',          kvPrintable, -1 },
  { 0,            VK_SPACE,     kvPrintable, -1 },
  { S_,           VK_SPACE,     kvPrintable, -1 },
  { 0,            VK_OEM_1,     kvPrintable, -1 },
  { 0,            VK_OEM_PLUS,  kvPrintable, -1 },
  { S_,           VK_OEM_COMMA, kvPrintable, -1 },
  { 0,            VK_OEM_3,     kvPrintable, -1 },
  { 0,            VK_OEM_4,     kvPrintable, -1 },
  { 0,            VK_OEM_7,     kvPrintable, -1 },
  { 0,            VK_OEM_8,     kvPrintable, -1 },
  { 0,            VK_OEM_102,   kvPrintable, -1 },
  { 0,            VK_NUMPAD0,   kvPrintable, -1 },
  { 0,            VK_NUMPAD9,   kvPrintable, -1 },
  { 0,            VK_MULTIPLY,  kvPrintable, -1 },
  { 0,            VK_ADD,       kvPrintable, -1 },
  { 0,            VK_SUBTRACT,  kvPrintable, -1 },
  { 0,            VK_DECIMAL,   kvPrintable, -1 },
  { 0,            VK_DIVIDE,    kvPrintable, -1 },
  // ... with Ctrl or Alt they are keys like any other, with both they may be AltGr
  { C_,           'A',          kvOk,        -1 },
  { A_,           'A',          kvOk,        -1 },
  { C_ | S_,      'A',          kvOk,        -1 },
  { A_ | S_,      'A',          kvOk,        -1 },
  { C_,           VK_SPACE,     kvOk,        -1 },
  { C_,           VK_ADD,       kvOk,        -1 },
  { C_ | A_,      'A',          kvAltGr,     -1 },
  { C_ | A_ | S_, 'A',          kvAltGr,     -1 },
  { C_ | A_,      VK_OEM_4,     kvAltGr,     -1 },
  { C_ | A_,      VK_SPACE,     kvAltGr,     -1 },
  { C_ | A_,      '7',          kvAltGr,     -1 },
  // keys that type nothing: never printable, never AltGr
  { 0,            VK_SEPARATOR, kvOk,        -1 },
  { 0,            VK_F5,        kvOk,        -1 },
  { 0,            VK_RETURN,    kvOk,        -1 },
  { 0,            VK_TAB,       kvOk,        -1 },
  { S_,           VK_TAB,       kvOk,        -1 },
  { 0,            VK_BACK,      kvOk,        -1 },
  { 0,            VK_DELETE,    kvOk,        -1 },
  { 0,            VK_LEFT,      kvOk,        -1 },
  { C_ | A_,      VK_F3,        kvOk,        -1 },
  { C_ | A_,      VK_LEFT,      kvOk,        -1 },
} ;

struct PlainCase
{
  const char  *Command ;
  BYTE        Mods ;
  UINT        Vk ;
  bool        Plain ;
} ;

// MainWindowPlainKey: a key without Ctrl or Alt that is not a function key (F1 to F24), for a main-window command
const PlainCase PlainCases [] =
{
  { "Render",     0,        VK_RETURN,  true  },
  { "Render",     S_,       VK_RETURN,  true  },
  { "Render",     0,        VK_LEFT,    true  },
  { "Render",     S_,       VK_HOME,    true  },
  { "Render",     0,        'K',        true  },
  { "Render",     0,        VK_F5,      false },
  { "Render",     S_,       VK_F12,     false },
  { "Render",     0,        VK_F1,      false },
  { "Render",     0,        VK_F24,     false },
  { "Render",     0,        VK_F24 + 1, true  },
  { "Render",     C_,       VK_RETURN,  false },
  { "Render",     A_,       VK_LEFT,    false },
  { "Render",     C_ | S_,  'K',        false },
  { "Exit",       0,        VK_ESCAPE,  true  },
  { "NextTab",    0,        VK_TAB,     true  },
  { "Find",       0,        VK_RETURN,  false },
  { "Find",       S_,       VK_HOME,    false },
  { "LineUp",     0,        VK_UP,      false },
} ;

} // namespace

TEST_GROUP (KeymapValidity)
{
  CHECK_EQ (SystemKeyCount, 9) ;
  for (size_t i = 0 ; i < sizeof (ValidityCases) / sizeof (ValidityCases [0]) ; i++)
  {
    const ValidityCase &v = ValidityCases [i] ;
    CHECK_CONTEXT ("key %s", KeyToString (v.Mods, v.Vk).c_str ()) ;
    CHECK_EQ (KeyValidity (v.Mods, v.Vk), v.Validity) ;
    CHECK_EQ (FindSystemKey (v.Mods, v.Vk), v.System) ;
  }
  for (size_t i = 0 ; i < sizeof (PlainCases) / sizeof (PlainCases [0]) ; i++)
  {
    const PlainCase &p = PlainCases [i] ;
    CHECK_CONTEXT ("%s, key %s", p.Command, KeyToString (p.Mods, p.Vk).c_str ()) ;
    CHECK_EQ (MainWindowPlainKey (Cmd (p.Command), p.Mods, p.Vk), p.Plain) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK (!IsMainWindowCommand (-1)) ;
  CHECK (!IsMainWindowCommand (EditCommandCount)) ;
  CHECK (IsMainWindowCommand (Cmd ("Exit"))) ;
  CHECK (!IsMainWindowCommand (Cmd ("Save"))) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Scintilla's key codes (SciKeyFromVk, SciKeyDirect). ScintillaDoc.html, "Keyboard commands": a key is one of the SCK_*
// codes or a character. The SCK_* values below are Scintilla.h's, written as numbers; the punctuation rule is
// keymap.cpp's: the five keys whose US character is / ` [ \ ] are that character, other keys their virtual-key code.

// AltGr is reported as Ctrl and Alt. A key that types a character with it is no command; the same key with Ctrl and the left Alt key is one.

extern "C" bool BesideKey (UINT Vk) ;

namespace
{

bool TypesWithBAndS (UINT Vk)                       // a keyboard with a character there for AltGr
{
  return (Vk == 'B' || Vk == 'S') ;
}

// the keys that are held, for this thread only; without an argument none is
void HoldKeys (const std::vector<BYTE> &Keys = std::vector<BYTE> ())
{
  BYTE        held [256] = { 0 } ;

  for (size_t i = 0 ; i < Keys.size () ; i++)
    held [Keys [i]] = 0x80 ;
  SetKeyboardState (held) ;
}

const std::vector<BYTE> AltGr = { VK_CONTROL, VK_LCONTROL, VK_MENU, VK_RMENU } ;
const std::vector<BYTE> CtrlAlt = { VK_CONTROL, VK_LCONTROL, VK_MENU, VK_LMENU } ;

} // namespace

TEST_GROUP (KeymapAltGr)
{
  static const struct { const char *Name ; std::vector<BYTE> Held ; UINT Vk ; bool Typed ; } cases [] =
  {
    { "AltGr",                                            AltGr,                                                  'B', true },
    { "AltGr and Shift",                                  { VK_CONTROL, VK_LCONTROL, VK_MENU, VK_RMENU, VK_SHIFT },  'B', true },
    { "AltGr with a key that types nothing",              AltGr,                                                  'F', false },
    { "Ctrl and the left Alt key",                        CtrlAlt,                                                'B', false },
    { "the right Alt key of a keyboard without AltGr",    { VK_MENU, VK_RMENU },                                  'B', false },
    { "Ctrl",                                             { VK_CONTROL, VK_LCONTROL },                            'B', false },
    { "nothing held",                                     { },                                                    'B', false },
  } ;
  bool          (*types) (UINT) = AltGrTypes ;
  KeyMapVector  keys = ActiveKeys ;
  MSG           msg ;

  AltGrTypes = TypesWithBAndS ;
  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].Name) ;
    HoldKeys (cases [i].Held) ;
    CHECK_EQ (TypedWithAltGr (cases [i].Vk), cases [i].Typed) ;
  }

  // in a window beside the main one: Ctrl+Alt+S is Save As in this set
  KeymapSetDefaultsFor (ksNotepadPlusPlus, ActiveKeys) ;
  CHECK_CONTEXT ("AltGr+S in a small window") ;
  HoldKeys (AltGr) ;
  CHECK (!BesideKey ('S')) ;
  CHECK (!PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE)) ;
  CHECK_CONTEXT ("Ctrl and the left Alt key with S in a small window") ;
  HoldKeys (CtrlAlt) ;
  CHECK (BesideKey ('S')) ;
  CHECK (PeekMessage (&msg, NULL, WM_COMMAND, WM_COMMAND, PM_REMOVE) && LOWORD (msg.wParam) == CM_SAVEAS) ;

  // the field that takes the new key of a command: what types a character with AltGr would never be a command
  static const struct { const char *Name ; std::vector<BYTE> Held ; UINT Vk ; const char *Refused ; } captured [] =
  {
    { "AltGr+B in the field",                       AltGr,                                                          'B', "Not allowed: AltGr+B types a character" },
    { "AltGr+Shift+B in the field",                 { VK_CONTROL, VK_LCONTROL, VK_MENU, VK_RMENU, VK_SHIFT },         'B', "Not allowed: AltGr+Shift+B types a character" },
    { "AltGr with a key that types nothing there",  AltGr,                                                          VK_F9, "" },
    { "Ctrl and the left Alt key with B",           CtrlAlt,                                                        'B', "" },
  } ;
  for (size_t i = 0 ; i < sizeof (captured) / sizeof (captured [0]) ; i++)
  {
    CaptureState c = { 0, 0, false } ;
    CHECK_CONTEXT ("%s", captured [i].Name) ;
    HoldKeys (captured [i].Held) ;
    CHECK_EQ (CaptureKeyMessage (&c, WM_SYSKEYDOWN, captured [i].Vk, 0), (LRESULT) 1) ;
    const std::string status = KeyDialogStatus (ActiveKeys, 0, c) ;
    CHECK_EQ (c.Types, *captured [i].Refused != '\0') ;
    if (*captured [i].Refused != '\0')
      CHECK_EQ (status, std::string (captured [i].Refused)) ;
    else
      CHECK (status.find ("Not allowed") == std::string::npos && status.find ("Ctrl+Alt+") == 0) ;
  }

  HoldKeys () ;
  ActiveKeys = keys ;
  AltGrTypes = types ;
}

// the keyboard of whoever runs this
TEST_GROUP (KeymapAltGrHere)
{
  const HKL     keyboard = GetKeyboardLayout (0) ;
  int           characters = 0 ;

  for (int c = ' ' ; c < 0x2500 ; c++)              // (Windows names one key for each character: the first that types it)
  {
    const SHORT key = VkKeyScanExW ((wchar_t) c, keyboard) ;
    if (key == -1 || (HIBYTE (key) & 6) != 6)
      continue ;
    CHECK_CONTEXT ("character %#x, key %#x", c, key) ;
    characters++ ;
    HoldKeys ((HIBYTE (key) & 1) != 0 ? std::vector<BYTE> { VK_SHIFT } : std::vector<BYTE> ()) ;
    CHECK (KeyboardTypes (LOBYTE (key))) ;
  }
  HoldKeys () ;
  CHECK_CONTEXT ("a keyboard without AltGr") ;
  for (UINT vk = '0' ; vk <= 'Z' && characters == 0 ; vk++)
    CHECK (!KeyboardTypes (vk)) ;
  CHECK_CONTEXT ("keys that type nothing") ;
  CHECK (!KeyboardTypes (VK_F3)) ;
  CHECK (!KeyboardTypes (VK_LEFT)) ;
}

TEST_GROUP (KeymapSciKeys)
{
  static const struct { UINT Vk ; int Sci ; } Cases [] =
  {
    { VK_DOWN, 300 },     { VK_UP, 301 },       { VK_LEFT, 302 },     { VK_RIGHT, 303 },    { VK_HOME, 304 },
    { VK_END, 305 },      { VK_PRIOR, 306 },    { VK_NEXT, 307 },     { VK_DELETE, 308 },   { VK_INSERT, 309 },
    { VK_ESCAPE, 7 },     { VK_BACK, 8 },       { VK_TAB, 9 },        { VK_RETURN, 13 },    { VK_ADD, 310 },
    { VK_SUBTRACT, 311 }, { VK_DIVIDE, 312 },   { VK_LWIN, 313 },     { VK_RWIN, 314 },     { VK_APPS, 315 },
    // the five punctuation keys that are their character
    { VK_OEM_2, '/' },    { VK_OEM_3, '`' },    { VK_OEM_4, '[' },    { VK_OEM_5, '\\' },   { VK_OEM_6, ']' },
    // other keys: their own code
    { 'A', 'A' },         { 'Z', 'Z' },         { '0', '0' },         { '9', '9' },         { VK_F1, VK_F1 },
    { VK_F12, VK_F12 },   { VK_SPACE, VK_SPACE }, { VK_OEM_1, VK_OEM_1 }, { VK_OEM_PLUS, VK_OEM_PLUS },
    { VK_OEM_MINUS, VK_OEM_MINUS }, { VK_OEM_COMMA, VK_OEM_COMMA }, { VK_OEM_PERIOD, VK_OEM_PERIOD },
    { VK_OEM_7, VK_OEM_7 }, { VK_NUMPAD0, VK_NUMPAD0 }, { VK_NUMPAD5, VK_NUMPAD5 }, { VK_MULTIPLY, VK_MULTIPLY },
    { VK_DECIMAL, VK_DECIMAL }, { VK_PAUSE, VK_PAUSE },
  } ;
  // the numbers above are Scintilla.h's constants
  CHECK_EQ (SCK_DOWN, 300) ;
  CHECK_EQ (SCK_ESCAPE, 7) ;
  CHECK_EQ (SCK_MENU, 315) ;
  for (size_t i = 0 ; i < sizeof (Cases) / sizeof (Cases [0]) ; i++)
  {
    CHECK_CONTEXT ("key %s", KeyToString (0, Cases [i].Vk).c_str ()) ;
    CHECK_EQ (SciKeyFromVk (Cases [i].Vk), Cases [i].Sci) ;
  }
  // Num0 (0x60, passed through) and ` (mapped to 0x60) share a code: only those two are not told apart
  std::string direct ;
  for (UINT vk = 1 ; vk <= 0xfe ; vk++)
    if (!SciKeyDirect (vk))
      direct += KeyToString (0, vk) + " " ;
  CHECK_CONTEXT ("") ;
  CHECK_EQ (direct, std::string ("Num0 ` ")) ;
  CHECK_EQ (SciKeyFromVk (VK_NUMPAD0), SciKeyFromVk (VK_OEM_3)) ;
}

//------------------------------------------------------------------------------------------------------------------------
// lookups: FindCommandByName (case ignored, the former names still read), FindCommandBySci (a row Scintilla runs),
// FindCommandByPost (the first row with that id), FindKeySet, MenuBarMnemonics and MenuForMnemonic

TEST_GROUP (KeymapLookups)
{
  static const struct { const char *Name ; const char *Row ; } Names [] =
  {
    { "Save",           "Save" },
    { "SAVE",           "Save" },
    { "lineduplicate",  "LineDuplicate" },
    { "ShiftTabLeft",   "MoveTabLeft" },
    { "shifttabright",  "MoveTabRight" },
    { "Properties",     "Options" },
    { "PreviousTab",    "PreviousTab" },
  } ;
  for (size_t i = 0 ; i < sizeof (Names) / sizeof (Names [0]) ; i++)
  {
    CHECK_CONTEXT ("name %s", Names [i].Name) ;
    int c = FindCommandByName (Names [i].Name) ;
    if (CHECK (c >= 0))
      CHECK_EQ (EditCommands [c].Name, Names [i].Row) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK_EQ (FindCommandByName ("Frobnicate"), -1) ;
  CHECK_EQ (FindCommandByName (""), -1) ;
  CHECK_EQ (FindCommandByName ("Save "), -1) ;

  CHECK_EQ (FindCommandBySci (SCI_UNDO), Cmd ("Undo")) ;
  CHECK_EQ (FindCommandBySci (SCI_NEWLINE), Cmd ("NewLine")) ;
  CHECK_EQ (FindCommandBySci (SCI_SELECTIONDUPLICATE), Cmd ("SelectionDuplicate")) ;
  CHECK_EQ (FindCommandBySci (SCI_LINEDOWNRECTEXTEND), Cmd ("LineDownRectExtend")) ;
  CHECK_EQ (FindCommandBySci (SCI_GOTOPOS), -1) ;
  CHECK_EQ (FindCommandByPost (CM_FIND), Cmd ("Find")) ;
  CHECK_EQ (FindCommandByPost (ID_FINDPREV), Cmd ("FindPrevious")) ;
  CHECK_EQ (FindCommandByPost (CM_LINEJOIN), Cmd ("JoinLines")) ;
  // NextWindow and NextTab post the same id: the first row is found
  CHECK_EQ (FindCommandByPost (EditCommands [Cmd ("NextTab")].Post), Cmd ("NextWindow")) ;

  CHECK_EQ (FindKeySet ("classic"), (int) ksClassic) ;
  CHECK_EQ (FindKeySet ("Standard"), (int) ksStandard) ;
  CHECK_EQ (FindKeySet ("NOTEPAD++"), (int) ksNotepadPlusPlus) ;
  CHECK_EQ (FindKeySet ("notepad"), -1) ;
  CHECK_EQ (FindKeySet (""), -1) ;
  CHECK_EQ (std::string (KeySetNames [ksClassic].Label), std::string ("Classic POV-Ray")) ;
  CHECK_EQ (std::string (KeySetNames [ksStandard].Label), std::string ("Standard")) ;
  CHECK_EQ (std::string (KeySetNames [ksNotepadPlusPlus].Label), std::string ("Notepad++")) ;

  // No menu: no letters. A made-up menu bar's letters (as MenuBarMnemonics writes them: the letter, the name, a line
  // end) open their menus with Alt and with Alt+Shift, with no other modifiers, and only for a letter or digit.
  KeymapState state ;
  CHECK_EQ (MenuBarMnemonics (NULL), std::string ("")) ;
  KeymapSetMenuBar ("") ;
  CHECK_EQ (MenuForMnemonic (A_, 'F'), std::string ("")) ;
  KeymapSetMenuBar ("FFile\nEEdit\n9Nine\n") ;
  static const struct { BYTE Mods ; UINT Vk ; const char *Menu ; } Menus [] =
  {
    { A_,           'F',      "File" },
    { A_ | S_,      'E',      "Edit" },
    { A_,           '9',      "Nine" },
    { A_,           'Z',      "" },
    { 0,            'F',      "" },
    { C_,           'F',      "" },
    { C_ | A_,      'F',      "" },
    { S_,           'E',      "" },
    { A_,           VK_F3,    "" },
    { A_,           VK_OEM_1, "" },
  } ;
  for (size_t i = 0 ; i < sizeof (Menus) / sizeof (Menus [0]) ; i++)
  {
    CHECK_CONTEXT ("key %s", KeyToString (Menus [i].Mods, Menus [i].Vk).c_str ()) ;
    CHECK_EQ (MenuForMnemonic (Menus [i].Mods, Menus [i].Vk), std::string (Menus [i].Menu)) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// The keys that a window beside the main one hands on (KeyBeside): those of the commands for files, for searching, for going
// to a place, for bookmarks, for the view and for the tabs, as far as the main window has a command for them. All others stay
// with that window: they would change the text or select in it, or they are the main window's accelerators.

TEST_GROUP (KeymapBeside)
{
  static const struct { const char *Key ; WORD Command ; } Keys [] =
  {
    { "Ctrl+S",               CM_SAVE },
    { "Ctrl+Shift+A",         CM_SAVEAS },
    { "Ctrl+Shift+V",         CM_SAVEALL },
    { "Ctrl+N",               CM_NEWFILE },
    { "Ctrl+O",               CM_OPENFILE },
    { "Ctrl+W",               CM_CLOSECURRENTFILE },
    { "Ctrl+P",               CM_PRINT },
    { "Ctrl+F",               CM_FIND },
    { "Alt+F3",               CM_FIND },
    { "F3",                   CM_FINDNEXT },
    // these three are carried out in the editor's window when it gets the key itself; the menu has a command for each
    { "Shift+F3",             CM_FINDPREVIOUS },
    { "Ctrl+F3",              CM_FINDWORDNEXT },
    { "Ctrl+Shift+F3",        CM_FINDWORDPREV },
    { "Ctrl+H",               CM_REPLACE },
    { "Ctrl+G",               CM_GOTOLINE },
    { "Ctrl+]",               CM_MATCHBRACE },
    { "Ctrl+F2",              CM_TOGGLEBOOKMARK },
    { "F2",                   CM_NEXTBOOKMARK },
    { "Ctrl+=",               CM_ZOOMIN },
    { "Ctrl+NumMinus",        CM_ZOOMOUT },
    { "Ctrl+0",               CM_ZOOMRESET },
    // what changes the text, or selects
    { "Ctrl+Z",               0 },
    { "Ctrl+Y",               0 },
    { "Ctrl+X",               0 },
    { "Ctrl+C",               0 },
    { "Ctrl+V",               0 },
    { "Ctrl+A",               0 },
    { "Ctrl+Space",           0 },
    { "Ctrl+Shift+T",         0 },
    { "Ctrl+Right",           0 },
    { "Ctrl+Home",            0 },
    { "Ctrl+Up",              0 },
    { "Ctrl+PageUp",          0 },
    // the main window's accelerators
    { "F5",                   0 },
    { "Shift+F5",             0 },
    { "F9",                   0 },
    { "F1",                   0 },
    { "Ctrl+Tab",             0 },
    // Windows' own, and one that nothing is bound to
    { "Alt+F4",               0 },
    { "Ctrl+Alt+Shift+F11",   0 },
  } ;
  KeyMapVector map ;
  KeymapSetDefaultsFor (ksClassic, map) ;
  for (size_t i = 0 ; i < sizeof (Keys) / sizeof (Keys [0]) ; i++)
  {
    BYTE mods = 0 ;
    UINT vk = 0 ;
    CHECK_CONTEXT ("key %s", Keys [i].Key) ;
    if (CHECK (KeyFromString (Keys [i].Key, &mods, &vk)))
      CHECK_EQ ((int) KeyBeside (map, mods, vk), (int) Keys [i].Command) ;
  }

  // Every command by a key of its own: 60 rows of the table are handed on (counted by a script that reads the table), each
  // with a command of the main window: no command of CodeMax, whose numbers are below 1000, and no local action.
  int handed = 0 ;
  std::string wrong ;
  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    KeyBinding key = { (BYTE) (C_ | S_), VK_F11, i } ;
    WORD command = KeyBeside (KeyMapVector (1, key), C_ | S_, VK_F11) ;
    BYTE category = EditCommands [i].Category ;
    if (command == 0)
      continue ;
    handed++ ;
    if (command < 1000 || command >= ID_FIRSTLOCAL || category == ccEdit || category == ccSelect || category == ccMacros || category == ccMainWindow)
      wrong += std::string (EditCommands [i].Name) + " " ;
  }
  CHECK_CONTEXT ("every command") ;
  CHECK_EQ (handed, 60) ;
  CHECK_EQ (wrong, std::string ("")) ;
}

//------------------------------------------------------------------------------------------------------------------------
// key sets (keymap.cpp above KeySetDefaultKeys). Classic is the table's keys. Standard changes the commands its list
// names and keeps the others. Notepad++ gives the commands its list names their keys and every other command no key,
// except the main window's commands and the three zoom rows, which keep the table's keys. No key is on two commands
// in a set, and no key of a set is one KeymapParse would refuse.
//
// The counts, from the tables (by hand for Standard, by a script that applies these rules for Notepad++):
//   classic:   123 keys on 108 commands (the table's comment says 123).
//   standard:  the list's 32 rows each change a command (so all 32 names are known: a misspelt one would change
//              nothing); 12 commands lose their only key, 12 gain one, Replace and Cut lose one each, Redo,
//              MoveSelectedLinesUp, MoveSelectedLinesDown and ToggleLineComment gain one each: 123 - 12 - 2 + 4 + 12 =
//              125 keys on 108 - 12 + 12 = 108 commands.
//   notepad++: the list's 110 rows all have keys; with the 13 main-window rows that keep theirs (NextTab and PreviousTab
//              are on the list) and the 3 zoom rows, 126 commands have keys (all 110 names known), 139 keys in all.
//   differences: classic and standard 32 commands, classic and Notepad++ 61, standard and Notepad++ 45.

namespace
{

struct SetCount
{
  int         Set ;
  int         Keys ;
  int         Commands ;
} ;

const SetCount SetCounts [] =
{
  { ksClassic,          123, 108 },
  { ksStandard,         125, 108 },
  { ksNotepadPlusPlus,  139, 126 },
} ;

struct SetKeysCase
{
  int         Set ;
  const char  *Command ;
  const char  *Keys ;
} ;

const SetKeysCase SetKeysCases [] =
{
  { ksClassic,          "SaveAs",           "Ctrl+Shift+A" },
  { ksClassic,          "Find",             "Ctrl+F, Alt+F3" },
  { ksClassic,          "NextTab",          "" },
  { ksClassic,          "ZoomReset",        "Ctrl+0, Ctrl+Num0, Ctrl+NumDivide" },
  // Standard: listed rows changed, the others the table's
  { ksStandard,         "SaveAs",           "Ctrl+Shift+S" },
  { ksStandard,         "SaveAll",          "" },
  { ksStandard,         "Preferences",      "Ctrl+Comma" },
  { ksStandard,         "Redo",             "Ctrl+Y, Ctrl+Shift+Z" },
  { ksStandard,         "Find",             "Ctrl+F, Alt+F3" },
  { ksStandard,         "Exit",             "Alt+X" },
  { ksStandard,         "NextTab",          "Ctrl+PageDown" },
  { ksStandard,         "LineOpenBelow",    "Ctrl+Enter" },
  // Notepad++: listed rows its keys, the others none, except main-window and zoom rows
  { ksNotepadPlusPlus,  "Find",             "Ctrl+F" },
  { ksNotepadPlusPlus,  "SaveAs",           "Ctrl+Alt+S" },
  { ksNotepadPlusPlus,  "GoToMatchingBrace","Ctrl+B" },
  { ksNotepadPlusPlus,  "ShowWhiteSpace",   "" },
  { ksNotepadPlusPlus,  "SetRepeatCount",   "" },
  { ksNotepadPlusPlus,  "LineDuplicate",    "" },
  { ksNotepadPlusPlus,  "ZoomIn",           "Ctrl+=, Ctrl+NumPlus" },
  { ksNotepadPlusPlus,  "ZoomOut",          "Ctrl+-, Ctrl+NumMinus" },
  { ksNotepadPlusPlus,  "ZoomReset",        "Ctrl+0, Ctrl+Num0, Ctrl+NumDivide" },
  { ksNotepadPlusPlus,  "Exit",             "Alt+X" },
  { ksNotepadPlusPlus,  "Render",           "Alt+G" },
  { ksNotepadPlusPlus,  "NextWindow",       "Ctrl+Tab, Alt+Right" },
  { ksNotepadPlusPlus,  "NextTab",          "Ctrl+PageDown" },
  { ksNotepadPlusPlus,  "PreviousTab",      "Ctrl+PageUp" },
  { ksNotepadPlusPlus,  "WordPartRight",    "Ctrl+\\" },
  // a set number out of range is the table's keys
  { -1,                 "SaveAs",           "Ctrl+Shift+A" },
  { ksCount,            "SaveAs",           "Ctrl+Shift+A" },
} ;

} // namespace

TEST_GROUP (KeymapKeySets)
{
  KeymapState state ;
  for (size_t s = 0 ; s < sizeof (SetCounts) / sizeof (SetCounts [0]) ; s++)
  {
    int set = SetCounts [s].Set ;
    CHECK_CONTEXT ("key set %s", KeySetNames [set].Name) ;
    KeyMapVector map = SetMap (set) ;
    CHECK_EQ ((int) map.size (), SetCounts [s].Keys) ;
    int         commands = 0 ;
    std::string unreadable, refused, differ ;
    for (int i = 0 ; i < EditCommandCount ; i++)
    {
      std::string keys = KeySetDefaultKeys (set, i) ;
      if (keys != "")
        commands++ ;
      // the map holds the set's keys in the set's order, written as the set writes them
      if (KeysForCommand (map, i) != keys)
        differ += std::string (EditCommands [i].Name) + " " ;
    }
    for (size_t k = 0 ; k < map.size () ; k++)
    {
      int v = KeyValidity (map [k].Mods, map [k].Vk) ;
      if (v == kvPrintable || v == kvSystem || MainWindowPlainKey (map [k].Command, map [k].Mods, map [k].Vk))
        refused += KeyToString (map [k].Mods, map [k].Vk) + " " ;
    }
    CHECK_EQ (commands, SetCounts [s].Commands) ;
    CHECK_EQ (differ, std::string ("")) ;
    CHECK_EQ (Duplicates (map), std::string ("")) ;
    CHECK_EQ (refused, std::string ("")) ;
    // KeymapSetDefaults is the active set's
    KeySetActive = set ;
    KeyMapVector active ;
    KeymapSetDefaults (active) ;
    CHECK_EQ (MapDifference (active, map), std::string ("")) ;
  }
  for (size_t i = 0 ; i < sizeof (SetKeysCases) / sizeof (SetKeysCases [0]) ; i++)
  {
    const SetKeysCase &k = SetKeysCases [i] ;
    CHECK_CONTEXT ("set %d, %s", k.Set, k.Command) ;
    CHECK_EQ (KeySetDefaultKeys (k.Set, Cmd (k.Command)), std::string (k.Keys)) ;
  }
}

// The key a menu shows: the first key of the command's row, or of the first of its rows that has one (Next window and Next
// tab are two rows of one command). Every command of the menu bar has a row, so that a key can be given to it.

namespace
{

struct MenuKeyCase
{
  int         Id ;
  const char  *Classic ;
  const char  *Standard ;
  const char  *NotepadPlusPlus ;
} ;

// all entries of the bar that show a key in one of the sets
const MenuKeyCase MenuKeyCases [] =
{
  { CM_NEWFILE,            "Ctrl+N",              "Ctrl+N",              "Ctrl+N" },
  { CM_OPENFILE,           "Ctrl+O",              "Ctrl+O",              "Ctrl+O" },
  { CM_SAVE,               "Ctrl+S",              "Ctrl+S",              "Ctrl+S" },
  { CM_SAVEAS,             "Ctrl+Shift+A",        "Ctrl+Shift+S",        "Ctrl+Alt+S" },
  { CM_SAVEALL,            "Ctrl+Shift+V",        "",                    "Ctrl+Shift+S" },
  { CM_CLOSECURRENTFILE,   "Ctrl+W",              "Ctrl+W",              "Ctrl+W" },
  { CM_CLOSEALLFILES,      "",                    "Ctrl+Shift+W",        "Ctrl+Shift+W" },
  { CM_PRINT,              "Ctrl+P",              "Ctrl+P",              "Ctrl+P" },
  { CM_EXIT,               "Alt+X",               "Alt+X",               "Alt+X" },
  { CM_UNDO,               "Ctrl+Z",              "Ctrl+Z",              "Ctrl+Z" },
  { CM_REDO,               "Ctrl+Y",              "Ctrl+Y",              "Ctrl+Y" },
  { CM_CUT,                "Ctrl+X",              "Ctrl+X",              "Ctrl+X" },
  { CM_COPY,               "Ctrl+C",              "Ctrl+C",              "Ctrl+C" },
  { CM_PASTE,              "Ctrl+V",              "Ctrl+V",              "Ctrl+V" },
  { CM_DELETE,             "Delete",              "Delete",              "Delete" },
  { CM_SELECTALL,          "Ctrl+A",              "Ctrl+A",              "Ctrl+A" },
  { CM_SELECTLINE,         "Ctrl+Alt+F8",         "",                    "" },
  { CM_SELECTTOBRACE,      "",                    "",                    "Ctrl+Alt+B" },
  { CM_COMMENTTOGGLE,      "Ctrl+Q",              "Ctrl+/",              "Ctrl+Q" },
  { CM_COMMENTBLOCK,       "Ctrl+Shift+Q",        "Ctrl+Shift+Q",        "Ctrl+Shift+Q" },
  { CM_UNCOMMENT,          "",                    "Ctrl+Shift+K",        "Ctrl+Shift+K" },
  { CM_LINEDUPLICATE,      "Ctrl+D",              "Ctrl+D",              "Ctrl+D" },
  { CM_LINEDELETE,         "",                    "Ctrl+Shift+L",        "Ctrl+Shift+L" },
  { CM_LINEMOVEUP,         "Ctrl+Shift+Up",       "Alt+Up",              "Ctrl+Shift+Up" },
  { CM_LINEMOVEDOWN,       "Ctrl+Shift+Down",     "Alt+Down",            "Ctrl+Shift+Down" },
  { CM_LINETRANSPOSE,      "",                    "Ctrl+T",              "Ctrl+T" },
  { CM_LINEJOIN,           "Ctrl+J",              "Ctrl+J",              "Ctrl+J" },
  { CM_LINEBLANKABOVE,     "Ctrl+Shift+N",        "Ctrl+Shift+Enter",    "Ctrl+Alt+Enter" },
  { CM_LINEBLANKBELOW,     "",                    "Ctrl+Enter",          "Ctrl+Alt+Shift+Enter" },
  { CM_INDENTSELECTION,    "Tab",                 "Tab",                 "Tab" },
  { CM_UNDENTSELECTION,    "Shift+Tab",           "Shift+Tab",           "Shift+Tab" },
  { CM_TABSTOSPACES,       "Ctrl+Shift+Space",    "",                    "" },
  { CM_SPACESTOTABS,       "Ctrl+Shift+T",        "",                    "" },
  { CM_UPPERCASESELECTION, "Ctrl+Shift+U",        "Ctrl+Shift+U",        "Ctrl+Shift+U" },
  { CM_LOWERCASESELECTION, "Ctrl+U",              "Ctrl+U",              "Ctrl+U" },
  { CM_TITLECASE,          "",                    "",                    "Alt+U" },
  { CM_FIND,               "Ctrl+F",              "Ctrl+F",              "Ctrl+F" },
  { CM_REPLACE,            "Ctrl+H",              "Ctrl+H",              "Ctrl+H" },
  { CM_FINDNEXT,           "F3",                  "F3",                  "F3" },
  { CM_FINDPREVIOUS,       "Shift+F3",            "Shift+F3",            "Shift+F3" },
  { CM_FINDWORDNEXT,       "Ctrl+F3",             "Ctrl+F3",             "Ctrl+F3" },
  { CM_FINDWORDPREV,       "Ctrl+Shift+F3",       "Ctrl+Shift+F3",       "Ctrl+Shift+F3" },
  { CM_GOTOLINE,           "Ctrl+G",              "Ctrl+G",              "Ctrl+G" },
  { CM_MATCHBRACE,         "Ctrl+]",              "Ctrl+]",              "Ctrl+B" },
  { CM_TOGGLEBOOKMARK,     "Ctrl+F2",             "Ctrl+F2",             "Ctrl+F2" },
  { CM_NEXTBOOKMARK,       "F2",                  "F2",                  "F2" },
  { CM_PREVIOUSBOOKMARK,   "Shift+F2",            "Shift+F2",            "Shift+F2" },
  { CM_SHOWMESSAGES,       "Alt+M",               "Alt+M",               "" },
  { CM_RENDERPEEK,         "F9",                  "F9",                  "F9" },
  { CM_ZOOMIN,             "Ctrl+=",              "Ctrl+=",              "Ctrl+=" },
  { CM_ZOOMOUT,            "Ctrl+-",              "Ctrl+-",              "Ctrl+-" },
  { CM_ZOOMRESET,          "Ctrl+0",              "Ctrl+0",              "Ctrl+0" },
  { CM_WORDWRAP,           "",                    "Alt+Z",               "" },
  { CM_SHOWWHITESPACE,     "Ctrl+Alt+T",          "",                    "" },
  { CM_FOLDALL,            "",                    "Alt+0",               "Alt+0" },
  { CM_UNFOLDALL,          "",                    "Alt+Shift+0",         "Alt+Shift+0" },
  { CM_FOLDLEVEL1,         "",                    "",                    "Alt+1" },
  { CM_FOLDLEVEL2,         "",                    "",                    "Alt+2" },
  { CM_FOLDLEVEL3,         "",                    "",                    "Alt+3" },
  { CM_STARTRENDER,        "F5",                  "F5",                  "F5" },
  { CM_STOPRENDER,         "Shift+F5",            "Shift+F5",            "Shift+F5" },
  { CM_SOURCEFILE,         "Alt+S",               "Alt+S",               "Alt+S" },
  { CM_FILEQUEUE,          "Alt+Q",               "Alt+Q",               "Alt+Q" },
  { CM_PREFERENCES,        "",                    "Ctrl+Comma",          "" },
  { CM_RECORDMACRO,        "Ctrl+Shift+R",        "Ctrl+Shift+R",        "Ctrl+Shift+R" },
  { CM_PLAYLASTMACRO,      "",                    "",                    "Ctrl+Shift+P" },
  { CM_SETREPEATCOUNT,     "Ctrl+R",              "",                    "" },
  { CM_NEXTWINDOW,         "Ctrl+Tab",            "Ctrl+Tab",            "Ctrl+Tab" },
  { CM_PREVWINDOW,         "Ctrl+Shift+Tab",      "Ctrl+Shift+Tab",      "Ctrl+Shift+Tab" },
  { CM_SHIFTLEFT,          "Ctrl+Shift+PageUp",   "Ctrl+Shift+PageUp",   "Ctrl+Shift+PageUp" },
  { CM_SHIFTRIGHT,         "Ctrl+Shift+PageDown", "Ctrl+Shift+PageDown", "Ctrl+Shift+PageDown" },
  { CM_SHOWMAINWINDOW,     "Alt+Y",               "Alt+Y",               "Alt+Y" },
  { CM_CONTEXTHELP,        "F1",                  "F1",                  "F1" },
  { CM_FINDCOMMAND,        "Ctrl+Shift+P",        "Ctrl+Shift+P",        "Ctrl+Shift+A" },
  { CM_HELPABOUT,          "Alt+B",               "Alt+B",               "Alt+B" },
} ;

} // namespace

TEST_GROUP (KeymapMenuKeys)
{
  KeymapState state ;
  std::string missing ;

  for (int id : povwin::CommandsInBar ())
  {
    bool found = false ;
    for (int i = 0 ; i < EditCommandCount ; i++)
      found |= EditCommands [i].MenuCmd == id || EditCommands [i].Post == id ;
    if (!found)
      missing += povwin::CommandPath (id) + "; " ;
  }
  CHECK_EQ (missing, std::string ("")) ;

  for (int set = 0 ; set < ksCount ; set++)
  {
    std::string others ;

    KeymapSetDefaultsFor (set, ActiveKeys) ;
    for (int id : povwin::CommandsInBar ())
    {
      const MenuKeyCase *k = std::find_if (std::begin (MenuKeyCases), std::end (MenuKeyCases), [id] (const MenuKeyCase& c) { return (c.Id == id) ; }) ;
      if (k == std::end (MenuKeyCases))
      {
        others += MenuKeyText (id) ;
        continue ;
      }
      CHECK_CONTEXT ("key set %s, %s", KeySetNames [set].Name, povwin::CommandPath (id).c_str ()) ;
      CHECK_EQ (MenuKeyText (id), std::string (set == ksClassic ? k->Classic : set == ksStandard ? k->Standard : k->NotepadPlusPlus)) ;
    }
    CHECK_CONTEXT ("key set %s", KeySetNames [set].Name) ;
    CHECK_EQ (others, std::string ("")) ;
  }

  // the entry of the right-click menu of the text, which is another command than the bar's
  CHECK_CONTEXT ("") ;
  KeymapSetDefaultsFor (ksClassic, ActiveKeys) ;
  CHECK_EQ (MenuKeyText (CM_PROPERTIES), std::string ("Alt+Enter")) ;
  // a key of the user's own, first and behind another one
  KeyBinding own = { C_ | S_, 'P', Cmd ("ProgramHelp") } ;
  ActiveKeys.push_back (own) ;
  CHECK_EQ (MenuKeyText (CM_HELPPOVWIN), std::string ("Ctrl+Shift+P")) ;
  KeyBinding second = { A_, 'P', Cmd ("ProgramHelp") } ;
  ActiveKeys.push_back (second) ;
  CHECK_EQ (MenuKeyText (CM_HELPPOVWIN), std::string ("Ctrl+Shift+P")) ;
  // numbers without a row, and 0, which many rows have in a column
  CHECK_EQ (MenuKeyText (0), std::string ("")) ;
  CHECK_EQ (MenuKeyText (-1), std::string ("")) ;
  CHECK_EQ (MenuKeyText (CM_MENUFILE), std::string ("")) ;
  CHECK_EQ (MenuKeyText (65536 + CM_SAVE), std::string ("")) ;
}

// KeySetDifferences: one line per command whose keys differ, in table order, "Label: old keys, now new keys" ("no key"
// for none), CR LF between lines; nothing for a set and itself.
TEST_GROUP (KeymapKeySetDifferences)
{
  static const struct { int From ; int To ; int Lines ; } Counts [] =
  {
    { ksClassic, ksClassic, 0 },                    { ksStandard, ksStandard, 0 },
    { ksNotepadPlusPlus, ksNotepadPlusPlus, 0 },    { ksClassic, ksStandard, 32 },
    { ksStandard, ksClassic, 32 },                  { ksClassic, ksNotepadPlusPlus, 61 },
    { ksNotepadPlusPlus, ksClassic, 61 },           { ksStandard, ksNotepadPlusPlus, 45 },
    { ksNotepadPlusPlus, ksStandard, 45 },
  } ;
  for (size_t i = 0 ; i < sizeof (Counts) / sizeof (Counts [0]) ; i++)
  {
    CHECK_CONTEXT ("from %d to %d", Counts [i].From, Counts [i].To) ;
    std::string d = KeySetDifferences (Counts [i].From, Counts [i].To) ;
    CHECK_EQ (CountLines (d), Counts [i].Lines) ;
    CHECK (d.size () < 2 || d.substr (d.size () - 2) != "\r\n") ;
  }
  CHECK_CONTEXT ("") ;
  std::string d = KeySetDifferences (ksClassic, ksStandard) ;
  // the example of keymap.cpp's comment, and the first line: SaveAs is the first row that differs
  CHECK_EQ (d.substr (0, d.find ("\r\n")), std::string ("Save as ...: Ctrl+Shift+A, now Ctrl+Shift+S")) ;
  CHECK (HasLine (d, "Save all: Ctrl+Shift+V, now no key")) ;
  CHECK (HasLine (d, "Preferences ...: no key, now Ctrl+Comma")) ;
  CHECK (HasLine (d, "Next tab: no key, now Ctrl+PageDown")) ;
  CHECK (!HasLine (d, "Find ...: Ctrl+F, Alt+F3, now Ctrl+F, Alt+F3")) ;
  std::string back = KeySetDifferences (ksStandard, ksClassic) ;
  CHECK_EQ (back.substr (0, back.find ("\r\n")), std::string ("Save as ...: Ctrl+Shift+S, now Ctrl+Shift+A")) ;
  std::string npp = KeySetDifferences (ksClassic, ksNotepadPlusPlus) ;
  CHECK (HasLine (npp, "Find ...: Ctrl+F, Alt+F3, now Ctrl+F")) ;
  CHECK (HasLine (npp, "Show spaces and tabs: Ctrl+Alt+T, now no key")) ;
  CHECK (npp.find ("Zoom in") == std::string::npos) ;
  CHECK (npp.find ("Exit POV-Ray") == std::string::npos) ;
}

//------------------------------------------------------------------------------------------------------------------------
// pvedit-keys.ini's lines (KeymapParse)

namespace
{

struct ParseCase
{
  const char  *Name ;
  int         Set ;               // KeySetActive while parsing
  const char  *Lines [5] ;        // NULL-terminated
  int         Problems ;
  const char  *Problem ;          // the first problem; NULL: not checked
  const char  *Command1 ;
  const char  *Keys1 ;
  const char  *Command2 ;         // NULL: none
  const char  *Keys2 ;
  int         Size ;              // keys on the map
} ;

#define FIND_DEFAULT  "Ctrl+F, Alt+F3"
#define NOTHING_USED(cmd) "; nothing on the line could be used, so " cmd " keeps its default keys"

const ParseCase ParseCases [] =
{
  // no lines: the set's keys
  { "no lines",                 ksClassic,  { NULL },                                         0, NULL, "Find", FIND_DEFAULT, "Exit", "Alt+X", 123 },
  { "Base only",                ksClassic,  { "Base=classic", NULL },                         0, NULL, "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "Version 1",                ksClassic,  { "Version=1", "Base=classic", NULL },            0, NULL, "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "Version 2",                ksClassic,  { "Version=2", "Base=classic", NULL },            1, "Version 2 is not known; read as version 1", "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "standard set",             ksStandard, { "Base=standard", NULL },                        0, NULL, "SaveAs", "Ctrl+Shift+S", NULL, NULL, 125 },
  { "notepad++ set",            ksNotepadPlusPlus, { "Base=notepad++", NULL },                0, NULL, "Find", "Ctrl+F", NULL, NULL, 139 },
  // a line replaces the command's keys
  { "one key",                  ksClassic,  { "Base=classic", "Find=Ctrl+K", NULL },          0, NULL, "Find", "Ctrl+K", "Replace", "Ctrl+H, Ctrl+Alt+F3", 122 },
  { "two keys",                 ksClassic,  { "Base=classic", "Find=Ctrl+K, Alt+F7", NULL },  0, NULL, "Find", "Ctrl+K, Alt+F7", NULL, NULL, 123 },
  { "blanks",                   ksClassic,  { "  Base = classic ", "  Find =  Ctrl + K ,  Alt+F7  ", NULL }, 0, NULL, "Find", "Ctrl+K, Alt+F7", NULL, NULL, 123 },
  { "empty value",              ksClassic,  { "Base=classic", "Find=", NULL },                0, NULL, "Find", "", NULL, NULL, 121 },
  { "name in any case",         ksClassic,  { "Base=classic", "FIND=ctrl+k", NULL },          0, NULL, "Find", "Ctrl+K", NULL, NULL, 122 },
  { "a former name",            ksClassic,  { "Base=classic", "ShiftTabLeft=Ctrl+K", NULL },  0, NULL, "MoveTabLeft", "Ctrl+K", NULL, NULL, 123 },
  { "same key twice on a line", ksClassic,  { "Base=classic", "Find=Ctrl+K, ctrl+k", NULL },  0, NULL, "Find", "Ctrl+K", NULL, NULL, 122 },
  { "a set's line",             ksStandard, { "Base=standard", "Replace=Ctrl+H, Ctrl+Alt+F3", NULL }, 0, NULL, "Replace", "Ctrl+H, Ctrl+Alt+F3", NULL, NULL, 126 },
  { "main-window function key", ksClassic,  { "Base=classic", "Render=F11", NULL },            0, NULL, "Render", "F11", NULL, NULL, 123 },
  // comments and blank lines are skipped
  { "comments",                 ksClassic,  { "Base=classic", "; Find=Ctrl+K", "# Find=Ctrl+K", "   ", NULL }, 0, NULL, "Find", FIND_DEFAULT, NULL, NULL, 123 },
  // lines that are refused, and how
  { "no '='",                   ksClassic,  { "Base=classic", "Find Ctrl+K", NULL },          1, "'Find Ctrl+K' has no '='", "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "unknown command",          ksClassic,  { "Base=classic", "Frobnicate=Ctrl+K", NULL },    1, "unknown command 'Frobnicate'", "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "unknown key",              ksClassic,  { "Base=classic", "Find=Ctrl+Foo", NULL },        1, "Find: 'Ctrl+Foo' is not a key" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "unknown key and a key",    ksClassic,  { "Base=classic", "Find=Ctrl+Foo, Ctrl+K", NULL }, 1, "Find: 'Ctrl+Foo' is not a key", "Find", "Ctrl+K", NULL, NULL, 122 },
  { "printable key",            ksClassic,  { "Base=classic", "find=Shift+K", NULL },         1, "find: Shift+K types a character and cannot be bound" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "system key",               ksClassic,  { "Base=classic", "Find=Alt+F4", NULL },          1, "Find: Alt+F4 cannot be bound (Windows: closes POV-Ray)" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "main-window plain key",    ksClassic,  { "Base=classic", "Render=Enter", NULL },         1, "Render: Enter has neither Ctrl nor Alt, which a main-window command needs (it would take the key from every field)" NOTHING_USED ("Render"), "Render", "Alt+G", NULL, NULL, 123 },
  { "listed twice",             ksClassic,  { "Base=classic", "Find=Ctrl+K", "Find=Alt+F7", NULL }, 1, "Find is listed twice; the later line is used", "Find", "Alt+F7", NULL, NULL, 122 },
  // a key on another command moves to the line's command, with a note
  { "takes a default key",      ksClassic,  { "Base=classic", "Find=Ctrl+J", NULL },          1, "Ctrl+J was a default of (JoinLines); it goes to Find", "Find", "Ctrl+J", "JoinLines", "", 121 },
  { "one key on two lines",     ksClassic,  { "Base=classic", "Find=Ctrl+K", "Replace=Ctrl+K", NULL }, 1, "Ctrl+K is on two lines (Find); it goes to Replace", "Find", "", "Replace", "Ctrl+K", 120 },
  { "F5 with a Base line",      ksClassic,  { "Base=classic", "Find=F5", NULL },              1, "F5 was a default of (StartRendering); it goes to Find", "Find", "F5", "StartRendering", "", 121 },
  { "a former key, Base line",  ksClassic,  { "Base=classic", "Find=Alt+G", NULL },           1, "Alt+G was a default of (Render); it goes to Find", "Find", "Alt+G", "Render", "", 121 },
} ;

// A file without a Base line was written while the main window's keys were fixed accelerators: those keys stay refused
// on other commands (an Alt + letter one with Shift too), the command that had one keeps it whatever its line says
// (after the line's own keys), and F5 moves from StartRendering without a note.
const ParseCase NoBaseCases [] =
{
  { "a fixed key",              ksClassic,  { "Find=Alt+G", NULL },                           1, "Find: Alt+G is fixed (main window: Start rendering)" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, "Render", "Alt+G", 123 },
  { "a fixed key with Shift",   ksClassic,  { "Find=Alt+Shift+G", NULL },                     1, "Find: Alt+Shift+G is fixed (main window: Start rendering)" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, "Render", "Alt+G", 123 },
  { "a fixed key, Ctrl+Tab",    ksClassic,  { "Find=Ctrl+Tab", NULL },                        1, "Find: Ctrl+Tab is fixed (main window: Next window)" NOTHING_USED ("Find"), "Find", FIND_DEFAULT, NULL, NULL, 123 },
  { "main window keeps its key",ksClassic,  { "Exit=Ctrl+K", NULL },                          0, NULL, "Exit", "Ctrl+K, Alt+X", NULL, NULL, 124 },
  { "empty main-window line",   ksClassic,  { "Render=", NULL },                              0, NULL, "Render", "Alt+G", NULL, NULL, 123 },
  { "F5 moves without a note",  ksClassic,  { "Find=F5", NULL },                              0, NULL, "Find", "F5", "StartRendering", "", 121 },
  { "an editor line",           ksClassic,  { "Version=1", "Find=Ctrl+K", NULL },             0, NULL, "Find", "Ctrl+K", NULL, NULL, 122 },
} ;

void RunParseCases (const ParseCase *Cases, size_t Count)
{
  KeymapState state ;
  for (size_t i = 0 ; i < Count ; i++)
  {
    const ParseCase &p = Cases [i] ;
    CHECK_CONTEXT ("case \"%s\"", p.Name) ;
    KeySetActive = p.Set ;
    std::string              section = SectionOf (p.Lines) ;
    KeyMapVector             map ;
    std::vector<std::string> problems ;
    map.push_back (KeyBinding ()) ;                 // KeymapParse starts from the set's keys, whatever the map held
    KeymapParse (section.c_str (), map, problems) ;
    CHECK_EQ ((int) problems.size (), p.Problems) ;
    if (p.Problem != NULL && !problems.empty ())
      CHECK_EQ (problems [0], std::string (p.Problem)) ;
    CHECK_EQ (Keys (map, p.Command1), std::string (p.Keys1)) ;
    if (p.Command2 != NULL)
      CHECK_EQ (Keys (map, p.Command2), std::string (p.Keys2)) ;
    CHECK_EQ ((int) map.size (), p.Size) ;
    CHECK_EQ (Duplicates (map), std::string ("")) ;
  }
}

} // namespace

TEST_GROUP (KeymapParseLines)
{
  RunParseCases (ParseCases, sizeof (ParseCases) / sizeof (ParseCases [0])) ;

  // problems are added to the list given, not put in place of it
  KeymapState state ;
  KeySetActive = ksClassic ;
  static const char * const Lines [] = { "Base=classic", "Nope=Ctrl+K", NULL } ;
  std::string              section = SectionOf (Lines) ;
  KeyMapVector             map ;
  std::vector<std::string> problems (1, "earlier") ;
  KeymapParse (section.c_str (), map, problems) ;
  CHECK_CONTEXT ("") ;
  CHECK_EQ ((int) problems.size (), 2) ;
  CHECK_EQ (problems [0], std::string ("earlier")) ;
  // no section at all: the set's keys
  problems.clear () ;
  KeymapParse (NULL, map, problems) ;
  CHECK_EQ ((int) map.size (), 123) ;
  CHECK (problems.empty ()) ;
}

TEST_GROUP (KeymapParseWithoutBase)
{
  RunParseCases (NoBaseCases, sizeof (NoBaseCases) / sizeof (NoBaseCases [0])) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the Key Bindings page's rules, without the page (keydialog.cpp): KeyDialogAssign refuses a key Windows needs, a key
// that types a character and a main-window command's key without Ctrl or Alt (in that order); asks before an Alt + menu
// letter key that is not already the command's (unless TakeMenuKey); says when the key is the command's already, asks
// before taking it from another command (unless Move), and otherwise adds it after the command's keys.

namespace
{

struct AssignStep
{
  const char  *Command ;
  BYTE        Mods ;
  UINT        Vk ;
  bool        Move ;
  bool        TakeMenuKey ;
  int         Result ;
  const char  *Keys ;             // the command's keys afterwards
  const char  *Other ;            // another command afterwards; NULL: none
  const char  *OtherKeys ;
  int         Size ;
} ;

// one map, the steps in order; the menu bar has File, Edit, Search and Text
const AssignStep AssignSteps [] =
{
  { "Find",                 0,        0,          false, false, kaNothing,              FIND_DEFAULT, NULL, NULL, 123 },
  { "Find",                 A_,       VK_F4,      false, false, kaRefusedSystem,        FIND_DEFAULT, NULL, NULL, 123 },
  { "Find",                 S_,       VK_F10,     true,  true,  kaRefusedSystem,        FIND_DEFAULT, NULL, NULL, 123 },
  { "Render",               A_,       VK_F4,      false, false, kaRefusedSystem,        "Alt+G", NULL, NULL, 123 },
  { "Find",                 0,        'K',        false, false, kaRefusedPrintable,     FIND_DEFAULT, NULL, NULL, 123 },
  { "Find",                 S_,       'K',        true,  true,  kaRefusedPrintable,     FIND_DEFAULT, NULL, NULL, 123 },
  { "Render",               0,        'K',        false, false, kaRefusedPrintable,     "Alt+G", NULL, NULL, 123 },
  { "Render",               0,        VK_RETURN,  false, false, kaRefusedPlain,         "Alt+G", NULL, NULL, 123 },
  { "Render",               S_,       VK_HOME,    true,  true,  kaRefusedPlain,         "Alt+G", NULL, NULL, 123 },
  { "Render",               0,        VK_F11,     false, false, kaAdded,                "Alt+G, F11", NULL, NULL, 124 },
  { "Find",                 C_,       'K',        false, false, kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K", NULL, NULL, 125 },
  { "Find",                 C_,       'K',        false, false, kaAlready,              "Ctrl+F, Alt+F3, Ctrl+K", NULL, NULL, 125 },
  { "Find",                 C_,       'J',        false, false, kaNeedsMove,            "Ctrl+F, Alt+F3, Ctrl+K", "JoinLines", "Ctrl+J", 125 },
  { "Find",                 C_,       'J',        true,  false, kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J", "JoinLines", "", 125 },
  { "Find",                 A_,       'E',        false, false, kaNeedsMenuKeyConfirm,  "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J", NULL, NULL, 125 },
  { "Find",                 A_ | S_,  'E',        true,  false, kaNeedsMenuKeyConfirm,  "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J", NULL, NULL, 125 },
  { "Find",                 A_,       'E',        false, true,  kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J, Alt+E", NULL, NULL, 126 },
  { "Find",                 A_,       'E',        false, false, kaAlready,              "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J, Alt+E", NULL, NULL, 126 },
  { "Replace",              A_,       'E',        false, false, kaNeedsMenuKeyConfirm,  "Ctrl+H, Ctrl+Alt+F3", NULL, NULL, 126 },
  { "Replace",              A_,       'E',        false, true,  kaNeedsMove,            "Ctrl+H, Ctrl+Alt+F3", NULL, NULL, 126 },
  { "Replace",              A_,       'E',        true,  true,  kaAdded,                "Ctrl+H, Ctrl+Alt+F3, Alt+E", "Find", "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J", 126 },
  { "Find",                 C_ | A_,  'Z',        false, false, kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J, Ctrl+Alt+Z", NULL, NULL, 127 },
  { "Find",                 C_,       'E',        false, false, kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J, Ctrl+Alt+Z, Ctrl+E", NULL, NULL, 128 },
  { "Find",                 A_,       'Z',        false, false, kaAdded,                "Ctrl+F, Alt+F3, Ctrl+K, Ctrl+J, Ctrl+Alt+Z, Ctrl+E, Alt+Z", NULL, NULL, 129 },
  { "Exit",                 A_,       'S',        false, false, kaNeedsMenuKeyConfirm,  "Alt+X", "SelectFileAndRender", "Alt+S", 129 },
  { "SelectFileAndRender",  A_,       'S',        false, false, kaAlready,              "Alt+S", NULL, NULL, 129 },
} ;

} // namespace

TEST_GROUP (KeymapDialogAssign)
{
  KeymapState state ;
  KeySetActive = ksClassic ;
  KeymapSetDefaults (DefaultKeys) ;
  KeymapSetMenuBar ("FFile\nEEdit\nSSearch\nTText\n") ;
  KeyMapVector map = SetMap (ksClassic) ;

  CHECK_EQ (KeyDialogAssign (map, -1, C_, 'K', true, true), (int) kaNothing) ;
  CHECK_EQ (KeyDialogAssign (map, EditCommandCount, C_, 'K', true, true), (int) kaNothing) ;
  CHECK_EQ ((int) map.size (), 123) ;
  for (size_t i = 0 ; i < sizeof (AssignSteps) / sizeof (AssignSteps [0]) ; i++)
  {
    const AssignStep &a = AssignSteps [i] ;
    CHECK_CONTEXT ("step %d: %s, %s%s%s", (int) i + 1, a.Command, KeyToString (a.Mods, a.Vk).c_str (),
                   a.Move ? ", move" : "", a.TakeMenuKey ? ", take menu key" : "") ;
    CHECK_EQ (KeyDialogAssign (map, Cmd (a.Command), a.Mods, a.Vk, a.Move, a.TakeMenuKey), a.Result) ;
    CHECK_EQ (Keys (map, a.Command), std::string (a.Keys)) ;
    if (a.Other != NULL)
      CHECK_EQ (Keys (map, a.Other), std::string (a.OtherKeys)) ;
    CHECK_EQ ((int) map.size (), a.Size) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK_EQ (Duplicates (map), std::string ("")) ;
}

// KeyDialogRemove takes a key from a command only if the command has it; KeyDialogResetCommand gives a command its
// default keys (DefaultKeys) back, except one another command has now. KeyDialogStatus describes the captured key;
// KeyDialogRows lists the commands that match every word of the filter (in category, label, name or keys, case ignored),
// sorted by category, then label. CaptureKeyMessage takes a key press that is not a modifier.
TEST_GROUP (KeymapDialogEdits)
{
  KeymapState state ;
  KeySetActive = ksClassic ;
  KeymapSetDefaults (DefaultKeys) ;
  KeyMapVector map = SetMap (ksClassic) ;

  KeyDialogRemove (map, Cmd ("Find"), C_, 'F') ;
  CHECK_EQ (Keys (map, "Find"), std::string ("Alt+F3")) ;
  KeyDialogRemove (map, Cmd ("Find"), C_, 'J') ;          // JoinLines's key
  CHECK_EQ (Keys (map, "JoinLines"), std::string ("Ctrl+J")) ;
  KeyDialogRemove (map, Cmd ("Find"), C_, 'K') ;          // nobody's
  CHECK_EQ ((int) map.size (), 122) ;

  CHECK_EQ (KeyDialogAssign (map, Cmd ("Find"), C_, 'K', false), (int) kaAdded) ;
  CHECK_EQ (KeyDialogAssign (map, Cmd ("Replace"), A_, VK_F3, true), (int) kaAdded) ;
  CHECK_EQ (KeyDialogAssign (map, Cmd ("Replace"), C_, 'F', true), (int) kaAdded) ;
  KeyDialogResetCommand (map, Cmd ("Find")) ;
  CHECK_EQ (Keys (map, "Find"), std::string ("")) ;         // both its defaults are Replace's now
  KeyDialogResetCommand (map, Cmd ("Replace")) ;
  CHECK_EQ (Keys (map, "Replace"), std::string ("Ctrl+H, Ctrl+Alt+F3")) ;
  KeyDialogResetCommand (map, Cmd ("Find")) ;
  CHECK_EQ (Keys (map, "Find"), std::string (FIND_DEFAULT)) ;
  CHECK_EQ (MapDifference (map, SetMap (ksClassic)), std::string ("")) ;
  CHECK_EQ (KeyDialogAssign (map, Cmd ("LineDuplicate"), C_, 'K', false), (int) kaAdded) ;
  KeyDialogResetCommand (map, Cmd ("LineDuplicate")) ;
  CHECK_EQ (Keys (map, "LineDuplicate"), std::string ("")) ;

  // the status line
  KeymapSetMenuBar ("FFile\nEEdit\n") ;
  static const struct { const char *Command ; BYTE Mods ; UINT Vk ; bool Have ; const char *Text ; } Status [] =
  {
    { "Find",   0,        0,          false, "Press the new key in the field above; click another control to leave it." },
    { "Find",   A_,       VK_F4,      true,  "Not allowed: Alt+F4 belongs to Windows (Windows: closes POV-Ray)" },
    { "Find",   0,        VK_APPS,    true,  "Not allowed: Menu belongs to Windows (Windows: opens the context menu)" },
    { "Find",   S_,       'K',        true,  "Not allowed: Shift+K types a character" },
    { "Render", 0,        VK_RETURN,  true,  "Not allowed for a main-window command: Enter has neither Ctrl nor Alt, and the main window would take it from the editor, the message pane and the toolbar's fields" },
    { "Find",   C_,       'K',        true,  "Ctrl+K: not used" },
    { "Find",   C_,       'F',        true,  "Ctrl+F: already a key of this command" },
    { "Find",   C_,       'J',        true,  "Ctrl+J: used by Join lines" },
    { "Find",   C_ | A_,  'Z',        true,  "Ctrl+Alt+Z: not used. Warning: Ctrl+Alt is AltGr on some keyboards" },
    { "Find",   A_,       'E',        true,  "Alt+E: not used. Warning: it opens the Edit menu" },
    { "Find",   A_ | S_,  'F',        true,  "Alt+Shift+F: not used. Warning: it opens the File menu" },
    { "Find",   A_,       'X',        true,  "Alt+X: used by Exit POV-Ray" },
  } ;
  for (size_t i = 0 ; i < sizeof (Status) / sizeof (Status [0]) ; i++)
  {
    CaptureState c ;
    c.Mods = Status [i].Mods ;
    c.Vk = Status [i].Vk ;
    c.Have = Status [i].Have ;
    c.Types = false ;
    CHECK_CONTEXT ("status %d", (int) i + 1) ;
    CHECK_EQ (KeyDialogStatus (map, Cmd (Status [i].Command), c), std::string (Status [i].Text)) ;
  }

  // the rows
  CHECK_CONTEXT ("") ;
  std::vector<int> all = KeyDialogRows (map, "") ;
  CHECK_EQ ((int) all.size (), CommandRows) ;
  CHECK_EQ ((int) KeyDialogRows (map, NULL).size (), CommandRows) ;
  std::string order ;
  for (size_t i = 1 ; i < all.size () ; i++)
  {
    const EditCommand &a = EditCommands [all [i - 1]] ;
    const EditCommand &b = EditCommands [all [i]] ;
    if (a.Category > b.Category || (a.Category == b.Category && _stricmp (a.Label, b.Label) > 0))
      order += std::string (a.Name) + " before " + b.Name + "; " ;
  }
  CHECK_EQ (order, std::string ("")) ;
  std::vector<int> join = KeyDialogRows (map, "JOIN lines") ;
  CHECK_EQ ((int) join.size (), 1) ;
  CHECK (join.size () == 1 && join [0] == Cmd ("JoinLines")) ;
  std::vector<int> byKey = KeyDialogRows (map, "ctrl+j") ;
  CHECK (byKey.size () == 1 && byKey [0] == Cmd ("JoinLines")) ;
  CHECK (KeyDialogRows (map, "zzzzzz").empty ()) ;
  std::vector<int> mainRows = KeyDialogRows (map, "main window") ;
  std::string notMain ;
  for (size_t i = 0 ; i < mainRows.size () ; i++)
    if (!IsMainWindowCommand (mainRows [i]))
      notMain += std::string (EditCommands [mainRows [i]].Name) + " " ;
  CHECK_EQ ((int) mainRows.size (), 75) ;
  CHECK_EQ (notMain, std::string ("")) ;

  // the capture field (the modifiers come from the keyboard's state and are not checked)
  CaptureState c = { 0, 0, false } ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_GETDLGCODE, 0, 0), (LRESULT) DLGC_WANTALLKEYS) ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_KEYDOWN, VK_SHIFT, 0), (LRESULT) 0) ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_SYSKEYDOWN, VK_MENU, 0), (LRESULT) 0) ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_KEYDOWN, VK_PROCESSKEY, 0), (LRESULT) 0) ;
  CHECK (!c.Have) ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_KEYDOWN, VK_F7, 0), (LRESULT) 1) ;
  CHECK (c.Have && c.Vk == VK_F7) ;
  CHECK_EQ (CaptureKeyMessage (&c, WM_CHAR, 'a', 0), (LRESULT) 0) ;
  CHECK_EQ (c.Vk, (UINT) VK_F7) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the old editor's keys (keymap.h above CodeMaxBinding): one byte version 1, a DWORD count, then 18-byte records (WORD
// command, BYTE modifiers, 3 pad bytes, DWORD key, then the second keystroke the same way), little-endian. A value that
// is anything else is refused whole, with a reason; so is one with no binding or without one of the plain movement and
// deletion keys the old editor always had.

namespace
{

struct CodeMaxKey
{
  WORD        Cmd ;
  const char  *Key ;
  const char  *Key2 ;             // second keystroke; NULL: none
} ;

// CodeMax's default keys as the old editor stored them when never changed: the classic table's first 87 keys without the
// 9 of Save ... Print and the 3 of NewLine and Cancel, 75 bindings, by CodeMax command number
const CodeMaxKey CodeMaxDefaults [] =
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

const size_t CodeMaxDefaultCount = sizeof (CodeMaxDefaults) / sizeof (CodeMaxDefaults [0]) ;

// the ten plain keys the old editor always had: Left, Right, Up, Down, Home, End, PageUp, PageDown, Backspace, Delete
const CodeMaxKey PlainKeys [] =
{
  { 203, "Left" },  { 201, "Right" },  { 149, "Up" },  { 157, "Down" },  { 165, "Home" },
  { 155, "End" },   { 144, "PageUp" }, { 146, "PageDown" }, { 194, "Backspace" }, { 195, "Delete" },
} ;

CodeMaxBinding Binding (const CodeMaxKey &k)
{
  CodeMaxBinding b = { k.Cmd, 0, 0, 0, 0 } ;
  KeyFromString (k.Key, &b.Mods1, &b.Vk1) ;
  if (k.Key2 != NULL)
    KeyFromString (k.Key2, &b.Mods2, &b.Vk2) ;
  return (b) ;
}

std::vector<CodeMaxBinding> Bindings (const CodeMaxKey *Keys, size_t Count)
{
  std::vector<CodeMaxBinding> v ;
  for (size_t i = 0 ; i < Count ; i++)
    v.push_back (Binding (Keys [i])) ;
  return (v) ;
}

void PutDword (std::string &s, DWORD v)
{
  for (int i = 0 ; i < 4 ; i++)
    s += (char) ((v >> (8 * i)) & 0xff) ;
}

// the registry value for these bindings; Pad fills the pad bytes
std::string Blob (const std::vector<CodeMaxBinding> &Keys, char Pad = 0, BYTE Version = 1)
{
  std::string s (1, (char) Version) ;
  PutDword (s, (DWORD) Keys.size ()) ;
  for (size_t i = 0 ; i < Keys.size () ; i++)
  {
    const CodeMaxBinding &k = Keys [i] ;
    s += (char) (k.Cmd & 0xff) ;
    s += (char) (k.Cmd >> 8) ;
    s += (char) k.Mods1 ;
    s += std::string (3, Pad) ;
    PutDword (s, k.Vk1) ;
    s += (char) k.Mods2 ;
    s += std::string (3, Pad) ;
    PutDword (s, k.Vk2) ;
  }
  return (s) ;
}

std::string Describe (const CodeMaxBinding &b)
{
  return (std::to_string (b.Cmd) + " " + ModsVk (b.Mods1, b.Vk1) + " " + ModsVk (b.Mods2, b.Vk2)) ;
}

} // namespace

TEST_GROUP (KeymapCodeMaxDecode)
{
  std::vector<CodeMaxBinding> plain = Bindings (PlainKeys, sizeof (PlainKeys) / sizeof (PlainKeys [0])) ;
  std::vector<CodeMaxBinding> out ;
  std::string                 why ;

  // the ten plain keys, and one binding of two keystrokes after them: every field read back
  std::vector<CodeMaxBinding> keys = plain ;
  CodeMaxKey two = { 0x1234, "Ctrl+K", "Ctrl+Alt+Shift+F12" } ;
  keys.push_back (Binding (two)) ;
  std::string blob = Blob (keys) ;
  CHECK_EQ (blob.size (), (size_t) (5 + 18 * 11)) ;
  CHECK (DecodeCodeMaxKeys (blob, out, &why)) ;
  if (CHECK_EQ (out.size (), keys.size ()))
    for (size_t i = 0 ; i < out.size () ; i++)
    {
      CHECK_CONTEXT ("binding %d", (int) i + 1) ;
      CHECK_EQ (Describe (out [i]), Describe (keys [i])) ;
    }
  CHECK_CONTEXT ("") ;
  // the pad bytes are not looked at
  CHECK (DecodeCodeMaxKeys (Blob (keys, (char) 0xcc), out, &why)) ;
  CHECK_EQ (out.size (), keys.size ()) ;

  static const struct { const char *Name ; int Change ; const char *Why ; } Bad [] =
  {
    { "empty",              0, "it is 0 bytes long, too short to hold anything" },
    { "four bytes",         1, "it is 4 bytes long, too short to hold anything" },
    { "version 2",          2, "its format number is 2, and only 1 is known" },
    { "one byte short",     3, "it is 202 bytes long, where 11 bindings take 203" },
    { "one byte more",      4, "it is 204 bytes long, where 11 bindings take 203" },
    { "count too large",    5, "it is 203 bytes long, where 5000 bindings take more" },
    { "no binding",         6, "it holds no bindings at all" },
    { "command 0",          7, "binding 11 of 11 is not one the old editor could have written" },
    { "no key",             8, "binding 11 of 11 is not one the old editor could have written" },
    { "key FF",             9, "binding 11 of 11 is not one the old editor could have written" },
    { "modifier bit 8",    10, "binding 11 of 11 is not one the old editor could have written" },
    { "second key FF",     11, "binding 11 of 11 is not one the old editor could have written" },
    { "modifier, no key",  12, "binding 11 of 11 is not one the old editor could have written" },
    { "no Left",           13, "it does not give Left to CodeMax command 203, left, which the old editor always did" },
    { "Ctrl+Left only",    14, "it does not give Left to CodeMax command 203, left, which the old editor always did" },
    { "no Delete",         15, "it does not give Delete to CodeMax command 195, delete, which the old editor always did" },
    { "Delete two-stroke", 16, "it does not give Delete to CodeMax command 195, delete, which the old editor always did" },
  } ;
  for (size_t i = 0 ; i < sizeof (Bad) / sizeof (Bad [0]) ; i++)
  {
    std::vector<CodeMaxBinding> k = keys ;
    std::string                 b ;
    switch (Bad [i].Change)
    {
      case 0 :  b = "" ; break ;
      case 1 :  b = blob.substr (0, 4) ; break ;
      case 2 :  b = Blob (k, 0, 2) ; break ;
      case 3 :  b = blob.substr (0, blob.size () - 1) ; break ;
      case 4 :  b = blob + "x" ; break ;
      case 5 :  b = blob ; b [1] = (char) 0x88 ; b [2] = (char) 0x13 ; break ;      // 5000 = 0x1388
      case 6 :  b = Blob (std::vector<CodeMaxBinding> ()) ; break ;
      case 7 :  k.back ().Cmd = 0 ; b = Blob (k) ; break ;
      case 8 :  k.back ().Vk1 = 0 ; b = Blob (k) ; break ;
      case 9 :  k.back ().Vk1 = 0xff ; b = Blob (k) ; break ;
      case 10 : k.back ().Mods1 = 8 ; b = Blob (k) ; break ;
      case 11 : k.back ().Vk2 = 0xff ; b = Blob (k) ; break ;
      case 12 : k.back ().Vk2 = 0 ; k.back ().Mods2 = HOTKEYF_SHIFT ; b = Blob (k) ; break ;
      case 13 : k.erase (k.begin ()) ; b = Blob (k) ; break ;
      case 14 : k [0].Mods1 = C_ ; b = Blob (k) ; break ;
      case 15 : k.erase (k.begin () + 9) ; b = Blob (k) ; break ;
      case 16 : k [9].Vk2 = 'K' ; b = Blob (k) ; break ;
    }
    CHECK_CONTEXT ("value \"%s\"", Bad [i].Name) ;
    out.assign (3, CodeMaxBinding ()) ;
    why = "" ;
    CHECK (!DecodeCodeMaxKeys (b, out, &why)) ;
    CHECK_EQ (why, std::string (Bad [i].Why)) ;
    CHECK (out.empty ()) ;
  }

  // the untouched defaults, in any order, and nothing else
  CHECK_CONTEXT ("") ;
  std::vector<CodeMaxBinding> defaults = Bindings (CodeMaxDefaults, CodeMaxDefaultCount) ;
  CHECK_EQ (CodeMaxDefaultCount, (size_t) 75) ;
  CHECK (DecodeCodeMaxKeys (Blob (defaults), out, &why)) ;
  CHECK (CodeMaxKeysUnaltered (out)) ;
  std::vector<CodeMaxBinding> reversed (defaults.rbegin (), defaults.rend ()) ;
  CHECK (CodeMaxKeysUnaltered (reversed)) ;
  std::vector<CodeMaxBinding> fewer (defaults.begin () + 1, defaults.end ()) ;
  CHECK (!CodeMaxKeysUnaltered (fewer)) ;
  std::vector<CodeMaxBinding> more = defaults ;
  more.push_back (Binding (two)) ;
  CHECK (!CodeMaxKeysUnaltered (more)) ;
  CHECK (!CodeMaxKeysUnaltered (plain)) ;
}

// ImportCodeMaxKeys: the classic map with the old keys' differences from CodeMax's defaults. A default the user removed
// goes; a key the user added comes in and leaves the command that had it. A key of two strokes, a key the old main window
// kept, a command this editor has no row for, a key that types a character and a key Windows needs are named in Skipped.
TEST_GROUP (KeymapCodeMaxImport)
{
  KeymapState                 state ;
  std::vector<CodeMaxBinding> defaults = Bindings (CodeMaxDefaults, CodeMaxDefaultCount) ;
  KeyMapVector                classic = SetMap (ksClassic) ;
  KeyMapVector                map ;
  std::vector<std::string>    skipped ;

  // unchanged: the classic map whatever the map held before
  map.push_back (KeyBinding ()) ;
  CHECK_EQ (ImportCodeMaxKeys (defaults, map, skipped), 0) ;
  CHECK_EQ (MapDifference (map, classic), std::string ("")) ;
  CHECK (skipped.empty ()) ;

  // each default removed in turn: that key goes from the map, and it is one change (which also shows that each of the 75
  // CodeMax commands is on the classic row that has the key)
  std::string notRemoved ;
  for (size_t i = 0 ; i < CodeMaxDefaultCount ; i++)
  {
    std::vector<CodeMaxBinding> keys = defaults ;
    keys.erase (keys.begin () + i) ;
    skipped.clear () ;
    int changes = ImportCodeMaxKeys (keys, map, skipped) ;
    if (changes != 1 || FindKey (map, defaults [i].Mods1, defaults [i].Vk1) >= 0 || map.size () != 122 || !skipped.empty ())
      notRemoved += std::to_string (defaults [i].Cmd) + " " + CodeMaxDefaults [i].Key + "; " ;
  }
  CHECK_EQ (notRemoved, std::string ("")) ;

  static const struct
  {
    const char  *Name ;
    CodeMaxKey  Key ;
    int         Changes ;
    const char  *Skipped ;        // NULL: none
    const char  *Command ;
    const char  *Keys ;
    const char  *Other ;
    const char  *OtherKeys ;
  } Added [] =
  {
    { "a free key",           { 176, "Ctrl+K" },              1, NULL, "FindNext", "F3, Ctrl+K", NULL, NULL },
    { "another row's key",    { 176, "Ctrl+J" },              1, NULL, "FindNext", "F3, Ctrl+J", "JoinLines", "" },
    { "the row's own key",    { 142, "Ctrl+Alt+Right" },      0, NULL, "ParaDown", "Ctrl+Alt+Right", NULL, NULL },
    { "a default twice",      { 186, "Insert" },              0, NULL, "EditToggleOvertype", "Insert", NULL, NULL },
    { "two strokes",          { 178, "Ctrl+K", "Ctrl+F" },    0, "Ctrl+K then Ctrl+F (CodeMax command 178, find): keys of two strokes cannot be bound", "Find", FIND_DEFAULT, NULL, NULL },
    { "a main-window key",    { 176, "Alt+G" },               0, "Alt+G (CodeMax command 176, find next): the old main window kept this key (Start rendering), so it never acted in the editor", "Render", "Alt+G", NULL, NULL },
    { "no such row",          { 100, "Ctrl+K" },              0, "Ctrl+K (CodeMax command 100, upper-case the word): no command of this editor does that", "Find", FIND_DEFAULT, NULL, NULL },
    { "unknown command",      { 999, "Ctrl+K" },              0, "Ctrl+K (CodeMax command 999, not known): no command of this editor does that", "Find", FIND_DEFAULT, NULL, NULL },
    { "a character",          { 176, "K" },                   0, "K (CodeMax command 176, find next): it types a character", "FindNext", "F3", NULL, NULL },
    { "a Windows key",        { 176, "Alt+F4" },              0, "Alt+F4 (CodeMax command 176, find next): it belongs to Windows", "FindNext", "F3", NULL, NULL },
  } ;
  for (size_t i = 0 ; i < sizeof (Added) / sizeof (Added [0]) ; i++)
  {
    CHECK_CONTEXT ("added \"%s\"", Added [i].Name) ;
    std::vector<CodeMaxBinding> keys = defaults ;
    keys.push_back (Binding (Added [i].Key)) ;
    skipped.clear () ;
    CHECK_EQ (ImportCodeMaxKeys (keys, map, skipped), Added [i].Changes) ;
    CHECK_EQ ((int) skipped.size (), Added [i].Skipped != NULL ? 1 : 0) ;
    if (Added [i].Skipped != NULL && !skipped.empty ())
      CHECK_EQ (skipped [0], std::string (Added [i].Skipped)) ;
    CHECK_EQ (Keys (map, Added [i].Command), std::string (Added [i].Keys)) ;
    if (Added [i].Other != NULL)
      CHECK_EQ (Keys (map, Added [i].Other), std::string (Added [i].OtherKeys)) ;
  }

  // a key moved between commands: removed from Undo, added to Redo
  CHECK_CONTEXT ("moved") ;
  std::vector<CodeMaxBinding> keys = defaults ;
  for (size_t i = keys.size () ; i-- > 0 ; )
    if (keys [i].Cmd == 129 && keys [i].Mods1 == A_ && keys [i].Vk1 == VK_BACK)
      keys.erase (keys.begin () + i) ;
  CodeMaxKey redo = { 139, "Alt+Backspace" } ;
  keys.push_back (Binding (redo)) ;
  skipped.clear () ;
  CHECK_EQ (ImportCodeMaxKeys (keys, map, skipped), 2) ;
  CHECK_EQ (Keys (map, "Undo"), std::string ("Ctrl+Z")) ;
  CHECK_EQ (Keys (map, "Redo"), std::string ("Ctrl+Y, Alt+Backspace")) ;
  CHECK_EQ ((int) map.size (), 123) ;
}

//------------------------------------------------------------------------------------------------------------------------
// saving (KeymapSave): pvedit-keys.ini gets Version=1, the active set's Base line and a line for each command whose keys
// differ from DefaultKeys (an empty value for no key); a command back at its defaults loses its line; a save that
// changes nothing writes nothing. KeymapLoad reads the file back. The file is in EditIniDir, made a temporary folder.

TEST_GROUP (KeymapSave)
{
  KeymapState state ;
  TempFolder  folder ("keys") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string fake = NoSuchKey () ;
  EditRegistryBase = fake.c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  EditIniDir = folder.Path ().c_str () ;
  std::string file = folder.File ("pvedit-keys.ini") ;
  CHECK_EQ (KeysFileName (), file) ;
  CHECK_EQ (MacrosFileName (), folder.File ("pvedit-macros.ini")) ;

  KeySetActive = ksClassic ;
  KeymapSetDefaults (DefaultKeys) ;
  KeyMapVector map = DefaultKeys ;

  // the defaults: no command line
  CHECK (KeymapSave (map)) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=classic")) ;
  std::string bytes = ReadFileBytes (file) ;
  CHECK_EQ (bytes.substr (0, 46), std::string ("; POV-Ray for Windows key bindings: the editor")) ;

  // one command changed
  CHECK_EQ (KeyDialogAssign (map, Cmd ("Find"), C_, 'K', false), (int) kaAdded) ;
  KeyDialogRemove (map, Cmd ("Find"), C_, 'F') ;
  KeyDialogRemove (map, Cmd ("Find"), A_, VK_F3) ;
  CHECK (KeymapSave (map)) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=classic | Find=Ctrl+K")) ;

  // the same again: nothing written
  bytes = ReadFileBytes (file) ;
  std::string when = WriteTimeText (file) ;
  Sleep (20) ;
  CHECK (KeymapSave (map)) ;
  CHECK_EQ (ReadFileBytes (file), bytes) ;
  CHECK_EQ (WriteTimeText (file), when) ;
  CHECK (KeymapCreateFile ()) ;                    // the file is there: left alone
  CHECK_EQ (ReadFileBytes (file), bytes) ;

  // a key taken from another command: both lines, the other one empty; a comment of the user's own stays
  CHECK (WriteFileBytes (file, "; my own note\r\n" + bytes)) ;
  CHECK_EQ (KeyDialogAssign (map, Cmd ("Find"), C_, 'J', true), (int) kaAdded) ;
  CHECK (KeymapSave (map)) ;
  std::string section = SectionText (file, "Keys") ;
  CHECK (section.find ("Find=Ctrl+K, Ctrl+J") != std::string::npos) ;
  CHECK (section.find ("JoinLines=") != std::string::npos) ;
  CHECK (section.find ("JoinLines=Ctrl") == std::string::npos) ;
  CHECK (ReadFileBytes (file).find ("; my own note") != std::string::npos) ;

  // read back
  KeymapLoad () ;
  CHECK_EQ (KeySetActive, (int) ksClassic) ;
  CHECK (KeymapProblems.empty ()) ;
  CHECK_EQ (MapDifference (ActiveKeys, map), std::string ("")) ;
  CHECK_EQ (MapDifference (DefaultKeys, SetMap (ksClassic)), std::string ("")) ;

  // back to the defaults: the command lines go
  CHECK (KeymapSave (SetMap (ksClassic))) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=classic")) ;

  // another set: its Base line, and its keys are the defaults now
  KeySetActive = ksStandard ;
  KeymapSetDefaults (DefaultKeys) ;
  CHECK (KeymapSave (DefaultKeys)) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=standard")) ;
  KeySetActive = ksClassic ;
  KeymapLoad () ;
  CHECK_EQ (KeySetActive, (int) ksStandard) ;
  CHECK_EQ ((int) ActiveKeys.size (), 125) ;
  CHECK (KeymapProblems.empty ()) ;
  // the classic keys saved against the standard set: each command that differs gets its line (32 of them)
  CHECK (KeymapSave (SetMap (ksClassic))) ;
  section = SectionText (file, "Keys") ;
  CHECK_EQ (CountLines (KeySetDifferences (ksStandard, ksClassic)), 32) ;
  int lines = 1 ;
  for (size_t at = section.find (" | ") ; at != std::string::npos ; at = section.find (" | ", at + 3))
    lines++ ;
  CHECK_EQ (lines, 2 + 32) ;
  CHECK (section.find ("SaveAs=Ctrl+Shift+A") != std::string::npos) ;
  KeymapLoad () ;
  CHECK_EQ (MapDifference (ActiveKeys, SetMap (ksClassic)), std::string ("")) ;

  // a Base line that names no set: classic, and a problem
  CHECK (WritePrivateProfileStringA ("Keys", "Base", "foo", file.c_str ()) != 0) ;
  KeymapLoad () ;
  CHECK_EQ (KeySetActive, (int) ksClassic) ;
  CHECK_EQ ((int) KeymapProblems.size (), 1) ;
  if (!KeymapProblems.empty ())
    CHECK_EQ (KeymapProblems [0], std::string ("pvedit-keys.ini: Base=foo is not a key set (classic, standard or notepad++); Classic POV-Ray is used")) ;

  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// a change on the page Keyboard (KeymapChange): saved, read back and applied. If the file cannot be written, the keys
// count all the same until the program ends, those of the main window too, and the next change that can be saved saves
// them with it.

TEST_GROUP (KeymapChange)
{
  KeymapState state ;
  TempFolder  folder ("keys-change") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string fake = NoSuchKey () ;
  EditRegistryBase = fake.c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  EditIniDir = folder.Path ().c_str () ;
  const std::string file = folder.File ("pvedit-keys.ini") ;
  const int upper = FindCommandByName ("UpperCase") ;
  const int start = FindCommandByName ("StartRendering") ;     // a key of the main window
  auto has = [] (int Command, BYTE Mods, WORD Vk)
  {
    const int i = FindKey (ActiveKeys, Mods, Vk) ;
    return (i >= 0 && ActiveKeys [i].Command == Command) ;
  } ;

  KeySetActive = ksClassic ;
  KeymapSetDefaults (DefaultKeys) ;
  ActiveKeys = DefaultKeys ;

  CHECK_CONTEXT ("a file that can be written") ;
  KeyMapVector map = ActiveKeys ;
  CHECK_EQ (KeyDialogAssign (map, upper, C_, VK_F9, false), (int) kaAdded) ;
  CHECK (KeymapChange (map)) ;
  CHECK (has (upper, C_, VK_F9)) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=classic | UpperCase=Ctrl+Shift+U, Ctrl+F9")) ;

  CHECK_CONTEXT ("a file that cannot be written") ;
  const std::string bytes = ReadFileBytes (file) ;
  CHECK (SetFileAttributesA (file.c_str (), FILE_ATTRIBUTE_READONLY) != 0) ;
  map = ActiveKeys ;
  CHECK_EQ (KeyDialogAssign (map, upper, C_, VK_F8, false), (int) kaAdded) ;
  CHECK_EQ (KeyDialogAssign (map, start, C_, VK_F7, false), (int) kaAdded) ;
  CHECK (!KeymapChange (map)) ;
  CHECK_EQ (ReadFileBytes (file), bytes) ;
  CHECK (has (upper, C_, VK_F9)) ;
  CHECK (has (upper, C_, VK_F8)) ;
  CHECK (has (start, C_, VK_F7)) ;
  CHECK_EQ (MainWindowCommand (C_, VK_F7), (int) CM_STARTRENDER) ;

  CHECK_CONTEXT ("it can be written again") ;
  CHECK (SetFileAttributesA (file.c_str (), FILE_ATTRIBUTE_NORMAL) != 0) ;
  map = ActiveKeys ;
  KeyDialogRemove (map, upper, C_, VK_F9) ;
  CHECK (KeymapChange (map)) ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=classic | UpperCase=Ctrl+Shift+U, Ctrl+F8 | StartRendering=F5, Ctrl+F7")) ;
  CHECK (!has (upper, C_, VK_F9) && has (upper, C_, VK_F8) && has (start, C_, VK_F7)) ;
  CHECK_EQ (MainWindowCommand (C_, VK_F7), (int) CM_STARTRENDER) ;

  CHECK_CONTEXT ("the map that is in use, given to itself") ;
  const KeyMapVector used = ActiveKeys ;
  CHECK (SetFileAttributesA (file.c_str (), FILE_ATTRIBUTE_READONLY) != 0) ;
  KeyDialogRemove (ActiveKeys, start, C_, VK_F7) ;
  CHECK (!KeymapChange (ActiveKeys)) ;
  CHECK (ActiveKeys.size () + 1 == used.size () && !has (start, C_, VK_F7)) ;
  CHECK_EQ (MainWindowCommand (C_, VK_F7), 0) ;
  CHECK (SetFileAttributesA (file.c_str (), FILE_ATTRIBUTE_NORMAL) != 0) ;

  CHECK (folder.Remove ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the first start (KeymapStartup) with no keys file and no keys of an earlier editor to bring over: a new installation,
// which gets the Standard set, written into a new pvedit-keys.ini. An unattended start (EditMayCreate false) has the
// same keys but writes nothing: it makes neither the file nor the folder. (This path of KeymapStartup touches no editor
// window and asks nothing: it writes the file and calls KeymapLoad.)

TEST_GROUP (KeymapStartupNew)
{
  KeymapState state ;
  TempFolder  folder ("keys-startup") ;
  if (!CHECK (folder.Ok ()))
    return ;
  bool mayCreate = EditMayCreate ;
  bool noEarlier = EditNoEarlierInstallation ;
  std::string fake = NoSuchKey () ;
  EditRegistryBase = fake.c_str () ;
  EditNoEarlierInstallation = true ;

  CHECK_CONTEXT ("unattended, and the settings folder does not exist: it is not made") ;
  std::string missing = folder.Path () + "not-made\\" ;
  EditSettingsFolder = missing.c_str () ;
  EditIniDir = missing.c_str () ;
  EditMayCreate = false ;
  KeySetActive = ksClassic ;
  KeymapStartup () ;
  CHECK (GetFileAttributesA ((folder.Path () + "not-made").c_str ()) == INVALID_FILE_ATTRIBUTES) ;
  CHECK_EQ (KeySetActive, (int) ksStandard) ;
  CHECK_EQ (MapDifference (ActiveKeys, SetMap (ksStandard)), std::string ("")) ;
  CHECK (!KeySetQuestionDue ()) ;

  CHECK_CONTEXT ("unattended, and the settings folder is there: no file is written") ;
  EditSettingsFolder = folder.Path ().c_str () ;
  EditIniDir = folder.Path ().c_str () ;
  std::string file = folder.File ("pvedit-keys.ini") ;
  KeySetActive = ksClassic ;
  KeymapStartup () ;
  CHECK (GetFileAttributesA (file.c_str ()) == INVALID_FILE_ATTRIBUTES) ;
  CHECK_EQ (KeySetActive, (int) ksStandard) ;
  CHECK_EQ (MapDifference (ActiveKeys, SetMap (ksStandard)), std::string ("")) ;

  CHECK_CONTEXT ("an ordinary first start: the file is written and names the Standard set") ;
  EditMayCreate = true ;
  KeySetActive = ksClassic ;
  KeymapStartup () ;
  CHECK_EQ (SectionText (file, "Keys"), std::string ("Version=1 | Base=standard")) ;
  CHECK_EQ (KeySetActive, (int) ksStandard) ;
  CHECK_EQ (MapDifference (ActiveKeys, SetMap (ksStandard)), std::string ("")) ;
  CHECK (!KeySetQuestionDue ()) ;

  EditMayCreate = mayCreate ;
  EditNoEarlierInstallation = noEarlier ;
  CHECK_CONTEXT ("temporary folder removed") ;
  CHECK (folder.Remove ()) ;
}
