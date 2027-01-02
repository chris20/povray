//******************************************************************************
///
/// @file tests/windows/test_filename.cpp
///
/// Tests of taking names of files from Windows (windows/pvfilename.h).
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

#include "pvfilename.h"

#include <cderr.h>
#include <shlobj.h>

#include <cstring>

#include "check.h"

// The rule (pvfilename.h): a name of a file is only taken if it is the same in the code page of Windows. The dialogs are not
// opened here: functions of the test's own write down what they were asked and answer in the user's place.

using namespace povwin ;

namespace
{

// The fraction slash. No code page of Windows has it but UTF-8, and it looks like the slash between folders, which it becomes.
#define SLASH           L"\u2044"

struct Answer
{
  BOOL                  Ok ;
  std::wstring          File ;                      // as the dialog gives it back; several files: the folder, then the names
  WORD                  Offset ;
} ;

std::wstring            Asked ;
std::vector<Answer>     Answers ;                   // of the dialogs, in their order
DWORD                   ErrorAnswer ;

BOOL Dialog (const wchar_t *Name, OPENFILENAMEW *Choice)
{
  Asked += std::wstring (Name) + L" (" + Choice->lpstrFile + L") | " ;
  if (Answers.empty ())
    return (FALSE) ;
  const Answer          answer = Answers.front () ;
  Answers.erase (Answers.begin ()) ;
  CHECK (answer.File.size () + 2 <= Choice->nMaxFile) ;
  memcpy (Choice->lpstrFile, answer.File.c_str (), (answer.File.size () + 1) * sizeof (wchar_t)) ;
  if (answer.Offset > 0 && answer.File [answer.Offset - 1] == L'\0')
    Choice->lpstrFile [answer.File.size () + 1] = L'\0' ;
  Choice->nFileOffset = answer.Offset ;
  return (answer.Ok) ;
}

BOOL WINAPI TestOpen (OPENFILENAMEW *Choice)
{
  return (Dialog (L"open", Choice)) ;
}

BOOL WINAPI TestSave (OPENFILENAMEW *Choice)
{
  return (Dialog (L"save", Choice)) ;
}

DWORD WINAPI TestError (void)
{
  return (ErrorAnswer) ;
}

void TestTell (HWND, const std::wstring& Text)
{
  Asked += L"tell " + Text + L" | " ;
}

std::wstring            ShortAnswer ;               // empty: Windows has none

DWORD WINAPI TestShort (const wchar_t *Name, wchar_t *Result, DWORD Size)
{
  Asked += std::wstring (L"short ") + Name + L" | " ;
  if (ShortAnswer.size () + 1 > Size)
    return ((DWORD) ShortAnswer.size () + 1) ;      // (the room it takes, and nothing written)
  wcscpy (Result, ShortAnswer.c_str ()) ;
  return ((DWORD) ShortAnswer.size ()) ;
}

// the test's functions in the place of the real ones, and a dialog that a caller has prepared
class TestDialog
{
  public:
    OPENFILENAMEA       Choice ;
    char                Name [_MAX_PATH] ;

    TestDialog (const char *Start) : Choice (), m_Kept (TheFileNameShell)
    {
      static const FileNameShell test = { TestOpen, TestSave, TestError, TestTell, TestShort } ;

      TheFileNameShell = test ;
      Asked.clear () ;
      Answers.clear () ;
      ErrorAnswer = 0 ;
      memset (Name, 'x', sizeof (Name)) ;           // whoever reads behind the name finds this
      strcpy (Name, Start) ;
      Choice.lStructSize = sizeof (Choice) ;
      Choice.lpstrFile = Name ;
      Choice.nMaxFile = sizeof (Name) ;
    }
    ~TestDialog ()
    {
      TheFileNameShell = m_Kept ;
    }

    // what came back: the names with a bar behind each
    std::string Names (void) const
    {
      std::string       names ;

      if (Choice.nFileOffset == 0 || Name [Choice.nFileOffset - 1] != '\0')
        return (std::string (Name) + "|") ;
      for (const char *s = Name ; *s != '\0' ; s += strlen (s) + 1)
        names += std::string (s) + "|" ;
      return (names) ;
    }

