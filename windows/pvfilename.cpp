//******************************************************************************
///
/// @file windows/pvfilename.cpp
///
/// Names of files that come from Windows, in the code page that the program has them in (see pvfilename.h).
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

#include <cstdio>
#include <cstring>

namespace povwin
{

namespace
{

const wchar_t           Title [] = L"POV-Ray for Windows" ;
const size_t            MostNames = 10 ;            // that a message shows

void TellUser (HWND Owner, const std::wstring& Text)
{
  MessageBoxW (Owner, Text.c_str (), Title, MB_OK | MB_ICONEXCLAMATION) ;
}

// a list of texts, each with its zero, with an empty one at its end (c_str () has that)
std::wstring WideList (const char *List)
{
  std::wstring          wide ;

  for (const char *s = List ; s != NULL && *s != '\0' ; s += strlen (s) + 1)
    wide += WideText (s) + L'\0' ;
  return (wide) ;
}

// The characters of the names that the code page lacks, each once, with a space in front. One that is not seen by itself,
// such as the two dots that a Mac puts behind a letter instead of on it, is given by its number.
std::wstring Lacking (const std::vector<std::wstring>& Names)
{
  std::wstring          found ;
  std::string           ignored ;

  for (size_t i = 0 ; i < Names.size () ; i++)
    for (size_t k = 0, n ; k < Names [i].size () ; k += n)
    {
      n = k + 1 < Names [i].size () && IS_SURROGATE_PAIR (Names [i] [k], Names [i] [k + 1]) ? 2 : 1 ;
      std::wstring      character = Names [i].substr (k, n) ;
      WORD              type = 0 ;
      wchar_t           number [16] ;
      if (NameInCodePage (character, ignored))
        continue ;
      if (n == 1 && (!GetStringTypeW (CT_CTYPE3, character.c_str (), 1, &type) || type == 0 || (type & (C3_NONSPACING | C3_VOWELMARK)) != 0))
      {
        swprintf_s (number, L"U+%04X", (unsigned) character [0]) ;
        character = number ;
      }
      character = L" " + character ;
      if ((found + L" ").find (character + L" ") == std::wstring::npos)
        found += character ;
    }
  return (found) ;
}

std::wstring NotUsable (const std::vector<std::wstring>& Names)
{
  std::wstring          text = L"POV-Ray for Windows cannot use names of files and folders with these characters:" + Lacking (Names) + L"\n" ;
  wchar_t               more [32] ;

  for (size_t i = 0 ; i < Names.size () && i < MostNames ; i++)
    text += L"\n" + Names [i] ;
  if (Names.size () > MostNames)
  {
    swprintf_s (more, L"\nand %u more", (unsigned) (Names.size () - MostNames)) ;
    text += more ;
  }
  return (text) ;
}

void TellTooLong (const OPENFILENAMEA *Choice)
{
  wchar_t               text [128] ;

  if ((Choice->Flags & OFN_ALLOWMULTISELECT) != 0)
    TheFileNameShell.Tell (Choice->hwndOwner, L"Too many files were selected at once.\n\nPlease select fewer files at a time.") ;
  else
  {
    swprintf_s (text, L"The name of the file is too long: with its folder it can have at most %d characters.",
              (int) (Choice->nMaxFile < _MAX_PATH ? Choice->nMaxFile : _MAX_PATH) - 1) ;
    TheFileNameShell.Tell (Choice->hwndOwner, text) ;
  }
}

BOOL ChooseName (OPENFILENAMEA *Choice, bool Save)
{
  const std::wstring    filter = WideList (Choice->lpstrFilter) ;
  const std::wstring    folder = WideText (Choice->lpstrInitialDir) ;
  const std::wstring    title = WideText (Choice->lpstrTitle) ;
  const std::wstring    extension = WideText (Choice->lpstrDefExt) ;
  std::vector<wchar_t>  file (Choice->nMaxFile + 1) ;
  OPENFILENAMEW         wide = { sizeof (wide) } ;

  wcsncpy (&file [0], WideText (Choice->lpstrFile).c_str (), Choice->nMaxFile) ;
  wide.hwndOwner = Choice->hwndOwner ;
  wide.hInstance = Choice->hInstance ;
  wide.lpstrFilter = Choice->lpstrFilter == NULL ? NULL : filter.c_str () ;
  wide.nFilterIndex = Choice->nFilterIndex ;
  wide.lpstrFile = &file [0] ;
  wide.nMaxFile = Choice->nMaxFile ;
  wide.lpstrInitialDir = Choice->lpstrInitialDir == NULL ? NULL : folder.c_str () ;
  wide.lpstrTitle = Choice->lpstrTitle == NULL ? NULL : title.c_str () ;
  wide.lpstrDefExt = Choice->lpstrDefExt == NULL ? NULL : extension.c_str () ;
  wide.Flags = Choice->Flags ;

  for (;;)
  {
    if (!(Save ? TheFileNameShell.Save : TheFileNameShell.Open) (&wide))
    {
      if (TheFileNameShell.Error () == FNERR_BUFFERTOOSMALL)
        TellTooLong (Choice) ;
      return (FALSE) ;
    }

    // one file has its folder in front of it; several have it as the first of the texts, each of which ends with a zero
    const wchar_t       *s = &file [wide.nFileOffset] ;
    const bool          several = wide.nFileOffset > 0 && file [wide.nFileOffset - 1] == L'\0' ;
    std::wstring        path = several ? std::wstring (&file [0]) : std::wstring (&file [0], wide.nFileOffset) ;
    std::string         names, name ;
    std::vector<std::wstring> notUsable ;
    const bool          usable = NameInCodePage (path, name) ;

    names = name ;
    if (several)
    {
      names += '\0' ;
      if (path.empty () || path [path.size () - 1] != L'\\')
        path += L'\\' ;
    }
    const size_t        first = names.size () ;
    do
    {
      if (usable && NameInCodePage (s, name))
        names += name + '\0' ;
      else
        notUsable.push_back (path + s) ;
      s += wcslen (s) + 1 ;
    } while (several && *s != L'\0') ;

    if (Save && !notUsable.empty ())
    {
      // the dialog comes again, with this name
      TheFileNameShell.Tell (Choice->hwndOwner, NotUsable (notUsable) + L"\n\nPlease choose another name, or another folder.") ;
      continue ;
    }
    SayNotUsable (Choice->hwndOwner, notUsable) ;
    if (names.size () == first)
      return (FALSE) ;
    if (names.size () + (several ? 1 : 0) > Choice->nMaxFile)       // (a character can take more than one byte)
    {
      TellTooLong (Choice) ;
      return (FALSE) ;
    }
    memcpy (Choice->lpstrFile, names.data (), names.size ()) ;
    if (names.size () < Choice->nMaxFile)
      Choice->lpstrFile [names.size ()] = '\0' ;
    Choice->nFileOffset = (WORD) first ;
    Choice->nFilterIndex = wide.nFilterIndex ;
    Choice->Flags = wide.Flags ;
    return (TRUE) ;
  }
}

}

FileNameShell           TheFileNameShell = { GetOpenFileNameW, GetSaveFileNameW, CommDlgExtendedError, TellUser, GetShortPathNameW } ;

bool NameInCodePage (const std::wstring& Name, std::string& Result)
{
  // (UTF-8, a choice in the settings of Windows, has every character, and takes no such question)
  const bool            utf8 = GetACP () == CP_UTF8 ;
  const DWORD           flags = utf8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS ;
  BOOL                  lacking = FALSE ;
  int                   length ;

  Result.clear () ;
  if (Name.empty ())
    return (true) ;
  length = WideCharToMultiByte (CP_ACP, flags, Name.c_str (), (int) Name.size (), NULL, 0, NULL, NULL) ;
  if (length <= 0)
    return (false) ;
  Result.resize (length) ;
  WideCharToMultiByte (CP_ACP, flags, Name.c_str (), (int) Name.size (), &Result [0], length, NULL, utf8 ? NULL : &lacking) ;
  return (!lacking) ;
}

std::string NameToUse (const std::wstring& Name)
{
  std::string           result ;
  std::vector<wchar_t>  brief (32768) ;

  if (NameInCodePage (Name, result))
    return (result) ;
  const DWORD           length = TheFileNameShell.Short (Name.c_str (), &brief [0], (DWORD) brief.size ()) ;
  if (length == 0 || length >= brief.size () || !NameInCodePage (&brief [0], result))
    result.clear () ;
  return (result) ;
}

std::wstring PathInLines (const std::wstring& Path, size_t Most)
{
  std::wstring          lines ;
  size_t                from = 0 ;

  while (Path.size () - from > Most)
  {
    size_t              end = 0 ;                   // behind the last backslash that is still on this line, or else behind the next one

    for (size_t i = from + 1 ; i + 1 < Path.size () && (i < from + Most || end == 0) ; i++)
      if (Path [i] == L'\\' && Path [i - 1] != L'\\')
        end = i + 1 ;
    if (end == 0)
      break ;
    lines += Path.substr (from, end - from) + L'\n' ;
    from = end ;
  }
  return (lines + Path.substr (from)) ;
}

std::wstring WideText (const char *Text)
{
  int                   length = Text == NULL || *Text == '\0' ? 0 : MultiByteToWideChar (CP_ACP, 0, Text, -1, NULL, 0) ;

  if (length < 2)
    return (std::wstring ()) ;
  std::wstring          wide (length, L'\0') ;
  MultiByteToWideChar (CP_ACP, 0, Text, -1, &wide [0], length) ;
  wide.resize (length - 1) ;
  return (wide) ;
}

std::wstring WideIniText (const std::string& Text)
{
  std::wstring          wide (Text.size () + 1, L'\0') ;
  const int             length = MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, Text.c_str (), -1, &wide [0], (int) wide.size ()) ;

