//******************************************************************************
///
/// @file windows/pvfilename.h
///
/// Names of files that come from Windows, in the code page that the program has them in.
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


#ifndef POVRAY_WINDOWS_PVFILENAME_H
#define POVRAY_WINDOWS_PVFILENAME_H

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <string>
#include <vector>

// The program has the names of files in the code page of Windows, which in the West is one of some 200 characters. A name
// with others cannot be used here, and Windows does not say so: asked for such a name in the code page it puts characters
// there that look alike. "Omega.pov" with a Greek first letter becomes the plain "Omega.pov", which can be another file.
// The functions here give only names that are right, and tell the user about the others.

namespace povwin
{

// Name in the code page. False if the page lacks a character of it: Result has a question mark there.
bool NameInCodePage (const std::wstring& Name, std::string& Result) ;

// The name for a file or folder that is there and that nobody has chosen, such as the folder of the user. If the page lacks a character of it,
// this is its short name (C:\Users\4F2A~1), which Windows gives such files on most drives; empty if it has none.
std::string NameToUse (const std::wstring& Name) ;

// a text of the program, or a name that it has, for a function of Windows that takes every character
std::wstring WideText (const char *Text) ;

// Text from an INI file, or a message about it. What can be read as UTF-8 is taken as that, as POV-Ray does.
std::wstring WideIniText (const std::string& Text) ;

// In place of GetOpenFileName and GetSaveFileName. Only those of the chosen files come back that the program can name; when
// a name for saving is none of these, the dialog comes again. The user is told, also when the names are too long for the
// caller. No hooks, templates or custom filters, and neither lpstrFileTitle nor nFileExtension is given back.
BOOL ChooseOpenName (OPENFILENAMEA *Choice) ;
BOOL ChooseSaveName (OPENFILENAMEA *Choice) ;

// One of the files that were dropped on a window. NameInCodePage tells whether the program can use it.
std::wstring DroppedName (HDROP Files, UINT Index) ;

// The arguments of a command line, the program's own name left out, that have changed on their way into the code page.
std::vector<std::wstring> ChangedArguments (const wchar_t *CommandLine) ;

// The name of a file, if the command line (without the program's own name) is that name in double quotes and nothing else: Windows makes
// it so for a kind of files that was given to the program with "Open with". /INIDIR and its folder may stand before it. Otherwise empty.
// (Whether there is such a file is not asked.)
std::string SoleQuotedName (const char *CommandLine) ;

// A path for a tip, whole. Where a line of it would be longer than Most characters there is a line break behind a backslash; a name that is
// longer than that stays in one piece.
std::wstring PathInLines (const std::wstring& Path, size_t Most) ;

// Tells the user which files cannot be used, and which characters are the reason; nothing if there are no files.
void SayNotUsable (HWND Owner, const std::vector<std::wstring>& Names) ;

// What these functions ask of Windows and tell the user; a test puts functions of its own here.
struct FileNameShell
{
  BOOL        (WINAPI *Open) (OPENFILENAMEW *Choice) ;
  BOOL        (WINAPI *Save) (OPENFILENAMEW *Choice) ;
  DWORD       (WINAPI *Error) (void) ;
  void        (*Tell) (HWND Owner, const std::wstring& Text) ;
  DWORD       (WINAPI *Short) (const wchar_t *Name, wchar_t *Result, DWORD Size) ;
} ;

extern FileNameShell    TheFileNameShell ;

}

#endif // POVRAY_WINDOWS_PVFILENAME_H