  private:
    FileNameShell       m_Kept ;
} ;

// several files as a dialog gives them back
Answer Several (const wchar_t *Folder, const std::vector<std::wstring>& Files)
{
  Answer                answer = { TRUE, Folder, (WORD) (wcslen (Folder) + 1) } ;

  for (size_t i = 0 ; i < Files.size () ; i++)
    answer.File += L'\0' + Files [i] ;
  return (answer) ;
}

const bool              EveryCharacter = GetACP () == CP_UTF8 ;       // a choice in Windows' settings: nothing is lost then

}

TEST_GROUP (FileNameInTheCodePage)
{
  std::string           name = "before" ;

  CHECK (NameInCodePage (L"C:\\Scenes\\lamps.pov", name)) ;
  CHECK_EQ (name, std::string ("C:\\Scenes\\lamps.pov")) ;
  CHECK (NameInCodePage (L"", name)) ;
  CHECK_EQ (name, std::string ("")) ;
  CHECK_EQ (WideText ("C:\\Scenes"), L"C:\\Scenes") ;
  CHECK_EQ (WideText (""), L"") ;
  CHECK_EQ (WideText (NULL), L"") ;

  // a text that somebody has typed into a file can be in UTF-8 as well
  CHECK_EQ (WideIniText ("f\xC3\xBCr.pov"), L"f\u00fcr.pov") ;
  CHECK_EQ (WideIniText ("C:\\Scenes"), L"C:\\Scenes") ;
  CHECK_EQ (WideIniText (""), L"") ;

  // a character that the page has arrives as itself, there and back
  if (EveryCharacter || GetACP () == 1252)
  {
    CHECK (NameInCodePage (L"f\u00fcr.pov", name)) ;
    CHECK_EQ (WideText (name.c_str ()), L"f\u00fcr.pov") ;
    CHECK_EQ (WideIniText (name.c_str ()), L"f\u00fcr.pov") ;
  }
  // one that it lacks is not replaced by a similar one
  CHECK_EQ (NameInCodePage (L"C:\\one" SLASH L"half.pov", name), EveryCharacter) ;
  if (!EveryCharacter)
    CHECK_EQ (name, std::string ("C:\\one?half.pov")) ;
}

// a name that nobody has chosen, and nobody can change: the folder of a user called "A/B", as it were

TEST_GROUP (FileNameOfAFolder)
{
  const std::wstring    user = L"C:\\Users\\A" SLASH L"B" ;
  TestDialog            dialog ("") ;

  CHECK_CONTEXT ("a usual name") ;
  ShortAnswer = L"C:\\Users\\CHRIST~1" ;
  CHECK_EQ (NameToUse (L"C:\\Users\\Christopher"), std::string ("C:\\Users\\Christopher")) ;
  CHECK_EQ (NameToUse (L""), std::string ("")) ;
  CHECK (Asked == L"") ;

  CHECK_CONTEXT ("a character that the code page lacks") ;
  ShortAnswer = L"C:\\Users\\A4F2~1" ;
  CHECK_EQ (NameToUse (user), std::string ("C:\\Users\\A4F2~1")) ;
  CHECK (Asked == L"short " + user + L" | ") ;

  CHECK_CONTEXT ("a drive without short names, for which Windows gives the long one") ;
  ShortAnswer = user ;
  CHECK_EQ (NameToUse (user), std::string ("")) ;
  CHECK_CONTEXT ("no such folder") ;
  ShortAnswer = L"" ;
  CHECK_EQ (NameToUse (user), std::string ("")) ;
  CHECK_CONTEXT ("a short name that is too long") ;
  ShortAnswer = std::wstring (40000, L'x') ;
  CHECK_EQ (NameToUse (user), std::string ("")) ;
}