  return (length > 0 ? wide.substr (0, length - 1) : WideText (Text.c_str ())) ;
}

BOOL ChooseOpenName (OPENFILENAMEA *Choice)
{
  return (ChooseName (Choice, false)) ;
}

BOOL ChooseSaveName (OPENFILENAMEA *Choice)
{
  return (ChooseName (Choice, true)) ;
}

std::wstring DroppedName (HDROP Files, UINT Index)
{
  std::vector<wchar_t>  name (DragQueryFileW (Files, Index, NULL, 0) + 1) ;

  DragQueryFileW (Files, Index, &name [0], (UINT) name.size ()) ;
  return (std::wstring (&name [0])) ;
}

std::vector<std::wstring> ChangedArguments (const wchar_t *CommandLine)
{
  std::vector<std::wstring> changed ;
  std::string           ignored ;
  int                   count = 0 ;
  wchar_t               **arguments = *CommandLine == L'\0' ? NULL : CommandLineToArgvW (CommandLine, &count) ;

  for (int i = 1 ; arguments != NULL && i < count ; i++)
    if (!NameInCodePage (arguments [i], ignored))
      changed.push_back (arguments [i]) ;
  LocalFree (arguments) ;
  return (changed) ;
}

std::string SoleQuotedName (const char *CommandLine)
{
  const auto  blank = [] (char c) { return (c == ' ' || c == '\t') ; } ;
  const char  *s = CommandLine ;

  while (blank (*s))
    s++ ;
  if (_strnicmp (s, "/INIDIR", 7) == 0 && blank (s [7]))
  {
    for (s += 7 ; blank (*s) ; s++) ;
    const char quote = *s == '"' || *s == '\'' ? *s++ : '\0' ;
    // (an apostrophe within a name does not end it: only one with a blank behind it does)
    while (*s != '\0' && !(quote == '\0' ? blank (*s) : *s == quote && (quote == '"' || s [1] == '\0' || blank (s [1]))))
      s++ ;
    if (quote != '\0' && *s != '\0')
      s++ ;
    while (blank (*s))
      s++ ;
  }
  if (*s++ != '"')
    return ("") ;
  const char  *end = strchr (s, '"') ;
  if (end == NULL || end [1 + strspn (end + 1, " \t")] != '\0')
    return ("") ;
  return (std::string (s, end)) ;
}

void SayNotUsable (HWND Owner, const std::vector<std::wstring>& Names)
{
  if (!Names.empty ())
    TheFileNameShell.Tell (Owner, NotUsable (Names)) ;
}

}
