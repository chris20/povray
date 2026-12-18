//******************************************************************************
///
/// @file tests/windows/test_macros.cpp
///
/// Tests of the editor's keystroke macros in windows/cmedit/macros.cpp: steps as
/// text and the macros file.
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

#include <stdio.h>
#include <string>
#include <vector>

#include "check.h"

// The rules are pvedit-macros.ini's header (macros.cpp, MacrosFileHeader): a step is one of
//   Sci <Command>                        a Scintilla command (names as in pvedit-keys.ini)
//   Text "<text>"                        typed text; escapes \n \t \" \\ and \xNN
//   Cmd <HostCommand>                    a POV-Ray editor command
//   Find "<text>" [case] [word] [regexp] [up]
//   Replace "<text>" "<with>" [case] [word] [regexp] [all]
// with the command table's rules (keymap.h): a Sci step names a row that Scintilla runs (Sci set, no Post id), a Cmd
// step a row a macro may record (Macro). [Macro1] to [Macro10] hold the slots with a Name line, [Last] the last
// recording without one; a name is at most MACRO_NAME_MAX characters.
//
// Recording, playing and the Save Macro dialog need an editor window and are not called. MacrosLoad and MacrosSave are:
// they read and write pvedit-macros.ini in EditIniDir (pointed at a temporary folder), and MacrosLoad updates the menu
// items, of which there are none here. The groups put back the macro slots, their names, MacroProblems, EditIniDir,
// EditSettingsFolder and EditRegistryBase.

namespace
{

int Cmd (const char *Name)
{
  return (FindCommandByName (Name)) ;
}

MacroStep MakeStep (int Kind, const char *Command, const std::string &Text = "", const std::string &With = "", int Flags = 0)
{
  MacroStep s ;
  s.Kind = Kind ;
  s.Command = Command != NULL ? Cmd (Command) : -1 ;
  s.Text = Text ;
  s.With = With ;
  s.Flags = Flags ;
  return (s) ;
}

// a step as text of the test's own making, for comparing steps: kind, command name, text, with, flags
std::string Describe (const MacroStep &s)
{
  static const char * const Kinds [] = { "Sci", "Text", "Cmd", "Find", "Replace" } ;
  std::string r = s.Kind >= 0 && s.Kind <= msReplace ? Kinds [s.Kind] : "kind " + std::to_string (s.Kind) ;
  if (s.Kind == msSci || s.Kind == msCmd)
    r += std::string (" ") + (s.Command >= 0 && s.Command < EditCommandCount ? EditCommands [s.Command].Name : "(none)") ;
  if (s.Kind == msText || s.Kind == msFind || s.Kind == msReplace)
    r += " [" + s.Text + "]" ;
  if (s.Kind == msReplace)
    r += " [" + s.With + "]" ;
  if (s.Kind == msFind || s.Kind == msReplace)
    r += " flags " + std::to_string (s.Flags) ;
  return (r) ;
}

std::string Describe (const Macro &m)
{
  std::string r ;
  for (size_t i = 0 ; i < m.size () ; i++)
    r += (i > 0 ? " / " : "") + Describe (m [i]) ;
  return (r) ;
}

// the macro slots, their names, MacroProblems and the folders, saved when made and put back when destroyed
class MacroState
{
public:
  MacroState () : m_Problems (MacroProblems), m_IniDir (EditIniDir), m_Folder (EditSettingsFolder), m_Registry (EditRegistryBase)
  {
    for (int i = 0 ; i <= MACRO_LAST ; i++)
    {
      m_Macros [i] = Macros [i] ;
      m_Names [i] = MacroNames [i] ;
    }
  }