TEST_GROUP (FileNameToSave)
{
  TestDialog            dialog ("lamps.pov") ;

  Answers.push_back (Answer { TRUE, L"C:\\Scenes\\new.pov", 10 }) ;
  CHECK (ChooseSaveName (&dialog.Choice)) ;
  CHECK_EQ (Asked, L"save (lamps.pov) | ") ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes\\new.pov|")) ;
  CHECK_EQ (dialog.Choice.nFileOffset, 10) ;

  CHECK_CONTEXT ("canceled") ;
  Asked.clear () ;
  CHECK (!ChooseSaveName (&dialog.Choice)) ;
  CHECK_EQ (Asked, L"save (C:\\Scenes\\new.pov) | ") ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes\\new.pov|")) ;

  if (EveryCharacter)
    return ;
  CHECK_CONTEXT ("a name that the program cannot use, then another") ;
  Asked.clear () ;
  Answers.push_back (Answer { TRUE, L"C:\\Scenes\\one" SLASH L"half.pov", 10 }) ;
  Answers.push_back (Answer { TRUE, L"C:\\Scenes\\half.pov", 10 }) ;
  CHECK (ChooseSaveName (&dialog.Choice)) ;
  CHECK_EQ (Asked, L"save (C:\\Scenes\\new.pov) | "
                   L"tell POV-Ray for Windows cannot use names of files and folders with these characters: " SLASH L"\n\n"
                   L"C:\\Scenes\\one" SLASH L"half.pov\n\nPlease choose another name, or another folder. | "
                   L"save (C:\\Scenes\\one" SLASH L"half.pov) | ") ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes\\half.pov|")) ;

  CHECK_CONTEXT ("a name that the program cannot use, then Cancel") ;
  Answers.push_back (Answer { TRUE, L"C:\\Sc" SLASH L"nes\\half.pov", 10 }) ;
  CHECK (!ChooseSaveName (&dialog.Choice)) ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes\\half.pov|")) ;
}

TEST_GROUP (FileNameToOpen)
{
  TestDialog            dialog ("") ;
  std::vector<std::wstring> files ;

  Answers.push_back (Answer { TRUE, L"C:\\lamps.pov", 3 }) ;
  CHECK (ChooseOpenName (&dialog.Choice)) ;
  CHECK_EQ (Asked, L"open () | ") ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\lamps.pov|")) ;
  CHECK_EQ (dialog.Choice.nFileOffset, 3) ;
  CHECK_EQ (dialog.Name [strlen (dialog.Name) + 1], '\0') ;     // callers walk through the names until an empty one

  CHECK_CONTEXT ("several") ;
  files.push_back (L"one.pov") ;
  files.push_back (L"two.inc") ;
  Answers.push_back (Several (L"C:\\Scenes", files)) ;
  CHECK (ChooseOpenName (&dialog.Choice)) ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes|one.pov|two.inc|")) ;
  CHECK_EQ (dialog.Choice.nFileOffset, 10) ;

  CHECK_CONTEXT ("the longest name") ;
  const std::wstring    longest = L"C:\\" + std::wstring (sizeof (dialog.Name) - 4, L'n') ;
  dialog.Choice.nMaxFile = sizeof (dialog.Name) ;
  CHECK_EQ (longest.size () + 1, sizeof (dialog.Name)) ;
  Asked.clear () ;
  ErrorAnswer = FNERR_BUFFERTOOSMALL ;
  Answers.push_back (Answer { FALSE, L"", 0 }) ;
  CHECK (!ChooseOpenName (&dialog.Choice)) ;
  CHECK (Asked.find (L"tell The name of the file is too long: with its folder it can have at most 259 characters. | ") != std::wstring::npos) ;
  Asked.clear () ;
  dialog.Choice.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER ;
  Answers.push_back (Answer { FALSE, L"", 0 }) ;
  CHECK (!ChooseOpenName (&dialog.Choice)) ;
  CHECK (Asked.find (L"tell Too many files were selected at once.\n\nPlease select fewer files at a time. | ") != std::wstring::npos) ;
  Asked.clear () ;
  ErrorAnswer = 0 ;
  CHECK (!ChooseOpenName (&dialog.Choice)) ;                    // canceled
  CHECK (Asked.find (L"tell") == std::wstring::npos) ;

  if (EveryCharacter)
    return ;
  CHECK_CONTEXT ("several, and one that the program cannot use") ;
  strcpy (dialog.Name, "") ;
  Asked.clear () ;
  files.insert (files.begin () + 1, L"one" SLASH L"half.pov") ;
  Answers.push_back (Several (L"C:\\Scenes", files)) ;
  CHECK (ChooseOpenName (&dialog.Choice)) ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\Scenes|one.pov|two.inc|")) ;
  CHECK_EQ (Asked, L"open () | tell POV-Ray for Windows cannot use names of files and folders with these characters: " SLASH L"\n\n"
                   L"C:\\Scenes\\one" SLASH L"half.pov | ") ;

  CHECK_CONTEXT ("the folder is the reason") ;
  Asked.clear () ;
  files.erase (files.begin () + 1) ;
  Answers.push_back (Several (L"C:\\Sc" SLASH L"nes", files)) ;
  CHECK (!ChooseOpenName (&dialog.Choice)) ;
  CHECK (Asked.find (L"\n\nC:\\Sc" SLASH L"nes\\one.pov\nC:\\Sc" SLASH L"nes\\two.inc | ") != std::wstring::npos) ;

  CHECK_CONTEXT ("files in the root of a drive") ;
  Asked.clear () ;
  files.push_back (L"3" SLASH L"4.pov") ;
  Answers.push_back (Several (L"C:\\", files)) ;
  CHECK (ChooseOpenName (&dialog.Choice)) ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\|one.pov|two.inc|")) ;
  CHECK (Asked.find (L"\n\nC:\\3" SLASH L"4.pov | ") != std::wstring::npos) ;
}

