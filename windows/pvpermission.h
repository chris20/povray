//******************************************************************************
///
/// @file windows/pvpermission.h
///
/// The questions to the user when a scene wants more than it may: the camera of
/// the computer (once its render has failed for that; the rule is in
/// rtrsupport/vidcapask.h), or another folder for its picture (before its render).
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

#ifndef POVRAY_WINDOWS_PVPERMISSION_H
#define POVRAY_WINDOWS_PVPERMISSION_H

#include <windows.h>

namespace povwin
{

enum CameraAnswer
{
  caNo,
  caThisTime,                   // for the render that starts next
  caAlways                      // from now on, for every scene
} ;

// Asks over Owner. Scene: the file that was rendered. Seconds: after that time without an answer it is a no, because files
// wait in the queue and the user may have left them to it; 0: the question stays until it is answered.
CameraAnswer AskForCamera (HWND Owner, const char *Scene, unsigned Seconds) ;

// Asks whether scenes may write into a folder from now on, though not into those in it: the picture of the next render is meant for it.
bool AskForFolder (HWND Owner, const char *Folder, unsigned Seconds) ;

}

#endif // POVRAY_WINDOWS_PVPERMISSION_H
