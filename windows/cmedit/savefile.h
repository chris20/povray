//******************************************************************************
///
/// @file windows/cmedit/savefile.h
///
/// How a text gets into its file, also while somebody reads that file.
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

#ifndef POVRAY_WINDOWS_CMEDIT_SAVEFILE_H
#define POVRAY_WINDOWS_CMEDIT_SAVEFILE_H

// Before another text is written to a file: what the file has goes to <name>.bak, in place of an older backup. Mostly the file
// itself gets that name. If somebody has it open who does not allow that but lets others write to it, it stays, and the backup is a
// copy. After bkFailed (GetLastError has the reason) and bkReadOnly both files are as they were. MoveFromBackup brings a file back
// after bkMoved, in place of what has been written since.
enum TBackup { bkNoFile, bkMoved, bkCopied, bkReadOnly, bkFailed } ;
TBackup MoveToBackup (LPCSTR FileName) ;
bool MoveFromBackup (LPCSTR FileName) ;

// Writes a text to a file, which is made if there is none. Whoever reads the file just now and lets others delete it, as a render does
// that is parsing it, goes on with the old text: the new one goes to a new file of this name, and the old one goes when nobody reads it any
// more. False: it could not be written, and GetLastError has the reason. The file has what it had then: that the disk is full, for instance,
// shows before anything is changed.
bool WriteTextFile (LPCSTR FileName, const char *Text, DWORD Length) ;

#endif