  ~MacroState ()
  {
    for (int i = 0 ; i <= MACRO_LAST ; i++)
    {
      Macros [i] = m_Macros [i] ;
      MacroNames [i] = m_Names [i] ;
    }
    MacroProblems = m_Problems ;
    EditIniDir = m_IniDir ;
    EditSettingsFolder = m_Folder ;
    EditRegistryBase = m_Registry ;
  }

private:
  Macro                    m_Macros [MACRO_SLOTS + 1] ;
  std::string              m_Names [MACRO_SLOTS + 1] ;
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

std::string NoSuchKey (void)
{
  char name [128] ;
  sprintf (name, "Software\\POV-Ray-Tests-NoSuchKey-%lu-%lu", (unsigned long) GetCurrentProcessId (), (unsigned long) GetTickCount ()) ;
  return (name) ;
}

//------------------------------------------------------------------------------------------------------------------------
// steps written

struct ToStringCase
{
  int         Kind ;
  const char  *Command ;          // msSci, msCmd
  const char  *Text ;
  const char  *With ;
  int         Flags ;
  const char  *Written ;
} ;

const ToStringCase ToStringCases [] =
{
  { msSci,      "LineDuplicate",      "",                         "",       0,                  "Sci LineDuplicate" },
  { msSci,      "NewLine",            "",                         "",       0,                  "Sci NewLine" },
  { msSci,      "SelectionDuplicate", "",                         "",       0,                  "Sci SelectionDuplicate" },
  { msCmd,      "JoinLines",          "",                         "",       0,                  "Cmd JoinLines" },
  { msCmd,      "FindWordNext",       "",                         "",       0,                  "Cmd FindWordNext" },
  // text in double quotes; the escapes of the header, and \xNN for any other byte that is not printable ASCII
  { msText,     NULL,                 "abc",                      "",       0,                  "Text \"abc\"" },
  { msText,     NULL,                 " spaced  out ",            "",       0,                  "Text \" spaced  out \"" },
  { msText,     NULL,                 "a\\b",                     "",       0,                  "Text \"a\\\\b\"" },
  { msText,     NULL,                 "say \"hi\"",               "",       0,                  "Text \"say \\\"hi\\\"\"" },
  { msText,     NULL,                 "\n",                       "",       0,                  "Text \"\\n\"" },
  { msText,     NULL,                 "\t",                       "",       0,                  "Text \"\\t\"" },
  { msText,     NULL,                 "if (a) {\n\tb = \"x\\y\";\n}", "",   0,                  "Text \"if (a) {\\n\\tb = \\\"x\\\\y\\\";\\n}\"" },
  { msText,     NULL,                 "\r\n",                     "",       0,                  "Text \"\\x0D\\n\"" },
  { msText,     NULL,                 "\x01\x1f\x7f",             "",       0,                  "Text \"\\x01\\x1F\\x7F\"" },
  { msText,     NULL,                 "\xc3\xa9t\xc3\xa9",        "",       0,                  "Text \"\\xC3\\xA9t\\xC3\\xA9\"" },
  { msText,     NULL,                 "~ !#'=;",                  "",       0,                  "Text \"~ !#'=;\"" },
  // Find: the text and the options case, word, regexp, up in that order; "all" is Replace's
  { msFind,     NULL,                 "foo",                      "",       0,                  "Find \"foo\"" },
  { msFind,     NULL,                 "foo",                      "",       mfCase,             "Find \"foo\" case" },
  { msFind,     NULL,                 "foo",                      "",       mfWord | mfUp,      "Find \"foo\" word up" },
  { msFind,     NULL,                 "foo",                      "",       mfCase | mfWord | mfRegExp | mfUp, "Find \"foo\" case word regexp up" },
  { msFind,     NULL,                 "foo",                      "",       mfAll,              "Find \"foo\"" },
  { msFind,     NULL,                 "a\tb",                     "",       mfRegExp,           "Find \"a\\tb\" regexp" },
  // Replace: the two texts and the options case, word, regexp, all; "up" is Find's
  { msReplace,  NULL,                 "a",                        "b",      0,                  "Replace \"a\" \"b\"" },
  { msReplace,  NULL,                 "a",                        "",       mfAll,              "Replace \"a\" \"\" all" },
  { msReplace,  NULL,                 "a",                        "b",      mfCase | mfWord,    "Replace \"a\" \"b\" case word" },
  { msReplace,  NULL,                 "a\"",                      "b\n",    mfRegExp | mfAll | mfUp, "Replace \"a\\\"\" \"b\\n\" regexp all" },
} ;

} // namespace

// Each step written as the header says, and the written text read back gives the same text when written again.
TEST_GROUP (MacrosStepToString)
{
  for (size_t i = 0 ; i < sizeof (ToStringCases) / sizeof (ToStringCases [0]) ; i++)
  {
    const ToStringCase &c = ToStringCases [i] ;
    CHECK_CONTEXT ("step %s", c.Written) ;
    MacroStep   s = MakeStep (c.Kind, c.Command, c.Text, c.With, c.Flags) ;
    CHECK_EQ (MacroStepToString (s), std::string (c.Written)) ;
    MacroStep   back = MakeStep (msSci, "NewLine") ;
    std::string problem ;
    CHECK (MacroStepFromString (c.Written, &back, &problem)) ;
    CHECK_EQ (MacroStepToString (back), std::string (c.Written)) ;
  }
}

//------------------------------------------------------------------------------------------------------------------------
// steps read

namespace
{

struct FromStringCase
{
  const char  *Text ;
  bool        Ok ;
  int         Kind ;
  const char  *Command ;
  const char  *StepText ;
  const char  *With ;
  int         Flags ;
  const char  *Problem ;          // when refused
} ;

const FromStringCase FromStringCases [] =
{
  // read: the kind and command names in any case, blanks (spaces and tabs) around the words
  { "Sci LineDuplicate",                  true,  msSci,     "LineDuplicate",      "",     "",   0,                                    NULL },
  { "  sci   lineduplicate  ",            true,  msSci,     "LineDuplicate",      "",     "",   0,                                    NULL },
  { "Sci\tNewLine",                       true,  msSci,     "NewLine",            "",     "",   0,                                    NULL },
  { "Sci SelectionDuplicate",             true,  msSci,     "SelectionDuplicate", "",     "",   0,                                    NULL },
  { "Cmd JoinLines",                      true,  msCmd,     "JoinLines",          "",     "",   0,                                    NULL },
  { "CMD joinlines",                      true,  msCmd,     "JoinLines",          "",     "",   0,                                    NULL },
  { "Cmd FindWordNext",                   true,  msCmd,     "FindWordNext",       "",     "",   0,                                    NULL },
  { "Text \"abc\"",                       true,  msText,    NULL,                 "abc",  "",   0,                                    NULL },
  { "TEXT \"abc\"  ",                     true,  msText,    NULL,                 "abc",  "",   0,                                    NULL },
  { "Text \"\\x41\\x0d\\x0A\"",           true,  msText,    NULL,                 "A\r\n", "",  0,                                    NULL },
  { "Text \"a\\\\b\\\"c\\td\\ne\"",       true,  msText,    NULL,                 "a\\b\"c\td\ne", "", 0,                             NULL },
  { "Text \"\\xff\"",                     true,  msText,    NULL,                 "\xff", "",   0,                                    NULL },
  { "Find \"x\"",                         true,  msFind,    NULL,                 "x",    "",   0,                                    NULL },
  { "Find \"x\" Case WORD regexp up",     true,  msFind,    NULL,                 "x",    "",   mfCase | mfWord | mfRegExp | mfUp,    NULL },
  { "find \"x\"   up",                    true,  msFind,    NULL,                 "x",    "",   mfUp,                                 NULL },
  { "Replace \"a\" \"b\"",                true,  msReplace, NULL,                 "a",    "b",  0,                                    NULL },
  { "Replace \"a\" \"\"",                 true,  msReplace, NULL,                 "a",    "",   0,                                    NULL },
  { "Replace \"a\"   \"b\" all case",     true,  msReplace, NULL,                 "a",    "b",  mfAll | mfCase,                       NULL },
  // refused, and why
  { "Sci Nope",                           false, 0, NULL, "", "", 0, "unknown command 'Nope'" },
  { "Sci",                                false, 0, NULL, "", "", 0, "unknown command ''" },
  { "Sci JoinLines",                      false, 0, NULL, "", "", 0, "JoinLines is not a Scintilla command" },
  { "Sci Find",                           false, 0, NULL, "", "", 0, "Find is not a Scintilla command" },
  { "Sci ZoomIn",                         false, 0, NULL, "", "", 0, "ZoomIn is not a Scintilla command" },
  { "Cmd Save",                           false, 0, NULL, "", "", 0, "Save cannot be used in a macro" },
  { "Cmd LineDuplicate",                  false, 0, NULL, "", "", 0, "LineDuplicate cannot be used in a macro" },
  { "Cmd ShiftTabLeft",                   false, 0, NULL, "", "", 0, "ShiftTabLeft cannot be used in a macro" },
  { "Sci LineDuplicate extra",            false, 0, NULL, "", "", 0, "unexpected text after the step" },
  { "Text abc",                           false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text",                               false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"\"",                          false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"abc",                         false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"a\\q\"",                      false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"a\\r\"",                      false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"\\x4\"",                      false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"\\xZZ\"",                     false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"abc\\\"",                     false, 0, NULL, "", "", 0, "Text needs a quoted string" },
  { "Text \"a\" \"b\"",                   false, 0, NULL, "", "", 0, "unexpected text after the step" },
  { "Text \"a\" x",                       false, 0, NULL, "", "", 0, "unexpected text after the step" },
  { "Find",                               false, 0, NULL, "", "", 0, "Find needs a quoted string" },
  { "Find \"\"",                          false, 0, NULL, "", "", 0, "Find needs a quoted string" },
  { "Find x",                             false, 0, NULL, "", "", 0, "Find needs a quoted string" },
  { "Find \"x\" all",                     false, 0, NULL, "", "", 0, "unknown option 'all'" },
  { "Find \"x\" backwards",               false, 0, NULL, "", "", 0, "unknown option 'backwards'" },
  { "Replace \"a\"",                      false, 0, NULL, "", "", 0, "Replace needs two quoted strings" },
  { "Replace \"\" \"b\"",                 false, 0, NULL, "", "", 0, "Replace needs two quoted strings" },
  { "replace \"a\" b",                    false, 0, NULL, "", "", 0, "replace needs two quoted strings" },
  { "Replace \"a\" \"b\" up",             false, 0, NULL, "", "", 0, "unknown option 'up'" },
  { "Foo",                                false, 0, NULL, "", "", 0, "unknown step 'Foo'" },
  { "Type \"abc\"",                       false, 0, NULL, "", "", 0, "unknown step 'Type'" },
  { "",                                   false, 0, NULL, "", "", 0, "unknown step ''" },
} ;

} // namespace

TEST_GROUP (MacrosStepFromString)
{
  for (size_t i = 0 ; i < sizeof (FromStringCases) / sizeof (FromStringCases [0]) ; i++)
  {
    const FromStringCase &c = FromStringCases [i] ;
    CHECK_CONTEXT ("text %s", c.Text) ;
    MacroStep   s = MakeStep (msFind, NULL, "old", "old", mfAll) ;
    std::string problem ;
    bool        ok = MacroStepFromString (c.Text, &s, &problem) ;
    CHECK_EQ (ok, c.Ok) ;
    if (c.Ok)
      CHECK_EQ (Describe (s), Describe (MakeStep (c.Kind, c.Command, c.StepText, c.With, c.Flags))) ;
    else
      CHECK_EQ (problem, std::string (c.Problem)) ;
  }
}

// Round trips over the whole command table, every byte and every flag: written, then read back, the same step.
TEST_GROUP (MacrosStepRoundTrip)
{
  std::string sciWrong, cmdWrong ;
  int         sciRows = 0, cmdRows = 0 ;
  for (int i = 0 ; i < EditCommandCount ; i++)
  {
    const EditCommand &c = EditCommands [i] ;
    bool        sciAllowed = c.Sci != 0 && c.Post == 0 ;
    bool        cmdAllowed = c.Macro != 0 ;
    MacroStep   back = MakeStep (msText, NULL, "x") ;
    std::string problem ;
    MacroStep   sci = MakeStep (msSci, c.Name) ;
    MacroStep   cmd = MakeStep (msCmd, c.Name) ;
    sciRows += sciAllowed ? 1 : 0 ;
    cmdRows += cmdAllowed ? 1 : 0 ;
    // a row is read as a Sci step only if Scintilla runs it, as a Cmd step only if a macro may record it
    bool ok = MacroStepFromString (("Sci " + std::string (c.Name)).c_str (), &back, &problem) ;
    if (ok != sciAllowed || (ok && Describe (back) != Describe (sci)) || (ok && MacroStepToString (back) != "Sci " + std::string (c.Name)))
      sciWrong += std::string (c.Name) + " " ;
    ok = MacroStepFromString (("Cmd " + std::string (c.Name)).c_str (), &back, &problem) ;
    if (ok != cmdAllowed || (ok && Describe (back) != Describe (cmd)) || (ok && MacroStepToString (back) != "Cmd " + std::string (c.Name)))
      cmdWrong += std::string (c.Name) + " " ;
  }
  CHECK_EQ (sciWrong, std::string ("")) ;
  CHECK_EQ (cmdWrong, std::string ("")) ;
  CHECK (sciRows > 0) ;
  CHECK (cmdRows > 0) ;

  // every byte but NUL, in Text, Find and Replace: written as printable ASCII only, read back unchanged
  std::string all ;
  for (int b = 1 ; b <= 255 ; b++)
    all += (char) b ;
  static const int Kinds [] = { msText, msFind, msReplace } ;
  for (size_t k = 0 ; k < sizeof (Kinds) / sizeof (Kinds [0]) ; k++)
  {
    CHECK_CONTEXT ("kind %d, every byte", Kinds [k]) ;
    MacroStep   s = MakeStep (Kinds [k], NULL, all, Kinds [k] == msReplace ? all : "") ;
    std::string written = MacroStepToString (s) ;
    std::string outside ;
    for (size_t i = 0 ; i < written.size () ; i++)
      if ((unsigned char) written [i] < 0x20 || (unsigned char) written [i] > 0x7e)
        outside += std::to_string ((unsigned char) written [i]) + " " ;
    CHECK_EQ (outside, std::string ("")) ;
    MacroStep   back = MakeStep (msSci, "NewLine") ;
    std::string problem ;
    CHECK (MacroStepFromString (written.c_str (), &back, &problem)) ;
    CHECK_EQ (Describe (back), Describe (s)) ;
  }

  // every combination of the five flags: Find keeps case, word, regexp and up; Replace keeps case, word, regexp and all
  CHECK_CONTEXT ("") ;
  std::string flagsWrong ;
  for (int f = 0 ; f < 32 ; f++)
  {
    MacroStep   find = MakeStep (msFind, NULL, "x", "", f) ;
    MacroStep   replace = MakeStep (msReplace, NULL, "x", "y", f) ;
    MacroStep   back = MakeStep (msSci, "NewLine") ;
    std::string problem ;
    if (!MacroStepFromString (MacroStepToString (find).c_str (), &back, &problem) || back.Flags != (f & (mfCase | mfWord | mfRegExp | mfUp)))
      flagsWrong += "Find " + std::to_string (f) + " " ;
    if (!MacroStepFromString (MacroStepToString (replace).c_str (), &back, &problem) || back.Flags != (f & (mfCase | mfWord | mfRegExp | mfAll)))
      flagsWrong += "Replace " + std::to_string (f) + " " ;
  }
  CHECK_EQ (flagsWrong, std::string ("")) ;
}

//------------------------------------------------------------------------------------------------------------------------
// pvedit-macros.ini (MacrosSave, MacrosLoad) and the Play Macro menu's text (MacroMenuText)

TEST_GROUP (MacrosFile)
{
  MacroState  state ;
  TempFolder  folder ("macros") ;
  if (!CHECK (folder.Ok ()))
    return ;
  std::string fake = NoSuchKey () ;
  EditRegistryBase = fake.c_str () ;
  EditSettingsFolder = folder.Path ().c_str () ;
  EditIniDir = folder.Path ().c_str () ;
  std::string file = folder.File ("pvedit-macros.ini") ;
  CHECK_EQ (MacrosFileName (), file) ;
  for (int i = 0 ; i <= MACRO_LAST ; i++)
  {
    Macros [i].clear () ;
    MacroNames [i] = "" ;
  }

  // a slot: its Name line, then Step1, Step2 ... in order, each as MacroStepToString writes it
  Macro m ;
  m.push_back (MakeStep (msSci, "LineDuplicate")) ;
  m.push_back (MakeStep (msText, NULL, "if (a) {\n\tb = \"x\\y\";\n}")) ;
  m.push_back (MakeStep (msCmd, "JoinLines")) ;
  m.push_back (MakeStep (msFind, NULL, "foo", "", mfCase | mfWord)) ;
  m.push_back (MakeStep (msReplace, NULL, "a", "b", mfRegExp | mfAll)) ;
  m.push_back (MakeStep (msText, NULL, "\xc3\xa9t\xc3\xa9")) ;
  Macros [0] = m ;
  MacroNames [0] = "My macro" ;
  CHECK (MacrosSave (0)) ;
  CHECK_EQ (SectionText (file, "Macro1"), std::string ("Name=My macro | Step1=Sci LineDuplicate | "
            "Step2=Text \"if (a) {\\n\\tb = \\\"x\\\\y\\\";\\n}\" | Step3=Cmd JoinLines | Step4=Find \"foo\" case word | "
            "Step5=Replace \"a\" \"b\" regexp all | Step6=Text \"\\xC3\\xA9t\\xC3\\xA9\"")) ;
  CHECK_EQ (ReadFileBytes (file).substr (0, 37), std::string ("; POV-Ray for Windows editor macros. ")) ;

  // the last recording: [Last], no Name line
  Macros [MACRO_LAST].push_back (MakeStep (msSci, "NewLine")) ;
  MacroNames [MACRO_LAST] = "ignored" ;
  CHECK (MacrosSave (MACRO_LAST)) ;
  CHECK_EQ (SectionText (file, "Last"), std::string ("Step1=Sci NewLine")) ;

  // a shorter macro replaces the whole section; an empty slot has none
  for (int i = 0 ; i < 3 ; i++)
    Macros [1].push_back (MakeStep (msCmd, "JoinLines")) ;
  CHECK (MacrosSave (1)) ;
  CHECK_EQ (SectionText (file, "Macro2"), std::string ("Name= | Step1=Cmd JoinLines | Step2=Cmd JoinLines | Step3=Cmd JoinLines")) ;
  Macros [1].resize (1) ;
  CHECK (MacrosSave (1)) ;
  CHECK_EQ (SectionText (file, "Macro2"), std::string ("Name= | Step1=Cmd JoinLines")) ;
  Macros [1].clear () ;
  CHECK (MacrosSave (1)) ;
  CHECK_EQ (SectionText (file, "Macro2"), std::string ("")) ;
  CHECK (!MacrosSave (-1)) ;
  CHECK (!MacrosSave (MACRO_LAST + 1)) ;

  // read back
  for (int i = 0 ; i <= MACRO_LAST ; i++)
  {
    Macros [i].clear () ;
    MacroNames [i] = "stale" ;
  }
  MacroProblems.push_back ("stale") ;
  MacrosLoad () ;
  CHECK (MacroProblems.empty ()) ;
  CHECK_EQ (Describe (Macros [0]), Describe (m)) ;
  CHECK_EQ (MacroNames [0], std::string ("My macro")) ;
  CHECK_EQ (Describe (Macros [MACRO_LAST]), Describe (MakeStep (msSci, "NewLine"))) ;
  CHECK_EQ (MacroNames [MACRO_LAST], std::string ("")) ;
  int filled = 0 ;
  for (int i = 0 ; i <= MACRO_LAST ; i++)
    filled += Macros [i].empty () ? 0 : 1 ;
  CHECK_EQ (filled, 2) ;
  CHECK_EQ (MacroNames [1], std::string ("")) ;

  // a hand-edited slot: a name too long is cut to MACRO_NAME_MAX, a step that cannot be read and a line that is neither
  // Name nor a step are skipped and reported; comments and lines without '=' are passed over
  std::string longName (70, 'n') ;
  std::string lines = "Name=" + longName + std::string (1, '\0') + "Step1=Sci Nope" + std::string (1, '\0') +
                      "Step2=Text \"ok\"" + std::string (1, '\0') + "Foo=bar" + std::string (1, '\0') +
                      "; a comment" + std::string (1, '\0') + std::string (2, '\0') ;
  CHECK (WritePrivateProfileSectionA ("Macro3", lines.c_str (), file.c_str ()) != 0) ;
  std::string exact = "Name=" + std::string (MACRO_NAME_MAX, 'm') + std::string (1, '\0') + "Step1=Cmd JoinLines" + std::string (2, '\0') ;
  CHECK (WritePrivateProfileSectionA ("Macro4", exact.c_str (), file.c_str ()) != 0) ;
  MacrosLoad () ;
  CHECK_EQ (Describe (Macros [2]), Describe (MakeStep (msText, NULL, "ok"))) ;
  CHECK_EQ (MacroNames [2], std::string (MACRO_NAME_MAX, 'n')) ;
  CHECK_EQ (MacroNames [3], std::string (MACRO_NAME_MAX, 'm')) ;
  CHECK_EQ ((int) Macros [3].size (), 1) ;
  CHECK_EQ (Describe (Macros [0]), Describe (m)) ;
  if (CHECK_EQ ((int) MacroProblems.size (), 3))
  {
    CHECK_EQ (MacroProblems [0], std::string ("pvedit-macros.ini [Macro3] Name: longer than 60 characters (shortened)")) ;
    CHECK_EQ (MacroProblems [1], std::string ("pvedit-macros.ini [Macro3] Step1: unknown command 'Nope' (skipped)")) ;
    CHECK_EQ (MacroProblems [2], std::string ("pvedit-macros.ini [Macro3] Foo: 'Foo' is not Name or StepN (skipped)")) ;
  }

  // the menu's text: "&N name" ("1&0" for the tenth), "(empty)" for an empty slot, "Macro N" for one without a name, a
  // '&' of the name doubled, the name cut to MACRO_NAME_MAX; the last recording has its own item
  for (int i = 0 ; i <= MACRO_LAST ; i++)
  {
    Macros [i].clear () ;
    MacroNames [i] = "" ;
  }
  CHECK_EQ (MacroMenuText (MACRO_LAST), std::string ("Play &Last Recording")) ;
  CHECK_EQ (MacroMenuText (0), std::string ("&1 (empty)")) ;
  CHECK_EQ (MacroMenuText (8), std::string ("&9 (empty)")) ;
  CHECK_EQ (MacroMenuText (9), std::string ("1&0 (empty)")) ;
  Macros [2] = m ;
  CHECK_EQ (MacroMenuText (2), std::string ("&3 Macro 3")) ;
  Macros [3] = m ;
  MacroNames [3] = "A&B" ;
  CHECK_EQ (MacroMenuText (3), std::string ("&4 A&&B")) ;
  Macros [9] = m ;
  MacroNames [9] = "Ten" ;
  CHECK_EQ (MacroMenuText (9), std::string ("1&0 Ten")) ;
  Macros [4] = m ;
  MacroNames [4] = std::string (70, 'x') ;
  CHECK_EQ (MacroMenuText (4), "&5 " + std::string (MACRO_NAME_MAX, 'x')) ;
  MacroNames [0] = "named but empty" ;
  CHECK_EQ (MacroMenuText (0), std::string ("&1 (empty)")) ;

  CHECK (folder.Remove ()) ;
}
