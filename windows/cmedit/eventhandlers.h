//******************************************************************************
///
/// @file windows/cmedit/eventhandlers.h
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

#ifndef __EVENTHANDLERS_H__
#define __EVENTHANDLERS_H__

#include <string>
#include <vector>

bool HandleCommand (WPARAM wParam, LPARAM lParam) ;
void SaveFileAs (CCodeMax *e, const EditTagStruct &Tag) ;
void OpenFileUnderCursorClick (WPARAM wParam, LPARAM lParam) ;   // IncludeFilename, or CommandLine if there is none
void PageSetupClick (HWND Owner = NULL) ;            // Owner, so the Preferences can own it
int PrintText (CCodeMax *e, const CodemaxPrintEx &What, const char *Output) ;     // on the printer of What.DC
int MetricToInchThousandths (int Hundredths) ;       // hundredths of a millimeter in thousandths of an inch
RECT MarginsOfPage (bool &Metric) ;                  // in hundredths of a millimeter if Metric is set afterwards, else in thousandths of an inch
// The folders that an INI file names in its Library_Path lines, as a render takes them. The program hands this function over
// (pvlibfolders.h), since only POV-Ray's own parser knows what such a line means; without it there are none. Asked without a
// file, it gives the program's own include folder, or none if that is not to be searched.
typedef std::vector<std::string> (*LibraryFoldersFunction) (const std::string &IniFile) ;
extern "C" void SetLibraryFolders (LibraryFoldersFunction Folders) ;
CStdString FindIncludeFile (LPCSTR Name, LPCSTR Current) ;    // the file that Name in an #include in the file Current leads to

#endif