// what a caller sets reaches the dialog, and what the user sets there comes back

namespace
{

std::wstring            Seen ;

BOOL WINAPI LookingDialog (OPENFILENAMEW *Choice)
{
  Seen = std::wstring (Choice->lpstrTitle) + L"|" + Choice->lpstrInitialDir + L"|" + Choice->lpstrDefExt + L"|" ;
  for (const wchar_t *s = Choice->lpstrFilter ; *s != L'\0' ; s += wcslen (s) + 1)
    Seen += std::wstring (s) + L"|" ;
  CHECK_EQ (Choice->lStructSize, (DWORD) sizeof (OPENFILENAMEW)) ;
  CHECK_EQ (Choice->hwndOwner, (HWND) 1234) ;
  CHECK_EQ (Choice->Flags, (DWORD) (OFN_EXPLORER | OFN_NOCHANGEDIR)) ;
  CHECK_EQ (Choice->nFilterIndex, 2u) ;
  CHECK_EQ (Choice->FlagsEx, 0u) ;
  wcscpy (Choice->lpstrFile, L"C:\\lamps.pov") ;
  Choice->nFileOffset = 3 ;
  Choice->nFilterIndex = 1 ;
  Choice->Flags |= OFN_EXTENSIONDIFFERENT ;
  return (TRUE) ;
}

}

TEST_GROUP (FileNameDialogIsTheCallers)
{
  TestDialog            dialog ("") ;

  memset (&dialog.Choice, 0xff, sizeof (dialog.Choice)) ;       // not every caller clears what it does not set
  dialog.Choice.lStructSize = sizeof (dialog.Choice) ;
  dialog.Choice.hwndOwner = (HWND) 1234 ;
  dialog.Choice.hInstance = NULL ;
  dialog.Choice.lpstrFile = dialog.Name ;
  dialog.Choice.nMaxFile = sizeof (dialog.Name) ;
  dialog.Choice.lpstrFilter = "Scenes (*.pov)\0*.pov\0All Files (*.*)\0*.*\0" ;
  dialog.Choice.nFilterIndex = 2 ;
  dialog.Choice.lpstrTitle = "Render File" ;
  dialog.Choice.lpstrInitialDir = "C:\\Scenes" ;
  dialog.Choice.lpstrDefExt = "pov" ;
  dialog.Choice.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR ;
  TheFileNameShell.Open = LookingDialog ;
  CHECK (ChooseOpenName (&dialog.Choice)) ;
  CHECK_EQ (Seen, L"Render File|C:\\Scenes|pov|Scenes (*.pov)|*.pov|All Files (*.*)|*.*|") ;
  CHECK_EQ (dialog.Names (), std::string ("C:\\lamps.pov|")) ;
  CHECK_EQ (dialog.Choice.nFilterIndex, 1u) ;
  CHECK ((dialog.Choice.Flags & OFN_EXTENSIONDIFFERENT) != 0) ;
}

