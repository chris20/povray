//******************************************************************************
///
/// @file windows/cmedit/builtin.h
///
/// The files that are built into the program, in the editor.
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

#ifndef __BUILTIN_H__
#define __BUILTIN_H__

#include <windows.h>
#include <string>
#include <vector>

// The files that are built into the program are known by names such as <builtin>/colors.inc. No such file is on a disk
// (Windows allows no '<' in a file name), the name is not relative to anything, and nobody can change the file: the editor
// shows it read-only. The program has the files; it hands these two functions over before the first file is opened.
struct BuiltinFiles
{
  // the text of a file, with the line ends of Windows. Name (<builtin>/...) becomes the name as the program writes it,
  // which may differ in letter case. false if there is no such file, or if it is no text (a picture, a font)
  bool                     (*Read) (std::string &Name, std::string &Text) ;
  // the names of the standard include files that are texts, without <builtin>/, sorted
  std::vector<std::string> (*List) (void) ;
} ;

extern "C" void SetBuiltinFiles (const BuiltinFiles *Files) ;

bool IsBuiltinName (LPCSTR FileName) ;              // <builtin>/ and anything after it
std::string BuiltinName (LPCSTR FileName) ;         // <builtin>/ and this name
bool ReadBuiltinFile (std::string &Name, std::string &Text) ;    // as BuiltinFiles::Read
bool IsBuiltinInclude (LPCSTR FileName) ;           // whether it is the name (<builtin>/...) of a file on the list
std::vector<std::string> NamesWithWords (const std::vector<std::string> &Names, const char *Words) ;     // see ContainsWords
void OpenBuiltinFileDialog (void) ;                 // the user chooses one of the files on the list, and it is opened

#endif
