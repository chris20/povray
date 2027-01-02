//******************************************************************************
///
/// @file windows/pvfolder.h
///
/// Opening a folder, or showing one file in its folder, in the program that the
/// user has chosen for that. Pure Win32, no pvengine globals, so that the editor
/// and the tests can use it too.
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

#ifndef POVRAY_WINDOWS_PVFOLDER_H
#define POVRAY_WINDOWS_PVFOLDER_H

#include <windows.h>

#include <string>
#include <vector>

// Which program shows a folder is the user's choice: Explorer, or a file manager that has taken its place (Directory
// Opus is one). Such a program adds an action of its own to the class Folder and makes it the default; the action
// named "open" stays with Explorer. So a folder has to be opened with its default action, neither with "open" nor by
// starting explorer.exe. For one file, selected in its folder, there is SHOpenFolderAndSelectItems, which these
// programs answer too.
//
// OpenFolder and ShowFileInFolder leave the work to a thread of its own and return at once: a file manager can take its
// time to start, and a network drive that does not answer takes longer still. When it did not work, that thread says so
// in a message box over Owner. Wait is how many milliseconds the caller stays for the work to be done; only a program
// that is about to end needs it. An empty name, or a file without a folder in its name, does nothing.

namespace povwin
{

// Opens a folder.
void OpenFolder (HWND Owner, const char *Folder, DWORD Wait = 0) ;

// Opens the folder that a file is in, with the file selected; when that fails (the file is gone, say), only the folder.
void ShowFileInFolder (HWND Owner, const char *File, DWORD Wait = 0) ;

// Lets the user choose a folder, beginning with Start if there is such a folder. The name comes with a backslash at its end; it is
// empty when the user has chosen none.
std::string ChooseFolder (HWND Owner, const wchar_t *Title, const std::string& Start) ;

// The name of a folder with backslashes only and one at the end: without it "C:\Scenes" could be taken for a
// C:\Scenes.exe that lies beside it. An empty name stays empty.
std::wstring FolderForShell (const std::wstring& Folder) ;

// The folder that a file is in, with its last backslash; empty when the name has no folder.
std::wstring FolderOfFile (const std::wstring& File) ;

// Lets the user choose files to be opened in the editor, and begins in this folder whatever was opened last. (GetOpenFileName
// begins with the folder of the last file when it finds that better.) The names come in full, those that the program can use:
// the user is told of the others (pvfilename.h). A canceled dialog has none.
std::vector<std::string> ChooseFiles (HWND Owner, const wchar_t *Title, const std::string& Folder) ;

// What the first two functions ask of the shell and tell the user; a test puts functions of its own here.
struct FolderShell
{
  bool        (*Open) (HWND Owner, const wchar_t *Action, const wchar_t *Folder) ;      // Action NULL: the default one
  bool        (*Select) (const wchar_t *File) ;
  void        (*Tell) (HWND Owner, const wchar_t *Folder) ;                             // that it could not be opened
} ;

extern FolderShell TheFolderShell ;

}

#endif // POVRAY_WINDOWS_PVFOLDER_H