TEST_GROUP (FileNamesDropped)
{
  const std::wstring    names [] = { L"C:\\Scenes\\lamps.pov", L"C:\\one" SLASH L"half.png", L"C:\\" + std::wstring (300, L'n') } ;
  std::wstring          list ;
  DROPFILES             *drop ;
  HGLOBAL               memory ;

  for (int i = 0 ; i < 3 ; i++)
    list += names [i] + L'\0' ;
  memory = GlobalAlloc (GHND, sizeof (DROPFILES) + (list.size () + 1) * sizeof (wchar_t)) ;
  drop = (DROPFILES *) GlobalLock (memory) ;
  drop->pFiles = sizeof (DROPFILES) ;
  drop->fWide = TRUE ;
  memcpy (drop + 1, list.c_str (), (list.size () + 1) * sizeof (wchar_t)) ;
  GlobalUnlock (memory) ;
  for (int i = 0 ; i < 3 ; i++)
    CHECK_EQ (DroppedName ((HDROP) memory, i), names [i]) ;
  CHECK_EQ (DroppedName ((HDROP) memory, 3), L"") ;
  DragFinish ((HDROP) memory) ;
}

TEST_GROUP (FileNamesOnTheCommandLine)
{
  std::vector<std::wstring> changed ;

  CHECK (ChangedArguments (L"\"C:\\Program Files\\pvengine64.exe\" /EDIT \"C:\\Scenes\\lamps.pov\"").empty ()) ;
  CHECK (ChangedArguments (L"pvengine64.exe").empty ()) ;
  CHECK (ChangedArguments (L"").empty ()) ;
  if (EveryCharacter)
    return ;
  CHECK (ChangedArguments (L"\"C:\\Pro" SLASH L"grams\\pvengine64.exe\" /EDIT C:\\lamps.pov").empty ()) ;
  changed = ChangedArguments (L"pvengine64.exe /EDIT \"C:\\My Scenes\\one" SLASH L"half.pov\"") ;
  CHECK_EQ (changed.size (), (size_t) 1) ;
  if (changed.size () == 1)
    CHECK_EQ (changed [0], L"C:\\My Scenes\\one" SLASH L"half.pov") ;
}

// a start with the quoted name of a file and nothing else is what Windows makes for a kind of files that was only given to the program
// ("Open with"); the settings folder may stand before it

TEST_GROUP (FileNameAlone)
{
  CHECK_EQ (SoleQuotedName ("\"C:\\My Scenes\\textures.inc\""), std::string ("C:\\My Scenes\\textures.inc")) ;
  CHECK_EQ (SoleQuotedName ("  \"C:\\textures.inc\" "), std::string ("C:\\textures.inc")) ;
  CHECK_EQ (SoleQuotedName ("/INIDIR \"D:\\my settings\" \"C:\\a b.inc\""), std::string ("C:\\a b.inc")) ;
  CHECK_EQ (SoleQuotedName ("/inidir D:\\settings  \"C:\\a b.inc\""), std::string ("C:\\a b.inc")) ;
  CHECK_EQ (SoleQuotedName ("/INIDIR 'D:\\my settings' \"C:\\a b.inc\""), std::string ("C:\\a b.inc")) ;

  // anything else is looked at as options and commands
  for (const char *line : { "", " ", "\"", "\"\"", "C:\\a.inc", "\"C:\\a.inc\" +W320", "+W320 \"C:\\a.inc\"", "\"C:\\a.inc\" \"C:\\b.inc\"", "/EDIT \"C:\\a.inc\"",
                            "/INIDIR", "/INIDIR ", "/INIDIR \"D:\\settings\"", "/INIDIR \"D:\\settings\" /EDIT \"C:\\a.inc\"", "/INIDIR \"D:\\settings",
                            "/INIDIRECTORY D: \"C:\\a.inc\"", "/INIDIR D:\\x C:\\a.inc" })
  {
    CHECK_CONTEXT (line) ;
    CHECK_EQ (SoleQuotedName (line), std::string ("")) ;
  }
}

// the message: which characters, each once, and which files, but not a list that is higher than the screen

