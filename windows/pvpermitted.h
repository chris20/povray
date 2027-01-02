//******************************************************************************
///
/// @file windows/pvpermitted.h
///
/// The folders that scenes may write into or read from, as pvengine.ini has them.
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

#ifndef POVRAY_WINDOWS_PVPERMITTED_H
#define POVRAY_WINDOWS_PVPERMITTED_H

#include <string>
#include <vector>

namespace povwin
{

// A folder that scenes may write into or read from, beside those that are always open to them: an entry of [Permitted Output Paths] or
// [Permitted Input Paths] in pvengine.ini.
struct PermittedFolder
{
  explicit PermittedFolder (const std::string& Folder = std::string (), bool WithFolders = true) : Folder (Folder), WithFolders (WithFolders) {}

  std::string           Folder ;
  bool                  WithFolders ;           // the folders in it are permitted too
} ;

// An entry as pvengine.ini has it. A name alone stands for the folder and for all folders in it, as in every version before 3.8. A mark behind
// the name says that only the folder itself is meant. No folder can have the character that the mark begins with in its name, so a version that
// does not know the mark permits nothing with such an entry. A scene can still ask for a folder with that name: there is no text for it (it would
// be read as that of another folder).
std::string PermittedText (const PermittedFolder& Entry) ;
PermittedFolder PermittedFolderOf (const std::string& Text) ;

// Whether the program may offer to permit a folder, because a scene or the INI file that came with it wants to write there. Not where Windows
// and other programs keep what they start or read on their own: a scene from somebody else could change that. Closed: these folders, each with
// all that is in it. Alone: folders where such things are too, but not in every folder in them, which can be offered: the user's folder and that
// of this program. (In the settings the user can permit every folder.)
bool CanOfferFolder (const std::string& Folder, const std::vector<std::string>& Closed, const std::vector<std::string>& Alone) ;

// Whether a folder has a name as those on other computers have it, or one that only programs use ("\\?\C:\pics\"). Such a name can lead to a
// folder of this computer too ("\\localhost\c$\Users"), and which one it is cannot be seen without asking the other computer, which would tell
// it who the user is. So the program does not offer to permit it.
bool FolderIsElsewhere (const std::string& Folder) ;

// The name under which a folder is kept that the user permits: without short names. Empty if there is no such folder.
std::string FolderToPermit (const std::string& Folder) ;

// The name that a permitted folder must have for the engine, which looks at the long name of the folder that a file is in, in the code page
// (Platform.TestAccessAllowed, vfe/win/vfeplatform.cpp). The name itself if there is no such folder, or if another computer would have to be asked.
std::string FolderAsCompared (const std::string& Folder) ;

// For Closed: the folders of programs and of their settings, as this Windows has them. For Alone: the user's folder.
std::vector<std::string> FoldersOfPrograms (void) ;
std::string FolderOfUser (void) ;

// The folder that a name leads to, without short names, and past links on the way. The name itself if there is no such folder, or if it is on
// another computer.
std::string FolderItLeadsTo (const std::string& Folder) ;

}

#endif // POVRAY_WINDOWS_PVPERMITTED_H