TEST_GROUP (FileNamesThatCannotBeUsed)
{
  TestDialog            dialog ("") ;
  std::vector<std::wstring> names ;

  SayNotUsable (NULL, names) ;
  CHECK_EQ (Asked, L"") ;
  if (EveryCharacter)
    return ;

  names.push_back (L"C:\\1" SLASH L"2" SLASH L"3.pov") ;
  names.push_back (L"C:\\\U0001f600\u2603.pov") ;               // the first of the two takes two units of UTF-16
  names.push_back (L"C:\\Gru\u0308n.pov") ;                      // as on a Mac: the two dots are a character of their own
  SayNotUsable (NULL, names) ;
  CHECK_EQ (Asked, L"tell POV-Ray for Windows cannot use names of files and folders with these characters: " SLASH L" \U0001f600 \u2603 U+0308\n\n"
                   L"C:\\1" SLASH L"2" SLASH L"3.pov\nC:\\\U0001f600\u2603.pov\nC:\\Gru\u0308n.pov | ") ;

  Asked.clear () ;
  names.assign (25, L"C:\\1" SLASH L"2.pov") ;
  SayNotUsable (NULL, names) ;
  size_t                lines = 0 ;
  for (size_t i = 0 ; i < Asked.size () ; i++)
    lines += Asked [i] == L'\n' ;
  CHECK_EQ (lines, (size_t) 12) ;                               // the empty line, ten files, and:
  CHECK (Asked.find (L"\nand 15 more | ") != std::wstring::npos) ;
}

// the tip over a tab: the whole path, in lines that end behind a backslash

TEST_GROUP (FileNameInLines)
{
  // what fits stays as it is
  CHECK_EQ (PathInLines (L"", 18), L"") ;
  CHECK_EQ (PathInLines (L"C:\\scenes\\room.pov", 18), L"C:\\scenes\\room.pov") ;
  // as much as fits, and then the rest
  CHECK_EQ (PathInLines (L"C:\\scenes\\room.pov", 17), L"C:\\scenes\\\nroom.pov") ;
  CHECK_EQ (PathInLines (L"C:\\scenes\\room.pov", 10), L"C:\\scenes\\\nroom.pov") ;
  CHECK_EQ (PathInLines (L"C:\\scenes\\room.pov", 9), L"C:\\\nscenes\\\nroom.pov") ;
  // a folder or a file with a longer name is not torn apart
  CHECK_EQ (PathInLines (L"C:\\a long folder\\b\\room.pov", 9), L"C:\\\na long folder\\\nb\\\nroom.pov") ;
  CHECK_EQ (PathInLines (L"a name alone, without a folder.pov", 9), L"a name alone, without a folder.pov") ;
  // nor are the two backslashes at the beginning of a network path
  CHECK_EQ (PathInLines (L"\\\\server\\share\\room.pov", 5), L"\\\\server\\\nshare\\\nroom.pov") ;
  CHECK_EQ (PathInLines (L"\\\\server\\share\\", 9), L"\\\\server\\\nshare\\") ;

  // whatever the length: nothing is left out, and a line is only too long when there is no backslash in it
  const std::wstring    path = L"\\\\server\\share\\The scenes of last year\\a\\b\\cc\\with all that belongs to them\\and one more folder\\room with a lamp.pov" ;
  int                   lost = 0 ;
  int                   over = 0 ;
  for (size_t most = 1 ; most <= path.size () + 1 ; most++)
  {
    const std::wstring  lines = PathInLines (path, most) ;
    std::wstring        whole ;
    size_t              from = 0 ;
    while (from <= lines.size ())
    {
      const size_t      end = lines.find (L'\n', from) == std::wstring::npos ? lines.size () : lines.find (L'\n', from) ;
      const std::wstring line = lines.substr (from, end - from) ;
      const size_t      slash = line.size () < 2 ? std::wstring::npos : line.find (L'\\', line.compare (0, 2, L"\\\\") == 0 ? 2 : 0) ;
      over += line.size () > most && slash != std::wstring::npos && slash + 1 < line.size () ;
      lost += line.empty () ;
      whole += line ;
      from = end + 1 ;
    }
    lost += whole != path ;
  }
  CHECK_EQ (lost, 0) ;
  CHECK_EQ (over, 0) ;
}
